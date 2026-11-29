#include "AsyncTerminal.h"
#include <algorithm>
#include <chrono>
#include <exception>
namespace dodev {
AsyncTerminal::AsyncTerminal() : worker_([this] { loop(); }) {}
AsyncTerminal::~AsyncTerminal() {
  requestClose();
  if (worker_.joinable())
    worker_.join();
}
bool AsyncTerminal::start(const fs::path &cwd, const std::string &shell,
                          const std::vector<std::string> &argv) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (state_ == State::Closing)
    return false;
  if (state_ != State::Idle)
    return true;
  queue_.push_back({Op::Start, cwd, shell, argv});
  state_ = State::Starting;
  cv_.notify_one();
  return true;
}
bool AsyncTerminal::restart(const fs::path &cwd, const std::string &shell,
                            const std::vector<std::string> &argv) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (state_ == State::Closing)
    return false;
  if (state_ == State::Starting)
    return false; // avoid overlapping start requests
  queue_.clear();
  queuedBytes_ = 0;
  output_.clear();
  queue_.push_back({Op::Start, cwd, shell, argv});
  state_ = State::Starting;
  cv_.notify_one();
  return true;
}
bool AsyncTerminal::sendBytes(const std::string &data) {
  std::lock_guard<std::mutex> lock(mutex_);
  if ((state_ != State::Starting && state_ != State::Running) ||
      data.size() > 65536 - queuedBytes_)
    return false;
  queue_.push_back({Op::Input, {}, data});
  queuedBytes_ += data.size();
  cv_.notify_one();
  return true;
}
bool AsyncTerminal::resize(int columns, int rows) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (state_ == State::Closing || columns < 1 || rows < 1)
    return false;
  columns_ = columns;
  rows_ = rows;
  resizePending_ = true;
  cv_.notify_one();
  return true;
}
bool AsyncTerminal::running() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return state_ == State::Starting || state_ == State::Running;
}
bool AsyncTerminal::starting() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return state_ == State::Starting;
}
void AsyncTerminal::requestClose() {
  std::lock_guard<std::mutex> lock(mutex_);
  state_ = State::Closing;
  queue_.clear();
  queuedBytes_ = 0;
  cv_.notify_one();
}
std::string AsyncTerminal::takeOutput(std::size_t limit) {
  std::lock_guard<std::mutex> lock(mutex_);
  auto n = std::min(limit, output_.size());
  auto out = output_.substr(0, n);
  output_.erase(0, n);
  return out;
}
void AsyncTerminal::append(std::string text) {
  if (text.empty())
    return;
  std::lock_guard<std::mutex> lock(mutex_);
  output_ += text;
  if (output_.size() > 2 * 1024 * 1024)
    output_.erase(0, output_.size() - 1024 * 1024);
}
void AsyncTerminal::loop() {
  TerminalSession session;
  bool live = false;
  try {
    for (;;) {
      Op op{};
      bool hasOp = false, resize = false;
      int cols = 0, rows = 0;
      {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait_for(lock, std::chrono::milliseconds(15), [&] {
          return state_ == State::Closing || !queue_.empty() || resizePending_;
        });
        if (state_ == State::Closing)
          break;
        if (!queue_.empty()) {
          op = std::move(queue_.front());
          queue_.pop_front();
          if (op.kind == Op::Input)
            queuedBytes_ -= op.data.size();
          hasOp = true;
        }
        cols = columns_;
        rows = rows_;
        resize = resizePending_;
        resizePending_ = false;
      }
      if (hasOp && op.kind == Op::Start) {
        // Old output must not leak into a restarted session.
        session.takeOutput();
        {
          std::lock_guard<std::mutex> lock(mutex_);
          output_.clear();
        }
        live = false;
        std::string error;
        const bool ok = session.start(op.cwd, &error, op.data, op.argv);
        live = ok;
        {
          std::lock_guard<std::mutex> lock(mutex_);
          if (state_ != State::Closing)
            state_ = ok ? State::Running : State::Idle;
          if (!ok) {
            queue_.clear();
            queuedBytes_ = 0;
          }
        }
        if (ok)
          session.resize(cols, rows);
        else
          append("\r\n[Terminal start failed: " + error + "]\r\n");
      } else if (hasOp && op.kind == Op::Input) {
        if (session.running() && !session.sendBytes(op.data))
          append("\r\n[Terminal input failed]\r\n");
      }
      if (resize && session.running())
        session.resize(cols, rows);
      append(session.takeOutput());
      if (live && !session.running()) {
        live = false;
        append(session.takeOutput());
        append("\r\n[Process exited: " + std::to_string(session.exitCode()) +
               "]\r\n");
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == State::Running)
          state_ = State::Idle;
      }
    }
  } catch (const std::exception &e) {
    append(std::string("\r\n[Terminal worker failed: ") + e.what() + "]\r\n");
  }
  session.stop();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    state_ = State::Closing;
    queue_.clear();
    queuedBytes_ = 0;
  }
  finished_ = true;
}
} // namespace dodev
