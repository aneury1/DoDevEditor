#include "Common.h"
#include "TerminalSession.h"
class Gdb final : public Plugin {
  std::unique_ptr<dodev::TerminalSession> session;
  std::string output;
  void poll(ViewId v) {
    if (session)
      output += session->takeOutput();
    if (output.size() > 1024 * 1024)
      output.erase(0, output.size() - 1024 * 1024);
    ctx_->setValue(v, "output", clean(output));
  }

public:
  void registerSettings(Context &c) override {
    c.setting("executable", "GDB executable", "string", "gdb");
  }
  void registerCommands(Context &c) override {
    c.command("gdb.open", "GDB Debugger",
              [this](ViewId) { ctx_->open("gdb.workspace"); });
    c.command("gdb.start", "Start GDB", [this](ViewId v) {
      auto path = ctx_->value(v, "program");
      if (path.empty())
        throw std::runtime_error("Specify a program");
      session = std::make_unique<dodev::TerminalSession>();
      auto exe = ctx_->getSetting("executable");
      auto cwd = ctx_->metadata("workspace.path");
      std::string e;
      if (!session->start(cwd.empty() ? std::filesystem::current_path()
                                      : pathFromUtf8(cwd),
                          &e, exe, {exe, "--quiet", "--nx", "--args", path}))
        throw std::runtime_error(e);
      output.clear();
      poll(ctx_->open("gdb.output"));
    });
    c.command("gdb.send", "Send GDB command", [this](ViewId v) {
      if (!session || !session->sendLine(ctx_->value(v, "command")))
        throw std::runtime_error("No active debugger");
      poll(v);
    });
    c.command("gdb.refresh", "Refresh debugger", [this](ViewId v) { poll(v); });
    c.command("gdb.stop", "Stop debugger", [this](ViewId v) {
      if (session)
        session->stop();
      poll(v);
      session.reset();
    });
  }
  void registerMenus(Context &c) override { c.menu("Run", "gdb.open"); }
  void registerWorkspace(Context &c) override {
    c.factory("gdb.workspace", "GDB", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->textField(v, "program", "Executable path", "");
                ctx_->button(v, "start", "Start GDB", "gdb.start");
              });
  }
  void registerOutput(Context &c) override {
    c.factory("gdb.output", "GDB Console", ViewLocation::Output,
              [this](ViewId v) {
                ctx_->textViewer(v, "output", output);
                ctx_->textField(v, "command",
                                "GDB command (run, break, next, etc.)", "");
                ctx_->button(v, "send", "Send", "gdb.send");
                ctx_->button(v, "refresh", "Refresh", "gdb.refresh");
                ctx_->button(v, "stop", "Stop", "gdb.stop");
              });
  }
  void registerEvents(Context &c) override {
    c.subscribe("workspace.closed", [this](auto, auto) {
      session.reset();
      output.clear();
    });
  }
  void onUnload() override { session.reset(); }
};
DODEV_EXPORT_PLUGIN(Gdb)
