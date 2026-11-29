#pragma once
#include "TerminalSession.h"
#include <condition_variable>
#include <deque>
#include <memory>

namespace dodev {
// Single transport owner. GUI calls enqueue work; only the worker touches the
// PTY. Destruction joins the worker, so the GUI must retain closing instances
// until finished().
class AsyncTerminal {
public:
  AsyncTerminal();
  ~AsyncTerminal();
  AsyncTerminal(const AsyncTerminal &) = delete;
  AsyncTerminal &operator=(const AsyncTerminal &) = delete;
  bool start(const fs::path &cwd, const std::string &shell = {},
             const std::vector<std::string> &argv = {});
  bool restart(const fs::path &cwd, const std::string &shell = {},
               const std::vector<std::string> &argv = {});
  bool sendBytes(const std::string &);
  bool interrupt() { return sendBytes("\x03"); }
  bool resize(int columns, int rows);
  bool running() const; // includes startup, so typed input can queue
  bool starting() const;
  bool finished() const { return finished_.load(); }
  void requestClose();
  std::string takeOutput(std::size_t limit = 32768);

private:
  enum class State { Idle, Starting, Running, Closing };
  struct Op {
    enum Kind { Start, Input } kind;
    fs::path cwd;
    std::string data;
    std::vector<std::string> argv;
  };
  mutable std::mutex mutex_;
  std::condition_variable cv_;
  std::deque<Op> queue_;
  std::size_t queuedBytes_ = 0;
  std::string output_;
  State state_ = State::Idle;
  int columns_ = 120, rows_ = 30;
  bool resizePending_ = false;
  std::atomic<bool> finished_{false};
  std::thread worker_;
  void loop();
  void append(std::string);
};
} // namespace dodev
