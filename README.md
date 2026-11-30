# Alpha 15 — Native build hotfix

See [Alpha 15 native build guide](docs/ALPHA15_NATIVE_BUILD.md) for the GTK compilation fix and MSVC/MinGW build instructions. The package includes a Linux/Windows native CI workflow.

# Alpha 8 — Syntax highlighting and Journal filters

See [Alpha 8 documentation](docs/ALPHA8_SYNTAX_JOURNAL.md) for per-language and per-theme syntax styles, the graphical Journal filter editor, SSH password authentication, and validation limits. Rebuild the editor and plugins together.

# Alpha 7 update — Windows installed-first dependency builds

See [Windows build and dependency guide](docs/ALPHA7_WINDOWS_DEPENDENCIES.md) for automatic fallback to pinned GitHub source archives, MSVC and MinGW presets, build scripts and validation scope. All 12 V2 plugins remain included.

# Alpha 6 update — Complete AUI panel theme propagation

See [Alpha 6 theme notes](docs/ALPHA6_THEME_PROPAGATION.md). Internal notebook docking managers, floating frames, empty surfaces, native GTK containers and late-created UI are now included in the theme lifecycle. No SDK ABI changes. All 12 plugins remain bundled.

# Alpha 5 update — Theme and responsiveness

See [Alpha 5 release and SDK notes](docs/ALPHA5_RESPONSIVENESS.md). This update replaces system-gray tab art, moves terminal transport and workspace search off the GUI thread, retains unchanged plugin views, and adds cooperative background jobs for HTTP, AI, Git, Docker and source parsing. All 12 plugins remain included. Earlier release descriptions below are historical.

# DoDevEditor 6.0.0-alpha.4 — Editor Workflow

See [Alpha 4 editor workflow](docs/ALPHA4_EDITOR_WORKFLOW.md) for plugin checkboxes, custom directories, tab context menus, shortcuts and Workspace Search.

See [Alpha 3 plugin migration](docs/ALPHA3_PLUGINS.md) for current build instructions, supported operations and limitations. All twelve modules are included; not all legacy features are restored. The notes below describe the previous milestones.

## Historical: DoDevEditor 6.0.0-alpha.2 — Workspace, Terminal and Settings

This is the V2 architecture alpha, not yet a replacement for the complete 5.3.4 application. SDK V1 plugins must be migrated and cannot be loaded by this host. Hello World and Git History are included as native V2 modules; no other existing plugin is migrated in this release.

## Build and launch

```sh
chmod +x build.sh
./build.sh --jobs 8
./build-release/DoDevEditor/DoDevEditorV2
```

Use `./build.sh --headless` for tests without a graphical build. On Windows use `./build.ps1 -Jobs 8`; automatic wxWidgets source fetching remains available. The GUI requires wxWidgets 3.2+ (base, core, aui, stc, adv, html). Log files are under the chosen build directory's `logs/` directory.

The default aggregate build stages both modules in `build-release/plugins-v2/` (or the selected build directory). Open **Plugins > Manage installed plugins** to select a module and load it. Only load trusted native code. Discovery lists V2 manifests with an existing library file; it does not automatically execute discovered libraries. User plugins can be installed under `~/.dodev/plugins-v2/`. Use `--core-only` in a fresh build directory to exclude bundled plugin targets.

## Changes in alpha.2

- Files: the tree starts empty (No folder open), lists only the selected directory, expands subdirectories on demand and excludes symbolic links. View > Refresh Files refreshes the tree. Open File still allows explicit selection of files elsewhere. Folder switching confirms unsaved documents, closes existing editor views/terminals and rebuilds the project tree.
- View: wxAUI-managed Workspace and Output notebooks can float, dock, hide and be restored via Reset Layout. Existing notebook contents are retained when panes are hidden or detached. Dock layout is not persisted across restarts.
- Terminal: New, Focus, Interrupt, Clear, Restart and Kill; PTY on Linux/macOS, ConPTY on Windows. Terminal settings configure new sessions; existing sessions retain their shell until recreated. Windows shell choices: default PowerShell, `cmd`, or `pwsh`.
- Settings: General, Themes, Editor, Syntax Highlighting, Terminal, Keyboard Shortcuts (registered plugin shortcuts, read-only), Plugins (discovered modules), and pages for loaded plugin settings. Core settings persist at `~/.dodev/settings.json`. The theme page selects built-in themes; custom theme editing and complete semantic syntax highlighting are pending.
- Git History: independent V2 plugin with a commit table in Workspace and details in a reused Output tab. Git executable required. Queries are synchronous (bounded by process timeout) in this alpha. Generic selectable tables are added to the SDK.

