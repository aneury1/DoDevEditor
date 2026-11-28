#pragma once
#include <filesystem>
#include <string>
namespace clangformat {
// Format a snapshot through stdin/stdout, never write the original source file.
std::string format(const std::string& executable, const std::string& style,
                   const std::filesystem::path& filename,
                   const std::string& source, int timeoutSeconds);
bool supports(const std::string& extensions,
              const std::filesystem::path& filename);
}  // namespace clangformat
