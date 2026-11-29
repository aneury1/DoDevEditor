#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace dodev::v2 {
// The public SDK exchanges UTF-8 bytes through char strings, not char8_t.
// Preserve the encoding on Windows and on Unix across C++17 and C++20+.
inline std::string pathToUtf8(const std::filesystem::path &path) {
  const auto bytes = path.u8string();
  return std::string(reinterpret_cast<const char *>(bytes.data()),
                     bytes.size());
}
inline std::filesystem::path pathFromUtf8(std::string_view bytes) {
#if defined(__cpp_char8_t)
  std::u8string text;
  text.reserve(bytes.size());
  for (unsigned char c : bytes)
    text.push_back(static_cast<char8_t>(c));
  return std::filesystem::path(text);
#else
  return std::filesystem::u8path(bytes.begin(), bytes.end());
#endif
}
} // namespace dodev::v2
