#include "AiClient.h"
#include "Common.h"
#include "Providers.h"
#include <atomic>
#include <chrono>
#include <cmath>
using namespace dodev::ai;
class AI final : public Plugin {
  std::vector<Message> conversation;
  std::string report, activeProvider, conversationKey;
  Config active;
  ViewId chatView = 0, diagnosticView = 0;
  struct Trace {
    std::atomic<std::uint64_t> uploaded{0}, downloaded{0};
    std::atomic<bool> started{false};
    std::chrono::steady_clock::time_point start =
        std::chrono::steady_clock::now();
    ViewId owner = 0;
    size_t bytes = 0;
    std::string provider, endpoint, model;
    bool cancelRequested = false;
  };
  std::shared_ptr<Trace> trace;
  std::string diagnosticText = "No chat request yet.", diagnosticPayload;
  static std::string safeUrl(const std::string &url) {
    auto end = url.find_first_of("?#");
    return url.substr(0, end) +
           (end == std::string::npos ? "" : " [query/fragment hidden]");
  }
  void publishDiagnostic() {
    if (diagnosticView) {
      ctx_->setValue(diagnosticView, "progress", diagnosticText);
      ctx_->setValue(diagnosticView, "payload", diagnosticPayload);
    }
  }
  void clearDiagnostic() {
    trace.reset();
    diagnosticText = "No chat request yet.";
    diagnosticPayload.clear();
    publishDiagnostic();
  }
  void openDiagnostic() {
    diagnosticView = ctx_->open("ai.diagnostics");
    publishDiagnostic();
  }
  void traceStatus(const std::shared_ptr<Trace> &t,
                   const std::string &final = {}, long http = 0) {
    if (trace != t)
      return;
    auto up = t->uploaded.load(), down = t->downloaded.load();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - t->start)
                  .count();
    std::string stage = final;
    if (stage.empty())
      stage = t->cancelRequested ? "Cancellation requested"
              : !t->started      ? "Queued"
              : down             ? "Receiving response"
              : up >= t->bytes   ? "Request uploaded; waiting for response"
              : up               ? "Uploading request"
                                 : "Connecting / preparing HTTP transfer";
    diagnosticText =
        "Provider: " + t->provider + "\nPOST " + t->endpoint +
        "\nModel: " + (t->model.empty() ? "Server default" : t->model) +
        "\nStatus: " + stage + "\nElapsed: " + std::to_string(ms) +
        " ms\nRequest body: " + std::to_string(t->bytes) +
        " bytes\nUploaded: " + std::to_string(up) +
        " bytes | Downloaded: " + std::to_string(down) +
        " bytes\nHTTP status: " +
        (http ? std::to_string(http) : "Not available yet") +
        "\nAuthentication headers are not displayed. Payload contains "
        "conversation text; kept in memory only.";
    if (diagnosticView)
      ctx_->setValue(diagnosticView, "progress", diagnosticText);
  }
  void finishRequest(ViewId v, const std::string &q,
                     const std::shared_ptr<Trace> &t, std::optional<Reply> a,
                     bool cancelled, const std::string & /*error*/) {
    if (trace != t)
      return;
    Reply r;
    if (a)
      r = std::move(*a);
    else
      r.error = "Background request could not be completed";
    if (cancelled) {
      r.success = false;
      r.error = "Cancelled";
    }
    // Avoid echoing provider response bodies or arbitrary exception text in
    // diagnostics.
    const auto result = cancelled   ? std::string("Cancelled")
                        : r.success ? std::string("Completed")
                                    : std::string("Failed: ") + r.error;
    traceStatus(t, result, r.httpStatus);
    trace.reset();
    showReply(v, q, r);
  }

  static bool hosted(const Provider &p) {
    return p.id == "openai" || p.id == "mistral" || p.id == "gemini";
  }
  Config settings(const Provider &p) {
    Config c;
    c.endpoint = hosted(p) ? p.endpoint : ctx_->getSetting(p.id + "Endpoint");
    c.model = ctx_->getSetting(p.id + "Model");
    c.keyEnvironment = ctx_->getSetting(p.id + "KeyEnvironment");
    c.authMode = hosted(p) ? "bearer" : ctx_->getSetting(p.id + "AuthMode");
    c.tokenField = p.tokenField;
    c.optionalModel = p.optionalModel;
    if (p.id == "custom")
      c.tokenField = ctx_->getSetting("customTokenField");
    c.systemPrompt = ctx_->getSetting("systemPrompt");
    auto number = [&](const std::string &k, double low, double high) {
      auto s = ctx_->getSetting(k);
      size_t n = 0;
      double x = std::stod(s, &n);
      if (n != s.size() || !std::isfinite(x) || x < low || x > high)
        throw std::runtime_error("Invalid AI setting: " + k);
      return x;
    };
    c.temperature = number("temperature", -1, 2);
    c.maxTokens = int(number("maxTokens", 0, 32768));
    c.timeoutSeconds = int(number("timeoutSeconds", 5, 180));
    return c;
  }
  void status(ViewId v, const std::string &s) {
    ctx_->setValue(v, "status", clean(s));
  }
  void resetChat() {
    conversation.clear();
    report.clear();
    conversationKey.clear();
  }
  void updateChat() {
    chatView = ctx_->open("ai.chat");
    ctx_->setValue(chatView, "chat", clean(report));
  }
  bool apply(ViewId v) {
    if (ctx_->jobsPending(v)) {
      status(v, "Cancel the current request before changing providers.");
      return false;
    }
    try {
      auto &p = provider(ctx_->value(v, "provider"));
      auto c = settings(p);
      std::string reason;
      if (!validEndpoint(c.endpoint, &reason))
        throw std::runtime_error(reason);
      if (c.authMode != "none" && c.authMode != "bearer" &&
          c.authMode != "auto")
        throw std::runtime_error("Authentication must be none, bearer or auto");
      active = std::move(c);
      activeProvider = p.id;
      resetChat();
      clearDiagnostic();
      if (chatView)
        ctx_->setValue(chatView, "chat", "");
      ctx_->setValue(v, "endpoint", active.endpoint);
      ctx_->setValue(v, "model", active.model);
      ctx_->setValue(v, "sessionKey", "");
      ctx_->setValue(v, "models", encodeTable({{"Model ID"}, {}}));
      status(v, "Using " + p.name +
                    ". New conversation; previous history will not be sent.");
      return true;
    } catch (const std::exception &e) {
      activeProvider.clear();
      ctx_->setValue(v, "sessionKey", "");
      status(v, e.what());
      return false;
    }
  }
  bool config(ViewId v, Config &c) {
    if (provider(ctx_->value(v, "provider")).id != activeProvider) {
      status(
          v,
          "Select Apply provider / settings before sending or listing models.");
      return false;
    }
    c = active;
    c.model = ctx_->value(v, "model");
    c.sessionKey = ctx_->value(v, "sessionKey");
    return true;
  }
  void showModels(ViewId v, const ModelList &m) {
    TableData table;
    table.columns = {"Model ID"};
    for (size_t i = 0; i < m.models.size(); ++i)
      table.rows.push_back({std::to_string(i), {m.models[i]}});
    ctx_->setValue(v, "models", encodeTable(table));
    status(v, m.success ? std::to_string(m.models.size()) +
                              " models. Select a row or type a model ID."
                        : m.error);
  }
  void showReply(ViewId v, const std::string &q, const Reply &a) {
    if (a.success) {
      conversation.push_back({"user", q});
      conversation.push_back({"assistant", a.answer});
      if (conversation.size() > 20)
        conversation.erase(conversation.begin(), conversation.begin() + 2);
      report += "User: " + q + "\n\nAssistant: " + a.answer + "\n\n";
      status(v, "Response received.");
    } else {
      report += "Error: " + a.error + "\n";
      status(v, a.error);
    }
    if (report.size() > 512 * 1024)
      report.erase(0, report.size() - 512 * 1024);
    updateChat();
  }
  ViewId workspace(ViewId v) { return v ? v : ctx_->open("ai.workspace"); }

