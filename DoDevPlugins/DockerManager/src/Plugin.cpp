#include "Common.h"
#include "TerminalSession.h"
#include <chrono>
#include <thread>
class Docker final : public Plugin {
  static std::string collect(std::vector<std::string> args,
                             const std::string &exe, const std::string &cwd,
                             const std::function<bool()> &cancelled = {}) {
    args.insert(args.begin(), exe);
    dodev::TerminalSession p;
    std::string e, out;
    if (!p.start(cwd.empty() ? std::filesystem::current_path()
                             : pathFromUtf8(cwd),
                 &e, exe, args))
      throw std::runtime_error(e);
    auto end = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (p.running()) {
      if (cancelled && cancelled()) {
        p.stop();
        return "Cancelled";
      }
      out += p.takeOutput();
      if (out.size() > 2 * 1024 * 1024 ||
          std::chrono::steady_clock::now() > end) {
        p.stop();
        out += "\nQuery stopped (limit)";
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    out += p.takeOutput();
    return clean(out);
  }
  void exec(std::vector<std::string> args) {
    auto exe = ctx_->getSetting("executable"),
         cwd = ctx_->metadata("workspace.path");
    auto v = ctx_->open("docker.output");
    if (!ctx_->supportsJobs()) {
      ctx_->setValue(v, "result", collect(args, exe, cwd));
      return;
    }
    ctx_->setValue(v, "result", "Running Docker command...");
    ctx_->job(
        v,
        [args, exe, cwd](JobToken t) {
          return collect(args, exe, cwd, [t] { return t.cancelled(); });
        },
        [this, v](std::optional<std::string> result, bool cancelled,
                  const std::string &e) {
          ctx_->setValue(v, "result",
                         cancelled ? "Cancelled"
                         : result  ? *result
                                   : e);
        });
  }

public:
  void registerSettings(Context &c) override {
    c.setting("executable", "Docker executable", "string", "docker");
  }
  void registerCommands(Context &c) override {
    c.command("docker.cancel", "Cancel Docker query",
              [this](ViewId v) { ctx_->cancelJobs(v); });
    c.command("docker.open", "Docker Manager",
              [this](ViewId) { ctx_->open("docker.workspace"); });
    c.command("docker.ps", "List containers",
              [this](ViewId) { exec({"ps", "-a"}); });
    c.command("docker.images", "List images",
              [this](ViewId) { exec({"images"}); });
    c.command("docker.inspect", "Inspect resource", [this](ViewId v) {
      exec({"inspect", "--", ctx_->value(v, "resource")});
    });
    c.command("docker.logs", "Container logs", [this](ViewId v) {
      exec({"logs", "--tail", "200", "--", ctx_->value(v, "resource")});
    });
  }
  void registerMenus(Context &c) override { c.menu("Tools", "docker.open"); }
  void registerWorkspace(Context &c) override {
    c.factory("docker.workspace", "Docker Manager", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->button(v, "ps", "Containers", "docker.ps");
                ctx_->button(v, "images", "Images", "docker.images");
                ctx_->textField(v, "resource", "Resource name / ID", "");
                ctx_->button(v, "inspect", "Inspect", "docker.inspect");
                ctx_->button(v, "logs", "Logs", "docker.logs");
              });
  }
  void registerOutput(Context &c) override {
    c.factory("docker.output", "Docker Output", ViewLocation::Output,
              [this](ViewId v) {
                ctx_->button(v, "cancel", "Cancel query", "docker.cancel");
                ctx_->textViewer(v, "result", "");
              });
  }
};
DODEV_EXPORT_PLUGIN(Docker)
