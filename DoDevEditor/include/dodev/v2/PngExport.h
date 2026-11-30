#pragma once
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
namespace dodev::v2 {
inline std::string decodePngHex(std::string_view hex) {
  if (hex.size() < 16 || hex.size() % 2 || hex.size() > 16 * 1024 * 1024)
    throw std::runtime_error("Invalid PNG data size");
  auto nib = [](char c) {
    return c >= '0' && c <= '9'   ? c - '0'
           : c >= 'a' && c <= 'f' ? c - 'a' + 10
           : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                  : -1;
  };
  std::string bytes;
  bytes.reserve(hex.size() / 2);
  for (size_t i = 0; i < hex.size(); i += 2) {
    auto a = nib(hex[i]), b = nib(hex[i + 1]);
    if (a < 0 || b < 0)
      throw std::runtime_error("Invalid PNG hexadecimal data");
    bytes.push_back(static_cast<char>(a * 16 + b));
  }
  if (bytes.compare(0, 8, "\x89PNG\r\n\x1a\n", 8) != 0)
    throw std::runtime_error("Not a PNG image");
  return bytes;
}
// Caller is responsible for requesting overwrite confirmation before calling.
inline void savePngHex(const std::filesystem::path &path,
                       std::string_view hex) {
  auto bytes =
      decodePngHex(hex); // validate before opening/truncating the target
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out)
    throw std::runtime_error("Cannot open PNG destination");
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  out.close();
  if (!out)
    throw std::runtime_error("Cannot write PNG destination");
}
} // namespace dodev::v2
