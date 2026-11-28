# Alpha 3 — Independent plugin suite

All 12 modules compile as native V2 shared libraries. They depend on the public
SDK and their own dependencies only; the host contains no plugin-specific calls.
This is a functional first migration, not full feature parity with 5.3.4.

## Build

Linux: install a C++ compiler, CMake, wxWidgets (GUI), libcurl and SQLite3 development packages. Optional zlib, OpenSSL and Expat enable compression, encrypted QR bundles and XML parsing. On Arch/CachyOS: `sudo pacman -S --needed base-devel cmake wxwidgets-gtk3 curl sqlite openssl zlib expat pkgconf`.
Windows: install the compiler and dependencies through a compatible toolchain (e.g. vcpkg with `curl`, `sqlite3`, `openssl`, `zlib`, `expat`); pass its CMake toolchain using `-CMakeArgs` or `--` in the build scripts. Automatic wxWidgets fetching is unchanged. The native Windows build has not been tested.

`./build.sh --jobs 8` builds all modules and GUI. `./build.sh --headless --jobs 8` builds the modules and host tests without wxWidgets. `--core-only` excludes all plugins in a fresh build directory. `./build.sh --install "$HOME/.local"` installs the SDK and modules.

Open Plugins > Manage installed plugins and select a plugin to load. Only load trusted code. The built libraries/manifests are staged under `build-release/plugins-v2/`. If installed under `~/.local`, the executable's sibling prefix is scanned; install plugins alone under `~/.dodev` for per-user discovery.

## Current functions and gaps

- Hello World and Git History: unchanged from alpha 2; Git Workspace table and selected commit details in Output.
- Serial Monitor: Workspace port/baud settings, one saved profile per workspace, multiple captures in editor tabs, manual refresh, TX, TXT export. Polkit helper builds on Linux; explicit admin settings and helper path required. Multi-profile management and automatic refresh pending.
- Remote Journal: SSH key/agent connection, one saved profile per workspace, multiple captures in editor tabs, structured log table, arbitrary positive/negative/marker rules edited as JSON in Workspace, TXT/SQLite export of all buffered records. Refresh manual, rule set shared across captures, marker names displayed rather than custom colors. Password authentication UI and independent per-capture persisted filter sets pending. The reused SSH backend is POSIX only.
- HTTP Client: method, URL, multiline headers/body, HTTP(S), request/response editor tab per send, history table in Workspace with manual refresh. Metadata history by default; full history opt-in, unencrypted. Requests synchronous and bounded; no cancellation dialog yet.
- Docker: list containers/images, inspect and logs in Output using the real Docker CLI. Start/stop/build/compose/network/volume management and rich tables pending.
- AI Assistant: configurable OpenAI-compatible endpoint, model, authentication, environment-variable key, list models, chat in editor. Conversation memory is session-only and requests synchronous. Provider profiles and streaming pending.
- Source Symbols: scan the active unsaved buffer with Clang-first lexical fallback, configurable kinds, table in Workspace. Workspace indexing, cache, source navigation and call hierarchy pending.
- GDB: launch a program under GDB, send commands and refresh Output console, stop session. Launch.json integration, F5, source breakpoints and debugger markers pending.
- QR: text or file/folder binary pack, optional encryption and PNG export, actual image view in editor. Single-symbol size limit; multi-symbol encoding pending.
- File Preview: HTML/Markdown/CSV/TSV, JSON/XML indented structure, SQLite read-only preview, binary hex, image and opt-in external PDF/SVG/diagram rendering. Audio, file explorer open-as handlers, tree widgets and interactive SQL query UI pending. External renderers require installed executables and trusted files.
- Clang Format: manual Edit and Editor.Context command, opt-in before-save formatting, project .clang-format and in-memory replacement. Synchronous formatter execution; executable must be installed. Formatter failure leaves text untouched.

## Public SDK additions

`DODEV2_TEXT_AREA`, `DODEV2_PASSWORD`, `DODEV2_HTML`, `DODEV2_IMAGE` are generic controls. Image bytes are hex-encoded to avoid NUL bytes over the string ABI, limit 8 MiB. HTML view blocks resource loading and navigation. `metadata("document.text")` returns the current source snapshot and `replaceDocument()` updates it through the host; GUI commits the result as one undoable edit. `view.closed` event allows session cleanup; callbacks stay on the UI thread. Capture workers do not invoke host callbacks. The host function table is append-only; recompile V2 plugins against the new SDK. The new SDK wrapper requires an alpha-3 host. V1 binaries are incompatible.

## Independent suite build

```
cmake -S DoDevSDK -B sdk-build
cmake --install sdk-build --prefix "$HOME/.local"
cmake -S DoDevPlugins -B plugins-build -DCMAKE_PREFIX_PATH="$HOME/.local"
cmake --build plugins-build --parallel 8
cmake --install plugins-build --prefix "$HOME/.dodev"
```
Each plugin directory is also a standalone CMake project. No editor source is needed for either build. External tools like git, gdb, docker, clang-format, clang and ssh must be installed separately as appropriate.
