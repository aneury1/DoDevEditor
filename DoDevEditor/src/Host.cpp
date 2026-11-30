#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <dodev/sdk/TableData.h>
#include <dodev/settings/Json.h>
#include <dodev/v2/Host.h>
#include <dodev/v2/SlowOperation.h>
#include <dodev/v2/Utf8Path.h>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace dodev::v2 {
namespace {
using Json = dodev::Json;
std::string str(const char *x) { return x ? x : ""; }
bool key(const std::string &s) {
  return !s.empty() && s.size() < 180 && s != "." && s != ".." &&
         std::all_of(
             s.begin(), s.end(),
             [](unsigned char c) {
               return std::isalnum(c) || c == '.' || c == '_' || c == '-';
             });
}
Json read(const fs::path &p) {
  std::ifstream f(p);
  if (!f)
    return Json::object();
  std::ostringstream b;
  b << f.rdbuf();
  Json j;
  if (!Json::parse(b.str(), j) || !j.isObject())
    throw std::runtime_error("Invalid JSON: " + pathToUtf8(p));
  return j;
}
void write(const fs::path &p, const Json &j) {
  fs::create_directories(p.parent_path());
  auto t = p;
  t += ".tmp";
  {
    std::ofstream f(t, std::ios::trunc);
    f << j.dump(2);
    f.close();
    if (!f)
      throw std::runtime_error("Settings write failed");
  }
#ifdef _WIN32
  if (!MoveFileExW(t.c_str(), p.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    throw std::runtime_error("Settings replace failed");
#else
  fs::rename(t, p);
#endif
}
bool valid(const std::string &type, const std::string &v) {
  if (type == "string")
    return true;
  if (type == "bool")
    return v == "true" || v == "false";
  if (type == "color")
    return v.size() == 7 && v[0] == '#' &&
           std::all_of(v.begin() + 1, v.end(),
                       [](unsigned char c) { return std::isxdigit(c); });
  return false;
}
struct Guard {
  unsigned &n;
  explicit Guard(unsigned &x) : n(x) { ++n; }
  ~Guard() { --n; }
};
struct AllowJobs {
  bool &flag;
  bool old;
  AllowJobs(bool &b) : flag(b), old(b) { flag = true; }
  ~AllowJobs() { flag = old; }
};
template <class R, class F> R safe(R fail, F f) noexcept {
  try {
    return f();
  } catch (...) {
    return fail;
  }
}
std::string workspaceKey(
    const fs::path &p) { // Stable, collision-free encoding of canonical UTF-8
                         // path, split into safe components below.
  static const char h[] = "0123456789abcdef";
  std::string r;
  for (unsigned char c : pathToUtf8(p)) {
    r += h[c >> 4];
    r += h[c & 15];
  }
  return r;
}
} // namespace
struct Host::Job {
  std::string owner;
  Dodev2View view;
  Dodev2JobWork work;
  Dodev2JobFinish finish;
  Dodev2JobDestroy destroy;
  void *payload;
  std::atomic<bool> cancelled{false}, done{false};
  bool discard = false, owned = false;
  std::thread thread;
  std::chrono::steady_clock::time_point nextPoll =
      std::chrono::steady_clock::now();
  Job(std::string o, Dodev2View v, Dodev2JobWork w, Dodev2JobFinish f,
      Dodev2JobDestroy d, void *p)
      : owner(std::move(o)), view(v), work(w), finish(f), destroy(d),
        payload(p) {}
  static int check(void *p) { return static_cast<Job *>(p)->cancelled ? 1 : 0; }
  void start() {
    thread = std::thread([this] {
      try {
        work(payload, check, this);
      } catch (...) {
        cancelled = true;
      }
      done = true;
    });
  }
  ~Job() {
    cancelled = true;
    if (thread.joinable())
      thread.join();
    if (owned)
      destroy(payload);
  }
};
bool Host::submitJob(const std::string &owner, Dodev2View v, Dodev2JobWork w,
                     Dodev2JobFinish f, Dodev2JobDestroy d, void *p) {
  if (!allowJobs_ || !w || !f || !d || !p || !v || !views_.count(v) ||
      views_.at(v).owner != owner || jobs_.size() >= 32)
    return false;
  // New work for the same view supersedes old results. Old workers remain
  // owned until they stop, but their completion cannot overwrite a newer view.
  cancelJobs(owner, v, true);
  auto job = std::make_unique<Job>(owner, v, w, f, d, p);
  jobs_.push_back(std::move(job));
  try {
    jobs_.back()->start();
    jobs_.back()->owned = true;
  } catch (...) {
    jobs_.pop_back();
    return false;
  }
  return true;
}
bool Host::pendingJobs(const std::string &owner, Dodev2View v) const {
  for (auto &j : jobs_)
    if (j->owner == owner && (!v || j->view == v))
      return true;
  return false;
}
void Host::cancelJobs(const std::string &owner, Dodev2View v, bool discard) {
  for (auto &j : jobs_)
    if ((owner.empty() || owner == j->owner) && (!v || v == j->view)) {
      j->cancelled = true;
      j->discard = j->discard || discard;
    }
}
bool Host::pollJobs() {
  if (dispatch_)
    return false;
  bool changed = false;
  for (size_t i = 0; i < jobs_.size();) {
    if (!jobs_[i]->done) {
      auto &j = *jobs_[i];
      const auto now = std::chrono::steady_clock::now();
      if (!j.discard && now >= j.nextPoll && views_.count(j.view) &&
          plugins_.count(j.owner)) {
        j.nextPoll = now + std::chrono::milliseconds(500);
        // Read-only progress observation on the host thread; no job submissions
        // here.
        const auto subscriptions = subscriptions_;
        const auto view = std::to_string(j.view);
        Guard g(dispatch_);
        for (const auto &sub : subscriptions)
          if (sub.owner == j.owner && sub.event == "job.poll") {
            if (!sub.fn(sub.data, "job.poll", view.c_str()))
              logs_.push_back(j.owner + ": job.poll callback failed");
            changed = true;
          }
      }
      ++i;
      continue;
    }
    auto j = std::move(jobs_[i]);
    jobs_.erase(jobs_.begin() + i);
    if (j->thread.joinable())
      j->thread.join();
    if (!j->discard && views_.count(j->view) && plugins_.count(j->owner)) {
      Guard g(dispatch_);
      if (!j->finish(j->payload, j->cancelled ? 1 : 0))
        logs_.push_back(j->owner + ": job completion failed");
      changed = true;
    }
  }
  return changed;
}
struct Host::Instance {
  Host &host;
  std::string id, scratch;
  void *lib = nullptr;
  const Dodev2Plugin *api = nullptr;
  void *object = nullptr;
  bool stopping = false;
  Dodev2Host table{};
  explicit Instance(Host &h, std::string i) : host(h), id(std::move(i)) {
    table.abi = DODEV2_ABI;
    table.size = sizeof(table);
    table.context = this;
    table.command = [](void *c, const char *id, const char *title,
                       Dodev2Action f, void *d) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto k = str(id);
        if (x.stopping || !key(k) || !f)
          return 0;
        return int(x.host.commands_.emplace(k, Command{x.id, str(title), f, d})
                       .second);
      });
    };
    table.menu = [](void *c, const char *where, const char *cmd) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto i = x.host.commands_.find(str(cmd));
        if (x.stopping || i == x.host.commands_.end() ||
            i->second.owner != x.id)
          return 0;
        x.host.menus_.push_back({x.id, str(where), str(cmd)});
        return 1;
      });
    };
    table.shortcut = [](void *c, const char *k, const char *cmd) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto i = x.host.commands_.find(str(cmd));
        if (x.stopping || !k || !*k || i == x.host.commands_.end() ||
            i->second.owner != x.id)
          return 0;
        for (auto &s : x.host.shortcuts_)
          if (s.key == k)
            return 0;
        x.host.shortcuts_.push_back({x.id, k, cmd});
        return 1;
      });
    };
    table.setting = [](void *c, const char *k, const char *label,
                       const char *type, const char *v) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        if (x.stopping || !key(str(k)) || !valid(str(type), str(v)))
          return 0;
        for (auto &s : x.host.settings_)
          if (s.owner == x.id && s.id == k)
            return 0;
        auto j = read(x.host.path(x.id, DODEV2_GLOBAL, "settings", "json"));
        auto val = j[k].string(v);
        x.host.settings_.push_back(
            {x.id, k, str(label), str(type), valid(type, val) ? val : str(v)});
        return 1;
      });
    };
    table.factory = [](void *c, const char *id, const char *title, int loc,
                       Dodev2Factory f, void *d) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        if (x.stopping || !key(str(id)) || !f || loc < 1 || loc > 4)
          return 0;
        return int(
            x.host.factories_.emplace(id, Factory{x.id, str(title), loc, f, d})
                .second);
      });
    };
    table.open = [](void *c, const char *id, int mode) -> Dodev2View {
      return safe(Dodev2View(0), [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto i = x.host.factories_.find(str(id));
        if (x.stopping || i == x.host.factories_.end() ||
            i->second.owner != x.id)
          return Dodev2View(0);
        return x.host.open(id, mode != 0);
      });
    };
    table.control = [](void *c, Dodev2View v, int type, const char *id,
                       const char *label, const char *value,
                       const char *cmd) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto i = x.host.views_.find(v);
        if (x.stopping || i == x.host.views_.end() || i->second.owner != x.id ||
            !key(str(id)) || type < 1 || type > DODEV2_SAVE_PATH)
          return 0;
        for (auto &w : i->second.controls)
          if (w.id == id)
            return 0;
        if (type == DODEV2_TABLE)
          dodev::sdk::decodeTable(str(value));
        if (type == DODEV2_CHOICE &&
            (str(value).empty() || str(value).find('\n') != std::string::npos ||
             ("\n" + str(cmd) + "\n").find("\n" + str(value) + "\n") ==
                 std::string::npos))
          return 0;
        if (type == DODEV2_BUTTON || type == DODEV2_TABLE) {
          auto a = x.host.commands_.find(str(cmd));
          if (a == x.host.commands_.end() || a->second.owner != x.id)
            return 0;
        }
        i->second.controls.push_back(
            {type, id, str(label), str(value), str(cmd)});
        return 1;
      });
    };
    table.set_value = [](void *c, Dodev2View v, const char *k,
                         const char *val) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto i = x.host.views_.find(v);
        return int(!x.stopping && i != x.host.views_.end() &&
                   i->second.owner == x.id &&
                   x.host.setValue(v, str(k), str(val)));
      });
    };
    table.value = [](void *c, Dodev2View v, const char *k) -> const char * {
      return safe<const char *>(nullptr, [&]() -> const char * {
        auto &x = *static_cast<Instance *>(c);
        auto i = x.host.views_.find(v);
        if (i == x.host.views_.end() || i->second.owner != x.id)
          return nullptr;
        for (auto &w : i->second.controls) {
          if (w.id == str(k)) {
            x.scratch = w.value;
            return x.scratch.c_str();
          }
          if (w.type == DODEV2_TABLE && w.id + ".selection" == str(k)) {
            x.scratch = w.selection;
            return x.scratch.c_str();
          }
        }
        return nullptr;
      });
    };
    table.get_setting = [](void *c, const char *k) -> const char * {
      return safe<const char *>(nullptr, [&]() -> const char * {
        auto &x = *static_cast<Instance *>(c);
        for (auto &s : x.host.settings_)
          if (s.owner == x.id && s.id == str(k)) {
            x.scratch = s.value;
            return x.scratch.c_str();
          }
        return nullptr;
      });
    };
    table.set_setting = [](void *c, const char *k, const char *v) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        return int(!x.stopping && x.host.setSetting(x.id, str(k), str(v)));
      });
    };
    table.metadata = [](void *c, const char *k) -> const char * {
      return safe<const char *>(nullptr, [&]() -> const char * {
        auto &x = *static_cast<Instance *>(c);
        x.scratch = x.host.metadata(str(k), x.id);
        return x.scratch.c_str();
      });
    };
    table.storage_path = [](void *c, int scope, const char *name,
                            const char *format) -> const char * {
      return safe<const char *>(nullptr, [&]() -> const char * {
        auto &x = *static_cast<Instance *>(c);
        auto p = x.host.path(x.id, scope, str(name), str(format));
        fs::create_directories(p.parent_path());
        x.scratch = pathToUtf8(p);
        return x.scratch.c_str();
      });
    };
    table.subscribe = [](void *c, const char *e, Dodev2Event f,
                         void *d) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        if (x.stopping || !key(str(e)) || !f)
          return 0;
        x.host.subscriptions_.push_back({x.id, e, f, d});
        return 1;
      });
    };
    table.replace_document = [](void *c, const char *text) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        if (x.stopping || !x.host.documentAvailable_ || !text)
          return 0;
        x.host.documentText_ = text;
        x.host.documentDirty_ = true;
        return 1;
      });
    };
    table.submit_job = [](void *c, Dodev2View v, Dodev2JobWork w,
                          Dodev2JobFinish f, Dodev2JobDestroy d,
                          void *p) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        return int(!x.stopping && x.host.submitJob(x.id, v, w, f, d, p));
      });
    };
    table.cancel_jobs = [](void *c, Dodev2View v) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        x.host.cancelJobs(x.id, v);
        return 1;
      });
    };
    table.jobs_pending = [](void *c, Dodev2View v) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        return int(x.host.pendingJobs(x.id, v));
      });
    };
    table.focus_output = [](void *c, Dodev2View v) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto i = x.host.views_.find(v);
        if (x.stopping || i == x.host.views_.end() || i->second.owner != x.id ||
            i->second.location != DODEV2_OUTPUT)
          return 0;
        x.host.lastOutputOpen_ = v;
        return 1;
      });
    };
    table.link_output = [](void *c, Dodev2View p, Dodev2View v) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto a = x.host.views_.find(p), b = x.host.views_.find(v);
        if (x.stopping || a == x.host.views_.end() ||
            b == x.host.views_.end() || a->second.owner != x.id ||
            b->second.owner != x.id || a->second.location != DODEV2_EDITOR ||
            b->second.location != DODEV2_OUTPUT)
          return 0;
        if (!x.host.outputParents_.count(v))
          b->second.title += " #" + std::to_string(p);
        x.host.outputParents_[v] = p;
        return 1;
      });
    };
    table.publish_completions = [](void *c, const char *const *items,
                                   size_t count) -> int {
      return safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        auto &h = x.host;
        if (x.stopping || !h.completing_ || count > 512 || (!items && count))
          return 0;
        for (size_t i = 0; i < count && h.completionItems_.size() < 2048; ++i) {
          auto word = str(items[i]);
          if (word.empty() || word.size() > 128 ||
              word.compare(0, h.completionPrefix_.size(),
                           h.completionPrefix_) != 0 ||
              !std::all_of(word.begin(), word.end(), [](unsigned char ch) {
                return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                       (ch >= '0' && ch <= '9') || ch == '_';
              }))
            continue;
          h.completionItems_.push_back(std::move(word));
        }
        return 1;
      });
    };
    table.log = [](void *c, const char *m) {
      safe(0, [&]() {
        auto &x = *static_cast<Instance *>(c);
        x.host.logs_.push_back(x.id + ": " + str(m));
        return 1;
      });
    };
  }
  ~Instance() {
    if (object && api)
      api->destroy(object);
    if (lib) {
#ifdef _WIN32
      FreeLibrary(static_cast<HMODULE>(lib));
#else
      dlclose(lib);
#endif
    }
  }
};
Host::Host(fs::path h) : home_(std::move(h)) { selectTheme(themeName_); }
std::string Host::metadata(const std::string &k,
                           const std::string &owner) const {
  if (k == "application.version")
    return "6.0.0-alpha.18";
  if (k == "application.name")
    return "DoDevEditor";
  if (k == "application.sdkVersion")
    return "2";
  if (k == "plugin.id")
    return owner;
  if (k == "capability.save_path")
    return "1";
  if (k == "workspace.selection")
    return fileSelection_;
  if (k == "workspace.path")
    return pathToUtf8(workspace_);
  if (k == "workspace.storage")
    return pathToUtf8(projectStorage_);
  if (k == "completion.prefix")
    return completing_ ? completionPrefix_ : std::string{};
  if (k == "completion.qualifier")
    return completing_ ? completionQualifier_ : std::string{};
  if (k == "completion.language")
    return completing_ ? completionLanguage_ : std::string{};
  if (k == "completion.document_text")
    return completing_ ? completionText_ : std::string{};
  if (k == "completion.trigger")
    return completing_ ? completionTrigger_ : std::string{};
  if (k == "document.path")
    return document_;
  if (k == "document.text")
    return documentText_;
  if (k == "theme.name")
    return themeName_;
  if (k.rfind("theme.", 0) == 0 && roles_.count(k.substr(6)))
    return roles_.at(k.substr(6));
  return {};
}
bool Host::selectTheme(const std::string &name) {
  for (auto &p : palettes)
    if (name == p.name) {
      themeName_ = name;
      roles_ = makeRoles(p);
      emit("theme.changed", name);
      return true;
    }
  return false;
}
Host::~Host() {
  cancelJobs({}, 0, true);
  jobs_.clear();
  while (!plugins_.empty())
    unload(plugins_.begin()->first);
}
fs::path Host::path(const std::string &owner, int scope,
                    const std::string &name, const std::string &fmt) const {
  if (!key(owner) || !key(name) || (fmt != "json" && fmt != "sqlite") ||
      (scope != DODEV2_GLOBAL && scope != DODEV2_PROJECT))
    throw std::runtime_error("Invalid storage key");
  if (scope == DODEV2_PROJECT && workspace_.empty())
    throw std::runtime_error("No workspace");
  return (scope == DODEV2_GLOBAL ? home_ : projectStorage_) / "plugins" /
         owner / (name + "." + fmt);
}
bool Host::load(const fs::path &manifest, std::string &error) {
  if (dispatch_) {
    error = "Callback active";
    return false;
  }
  std::string id;
  bool inserted = false;
  try {
    auto j = read(manifest);
    id = j["id"].string();
    if (!key(id) || plugins_.count(id) || j["sdkVersion"].integer() != 2)
      throw std::runtime_error("Invalid or duplicate manifest");
#ifdef _WIN32
    auto name = j["entry"]["windows"].string();
#elif __APPLE__
    auto name = j["entry"]["macos"].string();
#else
    auto name = j["entry"]["linux"].string();
#endif
    if (!key(name))
      throw std::runtime_error("Invalid library filename");
    auto file = fs::absolute(manifest.parent_path() / pathFromUtf8(name));
    auto x = std::make_unique<Instance>(*this, id);
#ifdef _WIN32
    x->lib =
        LoadLibraryExW(file.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!x->lib)
      throw std::runtime_error("Cannot load plugin DLL (Win32 error " +
                               std::to_string(GetLastError()) +
                               "): " + pathToUtf8(file));
    auto entry = x->lib ? reinterpret_cast<Dodev2Entry>(GetProcAddress(
                              static_cast<HMODULE>(x->lib), "dodev_plugin_v2"))
                        : nullptr;
#else
    x->lib = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    auto entry =
        x->lib ? reinterpret_cast<Dodev2Entry>(dlsym(x->lib, "dodev_plugin_v2"))
               : nullptr;
#endif
    if (!entry)
      throw std::runtime_error("Cannot load V2 entry: " + pathToUtf8(file));
    x->api = entry();
    if (!x->api || x->api->abi != DODEV2_ABI ||
        x->api->size < sizeof(Dodev2Plugin) || !x->api->create ||
        !x->api->load || !x->api->unload || !x->api->destroy)
      throw std::runtime_error("Incompatible ABI");
    x->object = x->api->create(&x->table);
    if (!x->object)
      throw std::runtime_error("Plugin creation failed");
    auto *raw = x.get();
    plugins_.emplace(id, std::move(x));
    inserted = true;
    {
      Guard g(dispatch_);
      if (!raw->api->load(raw->object))
        throw std::runtime_error("Plugin registration failed");
    }
    std::vector<std::string> initial;
    for (auto &f : factories_)
      if (f.second.owner == id && f.second.location == DODEV2_WORKSPACE)
        initial.push_back(f.first);
    if (id == "com.dodev.remotejournal" &&
        (initial.size() != 1 || initial.front() != "journal.workspace" ||
         factories_.at("journal.workspace").title != "Remote Journal"))
      throw std::runtime_error(
          "Obsolete Remote Journal binary (split workspace). Rebuild and "
          "select the new plugin.json: " +
          pathToUtf8(manifest));
    for (auto &f : initial)
      if (!open(f))
        throw std::runtime_error("Workspace factory failed");
    if (id == "com.dodev.remotejournal") {
      const auto v = open("journal.workspace");
      const auto &controls = views_.at(v).controls;
      for (const auto *k : {"host", "rules", "connect", "enabled"})
        if (std::none_of(controls.begin(), controls.end(),
                         [&](const auto &c) { return c.id == k; }))
          throw std::runtime_error("Incomplete Remote Journal workspace. "
                                   "Select the rebuilt plugin: " +
                                   pathToUtf8(manifest));
    }
    return true;
  } catch (const std::exception &e) {
    error = e.what();
    if (inserted) {
      cancelJobs(id, 0, true);
      jobs_.erase(
          std::remove_if(jobs_.begin(), jobs_.end(),
                         [&](const auto &job) { return job->owner == id; }),
          jobs_.end());
      unload(id);
    }
    return false;
  }
}
void Host::remove(const std::string &id) {
  auto erase = [&](auto &v) {
    v.erase(std::remove_if(v.begin(), v.end(),
                           [&](auto &x) { return x.owner == id; }),
            v.end());
  };
  erase(menus_);
  erase(shortcuts_);
  erase(settings_);
  erase(subscriptions_);
  auto maps = [&](auto &m) {
    for (auto i = m.begin(); i != m.end();)
      if (i->second.owner == id)
        i = m.erase(i);
      else
        ++i;
  };
  maps(views_);
  for (auto i = outputParents_.begin(); i != outputParents_.end();)
    if (!views_.count(i->first) || !views_.count(i->second))
      i = outputParents_.erase(i);
    else
      ++i;
  maps(commands_);
  maps(factories_);
}
bool Host::unload(const std::string &id) {
  if (dispatch_)
    return false;
  if (pendingJobs(id)) {
    cancelJobs(id);
    return false;
  }
  SlowOperation timing(home_ / "performance.log", "plugin.unload:" + id);
  auto i = plugins_.find(id);
  if (i == plugins_.end())
    return false;
  i->second->stopping = true;
  remove(id);
  {
    Guard g(dispatch_);
    i->second->api->unload(i->second->object);
  }
  plugins_.erase(i);
  return true;
}
bool Host::execute(const std::string &id, Dodev2View view) {
  auto i = commands_.find(id);
  if (i == commands_.end() || dispatch_ > 16)
    return false;
  if (view && (!views_.count(view) || views_.at(view).owner != i->second.owner))
    return false;
  auto c = i->second;
  SlowOperation timing(home_ / "performance.log", "plugin.command:" + id);
  Guard g(dispatch_);
  AllowJobs allow(allowJobs_);
  if (!c.fn(c.data, view)) {
    logs_.push_back(c.owner + ": command failed: " + id);
    return false;
  }
  return true;
}
std::vector<std::pair<std::string, std::string>>
Host::workspaceFactories() const {
  std::vector<std::pair<std::string, std::string>> out;
  for (const auto &x : factories_)
    if (x.second.location == DODEV2_WORKSPACE)
      out.emplace_back(x.first, x.second.title);
  return out;
}
Dodev2View Host::open(const std::string &id, bool fresh) {
  auto i = factories_.find(id);
  if (i == factories_.end() || dispatch_ > 16)
    return 0;
  if (!fresh || i->second.location == DODEV2_WORKSPACE)
    for (auto &v : views_)
      if (v.second.factory == id) {
        if (v.second.location == DODEV2_OUTPUT)
          lastOutputOpen_ = v.first;
        return v.first;
      }
  auto f = i->second;
  SlowOperation timing(home_ / "performance.log", "plugin.factory:" + id);
  auto n = next_++;
  views_.emplace(n, View{n, f.owner, id, f.title, f.location, {}});
  Guard g(dispatch_);
  AllowJobs allow(allowJobs_);
  if (!f.fn(f.data, n)) {
    cancelJobs(f.owner, n, true);
    views_.erase(n);
    logs_.push_back(f.owner + ": factory failed: " + id);
    return 0;
  }
  if (f.location == DODEV2_OUTPUT)
    lastOutputOpen_ = n;
  return n;
}
bool Host::close(Dodev2View v) {
  auto i = views_.find(v);
  if (i == views_.end() || i->second.location == DODEV2_WORKSPACE)
    return false;
  return destroyView(v);
}
bool Host::destroyView(Dodev2View v) {
  if (dispatch_ || !views_.erase(v))
    return false;
  std::vector<Dodev2View> children;
  for (auto &x : outputParents_)
    if (x.second == v)
      children.push_back(x.first);
  outputParents_.erase(v);
  for (auto child : children)
    destroyView(child);
  if (lastOutputOpen_ == v)
    lastOutputOpen_ = 0;
  cancelJobs({}, v, true);
  emit("view.closed", std::to_string(v));
  return true;
}
bool Host::pollViews() {
  AllowJobs allow(allowJobs_);
  valuesChanged_ = false;
  if (std::any_of(subscriptions_.begin(), subscriptions_.end(),
                  [](const auto &s) { return s.event == "ui.tick"; }))
    emit("ui.tick", "");
  return valuesChanged_;
}
bool Host::setValue(Dodev2View v, const std::string &k,
                    const std::string &val) {
  auto i = views_.find(v);
  if (i == views_.end())
    return false;
  for (auto &w : i->second.controls)
    if (w.id == k) {
      if (w.type == DODEV2_CHOICE &&
          (val.empty() || val.find('\n') != std::string::npos ||
           ("\n" + w.command + "\n").find("\n" + val + "\n") ==
               std::string::npos))
        return false;
      if (w.type == DODEV2_CHECKBOX && !valid("bool", val))
        return false;
      if (w.type == DODEV2_COLOR && !valid("color", val))
        return false;
      if (w.value == val)
        return true;
      if (w.type == DODEV2_TABLE) {
        try {
          auto rows = dodev::sdk::decodeTable(val);
          if (i->second.factory != "journal.capture" ||
              std::none_of(rows.rows.begin(), rows.rows.end(),
                           [&](const auto &r) { return r.id == w.selection; }))
            w.selection.clear();
        } catch (...) {
          return false;
        }
      }
      w.value = val;
      valuesChanged_ = true;
      return true;
    }
  return false;
}
bool Host::selectRow(Dodev2View v, const std::string &k,
                     const std::string &row) {
  auto i = views_.find(v);
  if (i == views_.end())
    return false;
  for (auto &w : i->second.controls)
    if (w.id == k && w.type == DODEV2_TABLE) {
      auto data = dodev::sdk::decodeTable(w.value);
      for (auto &r : data.rows)
        if (r.id == row) {
          w.selection = row;
          auto cmd = w.command;
          return execute(cmd, v);
        }
      return false;
    }
  return false;
}
bool Host::setSetting(const std::string &owner, const std::string &k,
                      const std::string &val) {
  return safe(false, [&]() {
    for (auto &s : settings_)
      if (s.owner == owner && s.id == k && valid(s.type, val)) {
        auto p = path(owner, DODEV2_GLOBAL, "settings", "json");
        auto j = read(p);
        j[k] = val;
        write(p, j);
        s.value = val;
        return true;
      }
    return false;
  });
}
void Host::workspace(const fs::path &p, bool local) {
  if (dispatch_)
    throw std::runtime_error("Callback active");
  if (!p.empty() && !fs::is_directory(p))
    throw std::runtime_error("Not a folder");
  auto next = p.empty() ? fs::path{} : fs::canonical(p);
  cancelJobs({}, 0, true);
  if (!workspace_.empty())
    emit("workspace.closed", pathToUtf8(workspace_));
  {
    std::vector<Dodev2View> closing;
    for (auto &v : views_)
      closing.push_back(v.first);
    for (auto id : closing)
      destroyView(id);
  }
  document({}, {}, false);
  fileSelection_.clear();
  workspace_ = next;
  projectStorage_.clear();
  if (!p.empty()) {
    projectStorage_ = local ? workspace_ / ".dodev" : home_ / "workspaces";
    if (!local) {
      auto k = workspaceKey(workspace_);
      for (size_t i = 0; i < k.size(); i += 80)
        projectStorage_ /= k.substr(i, 80);
      projectStorage_ /= "data";
    }
  }
  std::vector<std::string> initial;
  for (auto &f : factories_)
    if (f.second.location == DODEV2_WORKSPACE)
      initial.push_back(f.first);
  for (auto &f : initial)
    open(f);
  if (!p.empty())
    emit("workspace.opened", pathToUtf8(workspace_));
}
void Host::emit(const std::string &e, const std::string &v) {
  if (dispatch_ > 16)
    return;
  auto copy = subscriptions_;
  Guard g(dispatch_);
  for (auto &s : copy)
    if (s.event == e) {
      SlowOperation timing(home_ / "performance.log",
                           "plugin.event:" + s.owner + ":" + e);
      if (!s.fn(s.data, e.c_str(), v.c_str()))
        logs_.push_back(s.owner + ": event failed: " + e);
    }
}
bool Host::hasCompletionProviders() const {
  return std::any_of(
      subscriptions_.begin(), subscriptions_.end(),
      [](const auto &s) { return s.event == "editor.completion_requested"; });
}
std::vector<std::string> Host::complete(const std::string &prefix,
                                        const std::string &qualifier,
                                        const std::string &language,
                                        bool manual,
                                        const std::string *snapshot) {
  if (completing_ || !documentAvailable_ || !hasCompletionProviders())
    return {};
  completionPrefix_ = prefix;
  completionQualifier_ = qualifier;
  completionLanguage_ = language;
  completionTrigger_ = manual ? "manual" : "automatic";
  completionItems_.clear();
  completionText_ = snapshot ? *snapshot : documentText_;
  completing_ = true;
  struct Reset {
    bool &flag;
    std::string &text;
    ~Reset() {
      flag = false;
      text.clear();
    }
  } reset{completing_, completionText_};
  emit("editor.completion_requested", prefix);
  std::sort(completionItems_.begin(), completionItems_.end());
  completionItems_.erase(
      std::unique(completionItems_.begin(), completionItems_.end()),
      completionItems_.end());
  if (completionItems_.size() > 200)
    completionItems_.resize(200);
  return std::move(completionItems_);
}
std::vector<std::string> Host::pluginIds() const {
  std::vector<std::string> r;
  for (auto &p : plugins_)
    r.push_back(p.first);
  return r;
}
} // namespace dodev::v2
