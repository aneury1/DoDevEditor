#pragma once
#include <algorithm>
#include <string>
#include <vector>
namespace dodev::v2 {
struct TerminalProfile {
  std::string name;
  std::vector<std::string> argv;
};
inline std::vector<TerminalProfile> terminalProfiles() {
#ifdef _WIN32
  return {{"System default", {}},
          {"Command Prompt", {"cmd.exe"}},
          {"Windows PowerShell", {"powershell.exe", "-NoLogo", "-NoExit"}},
          {"PowerShell (no profile)",
           {"powershell.exe", "-NoLogo", "-NoProfile", "-NoExit"}},
          {"PowerShell 7", {"pwsh.exe", "-NoLogo", "-NoExit"}},
          {"PowerShell 7 (no profile)",
           {"pwsh.exe", "-NoLogo", "-NoProfile", "-NoExit"}},
          {"WSL", {"wsl.exe"}}};
#else
  return {{"System default", {}},
          {"Bash", {"bash", "-i"}},
          {"Bash (fast)", {"bash", "--noprofile", "--norc", "-i"}},
          {"Zsh", {"zsh", "-i"}},
          {"Zsh (no user rc)", {"zsh", "-f", "-i"}},
          {"Fish", {"fish", "-i"}},
          {"POSIX sh", {"sh", "-i"}}};
#endif
}
inline bool validTerminalProfile(const TerminalProfile &p) {
  return !p.name.empty() && p.name.size() <= 128 && !p.argv.empty() &&
         !p.argv.front().empty() && p.argv.size() <= 64 &&
         std::all_of(p.argv.begin(), p.argv.end(), [](const auto &a) {
           return a.size() <= 8192 && a.find('\0') == std::string::npos;
         });
}
} // namespace dodev::v2
