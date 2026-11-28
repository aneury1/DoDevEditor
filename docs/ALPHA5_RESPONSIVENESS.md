# DoDevEditor 6.0 alpha.5 — Theme and responsiveness

Based on Alpha 4. All 12 independent modules remain available. No plugin-specific implementation was added to the editor core.

## Why Alpha 4 could appear frozen

- AUI notebooks used the system's tab painting, regardless of the window's palette. The new custom tab art draws the background, captions, active tabs and close buttons from semantic colors. Dock art also colors sashes, captions, borders and grippers. Settings uses the same tab renderer. Newly built SDK views are themed recursively; top-level show events cover dialogs and floating windows. Static HTML uses the current theme's default body colors. If wx-config identifies GTK3 and pkg-config finds its development package, the application installs a GTK CSS provider for native controls. OS-owned window decorations, native controls that ignore custom colors, and explicit colors inside document content can still differ.
- PTY/ConPTY startup, stop, restart, writes and resizing used the GUI thread. `AsyncTerminal` now owns a worker and bounded input/output queues. The terminal tab displays a startup message before transport creation finishes. Input is queued during startup. Closing a tab requests shutdown and retains its transport until the worker finishes. GUI polling consumes bounded chunks. Scrollback retains its original line widths and does not reallocate every historical row on resize. The shell's own startup profile can still take time.
- All plugin widgets were rebuilt after each command. A view snapshot comparison now keeps unchanged panels, including edited form inputs. Changed views still rebuild; very large tables and image decoding can remain expensive. Git selection events ignore already-selected rows to prevent refresh feedback loops.
- Search and Quick Open previously indexed and scanned the filesystem synchronously. They now use background value-snapshot tasks with cooperative cancellation. Only one search and one index task can be active per frame. Results from a closed or changed workspace are discarded. `std::regex` can still spend time within a single pathological match; cancellation occurs between lines, files and directories rather than forcibly interrupting regex execution.
- HTTP Client, AI Assistant, Git History, Docker Manager and Source Symbols use generic V2 background jobs. HTTP response tabs appear while requests run. Git and Docker query loops observe cancellation; source parsing can finish its current bounded parse before stopping. Other legacy callbacks (including clang-format before saving, external preview rendering, GDB, serial and journal shutdown/export) still execute synchronously. This is not a guarantee of zero UI stalls.

## SDK jobs: additive ABI V2 extension

`Dodev2Host` appends `submit_job`, `cancel_jobs` and `jobs_pending` to its original prefix. Earlier compiled V2 plugins can still load into this host. The new C++ wrapper checks the host table size before using jobs. The migrated plugins retain synchronous fallbacks on an older V2 host, but use the new host for responsive behavior.

`Context::job(view, work, completion)` takes a live, owned view ID. `work(JobToken)` must capture immutable/value snapshots and return a result; it **must not** call the host, access UI, or mutate shared plugin instance state. Completion receives `std::optional<Result>`, a cancellation flag, and an error string on the host thread. The host limits jobs to 32, supersedes earlier jobs for the same view, and discards results after view closure or workspace changes. A job's shared library stays loaded until its worker joins and its callback payload is destroyed. An unload attempt while a job is pending requests cancellation and refuses the unload; retry after completion. Shutdown requests cancellation and joins remaining workers, so an uncooperative native job may delay final exit. This is cooperative, not forced thread termination.

```cpp
ctx_->job(view,
    [snapshot](dodev::sdk::JobToken token) {
        return process(snapshot, [&]{ return token.cancelled(); });
    },
    [this, view](std::optional<std::string> result, bool cancelled,
                 const std::string& error) {
        ctx_->setValue(view, "result",
            cancelled ? "Cancelled" : result ? *result : error);
    });
```

The main thread invokes `Host::pollJobs()` from its timer; headless consumers must call it themselves. It returns true if a completion changed the model. Never call SDK host functions from worker callbacks.

## Performance diagnostics

Slow completed operations (150 ms or more) are recorded in `~/.dodev/performance.log`. The file rolls at 512 KiB. Records contain durations and operation identifiers, not file contents, URLs, credentials or command arguments. Inspect `plugin.command`, `plugin.factory`, `plugin.event`, `plugin.unload`, `ui.refresh` and `workspace.switch` entries. A callback that never returns will not yet appear in this completion-based log. No remote telemetry.

```sh
tail -f ~/.dodev/performance.log
```

## Build and verification

Run `./build.sh --jobs 8 --build-dir build-alpha5` for desktop; `./build.sh --headless --jobs 8 --build-dir build-alpha5-headless` for backend tests. Windows: `./build.ps1 -Jobs 8 -BuildDir build-alpha5`. GTK CSS is optional; install the GTK3 development package alongside wxWidgets when using GTK3. Rebuild the editor and all plugins together to get the job API.

Manual desktop checks: switch between dark and light palettes with Workspace/Output docked and floating; open a new plugin view after switching; open Settings; check tab/caption/control contrast; open Terminal with a slow shell profile, type during startup, close while starting; run an HTTP request, continue editing, cancel or close the response; open a large workspace and search while editing. Verify performance.log for any long synchronous operation.

Native wxWidgets headers were not available in the delivery environment, and package download failed due DNS resolution. Native rendering, Windows ConPTY execution, real Docker/AI endpoints, and remaining synchronous device/plugin flows are not verified here. See VALIDATION.txt for headless tests.
