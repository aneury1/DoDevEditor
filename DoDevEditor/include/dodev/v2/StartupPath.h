#pragma once
#include "Utf8Path.h"
#include <filesystem>
#include <stdexcept>
#include <vector>
namespace dodev::v2 {
struct StartupPath {
  std::filesystem::path path;
  bool folder = false;
};
inline StartupPath startupPath(const std::vector<std::string> &args) {
  size_t i = 0;
  if (!args.empty() && args[0] == "--")
    ++i;
  if (i == args.size())
    return {};
  if (args.size() - i != 1 || args[i].empty())
    throw std::runtime_error("Usage: DoDevEditorV2 [--] [file-or-folder]");
  auto p = std::filesystem::absolute(pathFromUtf8(args[i])).lexically_normal();
  std::error_code ec;
  auto status = std::filesystem::status(p, ec);
  if (!ec && std::filesystem::is_directory(status))
    return {p, true};
  if (!ec && std::filesystem::is_regular_file(status))
    return {p, false};
  throw std::runtime_error("File or folder is unavailable: " + pathToUtf8(p));
}
} // namespace dodev::v2
