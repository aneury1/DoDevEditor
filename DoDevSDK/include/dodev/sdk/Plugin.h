#pragma once
#include <deque>
#include <dodev/abi/PluginABI.h>
#include <dodev/sdk/TableData.h>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
namespace dodev::sdk {
using ViewId = Dodev2View;
enum class ViewLocation : int {
  Workspace = DODEV2_WORKSPACE,
  Editor = DODEV2_EDITOR,
  Output = DODEV2_OUTPUT,
  Settings = DODEV2_SETTINGS
};
enum class OpenMode : int { Reuse = 0, NewInstance = 1 };
enum class StorageScope : int {
  Global = DODEV2_GLOBAL,
  Workspace = DODEV2_PROJECT
};
inline void require(int ok) {
  if (!ok)
    throw std::runtime_error("DoDev SDK operation failed");
}
struct JobToken {
  Dodev2Cancelled fn;
  void *data;
  bool cancelled() const { return fn && fn(data); }
  static int check(void *p) {
    return static_cast<JobToken *>(p)->cancelled() ? 1 : 0;
  }
};
class Context {
  const Dodev2Host *h_;
  // Stable callback addresses until the host removes all registrations.
  std::deque<std::function<void(ViewId)>> actions_, factories_;
  std::deque<std::function<void(std::string, std::string)>> events_;
  static int action(void *p, ViewId v) noexcept {
    try {
      (*static_cast<std::function<void(ViewId)> *>(p))(v);
      return 1;
    } catch (...) {
      return 0;
    }
  }
  static int event(void *p, const char *e, const char *data) noexcept {
    try {
      (*static_cast<std::function<void(std::string, std::string)> *>(p))(e,
                                                                         data);
      return 1;
    } catch (...) {
      return 0;
    }
  }
  static std::string copy(const char *p) { return p ? p : ""; }

public:
  explicit Context(const Dodev2Host *h) : h_(h) {
    if (!h || h->abi != DODEV2_ABI ||
        h->size < offsetof(Dodev2Host, submit_job))
      throw std::runtime_error("Incompatible host");
  }
  void command(const std::string &id, const std::string &title,
               std::function<void(ViewId)> cb) {
    actions_.push_back(std::move(cb));
    require(h_->command(h_->context, id.c_str(), title.c_str(), action,
                        &actions_.back()));
  }
  void menu(const std::string &where, const std::string &id) {
    require(h_->menu(h_->context, where.c_str(), id.c_str()));
  }
  void shortcut(const std::string &key, const std::string &id) {
    require(h_->shortcut(h_->context, key.c_str(), id.c_str()));
  }
  void setting(const std::string &id, const std::string &label,
               const std::string &type, const std::string &value) {
    require(h_->setting(h_->context, id.c_str(), label.c_str(), type.c_str(),
                        value.c_str()));
  }
  void factory(const std::string &id, const std::string &title,
               ViewLocation place, std::function<void(ViewId)> cb) {
    factories_.push_back(std::move(cb));
    require(h_->factory(h_->context, id.c_str(), title.c_str(), int(place),
                        action, &factories_.back()));
  }
  ViewId open(const std::string &id, OpenMode mode = OpenMode::Reuse) {
    auto v = h_->open(h_->context, id.c_str(), int(mode));
    require(v != 0);
    return v;
  }
  void control(ViewId v, int type, const std::string &id,
               const std::string &label, const std::string &val = {},
               const std::string &cmd = {}) {
    require(h_->control(h_->context, v, type, id.c_str(), label.c_str(),
                        val.c_str(), cmd.c_str()));
  }
  void focusOutput(ViewId v) {
    require(h_->size >= offsetof(Dodev2Host, link_output) && h_->focus_output &&
            h_->focus_output(h_->context, v));
  }
  void linkOutput(ViewId parent, ViewId child) {
    require(h_->size >= offsetof(Dodev2Host, publish_completions) &&
            h_->link_output && h_->link_output(h_->context, parent, child));
  }
  bool supportsCompletion() const {
    return h_->size >= offsetof(Dodev2Host, publish_completions) +
                           sizeof(h_->publish_completions) &&
           h_->publish_completions;
  }
  void publishCompletions(const std::vector<std::string> &items) {
    std::vector<const char *> ptrs;
    for (auto &i : items)
      ptrs.push_back(i.c_str());
    require(supportsCompletion() &&
            h_->publish_completions(h_->context, ptrs.data(), ptrs.size()));
  }
  void statusField(ViewId v, const std::string &id, const std::string &value) {
    control(v, DODEV2_STATUS_FIELD, id, {}, value);
  }
  void label(ViewId v, const std::string &id, const std::string &text) {
    control(v, DODEV2_LABEL, id, text);
  }
  void savePath(ViewId v, const std::string &id, const std::string &label,
                const std::string &value, const std::string &wildcard) {
    control(v, DODEV2_SAVE_PATH, id, label, value, wildcard);
  }
  void textField(ViewId v, const std::string &id, const std::string &label,
                 const std::string &val) {
    control(v, DODEV2_TEXT_FIELD, id, label, val);
  }
  void choice(ViewId v, const std::string &id, const std::string &label,
              const std::string &value,
              const std::vector<std::string> &options) {
    std::string choices;
    for (auto &x : options) {
      if (x.empty() || x.find('\n') != std::string::npos)
        throw std::runtime_error("Invalid choice");
      if (!choices.empty())
        choices += '\n';
      choices += x;
    }
    control(v, DODEV2_CHOICE, id, label, value, choices);
  }
  void button(ViewId v, const std::string &id, const std::string &title,
              const std::string &command) {
    control(v, DODEV2_BUTTON, id, title, {}, command);
  }
  void textViewer(ViewId v, const std::string &id, const std::string &val) {
    control(v, DODEV2_TEXT_VIEWER, id, {}, val);
  }
  void table(ViewId v, const std::string &id, const TableData &data,
             const std::string &selectedCommand) {
    control(v, DODEV2_TABLE, id, {}, encodeTable(data), selectedCommand);
  }
  std::string selectedRow(ViewId v, const std::string &id) {
    return value(v, id + ".selection");
  }
  std::string value(ViewId v, const std::string &id) {
    return copy(h_->value(h_->context, v, id.c_str()));
  }
  void setValue(ViewId v, const std::string &id, const std::string &val) {
    require(h_->set_value(h_->context, v, id.c_str(), val.c_str()));
  }
  void appendLine(ViewId v, const std::string &id, const std::string &line) {
    setValue(v, id, value(v, id) + line + "\n");
  }
  std::string getSetting(const std::string &id) {
    return copy(h_->get_setting(h_->context, id.c_str()));
  }
  void setSetting(const std::string &id, const std::string &val) {
    require(h_->set_setting(h_->context, id.c_str(), val.c_str()));
  }
  std::string metadata(const std::string &key) {
    return copy(h_->metadata(h_->context, key.c_str()));
  }
  std::string storagePath(StorageScope scope, const std::string &name,
                          const std::string &format) {
    return copy(h_->storage_path(h_->context, int(scope), name.c_str(),
                                 format.c_str()));
  }
  void subscribe(const std::string &name,
                 std::function<void(std::string, std::string)> cb) {
    events_.push_back(std::move(cb));
    require(h_->subscribe(h_->context, name.c_str(), event, &events_.back()));
  }
  // Binary image data encoded in hexadecimal to preserve NUL bytes over the
  // UTF-8 ABI.
  void image(ViewId v, const std::string &id, const std::string &bytes) {
    if (bytes.size() > 8 * 1024 * 1024)
      throw std::runtime_error("Image limit exceeded");
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (unsigned char b : bytes) {
      hex += "0123456789abcdef"[b >> 4];
      hex += "0123456789abcdef"[b & 15];
    }
    control(v, DODEV2_IMAGE, id, {}, hex);
  }
  void replaceDocument(const std::string &text) {
    require(h_->replace_document(h_->context, text.c_str()));
  }
  bool supportsJobs() const {
    return h_->size >= offsetof(Dodev2Host, focus_output) && h_->submit_job &&
           h_->cancel_jobs && h_->jobs_pending;
  }
  bool jobsPending(ViewId view) const {
    return supportsJobs() && h_->jobs_pending(h_->context, view) > 0;
  }
  void cancelJobs(ViewId view) {
    if (supportsJobs())
      h_->cancel_jobs(h_->context, view);
  }
  // Work takes a cancellation token, returns a value; finish runs on host
  // thread. Capture data snapshots in work, not Context, UI objects or plugin
  // state.
  template <class Work, class Finish>
  void job(ViewId view, Work work, Finish finish) {
    if (!supportsJobs())
      throw std::runtime_error("Host does not support background jobs");
    using R = std::invoke_result_t<Work, JobToken>;
    struct Payload {
      Work work;
      Finish finish;
      std::optional<R> value;
      std::string error;
      static void run(void *raw, Dodev2Cancelled fn, void *data) noexcept {
        auto &p = *static_cast<Payload *>(raw);
        try {
          p.value.emplace(p.work(JobToken{fn, data}));
        } catch (const std::exception &e) {
          p.error = e.what();
        } catch (...) {
          p.error = "Background job failed";
        }
      }
      static int done(void *raw, int cancelled) noexcept {
        auto &p = *static_cast<Payload *>(raw);
        try {
          p.finish(std::move(p.value), cancelled != 0, p.error);
          return 1;
        } catch (...) {
          return 0;
        }
      }
      static void destroy(void *raw) noexcept {
        delete static_cast<Payload *>(raw);
      }
    };
    auto p = std::make_unique<Payload>(
        Payload{std::move(work), std::move(finish), {}, {}});
    require(h_->submit_job(h_->context, view, Payload::run, Payload::done,
                           Payload::destroy, p.get()));
    p.release();
  }
  void log(const std::string &msg) { h_->log(h_->context, msg.c_str()); }
};
class Plugin {
protected:
  Context *ctx_ = nullptr;

public:
  virtual ~Plugin() = default;
  virtual bool onLoad(Context &c) {
    ctx_ = &c;
    return true;
  }
  virtual void onUnload() {}
  virtual void registerCommands(Context &) {}
  virtual void registerMenus(Context &) {}
  virtual void registerSettings(Context &) {}
  virtual void registerWorkspace(Context &) {}
  virtual void registerEditor(Context &) {}
  virtual void registerOutput(Context &) {}
  virtual void registerKeybindings(Context &) {}
  virtual void registerEvents(Context &) {}
};
template <class P> struct Adapter {
  Context context;
  P plugin;
  explicit Adapter(const Dodev2Host *h) : context(h) {}
  static void *create(const Dodev2Host *h) noexcept {
    try {
      return new Adapter(h);
    } catch (...) {
      return nullptr;
    }
  }
  static int load(void *p) noexcept {
    try {
      auto &a = *static_cast<Adapter *>(p);
      auto &c = a.context;
      auto &m = a.plugin;
      if (!m.onLoad(c))
        return 0;
      m.registerCommands(c);
      m.registerMenus(c);
      m.registerSettings(c);
      m.registerWorkspace(c);
      m.registerEditor(c);
      m.registerOutput(c);
      m.registerKeybindings(c);
      m.registerEvents(c);
      return 1;
    } catch (...) {
      return 0;
    }
  }
  static void unload(void *p) noexcept {
    try {
      static_cast<Adapter *>(p)->plugin.onUnload();
    } catch (...) {
    }
  }
  static void destroy(void *p) noexcept { delete static_cast<Adapter *>(p); }
};
} // namespace dodev::sdk
#define DODEV_EXPORT_PLUGIN(P)                                                 \
  extern "C" DODEV2_EXPORT const Dodev2Plugin *dodev_plugin_v2() {             \
    using A = ::dodev::sdk::Adapter<P>;                                        \
    static const Dodev2Plugin api = {DODEV2_ABI, sizeof(Dodev2Plugin),         \
                                     A::create,  A::load,                      \
                                     A::unload,  A::destroy};                  \
    return &api;                                                               \
  }