## Build a plugin independently

```sh
cmake -S DoDevSDK -B sdk-build
cmake --install sdk-build --prefix "$HOME/.local"
cmake -S DoDevPlugins/GitHistory -B git-build -DCMAKE_PREFIX_PATH="$HOME/.local"
cmake --build git-build --parallel
cmake --install git-build --prefix "$HOME/.dodev"
```

The V2 host still lacks advanced plugin migration, asynchronous jobs, full editor menu/shortcut parity, custom theme creation, and a complete document API. The native GUI and Windows have not been compiled or run in the delivery environment. See `VALIDATION.txt` for tested behavior.

## Previous alpha.1 details (historical)

# DoDevEditor 6.0.0-alpha.1 — V2 foundation

This is the first implementation of the proposed architecture, **not a drop-in replacement for 5.3.4**. Three independently buildable projects are provided. The existing editor and its plugins remain untouched in the transition archive. Do not copy V1 plugin DLLs into a V2 plugin folder; their ABI is incompatible.

## Build and test without wxWidgets

```sh
cmake -S . -B build -DDODEV_BUILD_GUI=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build/DoDevEditor/dodev-v2-inspect /tmp/dodev-v2-demo build/DoDevPlugins/HelloWorld/plugin/plugin.json
```

## Native frontend (requires wxWidgets 3.2+)

```sh
cmake -S . -B build-gui -DDODEV_BUILD_GUI=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-gui --parallel
```

Launch `build-gui/DoDevEditor/DoDevEditorV2` (Windows: `DoDevEditorV2.exe`, possibly under `Release` for multi-config generators). Use Plugins > Load V2 plugin and select `build-gui/DoDevPlugins/HelloWorld/plugin/plugin.json`. Only load trusted native code. In Workspace edit the message, click Show message, inspect the new Editor tab and the reused Output tab. Settings > Plugin Settings changes the default message and logging. Plugins > Unload V2 plugin removes all contributions. The native frontend has not been compiled or run in the delivery environment. Windows reuses the 5.3.4 wxWidgets download fallback; it was not tested here.

## Independent installation

```sh
cmake -S DoDevSDK -B sdk-build
cmake --install sdk-build --prefix "$HOME/.local"
cmake -S DoDevPlugins/HelloWorld -B hello-build -DCMAKE_PREFIX_PATH="$HOME/.local"
cmake --build hello-build --parallel
cmake --install hello-build --prefix "$HOME/.dodev"
cmake -S DoDevEditor -B host-build -DCMAKE_PREFIX_PATH="$HOME/.local" -DDODEV_BUILD_GUI=ON
cmake --build host-build --parallel
```

The editor can compile without the `DoDevPlugins` directory (build `DoDevEditor` directly against an installed SDK, or configure the aggregate with `-DDODEV_BUILD_EXAMPLE=OFF`). The example uses only `DoDev::SDK`. Use the manifest selector to load `$HOME/.dodev/plugins-v2/helloworld/plugin.json` after installation; automatic discovery is not implemented yet.

## Implemented

