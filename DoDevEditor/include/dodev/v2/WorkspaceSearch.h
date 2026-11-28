#pragma once
#include <atomic>
#include <filesystem>
#include <string>
#include <vector>
namespace dodev::v2 {
struct SearchOptions {
  std::string text, include, exclude;
  bool matchCase = false, wholeWord = false, regex = false;
};
struct SearchHit {
  std::filesystem::path path;
  size_t line, column;
  std::string preview;
};
struct FileIndex {
  std::vector<std::filesystem::path> files;
  bool limited = false;
};
struct SearchResult {
  std::vector<SearchHit> hits;
  size_t scanned = 0, skipped = 0;
  bool limited = false;
};
FileIndex indexWorkspace(const std::filesystem::path& root,
                         size_t limit = 20000,
                         const std::atomic<bool>* cancelled = nullptr);
SearchResult searchWorkspace(const std::filesystem::path& root,
                             const SearchOptions& options,
                             size_t maxHits = 1000,
                             const std::atomic<bool>* cancelled = nullptr);
}  // namespace dodev::v2
