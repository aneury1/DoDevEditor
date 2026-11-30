// Test-only executable: proves the password travels over an inherited FD and
// neither argv nor the child environment contains it. No network connection.
#include <cstdlib>
#include <iostream>
#include <string>
#ifndef _WIN32
#include <unistd.h>
#endif
int main(int argc, char **argv) {
#ifndef _WIN32
  if (argc < 5 || std::string(argv[1]) != "-d" || std::string(argv[3]) != "ssh")
    return 2;
  for (int i = 0; i < argc; ++i)
    if (std::string(argv[i]).find("fixture-password-78") != std::string::npos)
      return 3;
  if (std::getenv("SSHPASS"))
    return 4;
  std::string input;
  char c;
  int fd = std::stoi(argv[2]);
  while (read(fd, &c, 1) == 1)
    input += c;
  if (input != "fixture-password-78\n")
    return 5;
  bool strict = false, batch = false;
  for (int i = 0; i < argc; i++) {
    strict |= std::string(argv[i]) == "StrictHostKeyChecking=yes";
    batch |= std::string(argv[i]) == "BatchMode=no";
  }
  if (!strict || !batch)
    return 6;
  std::cout
      << R"({"__REALTIME_TIMESTAMP":"1760000000000000","PRIORITY":"3","APP_ID":"APP1","MESSAGE":"fixture failure","_SYSTEMD_UNIT":"test.service"})"
      << '\n';
  std::cout
      << R"({"__REALTIME_TIMESTAMP":"1760000060000000","PRIORITY":"6","APP_ID":"APP2","MESSAGE":"fixture success","_SYSTEMD_UNIT":"other.service"})"
      << '\n';
#endif
  return 0;
}