- Stable-shaped V2 C function table with size/version checks; header-only C++17 adapter with optional callbacks. The alpha ABI may still change before stable 2.0.
- Native dynamic loader for Linux/macOS/Windows (Linux verified), owner-scoped commands, menus, shortcut registrations, typed settings (string/bool/color), Workspace/Editor/Output factories, event subscriptions, reusable/unique view IDs.
- In-memory generic control model (label, text field, read-only viewer, button, checkbox, color); explicit callback source-view handles; host copies input strings; exceptions in C++ adapter translated to return codes.
- Synchronous callbacks with reentrancy-depth limit and refusal to unload while dispatching. Rollback of failed plugin registration; clean unload/reload of registrations.
- Common metadata snapshots and storage path resolution for JSON and SQLite, global JSON settings persisted via replace; private or local workspace storage. No SQLite service or credential store yet. Trusted plugins remain native code with OS-level access.
- 28 palettes derived from all 25 previous palettes and 3 new palettes; semantic roles with alpha compositing and foreground contrast adjustment. Native renderer recursively applies roles to managed controls; native OS color overrides may remain.
- New wx frontend source: three notebooks, file tree, basic source editor/C++ syntax, file open/save/close, workspace switching with unsaved document confirmation, plugin menus and settings, palette selection. No old plugin-specific dependencies.

## Pending before production

All existing V1 plugins must be migrated. This includes Serial Monitor, Journal, Git, HTTP, GDB, AI, Docker, Source Symbols, QR, File Preview and Clang Format. No claim is made that their features are available in V2. Full menu parity, terminal widget, rich GUI controls (virtual tables, trees, image, HTML, splitter, etc.), asynchronous jobs/cancellation, custom settings factories rendering, complete document editing/marker API, native GUI test coverage, SQLite manager, theme editor/persistence, service registry, full syntax/keybinding parity, credential storage, plugin discovery and permissions are future milestones. Shortcut activation in native GUI currently follows contributed menu accelerators; standalone shortcuts need a registry-driven dispatcher. Workspace view factory pages are rebuilt on workspace switch; native widget refresh currently recreates plugin panels. No asynchronous plugin callbacks or worker threads are permitted by this alpha ABI. No API V1 binary compatibility layer is provided.

See `docs/API_V2.md` for the contract and next milestones.

## Build scripts (alpha.1 build fix)

Linux/macOS (Bash):

```sh
./build.sh --jobs 8
./build.sh --headless --jobs 4
./build.sh --debug --install "$HOME/.local"
./build.sh --headless --standard 23 --build-dir build-cxx23
./build.sh -- -DwxWidgets_CONFIG_EXECUTABLE=/usr/local/bin/wx-config
```

Windows (PowerShell):

```powershell
.\build.ps1 -Generator 'Visual Studio 17 2022' -Architecture x64 -Jobs 8
.\build.ps1 -Headless
.\build.ps1 -Generator Ninja -BuildDir build-mingw -CMakeArgs @('-DCMAKE_C_COMPILER=gcc','-DCMAKE_CXX_COMPILER=g++')
```

The scripts configure, build and test in order and stop on failure. Optional installation occurs only after success. Logs are written to `<build-dir>/logs/{configure,build,tests,install}.log` (the last only when installing). No automatic deletion of existing build directories. Use separate build directories for different compilers/generators. Windows retains the existing wxWidgets source fallback and progress output; `-ForceWxFetch` forces it and `-WxSourceArchive` selects a local release archive. Linux requires wxWidgets for GUI builds unless source fallback is explicitly enabled.

The default C++ standard is now explicitly C++17 (not just a minimum compile feature). UTF-8 filesystem path conversion is centralized in `DoDevEditor/include/dodev/v2/Utf8Path.h` and preserves `std::string` across C++17 and C++20/23. No change to the SDK ABI or plugin behavior.

## Alpha 7 — automatic Windows dependencies

See [Windows build and dependency guide](docs/ALPHA7_WINDOWS_DEPENDENCIES.md).
`build.ps1` and the `windows-msvc` / `windows-mingw` CMake presets now select
installed dependencies first and build missing pinned GitHub sources by default.
Use `-ForceFetchDependencies` to exercise a clean source build, or
`-DependencyArchiveDir` to supply original release archives locally.

## Alpha 9

