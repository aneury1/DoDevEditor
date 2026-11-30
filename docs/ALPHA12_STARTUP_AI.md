# Alpha 12 — startup targets and AI providers

## Launch

`DoDevEditorV2 .` opens the current directory; `DoDevEditorV2 /path/to/project` opens a folder; `DoDevEditorV2 "file with spaces.cpp"` opens a file without implicitly opening its parent workspace. Relative paths resolve against the launching process's current working directory. One target is supported; `--` separates paths beginning with a dash. On POSIX, `--wait` (first argument) retains foreground operation. Invalid paths are reported in the GUI; the detached launcher's exit status reports process launch, not completion of GUI opening. Startup folder opening uses the saved General workspace-storage preference, private home storage by default. Both startup paths feed the normal recent history.

## AI Assistant

Enable the V2 AI Assistant in Settings > Plugins. Configure Settings > AI Assistant (the settings page may be labelled `com.dodev.aiassistant`). Choose a default provider ID (`llama`, `openai`, `ollama`, `mistral`, `gemini`, `custom`), model, environment variable name, system prompt, temperature, maximum tokens and timeout. Local and custom endpoints/authentication are configurable. Hosted presets have fixed HTTPS URLs. Save settings, then choose the provider in Workspace > AI Assistant and press Apply provider / settings. This clears the current conversation and session credential. Press List models, select a row or type a model ID manually. Write a message, Send; results appear in AI Chat editor tab. Cancel is cooperative. New conversation clears history. No source file contents are sent automatically.

| Provider | Endpoint | Default model | Key environment |
|---|---|---|---|
| llama.cpp | http://localhost:9999/v1/chat/completions | omitted (server model) | LLAMA_API_KEY (auth none by default) |
| OpenAI | https://api.openai.com/v1/chat/completions | gpt-4.1-mini (editable) | OPENAI_API_KEY |
| Ollama | http://localhost:11434/v1/chat/completions | llama3.2 (must be installed) | OLLAMA_API_KEY (auth none by default) |
| Mistral | https://api.mistral.ai/v1/chat/completions | mistral-small-latest (editable) | MISTRAL_API_KEY |
| Google Gemini | https://generativelanguage.googleapis.com/v1beta/openai/chat/completions | choose an available model | GEMINI_API_KEY |
| Custom | http://127.0.0.1:8080/v1/chat/completions | configure | CUSTOM_AI_API_KEY |

Use a provider's API credentials, not a ChatGPT password. API billing is separate from ChatGPT billing. Set the key environment variable before launching the editor or use the masked session key field (bearer or auto as applicable). Session keys are not stored in plugin settings or exported; they do exist in process memory. HTTPS verification is enabled, redirects disabled, and unencrypted HTTP is accepted only for loopback endpoints. Provider presets use separate key environment variables. Only trust endpoints you configure. The old Alpha 11 generic endpoint/model settings remain on disk but are not automatically imported; use the Custom or appropriate provider fields instead.

Default temperature 0.7, max tokens 256, timeout 60 seconds. Temperature -1 omits it; max tokens 0 omits the limit. OpenAI uses max_completion_tokens; other presets use max_tokens. Custom can choose the token field. Some models reject temperature or certain parameters; use the omitted values and a compatible model. List models derives /models from the chat-completions URL; servers lacking that operation can still use a manually specified model. Text-only, non-streaming Chat Completions; no Responses API, OAuth, account/chat synchronization or tool calling. Model names are not guaranteed to be available on every account. Conversation state is bounded in memory and cleared when switching provider or workspace; no chat persistence. Existing model changes reset transmitted history. 

Validation: local HTTP fixture checks llama.cpp-compatible request with no model, authenticated custom request with max_completion_tokens, model discovery/selection, provider isolation and no session secret in files. Native wxWidgets, Windows and live external provider credentials not exercised.
