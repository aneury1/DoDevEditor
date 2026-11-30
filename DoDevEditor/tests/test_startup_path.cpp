#include <dodev/v2/StartupPath.h>
#include <fstream>
#include <iostream>
using namespace dodev::v2;
namespace fs = std::filesystem;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main(int argc, char **argv) {
  try {
    if (argc != 2)
      return 2;
    auto root = fs::absolute(argv[1]);
    fs::create_directories(root);
    auto p = root / pathFromUtf8("folder with spaces ñ");
    fs::create_directories(p);
    auto f = p / pathFromUtf8("file α.cpp");
    std::ofstream(f) << "test";
    auto old = fs::current_path();
    fs::current_path(p);
    CHECK(startupPath({}).path.empty());
    CHECK(startupPath({"."}).folder);
    CHECK(fs::equivalent(startupPath({"."}).path, p));
    CHECK(startupPath({pathToUtf8(f.filename())}).path == f);
    CHECK(!startupPath({pathToUtf8(f)}).folder);
    CHECK(startupPath({"--", pathToUtf8(p)}).folder);
    bool failed = false;
    try {
      startupPath({"missing-file"});
    } catch (...) {
      failed = true;
    }
    CHECK(failed);
    failed = false;
    try {
      startupPath({".", "."});
    } catch (...) {
      failed = true;
    }
    CHECK(failed);
    fs::current_path(old);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
