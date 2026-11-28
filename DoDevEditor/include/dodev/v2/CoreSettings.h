#pragma once
#include <filesystem>
#include <map>
#include <string>
namespace dodev::v2 {
struct CoreSettings {
  std::string theme = "VS Code Dark Modern", font = "monospace", shell;
  int fontSize = 11, tabWidth = 4, scrollback = 3000;
  bool useTabs = false, lineNumbers = true, wrap = false, syntax = true,
       localStorage = false;
  std::map<std::string, std::string> syntaxColors;
  std::string pluginDirectory;
  std::map<std::string, std::string>
      enabledPlugins;  // ID -> explicitly trusted manifest path
  static CoreSettings load(const std::filesystem::path&);
  void save(const std::filesystem::path&) const;
};
}  // namespace dodev::v2
