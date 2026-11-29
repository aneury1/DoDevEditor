#include <dodev/v2/WorkspaceFiles.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs = std::filesystem;
using namespace dodev::v2;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main(int argc, char **argv) {
  try {
    if (argc != 2)
      return 2;
    fs::path base = argv[1], root = base / "project",
             outside = base / "project-other";
    fs::remove_all(base);
    fs::create_directories(root / "src");
    fs::create_directories(outside);
    std::ofstream(root / "README.md") << "readme";
    std::ofstream(root / "src" / "main.cpp") << "int main(){}";
    std::ofstream(outside / "secret.txt") << "outside";
    std::error_code ec;
    fs::create_directory_symlink(outside, root / "escape", ec);
    CHECK(workspaceEntries({}, root).empty());
    CHECK(workspaceEntries(root, outside).empty());
    CHECK(workspaceEntries(root, root / "escape").empty());
    auto rows = workspaceEntries(root, root);
    CHECK(rows.size() == 2);
    CHECK(rows[0].directory && rows[0].path.filename() == "src");
    CHECK(!rows[1].directory && rows[1].path.filename() == "README.md");
    auto sub = workspaceEntries(root, root / "src");
    CHECK(sub.size() == 1 && sub[0].path.filename() == "main.cpp");
    fs::remove_all(base);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
