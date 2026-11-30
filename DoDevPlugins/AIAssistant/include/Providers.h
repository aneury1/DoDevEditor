#pragma once
#include <string>
#include <vector>
namespace dodev::ai {
struct Provider {
  std::string id, name, endpoint, model, keyEnvironment, auth, tokenField;
  bool optionalModel = false;
};
inline const std::vector<Provider> &providers() {
  static const std::vector<Provider> p{
      {"llama", "llama.cpp", "http://localhost:9999/v1/chat/completions", "",
       "LLAMA_API_KEY", "none", "max_tokens", true},
      {"openai", "OpenAI", "https://api.openai.com/v1/chat/completions",
       "gpt-4.1-mini", "OPENAI_API_KEY", "bearer", "max_completion_tokens"},
      {"ollama", "Ollama", "http://localhost:11434/v1/chat/completions",
       "llama3.2", "OLLAMA_API_KEY", "none", "max_tokens"},
      {"mistral", "Mistral", "https://api.mistral.ai/v1/chat/completions",
       "mistral-small-latest", "MISTRAL_API_KEY", "bearer", "max_tokens"},
      {"gemini", "Google Gemini",
       "https://generativelanguage.googleapis.com/v1beta/openai/chat/"
       "completions",
       "", "GEMINI_API_KEY", "bearer", "max_tokens"},
      {"custom", "Custom / OpenAI-compatible",
       "http://127.0.0.1:8080/v1/chat/completions", "", "CUSTOM_AI_API_KEY",
       "none", "max_tokens"}};
  return p;
}
inline const Provider &provider(const std::string &id) {
  for (auto &p : providers())
    if (p.id == id || p.name == id)
      return p;
  return providers().front();
}
inline std::vector<std::string> providerNames() {
  std::vector<std::string> r;
  for (auto &p : providers())
    r.push_back(p.name);
  return r;
}
} // namespace dodev::ai
