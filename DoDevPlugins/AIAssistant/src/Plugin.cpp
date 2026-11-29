#include "AiClient.h"
#include "Common.h"
class AI final : public Plugin {
  std::vector<dodev::ai::Message> conversation;
  std::string report;
  dodev::ai::Config config(ViewId v) {
    dodev::ai::Config c;
    c.endpoint = ctx_->value(v, "endpoint");
    c.model = ctx_->value(v, "model");
    c.keyEnvironment = ctx_->getSetting("keyEnvironment");
    c.authMode = ctx_->getSetting("authMode");
    c.timeoutSeconds = 30;
    return c;
  }
  void showModels(ViewId v, const dodev::ai::ModelList &m) {
    std::string s = m.error;
    for (auto &x : m.models)
      s += x + "\n";
    ctx_->setValue(v, "models", s);
  }
  void showReply(const std::string &q, const dodev::ai::Reply &a) {
    if (a.success) {
      conversation.push_back({"user", q});
      conversation.push_back({"assistant", a.answer});
      if (conversation.size() > 20)
        conversation.erase(conversation.begin(), conversation.begin() + 2);
      report += "User: " + q + "\n\nAssistant: " + a.answer + "\n\n";
    } else
      report += "Error: " + a.error + "\n";
    auto o = ctx_->open("ai.chat");
    ctx_->setValue(o, "chat", clean(report));
  }

public:
  void registerSettings(Context &c) override {
    c.setting("endpoint", "Chat endpoint", "string",
              "http://127.0.0.1:11434/v1/chat/completions");
    c.setting("model", "Default model", "string", "llama3.2");
    c.setting("keyEnvironment", "API key environment variable", "string",
              "OPENAI_API_KEY");
    c.setting("authMode", "Authentication (auto, none, bearer)", "string",
              "none");
  }
  void registerCommands(Context &c) override {
    c.command("ai.open", "AI Assistant",
              [this](ViewId) { ctx_->open("ai.workspace"); });
    c.command("ai.cancel", "Cancel AI request",
              [this](ViewId v) { ctx_->cancelJobs(v); });
    c.command("ai.models", "List models", [this](ViewId v) {
      if (!v)
        v = ctx_->open("ai.workspace");
      if (ctx_->jobsPending(v))
        return;
      auto cfg = config(v);
      if (!ctx_->supportsJobs()) {
        showModels(v, dodev::ai::listModels(cfg));
        return;
      }
      ctx_->setValue(v, "models", "Loading models...");
      ctx_->job(
          v,
          [cfg](JobToken t) {
            return dodev::ai::listModels(cfg, {},
                                         [t] { return t.cancelled(); });
          },
          [this, v](std::optional<dodev::ai::ModelList> m, bool cancelled,
                    const std::string &e) {
            if (cancelled || !m)
              ctx_->setValue(v, "models", cancelled ? "Cancelled" : e);
            else
              showModels(v, *m);
          });
    });
    c.command("ai.send", "Send message", [this](ViewId v) {
      if (!v)
        v = ctx_->open("ai.workspace");
      if (ctx_->jobsPending(v))
        return;
      auto q = ctx_->value(v, "question");
      auto cfg = config(v);
      auto history = conversation;
      if (!ctx_->supportsJobs()) {
        showReply(q, dodev::ai::complete(cfg, history, q, ""));
        return;
      }
      auto out = ctx_->open("ai.chat");
      ctx_->setValue(out, "chat", clean(report + "Waiting for response...\n"));
      ctx_->job(
          v,
          [cfg, history, q](JobToken t) {
            return dodev::ai::complete(cfg, history, q, "",
                                       [t] { return t.cancelled(); });
          },
          [this, q](std::optional<dodev::ai::Reply> a, bool cancelled,
                    const std::string &e) {
            if (cancelled || !a) {
              dodev::ai::Reply reply;
              reply.error = cancelled ? "Cancelled" : e;
              showReply(q, reply);
            } else
              showReply(q, *a);
          });
    });
  }

  void registerMenus(Context &c) override { c.menu("Tools", "ai.open"); }
  void registerWorkspace(Context &c) override {
    c.factory("ai.workspace", "AI Assistant", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->textField(v, "endpoint", "Endpoint",
                                ctx_->getSetting("endpoint"));
                ctx_->textField(v, "model", "Model", ctx_->getSetting("model"));
                ctx_->button(v, "list", "List models", "ai.models");
                ctx_->textViewer(v, "models", "");
                ctx_->control(v, DODEV2_TEXT_AREA, "question", "Question", "");
                ctx_->button(v, "send", "Send", "ai.send");
                ctx_->button(v, "cancel", "Cancel current request",
                             "ai.cancel");
              });
  }
  void registerEditor(Context &c) override {
    c.factory("ai.chat", "AI Chat", ViewLocation::Editor,
              [this](ViewId v) { ctx_->textViewer(v, "chat", report); });
  }
  void registerEvents(Context &c) override {
    c.subscribe("workspace.closed", [this](auto, auto) {
      conversation.clear();
      report.clear();
    });
  }
};
DODEV_EXPORT_PLUGIN(AI)
