#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
namespace packager {
namespace fs = std::filesystem;
using Cancel = std::function<bool()>;
std::vector<fs::path> decodeSelection(const std::string &);
std::string archive(const fs::path &root, const std::vector<fs::path> &selected,
                    bool whole, const Cancel &cancel = {});
void save(const fs::path &path, const std::string &bytes);
std::string qrText(const std::string &bytes);
std::string upload(const std::string &url, const std::string &bytes,
                   const std::string &token, bool multipart,
                   const Cancel &cancel = {});
} // namespace packager