public:
  void registerSettings(Context &c) override {
    c.setting(
        "provider",
        "Default provider (llama, openai, ollama, mistral, gemini, custom)",
        "string", "llama");
    c.setting("systemPrompt", "System prompt", "string",
              "You are a helpful programming assistant.");
    c.setting("temperature", "Temperature (-1 = provider default)", "string",
              "0.7");
    c.setting("maxTokens", "Maximum tokens (0 = omit)", "string", "256");
    c.setting("timeoutSeconds", "Timeout (5-180 seconds)", "string", "60");
    for (auto &p : providers()) {
      if (!hosted(p))
        c.setting(p.id + "Endpoint", p.name + " chat endpoint", "string",
                  p.endpoint);
      c.setting(p.id + "Model", p.name + " model ID", "string", p.model);
      c.setting(p.id + "KeyEnvironment",
                p.name + " API key environment variable", "string",
                p.keyEnvironment);
      if (!hosted(p))
        c.setting(p.id + "AuthMode",
                  p.name + " authentication (none, bearer, auto)", "string",
                  p.auth);
    }
    c.setting("customTokenField",
              "Custom token limit field (max_tokens or max_completion_tokens)",
              "string", "max_tokens");
  }
  void registerCommands(Context &c) override {
    c.command("ai.open", "AI Assistant",
              [this](ViewId) { ctx_->open("ai.workspace"); });
    c.command("ai.apply", "Apply provider / settings",
              [this](ViewId v) { apply(workspace(v)); });
    c.command("ai.cancel", "Cancel AI request", [this](ViewId v) {
      v = workspace(v);
      ctx_->cancelJobs(v);
      if (trace && trace->owner == v) {
        trace->cancelRequested = true;
        traceStatus(trace);
        status(v, "Cancellation requested...");
      }
    });
    c.command("ai.diagnostics", "AI request output",
              [this](ViewId) { openDiagnostic(); });
    c.command("ai.clearDiagnostics", "Clear request output", [this](ViewId) {
      if (!trace)
        clearDiagnostic();
    });
    c.command("ai.new", "New conversation", [this](ViewId v) {
      v = workspace(v);
      if (ctx_->jobsPending(v)) {
        status(v, "Cancel the current request first.");
        return;
      }
      resetChat();
      clearDiagnostic();
      updateChat();
      status(v, "New conversation.");
    });
    c.command("ai.selectModel", "Select model", [this](ViewId v) {
      auto data = decodeTable(ctx_->value(v, "models"));
      auto id = ctx_->selectedRow(v, "models");
      for (auto &r : data.rows)
        if (r.id == id && !r.cells.empty()) {
          ctx_->setValue(v, "model", r.cells.front());
          break;
        }
    });
    c.command("ai.models", "List models", [this](ViewId v) {
      v = workspace(v);
      if (ctx_->jobsPending(v))
        return;
      Config cfg;
      if (!config(v, cfg))
        return;
      if (!ctx_->supportsJobs()) {
        status(v, "This host does not support background jobs.");
        return;
      }
      status(v, "Loading models...");
      ctx_->job(
          v,
          [cfg](JobToken t) {
            return listModels(cfg, {}, [t] { return t.cancelled(); });
          },
          [this, v](std::optional<ModelList> m, bool cancelled,
                    const std::string &e) {
            if (cancelled || !m)
              status(v, cancelled ? "Cancelled" : e);
            else
              showModels(v, *m);
          });
    });
    c.command("ai.send", "Send message", [this](ViewId v) {
      v = workspace(v);
      if (ctx_->jobsPending(v))
        return;
      auto q = ctx_->value(v, "question");
      if (q.empty()) {
        status(v, "Enter a message first.");
        return;
      }
      if (q.size() > 64000) {
        status(v, "Message exceeds 64 KB.");
        return;
      }
      Config cfg;
      if (!config(v, cfg))
        return;
      if (!ctx_->supportsJobs()) {
        status(v, "This host does not support background jobs.");
        return;
      }
      auto key = activeProvider + "\n" + cfg.endpoint + "\n" + cfg.model +
                 "\n" + cfg.systemPrompt;
      if (key != conversationKey) {
        resetChat();
        conversationKey = key;
      }
      auto payload = requestJson(cfg, conversation, q, "");
      auto t = std::make_shared<Trace>();
      t->owner = v;
      t->bytes = payload.size();
      t->provider = provider(activeProvider).name;
      t->endpoint = safeUrl(cfg.endpoint);
      t->model = cfg.model;
      trace = t;
      diagnosticPayload = payload;
      traceStatus(t);
      openDiagnostic();
      chatView = ctx_->open("ai.chat");
      ctx_->setValue(
          chatView, "chat",
          clean(report + "User: " + q + "\n\nWaiting for response...\n"));
      status(v, "Waiting for " + provider(activeProvider).name + "...");
      try {
        ctx_->job(
            v,
            [cfg, payload, t](JobToken token) {
              t->started = true;
              return completePayload(
                  cfg, payload, [token] { return token.cancelled(); },
                  [t](auto up, auto down) {
                    t->uploaded = up;
                    t->downloaded = down;
                  });
            },
            [this, v, q, t](std::optional<Reply> a, bool cancelled,
                            const std::string &e) {
              finishRequest(v, q, t, std::move(a), cancelled, e);
            });
      } catch (const std::exception &) {
        finishRequest(v, q, t, std::nullopt, false,
                      "Could not start background request");
      }
    });
  }
  void registerMenus(Context &c) override {
    c.menu("Tools", "ai.open");
    c.menu("Tools", "ai.diagnostics");
  }
  void registerWorkspace(Context &c) override {
    c.factory(
        "ai.workspace", "AI Assistant", ViewLocation::Workspace,
        [this](ViewId v) {
          auto &p = provider(ctx_->getSetting("provider"));
          ctx_->choice(v, "provider", "Provider", p.name, providerNames());
          ctx_->button(v, "apply", "Apply provider / settings", "ai.apply");
          ctx_->textViewer(v, "endpoint", p.endpoint);
          ctx_->textField(v, "model", "Model (optional for llama.cpp)",
                          p.model);
          ctx_->control(v, DODEV2_PASSWORD, "sessionKey",
                        "Session API key (bearer / auto; not saved)", "");
          ctx_->button(v, "list", "List models", "ai.models");
          ctx_->table(v, "models", {{"Model ID"}, {}}, "ai.selectModel");
          ctx_->control(v, DODEV2_TEXT_AREA, "question", "Message", "");
          ctx_->button(v, "send", "Send", "ai.send");
          ctx_->button(v, "diagnostics", "Request Output", "ai.diagnostics");
          ctx_->button(v, "cancel", "Cancel current request", "ai.cancel");
          ctx_->button(v, "new", "New conversation", "ai.new");
          ctx_->textViewer(v, "status", "");
          apply(v);
        });
  }
  void registerEditor(Context &c) override {
    c.factory("ai.chat", "AI Chat", ViewLocation::Editor, [this](ViewId v) {
      chatView = v;
      ctx_->textViewer(v, "chat", report);
    });
  }
  void registerOutput(Context &c) override {
    c.factory(
        "ai.diagnostics", "AI Assistant — Request Output", ViewLocation::Output,
        [this](ViewId v) {
          diagnosticView = v;
          ctx_->textViewer(v, "progress", diagnosticText);
          ctx_->label(
              v, "payloadLabel",
              "Prepared JSON body (exact bytes passed to HTTP transport)");
          ctx_->textViewer(v, "payload", diagnosticPayload);
          ctx_->button(v, "clear", "Clear request output (when idle)",
                       "ai.clearDiagnostics");
        });
  }
  void registerEvents(Context &c) override {
    c.subscribe("job.poll", [this](auto, auto data) {
      if (trace && data == std::to_string(trace->owner))
        traceStatus(trace);
    });
    c.subscribe("workspace.closed", [this](auto, auto) {
      resetChat();
      clearDiagnostic();
    });
    c.subscribe("view.closed", [this](auto, auto data) {
      if (data == std::to_string(chatView))
        chatView = 0;
      if (data == std::to_string(diagnosticView))
        diagnosticView = 0;
      if (trace && data == std::to_string(trace->owner)) {
        trace.reset();
        diagnosticText = "No chat request yet.";
        diagnosticPayload.clear();
      }
    });
  }
};
DODEV_EXPORT_PLUGIN(AI)
