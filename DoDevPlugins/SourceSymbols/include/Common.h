#pragma once
#include "Utf8Path.h"
#include <algorithm>
#include <dodev/sdk/Plugin.h>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
using namespace dodev::sdk;
using dodev::v2::pathFromUtf8;
using dodev::v2::pathToUtf8;
inline std::string readFile(const std::string &path) {
  std::ifstream f(pathFromUtf8(path), std::ios::binary);
  if (!f)
    throw std::runtime_error("Cannot read file");
  std::string s;
  char b[8192];
  while (f.read(b, sizeof b) || f.gcount()) {
    s.append(b, size_t(f.gcount()));
    if (s.size() > 2 * 1024 * 1024)
      throw std::runtime_error("File limit exceeded");
  }
  return s;
}
inline void writeFile(const std::string &path, const std::string &text) {
  if (path.empty() || std::filesystem::exists(pathFromUtf8(path)))
    throw std::runtime_error("Choose a new export filename");
  std::ofstream f(pathFromUtf8(path), std::ios::binary);
  f.write(text.data(), text.size());
  if (!f)
    throw std::runtime_error("Export failed");
}
inline std::string clean(std::string s) {
  std::replace(s.begin(), s.end(), '\0', '?');
  return s;
}
