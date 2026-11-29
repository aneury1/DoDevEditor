// POSIX launcher: detach before wxWidgets or application threads exist.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
namespace fs = std::filesystem;
static fs::path executable(const char *arg) {
  std::error_code ec;
#ifdef __linux__
  auto self = fs::read_symlink("/proc/self/exe", ec);
  if (!ec)
    return self;
#endif
  fs::path p(arg);
  if (p.has_parent_path())
    return fs::canonical(p);
  const char *env = std::getenv("PATH");
  std::string paths = env ? env : "/bin:/usr/bin";
  size_t at = 0;
  for (;;) {
    auto end = paths.find(':', at);
    auto dir = paths.substr(at, end == std::string::npos ? end : end - at);
    auto file = fs::path(dir.empty() ? "." : dir) / p;
    if (access(file.c_str(), X_OK) == 0)
      return fs::canonical(file);
    if (end == std::string::npos)
      break;
    at = end + 1;
  }
  throw std::runtime_error("Cannot locate launcher executable");
}
[[noreturn]] static void failed(int fd) {
  int e = errno;
  while (write(fd, &e, sizeof(e)) < 0 && errno == EINTR) {
  }
  _exit(127);
}
int main(int argc, char **argv) {
  try {
    auto gui =
        (executable(argv[0]).parent_path() / "DoDevEditorV2-gui").string();
    bool wait = argc > 1 && std::strcmp(argv[1], "--wait") == 0;
    std::vector<char *> args{gui.data()};
    for (int i = wait ? 2 : 1; i < argc; ++i)
      args.push_back(argv[i]);
    args.push_back(nullptr);
    if (wait) {
      execv(gui.c_str(), args.data());
      std::perror("DoDevEditor GUI");
      return 127;
    }
    int statusPipe[2];
    if (pipe(statusPipe) < 0) {
      std::perror("pipe");
      return 1;
    }
    for (int &fd : statusPipe) {
      int safe = fcntl(fd, F_DUPFD_CLOEXEC, 3);
      if (safe < 0) {
        std::perror("fcntl");
        return 1;
      }
      close(fd);
      fd = safe;
    }
    auto child = fork();
    if (child < 0) {
      std::perror("fork");
      return 1;
    }
    if (child == 0) {
      close(statusPipe[0]);
      if (setsid() < 0)
        failed(statusPipe[1]);
      auto grandchild = fork();
      if (grandchild < 0)
        failed(statusPipe[1]);
      if (grandchild > 0)
        _exit(0);
      int nullfd = open("/dev/null", O_RDWR);
      if (nullfd < 0)
        failed(statusPipe[1]);
      for (int i = 0; i < 3; ++i)
        if (dup2(nullfd, i) < 0)
          failed(statusPipe[1]);
      if (nullfd > 2)
        close(nullfd);
      execv(gui.c_str(), args.data());
      failed(statusPipe[1]);
    }
    close(statusPipe[1]);
    int status = 0;
    while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
    }
    int e = 0;
    ssize_t n;
    do {
      n = read(statusPipe[0], &e, sizeof(e));
    } while (n < 0 && errno == EINTR);
    close(statusPipe[0]);
    if (n != 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
      std::fprintf(stderr, "Cannot launch DoDevEditor: %s\n",
                   n == sizeof(e) ? std::strerror(e) : "launcher failed");
      return 1;
    }
    return 0;
  } catch (const std::exception &e) {
    std::fprintf(stderr, "DoDevEditor: %s\n", e.what());
    return 1;
  }
}
