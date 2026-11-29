#include "AsyncTerminal.h"
#include "TerminalScreen.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace dodev;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main() {
  try {
    TerminalScreen screen(60, 4);
    screen.feed("history should not be truncated at "
                "resize\r\nline2\r\nline3\r\nline4\r\nline5");
    screen.resize(10, 4);
    screen.resize(80, 4);
    screen.scroll(1);
    CHECK(screen.fullText().find("history should not be truncated at resize") !=
          std::string::npos);
    CHECK(screen.cell(0, 79).glyph == " ");
#ifndef _WIN32
    AsyncTerminal t;
    CHECK(t.start(std::filesystem::current_path(), "/bin/sh"));
    CHECK(t.sendBytes("printf '\\104\\117\\104\\105\\126_READY\\n'\n"));
    CHECK(t.resize(80, 25));
    std::string out;
    for (int i = 0; i < 200; ++i) {
      out += t.takeOutput();
      if (out.find("DODEV_READY") != std::string::npos)
        break;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CHECK(out.find("DODEV_READY") != std::string::npos);
    CHECK(!t.starting());
    CHECK(t.restart(std::filesystem::current_path(), "/bin/sh"));
    CHECK(t.sendBytes("printf '\\104\\117\\104\\105\\126_RESTART\\n'\n"));
    out.clear();
    for (int i = 0; i < 200; ++i) {
      out += t.takeOutput();
      if (out.find("DODEV_RESTART") != std::string::npos)
        break;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CHECK(out.find("DODEV_RESTART") != std::string::npos);
    t.requestClose();
    for (int i = 0; i < 200 && !t.finished(); ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(t.finished());
    CHECK(!t.sendBytes("ignored"));
    AsyncTerminal profile;
    CHECK(profile.start(std::filesystem::current_path(), "",
                        {"/bin/echo", "argument with spaces"}));
    std::string result;
    for (int i = 0; i < 200; ++i) {
      result += profile.takeOutput();
      if (result.find("argument with spaces") != std::string::npos)
        break;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CHECK(result.find("argument with spaces") != std::string::npos);
    profile.requestClose();
    AsyncTerminal quick;
    CHECK(quick.start(std::filesystem::current_path(), "/bin/sh"));
    quick.requestClose();
    for (int i = 0; i < 200 && !quick.finished(); ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(quick.finished());
#endif
    std::cout << "Async terminal and historical resize passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
