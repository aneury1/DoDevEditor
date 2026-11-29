#pragma once
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
namespace dodev::v2 {
// No document data, URLs, credentials or command arguments are recorded.
// A small rolling log is written only on completion of slow operations.
class SlowOperation {
  std::filesystem::path file_;
  std::string name_;
  std::chrono::steady_clock::time_point start_ =
      std::chrono::steady_clock::now();

public:
  SlowOperation(std::filesystem::path file, std::string name)
      : file_(std::move(file)), name_(std::move(name)) {}
  ~SlowOperation() noexcept {
    record(file_, name_, std::chrono::steady_clock::now() - start_);
  }
  static void record(const std::filesystem::path &file_,
                     const std::string &name_,
                     std::chrono::steady_clock::duration duration) noexcept {
    try {
      auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(duration)
                    .count();
      if (ms < 150)
        return;
      std::error_code ec;
      std::filesystem::create_directories(file_.parent_path(), ec);
      if (std::filesystem::file_size(file_, ec) > 512 * 1024 && !ec) {
        auto old = file_;
        old += ".1";
        std::filesystem::remove(old, ec);
        std::filesystem::rename(file_, old, ec);
      }
      std::ofstream f(file_, std::ios::app);
      f << ms << " ms " << name_ << '\n';
    } catch (...) {
    }
  }
};
} // namespace dodev::v2
