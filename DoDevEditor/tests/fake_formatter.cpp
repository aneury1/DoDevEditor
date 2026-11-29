#include <chrono>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif
int main(int argc, char **argv) {
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  if (argc != 4 || std::string(argv[2]) != "--fallback-style=LLVM" ||
      std::string(argv[3]).find("--assume-filename=") != 0)
    return 9;
  if (std::string(argv[1]) == "--style=fail")
    return 4;
  if (std::string(argv[1]) == "--style=timeout") {
    std::this_thread::sleep_for(std::chrono::seconds(5));
    return 0;
  }
  if (std::string(argv[3]).find("with spaces.cpp") == std::string::npos)
    return 7;
  std::string input(std::istreambuf_iterator<char>(std::cin), {});
  if (input.find("int  x") != std::string::npos)
    std::cout << "int x;\n";
  else
    std::cout << input;
}
