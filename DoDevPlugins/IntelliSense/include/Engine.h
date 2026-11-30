#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
namespace intel {
namespace fs = std::filesystem;
using Words = std::set<std::string>;
using Catalog = std::map<std::string, Words>;
struct Index {
  Catalog keywords, workspace, libraries;
  size_t files = 0, libraryFiles = 0;
  bool limited = false;
};
struct Options {
  bool keywords = true, document = true, workspace = true, libraries = true;
  size_t maximum = 50;
};
using Cancel = std::function<bool()>;
std::string language(const fs::path &);
Words words(const std::string &, size_t limit = 20000);
Catalog keywords();
std::vector<std::string> complete(const Index &, const Options &,
                                  const std::string &, const std::string &,
                                  const std::string &, const std::string &);
Index build(const fs::path &, const fs::path &, const fs::path &,
            const std::vector<fs::path> &, const Cancel &, bool force = false);
} // namespace intel
