#include <chrono>
#include <dodev/v2/FileOperations.h>
#include <dodev/v2/Host.h>
#include <dodev/v2/Utf8Path.h>
#include <fstream>
#include <iostream>
#include <thread>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error(#x);                                            \
  } while (0)
int main(int argc, char **argv) {
  try {
    CHECK(argc == 3);
    auto base = fs::absolute(pathFromUtf8(argv[2]));
    fs::remove_all(base);
    auto root = base / "project";
    fs::create_directories(root / "source");
    fs::create_directories(root / "dest");
    std::ofstream(root / "source" / "a.txt") << "hello";
    std::ofstream(root / "source" / "b.txt") << "world";
    auto selected =
        fileops::selected(root, {root / "source", root / "source" / "a.txt"});
    CHECK(selected.size() == 1);
    fileops::transfer(root, selected, root / "dest", false);
    CHECK(fs::exists(root / "dest" / "source" / "a.txt"));
    bool failed = false;
    try {
      fileops::transfer(root, selected, root / "dest", false);
    } catch (...) {
      failed = true;
    }
    CHECK(failed);
    fileops::transfer(root, {root / "source" / "b.txt"}, root / "dest", true);
    CHECK(!fs::exists(root / "source" / "b.txt") &&
          fs::exists(root / "dest" / "b.txt"));
    Host h(base / "home");
    h.workspace(root, false);
    std::string err;
    CHECK(h.load(pathFromUtf8(argv[1]), err));
    auto v = h.open("packager.workspace");
    CHECK(v != 0 && h.workspaceFactories().size() == 1);
    auto p = pathToUtf8(root / "source" / "a.txt");
    h.fileSelection(std::to_string(p.size()) + ":" + p);
    CHECK(h.execute("packager.selected"));
    CHECK(h.setValue(v, "destination", pathToUtf8(base / "selected.zip")));
    CHECK(h.execute("packager.save", v));
    auto wait = [&] {
      for (int i = 0; i < 500 && h.jobCount(); ++i) {
        h.pollJobs();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      CHECK(h.jobCount() == 0);
    };
    wait();
    CHECK(fs::is_regular_file(base / "selected.zip"));
    CHECK(h.execute("packager.qr", v));
    wait();
    bool preview = false;
    for (auto &x : h.views())
      if (x.second.factory == "packager.qr")
        preview = true;
    CHECK(preview);
    CHECK(h.unload("com.dodev.packager"));
    std::cout << "File operations and Packager host integration passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
