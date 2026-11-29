# Alpha 8 — Syntax highlighting and Journal filters

## Syntax settings

Open Settings → Syntax Highlighting. Enable the main checkbox. Choose a theme scope, a language (or All languages), and a token category. Enable foreground/background overrides to use the color picker or enter a hexadecimal color. Font family, point size, weight, italic, underline and strike are independently configurable. Inherit leaves the value to the preceding scope. Preview rule applies the draft to the sample, Reset rule removes only that override, Reset all syntax removes the draft's overrides. The Settings dialog saves the draft to the user's settings.json. Exact keyword rules are available for the selected language's built-in keyword list.

Profiles: plain text; C, C++, C#, Java, Kotlin, JavaScript, TypeScript, Go, Python, Lua, Rust, Ruby, Perl, PHP, PowerShell, Shell/Bash, Batch, SQL, CMake, Make, JSON/JSONC, XML, HTML, CSS, YAML, INI/Properties, Markdown and Diff/Patch. C/C++ headers use the C++ profile by default. Filename detection includes CMakeLists.txt, Makefile, Gemfile and shell startup files.

35 categories: default, keyword, directive, preprocessor, macro, comment, documentation, string, character, escape, regex, number, literal, operator, punctuation, identifier, type, function, functionCall, variable, constant, property, namespace, annotation, tag, attribute, entity, error, heading, link, target, label, added, deleted, changed. A category may be unused in a particular grammar. Native lexer styles are mapped to these roles; the additional classifier uses lexical heuristics, not semantic analysis. It cannot resolve overloads, imports, declarations in other files, or distinguish all ambiguous identifiers. Native lexer support differs by language (for example JS template expressions and embedded languages are not full parsers). Rules apply to a category, not an arbitrary regex. Exact overrides are limited to 61 style slots per active language/scope combination, in sorted order. For documents over 512 KiB, use native lexer highlighting without the extra token refinement, exact keyword overrides or strike indicator. Smaller documents use a debounced lexical pass and bulk styling. Explicit text foregrounds are contrast-corrected against their backgrounds. The legacy keyword/string/comment color settings are migrated to general token overrides on first load.

Precedence: default palette → general/all languages → general/language → theme/all languages → theme/language → general exact keyword → theme exact keyword. Overrides are JSON under `syntaxRules` in `~/.dodev/settings.json` (user home on Windows). No plugin-specific code is required.

## Journal Logs

Open Tools → Journal Logs (or its Workspace tab). Select Key / Agent or Password authentication, set host, user, port, optional service unit, and enter the masked password when needed. The password is cleared from the control on Connect and is excluded from saved profile JSON. Password authentication on POSIX requires `sshpass` and OpenSSH (Arch/CachyOS: `sudo pacman -S --needed openssh sshpass`). The existing backend uses an anonymous pipe, not an argument or environment password. Strict SSH host key verification is retained; establish trust with SSH first after verifying the server fingerprint. A password is not a sudo password; sudo is still noninteractive. SSH backend is POSIX-only in this release. No claim of complete memory erasure is made.

## Journal Filters

Open Tools → Journal Filters, or select its Workspace tab. Select a row then Add, Edit, Duplicate, Delete, Enable/disable, Move up/down. Add/Edit opens a dedicated form with name, rule type (positive/negative/marker), enabled, payload, regex, case sensitivity, application ID, service, host, process, PID, timestamp interval, priority bounds, and foreground/background color pickers. Save applies and persists a valid rule. Use the global checkbox and Apply enabled state to suspend the filter set. Reload JSON imports external edits; invalid rules are rejected. The rule editor detects stale edits by revision. Max 128 rules. Journal marker colors are corrected for readability by the host. A malformed filter file is not replaced when reloading fails. Fix the file and reload.

Active positive rules are ORed; negative rules veto; marker rules apply to the first match. Conditions within one rule are ANDed. The filter set is shared by captures in the current workspace, not per-capture. Applying rules refreshes existing views; continuous journal updates still require the Refresh button. JSON is stored at the plugin's resolved workspace path, e.g. `<workspace>/.dodev/plugins/com.dodev.remotejournal/filters.json`, or the home-based workspace directory selected by the user. If no workspace is active the global plugin store is used. DLT-inspired UI, not an importer/exporter for DLT Viewer .dlf files.

## SDK

Added `DODEV2_CHOICE` (host validates selected option) and optional `colors-v1` trailer for table rows. No changes to the ABI function table. Rebuild all modules; the new Journal UI requires the Alpha 8 host. The host owns the widgets, including color pickers and scrollable forms.

## Build and verification

Run `./build.sh --jobs 8 --build-dir build-alpha8` or `./build.ps1 -Jobs 8 -BuildDir build-alpha8`. Windows dependency fallback from Alpha 7 remains unchanged. Headless regression suite covers syntax detection, lexical classification, style inheritance, migration/persistence, filter CRUD, marker colors and a simulated SSH password pipe. Native wxWidgets regression `v2_native_syntax` requires a GUI build, `-DDODEV_RUN_GUI_TESTS=ON`, and a display. Native wxWidgets rendering, Windows compilation and live SSH were not verified in the implementation environment. Real remote credentials were not used.
