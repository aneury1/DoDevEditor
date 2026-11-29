# DoDevEditor 6.0 Alpha 9 — Terminal and Workspace

## Workspace tabs
**Historical behavior:** Alpha 10 supersedes the closure behavior below; all Workspace tabs are permanent.

Files and Search can be closed (the host retains their controls but removes them from the notebook). View > Files and View > Search / Ctrl+Shift+F restore them. Search jobs are cancelled on closing Search. Plugin Workspace tabs close through the host's normal view lifecycle; View > Open Plugin Workspace Tab lists factories registered by loaded plugins. Closing a tab is not unloading a plugin. As in earlier releases, switching workspace rebuilds plugin Workspace views.

## Terminal
Terminal > New Terminal starts the saved default profile. Terminal > New Terminal with Profile chooses a different shell for a new independent tab; Terminal > Select Default Profile or Settings > Terminal changes the default for future sessions. Normal shells load their usual startup files. Fast Bash skips profile and rc scripts; Zsh (no user rc) uses `-f`; PowerShell no-profile variants use `-NoProfile`. Listed executables must be installed. Existing System default shell field is retained; on Windows the default is Windows PowerShell, with `cmd` and `pwsh` aliases. Custom executable paths are supported. Each profile is executed using a separate argv array, with no command-line string parsing. Restart preserves the selected profile and working directory. Terminal shell launch is queued before showing/layout/theming the notebook. Repeated identical terminal theme applications no longer reconstruct fonts. The startup indicator persists until the first bytes arrive. The first output is not necessarily a ready prompt. Slow completed UI creation and first-output intervals (>=150 ms) appear in `~/.dodev/performance.log` as `terminal.create` and `terminal.first-output` respectively. Shell initialization, system load and synchronous plugin callbacks can still delay the prompt.

Add custom profiles by merging these keys into `~/.dodev/settings.json` while the editor is closed:

```json
{
  "defaultTerminalProfile": "Development Bash",
  "terminalProfiles": [
    {"name": "Development Bash", "argv": ["/bin/bash", "--noprofile", "--norc", "-i"]}
  ]
}
```

The default is also editable in the UI. Custom profile editing is JSON-only. Up to 32 custom profiles are accepted; duplicate names and invalid argv are ignored. A missing default falls back to System default when launching.

Every terminal has Copy and Export Output buttons. Terminal > Export Output also exports the active terminal. A save dialog selects the destination and confirms overwriting. The export is UTF-8 text from the retained scrollback and current screen, without ANSI escape sequences; it is not a raw session recording. An alternate screen exports its currently retained screen rather than hidden history. Previously cleared or evicted output cannot be recovered. Export is a synchronous snapshot/write and may take time for unusually large histories. Output may contain sensitive information; export it only where appropriate.

## Detached execution
On Unix the normal `DoDevEditorV2` executable is now a lightweight launcher and `DoDevEditorV2-gui` is the actual GUI binary. Keep them beside each other when distributing. The launcher creates a new session before executing the GUI and returns after the exec handshake, without occupying the calling terminal. Working directory and arguments are forwarded unchanged; this does not add VS Code-style single-instance CLI file dispatch. GUI stdout/stderr are redirected to `/dev/null` in detached mode. Use `DoDevEditorV2 --wait` (or launch `DoDevEditorV2-gui` directly) for foreground diagnostics. Windows retains the existing GUI-subsystem executable; no new Windows console launcher is introduced.

## Build and verification
`./build.sh --jobs 8 --build-dir build-alpha9` builds the GUI, launcher and all 12 plugins where wxWidgets is available. `./build.sh --headless --jobs 8` builds the host, modules and headless tests. The Linux headless suite passed 22/22, including explicit argv, profile persistence, retained scrollback export, plugin view close/reopen, real PTY I/O and a detached launcher fixture. The launcher test uses a stand-in process, not the actual GUI. Native wxWidgets headers/libraries are unavailable in the test environment; GUI compilation, tab rendering, timing and Windows ConPTY execution are unverified. No SDK ABI changes.
