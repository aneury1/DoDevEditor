#pragma once
#include <dodev/abi/PluginABI.h>
#include <dodev/v2/Theme.h>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace dodev::v2 {
namespace fs = std::filesystem;
struct Control {
  int type;
  std::string id, label, value, command, selection;
};
struct View {
  Dodev2View id;
  std::string owner, factory, title;
  int location;
  std::vector<Control> controls;
};
struct Menu {
  std::string owner, location, command;
};
struct Command {
  std::string owner, title;
  Dodev2Action fn;
  void *data;
};
struct Setting {
  std::string owner, id, label, type, value;
};
struct Shortcut {
  std::string owner, key, command;
};
class Host {
  struct Instance;
  struct Job;
  struct Factory {
    std::string owner, title;
    int location;
    Dodev2Factory fn;
    void *data;
  };
  struct Subscription {
    std::string owner, event;
    Dodev2Event fn;
    void *data;
  };
  std::map<std::string, std::unique_ptr<Instance>> plugins_;
  std::vector<std::unique_ptr<Job>> jobs_;
  bool allowJobs_ = false;
  std::map<std::string, Factory> factories_;
  std::vector<Subscription> subscriptions_;
  std::map<std::string, Command> commands_;
  std::vector<Menu> menus_;
  std::vector<Shortcut> shortcuts_;
  std::vector<Setting> settings_;
  std::map<Dodev2View, View> views_;
  std::vector<std::string> logs_;
  fs::path home_, workspace_, projectStorage_;
  std::string fileSelection_;
  std::string document_, documentText_;
  bool documentDirty_ = false, documentAvailable_ = false;
  std::string themeName_ = "VS Code Dark Modern";
  Roles roles_;
  uint64_t next_ = 1;
  unsigned dispatch_ = 0;
  Dodev2View lastOutputOpen_ = 0;
  std::map<Dodev2View, Dodev2View> outputParents_;
  bool valuesChanged_ = false;
  bool completing_ = false;
  std::string completionPrefix_, completionQualifier_, completionLanguage_,
      completionTrigger_, completionText_;
  std::vector<std::string> completionItems_;
  void remove(const std::string &);
  bool destroyView(Dodev2View); // Internal workspace lifecycle only.
  bool submitJob(const std::string &, Dodev2View, Dodev2JobWork,
                 Dodev2JobFinish, Dodev2JobDestroy, void *);
  bool pendingJobs(const std::string &, Dodev2View = 0) const;
  void cancelJobs(const std::string &, Dodev2View = 0, bool discard = false);
  fs::path path(const std::string &, int, const std::string &,
                const std::string &) const;

public:
  explicit Host(fs::path home);
  ~Host();
  Host(const Host &) = delete;
  Host &operator=(const Host &) = delete;
  bool load(const fs::path &manifest, std::string &error);
  bool unload(const std::string &id);
  bool execute(const std::string &, Dodev2View = 0);
  bool pollJobs();
  bool pollViews();
  size_t jobCount() const { return jobs_.size(); }
  Dodev2View open(const std::string &, bool = false);
  Dodev2View takeOutputOpenRequest() {
    auto id = lastOutputOpen_;
    lastOutputOpen_ = 0;
    return id;
  }
  std::vector<std::pair<std::string, std::string>> workspaceFactories() const;
  bool
      close(Dodev2View); // User-close: permanent Workspace views are protected.
  bool selectRow(Dodev2View, const std::string &, const std::string &);
  bool setValue(Dodev2View, const std::string &, const std::string &);
  bool setSetting(const std::string &, const std::string &,
                  const std::string &);
  void workspace(const fs::path &, bool local);
  bool selectTheme(const std::string &);
  std::string metadata(const std::string &key,
                       const std::string &owner = {}) const;
  const Roles &roles() const { return roles_; }
  const std::string &themeName() const { return themeName_; }
  void fileSelection(std::string encoded) {
    fileSelection_ = std::move(encoded);
  }
  void document(std::string p, std::string text = {}, bool available = false) {
    document_ = std::move(p);
    documentText_ = std::move(text);
    documentAvailable_ = available;
    documentDirty_ = false;
  }
  bool documentDirty() const { return documentDirty_; }
  void emit(const std::string &, const std::string &);
  bool hasCompletionProviders() const;
  std::vector<std::string> complete(const std::string &prefix,
                                    const std::string &qualifier,
                                    const std::string &language, bool manual,
                                    const std::string *snapshot = nullptr);
  const auto &views() const { return views_; }
  const auto &commands() const { return commands_; }
  const auto &menus() const { return menus_; }
  const auto &shortcuts() const { return shortcuts_; }
  const auto &settings() const { return settings_; }
  const auto &logs() const { return logs_; }
  std::vector<std::string> pluginIds() const;
};
} // namespace dodev::v2
