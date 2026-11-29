#include <dodev/settings/Json.h>
#include <dodev/v2/CoreSettings.h>
#include <dodev/v2/Theme.h>
#include <fstream>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif
namespace dodev::v2 {
namespace {
RecentPaths readRecent(const dodev::Json &data) {
  RecentPaths paths;
  for (const auto &item : data.asArray()) {
    if (!item.isString())
      continue;
    const auto raw = item.string();
    if (raw.empty() || raw.find('\0') != std::string::npos)
      continue;
    try {
      const auto path = pathFromUtf8(raw);
      if (!path.is_absolute())
        continue;
      auto key = recentPathKey(path);
      if (!key.empty() &&
          std::find(paths.begin(), paths.end(), key) == paths.end())
        paths.push_back(std::move(key));
    } catch (const std::exception &) {
      continue;
    }
    if (paths.size() >= recentPathLimit)
      break;
  }
  return paths;
}
dodev::Json writeRecent(const RecentPaths &paths) {
  dodev::Json::Array items;
  for (const auto &path : paths)
    items.emplace_back(path);
  return items;
}
} // namespace
CoreSettings CoreSettings::load(const std::filesystem::path &p) {
  CoreSettings c;
  std::ifstream f(p);
  if (!f)
    return c;
  std::ostringstream s;
  s << f.rdbuf();
  dodev::Json j;
  if (!dodev::Json::parse(s.str(), j) || !j.isObject())
    throw std::runtime_error("Invalid core settings JSON");
  auto name = j["theme"].string(c.theme);
  for (auto &t : palettes)
    if (name == t.name)
      c.theme = name;
  c.font = j["font"].string(c.font);
  c.shell = j["shell"].string();
  c.fontSize = std::clamp(j["fontSize"].integer(c.fontSize), 8, 48);
  c.tabWidth = std::clamp(j["tabWidth"].integer(c.tabWidth), 1, 16);
  c.scrollback = std::clamp(j["scrollback"].integer(c.scrollback), 100, 50000);
  c.useTabs = j["useTabs"].boolean(c.useTabs);
  c.lineNumbers = j["lineNumbers"].boolean(c.lineNumbers);
  c.wrap = j["wrap"].boolean(c.wrap);
  c.syntax = j["syntax"].boolean(c.syntax);
  c.localStorage = j["localStorage"].boolean(c.localStorage);
  for (auto role : {"keyword", "string", "comment"}) {
    auto v = j["syntaxColors"][role].string();
    if (v.size() == 7 && v[0] == '#' &&
        v.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos)
      c.syntaxColors[role] = v;
  }
  if (j["syntaxRules"].isObject())
    c.syntaxRules = j["syntaxRules"];
  else
    for (auto &x : c.syntaxColors)
      c.syntaxRules["global"]["*"]["tokens"][x.first]["foreground"] = x.second;
  c.defaultTerminalProfile =
      j["defaultTerminalProfile"].string(c.defaultTerminalProfile);
  for (const auto &item : j["terminalProfiles"].asArray()) {
    TerminalProfile profile;
    profile.name = item["name"].string();
    for (const auto &arg : item["argv"].asArray())
      if (arg.isString())
        profile.argv.push_back(arg.string());
    auto built = terminalProfiles();
    if (validTerminalProfile(profile) &&
        std::none_of(built.begin(), built.end(),
                     [&](const auto &x) { return x.name == profile.name; }) &&
        std::none_of(c.customTerminalProfiles.begin(),
                     c.customTerminalProfiles.end(),
                     [&](const auto &x) { return x.name == profile.name; }) &&
        c.customTerminalProfiles.size() < 32)
      c.customTerminalProfiles.push_back(std::move(profile));
  }
  c.pluginDirectory = j["pluginDirectory"].string();
  for (auto &x : j["enabledPlugins"].asObject())
    if (x.second.isString())
      c.enabledPlugins[x.first] = x.second.string();
  c.recentFiles = readRecent(j["recentFiles"]);
  c.recentFolders = readRecent(j["recentFolders"]);
  return c;
}
void CoreSettings::save(const std::filesystem::path &p) const {
  dodev::Json j = dodev::Json::object();
  j["theme"] = theme;
  j["font"] = font;
  j["shell"] = shell;
  j["fontSize"] = fontSize;
  j["tabWidth"] = tabWidth;
  j["scrollback"] = scrollback;
  j["useTabs"] = useTabs;
  j["lineNumbers"] = lineNumbers;
  j["wrap"] = wrap;
  j["syntax"] = syntax;
  j["localStorage"] = localStorage;
  for (auto &x : syntaxColors)
    j["syntaxColors"][x.first] = x.second;
  j["defaultTerminalProfile"] = defaultTerminalProfile;
  dodev::Json::Array profiles;
  for (const auto &p : customTerminalProfiles) {
    dodev::Json item = dodev::Json::object();
    item["name"] = p.name;
    dodev::Json::Array args;
    for (const auto &a : p.argv)
      args.emplace_back(a);
    item["argv"] = std::move(args);
    profiles.push_back(std::move(item));
  }
  j["terminalProfiles"] = std::move(profiles);
  j["recentFiles"] = writeRecent(recentFiles);
  j["recentFolders"] = writeRecent(recentFolders);
  j["syntaxRules"] = syntaxRules;
  j["pluginDirectory"] = pluginDirectory;
  for (auto &x : enabledPlugins)
    j["enabledPlugins"][x.first] = x.second;
  std::filesystem::create_directories(p.parent_path());
  auto t = p;
  t += ".tmp";
  {
    std::ofstream f(t);
    f << j.dump(2);
    f.close();
    if (!f)
      throw std::runtime_error("Cannot write core settings");
  }
#ifdef _WIN32
  if (!MoveFileExW(t.c_str(), p.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    throw std::runtime_error("Cannot replace core settings");
#else
  std::filesystem::rename(t, p);
#endif
}
} // namespace dodev::v2
