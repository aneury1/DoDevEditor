> Alpha 5 adds an optional, size-checked background job extension. See [Alpha 5 job contract](ALPHA5_RESPONSIVENESS.md#sdk-jobs-additive-abi-v2-extension); earlier statements about the absence of jobs describe older releases.

# SDK V2 alpha contract

## ABI and lifetime

The exported `dodev_plugin_v2()` returns a static `Dodev2Plugin` table. The host verifies version and size, creates a per-instance `Dodev2Host`, calls create (allocation only), then load. The C++ adapter invokes optional registration callbacks after onLoad. Each command, factory, subscription and view carries the originating plugin ID. Contributions are copied, not borrowed. Callback data belongs to the plugin and must outlive its registration. `const char*` returned by metadata, value, setting and storage callbacks is borrowed until the next API call; the wrapper returns a string copy. All ABI functions use UTF-8 null-terminated strings. Embedded NUL and arbitrary binary buffers are outside this first contract.

All access and callbacks are confined to the host's UI thread. The host disallows unload during callback dispatch. Unload removes all owned model registrations before onUnload/destroy and dlclose/FreeLibrary. Native GUI handlers store host-owned identifiers, not plugin function pointers. No plugin may create asynchronous work under this alpha contract; future job ownership and UI dispatch must be defined before enabling that. The host is not a security sandbox. Plugins must be trusted, and callbacks must not throw across the C ABI. The C++ SDK catches callback exceptions and reports failure. A failed view factory removes its incomplete view; failed initialization removes all owned registrations. Persistent data written during failed callbacks is not rolled back.

## Contributions

`Context::command`, `menu`, `shortcut`, `setting`, `factory`, `subscribe` register contributions. Commands and factories use globally unique IDs; settings are namespaced by plugin ID. Menu and button registrations may reference only owned commands. A view factory specifies the container; Workspace factories auto-open at load and workspace switch, Editor/Output open on request. `OpenMode::Reuse` returns the existing handle, `NewInstance` allocates a new one. `value` and `setValue` operate on a control within an owned view. `appendLine` is a convenience operation, not a streaming or bounded-buffer implementation.

## Metadata and storage

`metadata()` supports `application.name`, `application.version`, `application.sdkVersion`, `plugin.id`, `workspace.path`, `workspace.storage`, `document.path`, `theme.name` and `theme.<semantic-role>`. Core exposes the same snapshot method. Workspace events contain a UTF-8 path string, not a JSON object in this alpha. `storagePath(Global|Workspace,name,"json"|"sqlite")` returns a namespaced path, creates parent directories and rejects traversal-like keys. The plugin may open its own SQLite database; the path resolver does not create one. Global settings are written as JSON under `~/.dodev/plugins/<id>/settings.json`. A selected project can store under `<project>/.dodev` or `~/.dodev/workspaces/<encoded-path>/data`. The private directory key is a reversible hex encoding split into 80-character components to prevent collisions; it is not encryption. Storage choice is made at folder opening and is not yet persisted. The resolver is not a filesystem sandbox or cross-process locking system.

## GUI and theme

The renderer builds native widgets from the generic model. Current primitive controls are labels, editable text fields, buttons, read-only text viewers, checkboxes and color controls. Theme roles are shared by host and plugins via metadata; the palette maps 28 built-in names to semantic backgrounds and contrasting foregrounds. Theme change emits `theme.changed`. Custom rendering and complete OS widget theming are not implemented. Settings generated from string/bool/color schemas are supported; a settings-location factory can be registered in the model but is not rendered by the alpha GUI.

## Migration plan

1. This alpha: boundary, loader, model, basic native host and example.
2. Add document editing, stable handles, cancellation and ownership-aware jobs, streaming output, table/tree/splitter/layout API, context-sensitive shortcuts and settings scopes.
3. Migrate small modules (Clang Format, QR, Git, File Preview, HTTP); then Serial, Journal, AI, Docker, Source Symbols and GDB. Require standalone compilation and parity tests for each module.
4. Bring menu/terminal/editor behavior to parity, complete the theme editor, add configuration migration and native Windows/Linux/macOS testing.
5. Retire the V1 host only after equivalent functionality is verified; do not link plugin implementation targets into V2.
