#pragma once
#include <dodev/settings/Json.h>
#include <dodev/v2/RecentHistory.h>
#include <dodev/v2/TerminalProfiles.h>
#include <filesystem>
#include <map>
#include <string>
namespace dodev::v2 {
struct CoreSettings {
  std::string theme = "VS Code Dark Modern", font = "monospace", shell;
  std::string defaultTerminalProfile = "System default";
  std::vector<TerminalProfile> customTerminalProfiles;
  int fontSize = 11, tabWidth = 4, scrollback = 3000;
  bool useTabs = false, lineNumbers = true, wrap = false, syntax = true,
       localStorage = false;
  std::map<std::string, std::string> syntaxColors; // legacy import
  dodev::Json syntaxRules = dodev::Json::object();
  RecentPaths recentFiles, recentFolders;
  std::string pluginDirectory;
  std::map<std::string, std::string>
      enabledPlugins; // ID -> explicitly trusted manifest path
  static CoreSettings load(const std::filesystem::path &);
  void save(const std::filesystem::path &) const;
};
} // namespace dodev::v2
