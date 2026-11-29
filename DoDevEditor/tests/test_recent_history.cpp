#include <dodev/v2/CoreSettings.h>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace dodev::v2;
static void check(bool result, const char *what) {
  if (!result)
    throw std::runtime_error(what);
}
int main(int argc, char **argv) {
  try {
    if (argc != 2)
      return 2;
    const auto dir = fs::absolute(argv[1]);
    fs::create_directories(dir);
    const auto settings = dir / "settings.json";
    fs::remove(settings);
    auto c = CoreSettings::load(settings);
    check(c.recentFiles.empty() && c.recentFolders.empty(), "empty defaults");
    const auto first = dir / pathFromUtf8("Project & café") / "file.cpp";
    const auto second = dir / "src" / "file.cpp";
    check(rememberRecentPath(c.recentFiles, first), "first file");
    check(rememberRecentPath(c.recentFiles, second), "second file");
    check(rememberRecentPath(c.recentFiles,
                             first.parent_path() / "." / "file.cpp"),
          "promote normalized path");
    check(!rememberRecentPath(c.recentFiles, first), "unchanged newest");
    check(c.recentFiles ==
              RecentPaths{recentPathKey(first), recentPathKey(second)},
          "order and dedup");
    check(rememberRecentPath(c.recentFolders, dir / "workspace"), "folder");
    check(!rememberRecentPath(c.recentFolders, dir / "workspace" / "."),
          "trailing separator dedup");
    for (std::size_t i = 0; i < recentPathLimit + 5; ++i)
      rememberRecentPath(c.recentFiles, dir / std::to_string(i));
    check(c.recentFiles.size() == recentPathLimit, "limit");
    check(c.recentFiles.front() ==
              recentPathKey(dir / std::to_string(recentPathLimit + 4)),
          "newest first");
    check(c.recentFiles.back() == recentPathKey(dir / "5"), "oldest removed");
    check(rememberRecentPath(c.recentFiles, first), "restore unicode path");
    c.theme = "Nord Night";
    c.save(settings);
    auto restored = CoreSettings::load(settings);
    check(restored.recentFiles == c.recentFiles &&
              restored.recentFolders == c.recentFolders,
          "round trip");
    check(restored.theme == c.theme, "other settings retained");
    restored.recentFiles.clear();
    restored.save(settings);
    restored = CoreSettings::load(settings);
    check(restored.recentFiles.empty() &&
              restored.recentFolders == c.recentFolders,
          "independent clear");
    dodev::Json malformed = dodev::Json::object();
    malformed["recentFiles"] =
        dodev::Json::Array{false,
                           42,
                           "",
                           "relative.txt",
                           std::string("invalid\0path", 12),
                           recentPathKey(first),
                           recentPathKey(first),
                           recentPathKey(second)};
    malformed["recentFolders"] = dodev::Json::object();
    {
      std::ofstream f(settings);
      f << malformed.dump();
    }
    restored = CoreSettings::load(settings);
    check(restored.recentFiles ==
              RecentPaths{recentPathKey(first), recentPathKey(second)},
          "malformed entry recovery");
    check(restored.recentFolders.empty(), "invalid list type");
    {
      std::ofstream f(settings);
      f << "{\"fontSize\": 13}";
    }
    restored = CoreSettings::load(settings);
    check(restored.fontSize == 13 && restored.recentFiles.empty() &&
              restored.recentFolders.empty(),
          "alpha10 migration");
    fs::remove(settings);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
