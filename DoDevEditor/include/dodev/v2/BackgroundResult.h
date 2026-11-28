#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
namespace dodev::v2 {
// Work captures only value snapshots. No GUI, host or plugin pointer on worker.
// Closing or changing workspace discards the result; cancellation is
// cooperative.
template <class T>
struct BackgroundResult {
  std::mutex mutex;
  std::atomic<bool> cancelled{false};
  bool ready = false;
  std::optional<T> value;
  std::string error;
};
template <class T, class F>
std::shared_ptr<BackgroundResult<T>> background(F work) {
  auto state = std::make_shared<BackgroundResult<T>>();
  std::thread([state, work = std::move(work)]() mutable {
    std::optional<T> result;
    std::string error;
    try {
      result.emplace(work(state->cancelled));
    } catch (const std::exception& e) {
      error = e.what();
    } catch (...) {
      error = "Background operation failed";
    }
    std::lock_guard<std::mutex> lock(state->mutex);
    state->value = std::move(result);
    state->error = std::move(error);
    state->ready = true;
  }).detach();
  return state;
}
}  // namespace dodev::v2
