#include "Engine.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error(#x);                                            \
  } while (0)
int main(int argc, char **argv) {
  try {
    CHECK(argc == 2);
    auto base = intel::fs::u8path(argv[1]);
    intel::fs::remove_all(base);
    intel::fs::create_directories(base / "project");
    intel::fs::create_directories(base / "lib");
    std::ofstream(base / "project" / "main.cpp") << "class ProjectWidget {};";
    std::ofstream(base / "lib" / "library.h") << "void LibraryWidget();";
    auto db = base / "data";
    auto index = intel::build(base / "project", db / "project.sqlite",
                              db / "catalog.sqlite", {base / "lib"}, {});
    intel::Options o;
    auto has = [&](std::string prefix, std::string word,
                   std::string qualifier = {}, std::string doc = {}) {
      auto r = intel::complete(index, o, "cpp", prefix, qualifier, doc);
      return std::find(r.begin(), r.end(), word) != r.end();
    };
    CHECK(has("cons", "constexpr"));
    CHECK(has("vec", "vector", "std"));
    CHECK(has("Project", "ProjectWidget"));
    CHECK(has("Library", "LibraryWidget"));
    CHECK(has("Unsaved", "UnsavedName", {}, "int UnsavedName;"));
    CHECK(intel::fs::exists(db / "catalog.sqlite"));
    CHECK(index.files == 1);
    std::ofstream(base / "project" / "main.cpp", std::ios::trunc)
        << "class ReplacementWidget {};";
    index = intel::build(base / "project", db / "project.sqlite",
                         db / "catalog.sqlite", {}, {});
    CHECK(has("Replacement", "ReplacementWidget"));
    CHECK(!has("Project", "ProjectWidget"));
    CHECK(!has("Library", "LibraryWidget"));
    intel::fs::remove(base / "project" / "main.cpp");
    index = intel::build(base / "project", db / "project.sqlite",
                         db / "catalog.sqlite", {}, {});
    CHECK(!has("Replacement", "ReplacementWidget"));
    CHECK(index.files == 0);
    bool cancelled = false;
    try {
      intel::build(base / "project", db / "project.sqlite",
                   db / "catalog.sqlite", {}, [] { return true; });
    } catch (...) {
      cancelled = true;
    }
    CHECK(cancelled);
    o.keywords = false;
    CHECK(!has("cons", "constexpr"));
    std::cout << "IntelliSense engine regression passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
