# Alpha 16 — Remote Journal workspace and QR export

## Why a rebuilt editor may still show the old Journal tabs

The SDK plugin preferences persist the selected manifest's absolute path. Building a new editor does not replace libraries at other paths. Alpha 15 already has the combined `journal.workspace` factory in source, whereas Alpha 13 has `journal.workspace` and `journal.filters` as independent workspace factories. An old binary can therefore be restored by preferences. The Alpha 16 host checks the actual registered factories and expected controls for `com.dodev.remotejournal` before accepting it, rather than relying solely on a manifest version. A failed restore disables that entry and reports the old manifest path. It does not erase SSH profiles, filter JSON or other plugin data.

1. Close the running editor, particularly on Windows where DLLs may be locked.
2. Rebuild the editor and all plugins from the Alpha 16 source, preferably in a fresh build directory. Use `./build.sh --build-dir build-alpha16 --jobs 5` on Linux, or the `windows-msvc` / `windows-mingw` CMake presets on Windows.
3. Launch the newly compiled editor; verify the About version is Alpha 16.
4. Disable any old Remote Journal or QR Code modules that remain enabled in Plugins > Manage installed plugins.
5. Use Plugins > Load V2 plugin... to select `<new build>/plugins-v2/remotejournal/plugin.json` and `<new build>/plugins-v2/qrcode/plugin.json` explicitly. The saved absolute paths are updated by the normal enable operation. Do not select an old directory, and do not delete stored profiles or filters.
6. The Workspace notebook has one Remote Journal tab with SSH controls, saved filter table and filter actions. Filter editor tabs and journal capture tabs in the main editor remain separate by design. The output payload lifecycle and quick filters are unchanged.

## QR image export

Generate a QR Code, then click Save PNG As... on the selected QR Preview. The native wxFileDialog uses save mode with overwrite confirmation, defaults to `qrcode.png`, and saves the original encoded PNG bytes rather than a screenshot of the preview. If an extension is omitted, `.png` is appended, with overwrite confirmation for the resulting path. A cancelled dialog has no write side effect. Errors are surfaced via the editor error dialog. Existing optional direct export remains unchanged.

Implementation: `Main.cpp`, `PngExport.h`, and QR Code preview factory. Paths are carried as `std::filesystem::path` and written in binary mode, including Windows wide native paths via the existing UTF-8 conversion. No GTK-specific dependencies are introduced. No ABI layout changes.

## Tests

`v2_journal_upgrade` loads a fixture that registers the legacy two factories, verifies rejection and cleanup, then enables the new plugin and checks singleton views including workspace changes. `v2_plugin_suite` generates two different QR previews, checks independent PNG bytes, saves into a filename with non-ASCII characters, verifies exact binary output and checks invalid data cannot truncate a destination. Native dialog interaction requires a graphical environment. Windows native compilation/runtime requires MSVC or MinGW-w64 and wxWidgets.
