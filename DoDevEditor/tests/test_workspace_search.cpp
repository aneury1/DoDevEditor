#include <dodev/v2/WorkspaceSearch.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace dodev::v2;
namespace fs = std::filesystem;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main(int argc, char **argv) {
  try {
    if (argc != 2)
      return 2;
    fs::path base = argv[1], root = base / "project";
    fs::remove_all(base);
    fs::create_directories(root / "src");
    fs::create_directories(root / ".git");
    fs::create_directories(base / "outside");
    std::ofstream(root / "src" / "test.cpp") << "Needle needle_x\nneedle\n";
    std::ofstream(root / "readme.md") << "needle\n";
    std::ofstream(root / ".git" / "hidden") << "needle";
    std::ofstream(base / "outside" / "secret.txt") << "needle";
    {
      std::ofstream f(root / "binary.bin", std::ios::binary);
      f.write("needle\0", 7);
    }
    std::error_code ec;
    fs::create_directory_symlink(base / "outside", root / "link", ec);
    auto index = indexWorkspace(root);
    CHECK(index.files.size() == 3);
    CHECK(indexWorkspace(root, 1).limited);
    SearchOptions o;
    o.text = "needle";
    auto result = searchWorkspace(root, o);
    CHECK(result.hits.size() == 4);
    CHECK(result.skipped == 1);
    o.include = "*.cpp";
    o.wholeWord = true;
    result = searchWorkspace(root, o);
    CHECK(result.hits.size() == 2);
    CHECK(result.hits[1].line == 2 && result.hits[1].column == 1);
    o.matchCase = true;
    CHECK(searchWorkspace(root, o).hits.size() == 1);
    o.matchCase = false;
    o.regex = true;
    o.text = "n[e]+dle";
    CHECK(searchWorkspace(root, o).hits.size() == 2);
    o.exclude = "src/*";
    CHECK(searchWorkspace(root, o).hits.empty());
    o.exclude = "";
    o.text = "[";
    bool failed = false;
    try {
      searchWorkspace(root, o);
    } catch (const std::exception &) {
      failed = true;
    }
    CHECK(failed);
    o.regex = false;
    o.text = "needle";
    CHECK(searchWorkspace(root, o, 1).limited);
    CHECK(searchWorkspace({}, o).hits.empty());
    fs::remove_all(base);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
