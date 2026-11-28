# DoDevEditor 6.0 alpha.4 — editor workflow

## Plugin management

Open Settings > Plugins (or Plugins > Manage installed plugins). The checked
state is the actual loaded state. Checking a discovered V2 manifest loads its
library, menus, settings, views and callbacks immediately. Unchecking unloads
it and removes its contributions. The existing ownership-aware Host API is
used; there is no plugin-specific linkage. Only load trusted native code.

The additional plugin directory field accepts a directory containing plugin.json
or immediate child directories containing plugin.json and the platform library.
Browse chooses a directory; Rescan / Apply path validates and saves the text
field. The additional directory is searched before standard user/build/install
roots. Duplicate IDs use the first candidate; loaded plugins remain visible
with their actual manifest even when the directory changes. No plugin is loaded
merely because it was discovered. Missing or failed startup entries are unchecked
and reported; check the corrected plugin to retry.

Plugin toggles and directory changes are immediate and persist even if Cancel is
pressed in Settings. Other settings are applied on OK. Changes to plugin-owned
settings in an unloaded plugin's page are discarded; draft edits in other
plugin pages are preserved when the pages are rebuilt.

`~/.dodev/settings.json` includes `pluginDirectory` and `enabledPlugins`, a map
from plugin ID to the explicitly enabled canonical manifest path. Enabled
plugins are restored on startup. The SDK V2 ABI is unchanged.

## Tabs and navigation

Workspace, Editor and Output are AUI notebooks with tab close buttons and tab
reordering. Files and Search are pinned (their close request is vetoed). Closing
an edited source prompts Save/Discard/Cancel; closing a plugin view invokes
Host::close and its view.closed event; closing a terminal stops its session.
Right-click tabs: Close, Close Others, Close All; source tabs also provide Save
and Copy Path. Close Others/All works within the chosen notebook; a cancellation
stops the remaining closes, so earlier accepted closes may already have occurred.
Workspace and Output retain the detachable panes from Alpha 2. Source context
menu provides Undo, Redo, Cut, Copy, Paste, Select All, Find, Go to Line and
plugin Editor.Context contributions. File explorer context menu offers Open,
Copy Path and Refresh Files.

| Shortcut | Action |
| --- | --- |
| Ctrl+P | Quick Open (case-insensitive substring, workspace files) |
| Ctrl+Shift+P | Command Palette (core menu actions and plugin commands) |
| Ctrl+Shift+F | Focus Workspace Search |
| Ctrl+F | Find in active source document |
| Ctrl+G | Go to line |
| Ctrl+Tab / Ctrl+Shift+Tab | Next / previous editor tab |
| Ctrl+W | Close current editor tab |

## Workspace Search

The Search tab is next to Files. Enter the query, optional include/exclude glob
patterns separated by commas, and Case / Word / Regex flags. Click Search or
press Enter. Double-click a result to open the corresponding file and navigate
to the line and byte column. The scan reads on-disk files, not unsaved buffers.
Matching is line-oriented, ASCII case folding and word classification; regex
uses ECMAScript std::regex. `*` matches any sequence (including path separators),
`?` matches one byte. Matching checks basename and relative path. The result
list reports truncation/skipped entries. The explorer and search share
workspace-root isolation and skip symbolic links; search also skips .git,
.dodev, node_modules and .cache directories. Limits: 20,000 files/directories,
2 MiB per file, 64 MiB total scanned, 16 KiB lines, 1,000 results, 1,024-byte
query. Files with NUL bytes are skipped. Quick Open lists up to 500 matches at a
time. Search is explicit and synchronous; complex regex patterns can be slow.
Live searching, replace in files, full VS Code glob/ignore semantics, Unicode
case folding, editable shortcut bindings and native GUI verification remain
pending. Search results are cleared on opening or closing a workspace.

## Build

Use `./build.sh --jobs 8` or `./build.sh --headless --jobs 8` for tests without
wxWidgets. On Windows use `build.ps1`. All twelve existing V2 plugin targets
remain included. See ALPHA3_PLUGINS.md for the previous plugin functionality
and migration limitations, which are unchanged in this release.