See [Terminal and Workspace changes](docs/ALPHA9_TERMINAL_WORKSPACE.md) for profiles, output export, closable Workspace tabs and the detached launcher.

## Alpha 10 — Permanent Workspace tabs

Files, Search and all loaded plugin Workspace tabs cannot be closed by the user. This supersedes Alpha 9 tab closure. Editor and Output tabs remain closable; hiding/detaching the Workspace pane and plugin unloading still work. See [Alpha 10 notes](docs/ALPHA10_WORKSPACE_TABS.md).

## Alpha 11 — Recent history

File → Recent Files and File → Recent Folders provide separate persistent lists of the last 20 paths. Selecting a folder follows the normal workspace switch and unsaved-document prompts. Each submenu can clear its own history. See [Alpha 11 documentation](docs/ALPHA11_RECENT_HISTORY.md).

## Alpha 12 — Startup paths and AI providers

Pass `.` or a folder/file path to `DoDevEditorV2`. The AI Assistant supports llama.cpp, OpenAI, Ollama, Mistral, Google Gemini and a custom OpenAI-compatible provider. See [Alpha 12 documentation](docs/ALPHA12_STARTUP_AI.md).

## Alpha 13 — AI request diagnostics

See [Alpha 13 documentation](docs/ALPHA13_AI_REQUEST_OUTPUT.md) for the actual JSON payload and live transport progress in Output. Rebuild host and plugins together.

## Alpha 14 — Theme stability and Remote Journal

See [Alpha 14 documentation](docs/ALPHA14_REMOTE_JOURNAL_THEME.md) for stable tab artwork, unified Remote Journal workspace, live capture filters and one payload output tab per SSH connection. Rebuild the host and plugins together.

## Alpha 16 — Journal workspace upgrade and QR PNG export

The host rejects a legacy Remote Journal module that exposes the two separate Workspace factories. Existing settings store the absolute manifest path, so after rebuilding, disable old Remote Journal and QR Code plugins (if enabled) in **Plugins > Manage installed plugins**, then use **Plugins > Load V2 plugin...** to select the newly built `plugins-v2/remotejournal/plugin.json` and `plugins-v2/qrcode/plugin.json` inside the build directory (or installed prefix). Do not remove your workspace or global plugin storage. The new Remote Journal manifest version is 2.0.0-alpha.10 and QR Code is 2.0.0-alpha.4. The legacy journal filter command is an alias of the single workspace, not a second tab.

In the QR Code workspace, enter text or a supported file/folder payload and click Generate. In the generated QR Preview editor tab click **Save PNG As...**. Choose a destination and confirm replacement if necessary. Each preview saves its original encoded PNG bytes. Cancelling leaves the file system untouched. The optional direct export field remains available.

See [Alpha 16 upgrade instructions](docs/ALPHA16_JOURNAL_QR.md).

## Alpha 17 — Independent IntelliSense plugin

Adds the 13th V2 plugin, offline keyword/identifier completion, persistent SQLite indexing, native completion popup and a generic size-checked completion API. See [Alpha 17 documentation](docs/ALPHA17_INTELLISENSE.md). Semantic LSP is not included in this initial version.

## Alpha 18 — Packager and File Manager multi-selection

Packager is the 14th independent SDK V2 plugin. Open a workspace, enable Packager, select files with Ctrl-click or Shift-click, and use **Package selected items...** or **Package workspace folder...** from the File Manager context menu. The Packager Workspace tab captures the selection, offers a native Save As browse control and supports raw ZIP or multipart HTTP POST and a small binary-in-QR representation. Existing archives are never intentionally overwritten. See `DoDevPlugins/Packager/README.md` for limits and independent build instructions.

The Files tree supports Copy, Cut, Paste and Delete for multiple items, including folders. It uses an editor-local file clipboard, requires a new destination name (no overwrite), rejects symbolic links and prevents destructive operations on open editor documents or the workspace root. Cut uses filesystem rename and does not fall back to deletion on cross-volume errors. Delete is permanent and requires confirmation. Batch filesystem operations are not transactional; if a later item fails, earlier successful changes remain.
