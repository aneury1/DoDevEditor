#include "Formatter.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <random>
#include <stdexcept>
#include <thread>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
namespace clangformat {
namespace {
namespace fs = std::filesystem;
constexpr size_t MaxInput = 16u * 1024 * 1024, MaxOutput = 32u * 1024 * 1024;
// Private scratch directory: use atomic creation; clean up on every exit path.
struct Scratch {
  fs::path path;
  Scratch() {
#ifdef _WIN32
    std::random_device rng;
    for (int i = 0; i < 32; ++i) {
      auto candidate =
          fs::temp_directory_path() / ("dodev-format-" + std::to_string(rng()) +
                                       "-" + std::to_string(rng()));
      if (fs::create_directory(candidate)) {
        path = candidate;
        return;
      }
    }
#else
    auto pattern = (fs::temp_directory_path() / "dodev-format-XXXXXX").string();
    if (auto *p = mkdtemp(pattern.data())) {
      path = p;
      return;
    }
#endif
    throw std::runtime_error("Cannot create formatter scratch directory");
  }
  ~Scratch() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
};
#ifdef _WIN32
// Windows CRT quoting rules, including embedded quotes and trailing
// backslashes.
std::wstring quote(const std::wstring &s) {
  std::wstring out = L"\"";
  size_t n = 0;
  for (auto c : s) {
    if (c == L'\\') {
      ++n;
      continue;
    }
    if (c == L'"')
      out.append(n * 2 + 1, L'\\');
    else
      out.append(n, L'\\');
    out += c;
    n = 0;
  }
  out.append(n * 2, L'\\');
  return out + L"\"";
}
struct Handle {
  HANDLE h = INVALID_HANDLE_VALUE;
  ~Handle() {
    if (h != INVALID_HANDLE_VALUE && h != nullptr)
      CloseHandle(h);
  }
};
#endif
void run(const std::vector<std::string> &args, const Scratch &scratch,
         int timeout) {
  const auto input = scratch.path / "input", output = scratch.path / "output",
             errors = scratch.path / "errors";
#ifdef _WIN32
  SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
  Handle in{CreateFileW(input.c_str(), GENERIC_READ, FILE_SHARE_READ, &sa,
                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
  Handle out{CreateFileW(output.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa,
                         CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
  Handle err{CreateFileW(errors.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa,
                         CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
  if (in.h == INVALID_HANDLE_VALUE || out.h == INVALID_HANDLE_VALUE ||
      err.h == INVALID_HANDLE_VALUE)
    throw std::runtime_error("Cannot redirect formatter streams");
  std::wstring cmd;
  for (auto &a : args) {
    if (!cmd.empty())
      cmd += L' ';
    cmd += quote(fs::u8path(a).wstring());
  }
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = in.h;
  si.hStdOutput = out.h;
  si.hStdError = err.h;
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                      CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
    throw std::runtime_error("Cannot start clang-format (Windows error " +
                             std::to_string(GetLastError()) + ")");
  Handle process{pi.hProcess}, thread{pi.hThread};
  if (WaitForSingleObject(process.h, DWORD(timeout) * 1000) != WAIT_OBJECT_0) {
    TerminateProcess(process.h, 1);
    WaitForSingleObject(process.h, 5000);
    throw std::runtime_error("clang-format timed out");
  }
  DWORD code = 1;
  if (!GetExitCodeProcess(process.h, &code) || code)
    throw std::runtime_error("clang-format failed (exit " +
                             std::to_string(code) + ")");
#else
  std::vector<char *> argv;
  for (auto &a : args)
    argv.push_back(const_cast<char *>(a.c_str()));
  argv.push_back(nullptr);
  posix_spawn_file_actions_t actions;
  posix_spawnattr_t attr;
  if (posix_spawn_file_actions_init(&actions))
    throw std::runtime_error("Cannot initialize formatter redirection");
  struct Actions {
    posix_spawn_file_actions_t *p;
    ~Actions() { posix_spawn_file_actions_destroy(p); }
  } cleanup{&actions};
  if (posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, input.c_str(),
                                       O_RDONLY, 0) ||
      posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, output.c_str(),
                                       O_WRONLY | O_CREAT | O_EXCL, 0600) ||
      posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, errors.c_str(),
                                       O_WRONLY | O_CREAT | O_EXCL, 0600))
    throw std::runtime_error("Cannot redirect formatter streams");
  if (posix_spawnattr_init(&attr))
    throw std::runtime_error("Cannot initialize formatter process");
  struct Attr {
    posix_spawnattr_t *p;
    ~Attr() { posix_spawnattr_destroy(p); }
  } cleanupAttr{&attr};
  if (posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) ||
      posix_spawnattr_setpgroup(&attr, 0))
    throw std::runtime_error("Cannot configure formatter process");
  pid_t pid;
  int rc = posix_spawnp(&pid, argv[0], &actions, &attr, argv.data(), environ);
  if (rc)
    throw std::runtime_error("Cannot start clang-format (error " +
                             std::to_string(rc) + ")");
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(timeout);
  int status = 0;
  for (;;) {
    auto r = waitpid(pid, &status, WNOHANG);
    if (r == pid)
      break;
    if (r < 0 && errno != EINTR)
      throw std::runtime_error("Cannot wait for clang-format");
    if (std::chrono::steady_clock::now() >= deadline) {
      kill(-pid, SIGKILL);
      while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
      }
      throw std::runtime_error("clang-format timed out");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
  }
  if (!WIFEXITED(status) || WEXITSTATUS(status))
    throw std::runtime_error("clang-format failed (nonzero exit)");
#endif
}
std::string lower(std::string s) {
  for (auto &c : s)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
} // namespace
bool supports(const std::string &extensions, const fs::path &filename) {
  auto ext = lower(filename.extension().u8string());
  if (ext.empty())
    return false;
  size_t i = 0;
  while (i <= extensions.size()) {
    auto end = extensions.find(',', i);
    auto x = lower(extensions.substr(i, end - i));
    x.erase(std::remove_if(x.begin(), x.end(),
                           [](unsigned char c) { return std::isspace(c); }),
            x.end());
    if (x == ext)
      return true;
    if (end == std::string::npos)
      break;
    i = end + 1;
  }
  return false;
}
std::string format(const std::string &executable, const std::string &style,
                   const fs::path &filename, const std::string &source,
                   int timeout) {
  if (source.size() > MaxInput || source.find('\0') != std::string::npos)
    throw std::runtime_error(
        "Unsupported binary or oversized document (16 MiB limit)");
  if (executable.empty() || style.empty() || executable.size() > 4096 ||
      style.size() > 8192 || timeout < 1 || timeout > 60)
    throw std::runtime_error("Invalid formatter settings");
  Scratch scratch;
  {
    std::ofstream f(scratch.path / "input", std::ios::binary);
    f.write(source.data(), source.size());
    if (!f)
      throw std::runtime_error("Cannot write formatter input");
  }
  // Real document path allows clang-format to discover the project's
  // .clang-format.
  auto assumed =
      fs::absolute(filename.empty() ? fs::path("untitled.cpp") : filename)
          .lexically_normal();
  run({executable, "--style=" + style, "--fallback-style=LLVM",
       "--assume-filename=" + assumed.u8string()},
      scratch, timeout);
  auto path = scratch.path / "output";
  auto n = fs::file_size(path);
  if (n > MaxOutput)
    throw std::runtime_error("Formatter output exceeds 32 MiB");
  std::ifstream f(path, std::ios::binary);
  std::string result(static_cast<size_t>(n), '\0');
  if (n && !f.read(result.data(), static_cast<std::streamsize>(n)))
    throw std::runtime_error("Cannot read formatter output");
  if (result.find('\0') != std::string::npos ||
      (!source.empty() && result.empty()))
    throw std::runtime_error("Invalid formatter output; original retained");
  return result;
}
} // namespace clangformat
