# Alpha 17: independent IntelliSense plugin

The 13th V2 plugin lives in `DoDevPlugins/IntelliSense` and can build independently against the installed SDK. See [plugin documentation](../DoDevPlugins/IntelliSense/README.md).

The editor owns native popup display and the plugin owns keywords, indexing, matching, and storage. `Dodev2Host::publish_completions` is appended to the ABI V2 table. Older plugins retain their original field offsets; `Context::linkOutput` now checks its original field boundary rather than the expanded struct size.

A provider subscribes to `editor.completion_requested` and calls `Context::publishCompletions` within the callback. The host offers request-scoped metadata `completion.prefix`, `completion.qualifier`, `completion.language`, `completion.trigger` (`manual`/`automatic`), and `completion.document_text` (bounded snapshot). Responses are copied, prefix-validated, deduplicated and sorted; no delayed or stale responses are accepted. Multiple providers may respond. Only ASCII identifiers are supported by this first API revision. All host calls remain UI-thread-only. The existing background job API is now available from `ui.tick` for workspace-bound jobs; workers never call SDK UI functions.

The host does not link SQLite or the IntelliSense engine. Unloading the plugin removes its event subscriptions, workspace, output and jobs. All pre-existing V2 plugins remain bundled. Alpha 16 and earlier hosts cannot display completions from this plugin; rebuild the host once with the new ABI. Future changes confined to the plugin do not require rebuilding the editor.
