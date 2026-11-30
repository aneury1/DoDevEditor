# DoDev Packager 1.0.0 Alpha 1

An independent C++17 V2 plugin for DoDevEditor 6.0.0 Alpha 18 or newer host implementing `capability.save_path`. The native GUI is owned by the editor; this plugin links only the SDK, zlib and libcurl. The QR encoder is a local copy of the bundled QRCode plugin's encoder so Packager builds independently.

## Use

1. Open a workspace folder and enable Packager in Settings → Plugins (or load `plugins-v2/packager/plugin.json`).
2. Select files or folders in Files using Ctrl-click/Shift-click. Right-click → Package selected items. Alternatively select Package workspace folder, or choose either source in the Packager Workspace tab. The selected paths are snapshotted when choosing a source. The whole-folder choice includes the root directory as the top-level ZIP entry; selected items retain workspace-relative paths.
3. For local output click Browse Save As and select a new filename; click Save ZIP. A `.zip` extension is appended when no extension was given. Existing files are rejected. The archive is created before opening the destination, so a new output file inside the source is not recursively included.
4. For HTTP sharing enter the receiving endpoint, select Multipart POST (field `file`, name `package.zip`) or Raw ZIP POST (`Content-Type: application/zip`), optionally enter a bearer token, then click Upload ZIP to endpoint. The receiving server must already exist and accept the selected format. Only explicit uploads are sent. TLS verification stays enabled, redirects are not followed, and bearer tokens require HTTPS. The token is not stored as a setting. Server response is shown on successful 2xx responses; errors appear in status. Upload cancellation cannot retract data already sent.
5. For offline sharing click Generate binary ZIP QR. The QR contains `DODEVZIP1:` followed by RFC 4648 Base64 of the original ZIP bytes, not a URL. Each generated preview can save its own PNG via Save PNG As. A text copy is included. This representation is not encrypted. Scan using a normal QR reader, save the decoded text to `scan.txt`, then run `python tools/decode_qr.py scan.txt restored.zip`. Extract with a ZIP tool after reviewing its contents. The decoder verifies CRCs and refuses overwrite.

## Limits and safety

- 128 MiB total uncompressed input; 20,000 distinct entries; in-memory ZIP32, no ZIP64. Files are read from disk, not unsaved editor buffers. ZIP entries use UTF-8 filenames, normalized ZIP paths, Deflate when smaller, CRC32, and a fixed DOS date (file metadata/permissions are not preserved).
- Whole-folder packaging includes hidden files, including `.git`, `.dodev` and possible credentials; select individual files if they should not be shared. Symlinks and special files are rejected rather than followed. Filesystem root is rejected. No encryption or automatic exclusions. Save and upload are background jobs; cancellation is checked between files and reads, but deflate and filesystem writes are not interruptible mid-call.
- QR: a single code supports at most 1700 ZIP bytes with the current Base64 envelope and medium error correction. Use HTTP or a saved ZIP for larger packages. No multipart QR sequence or built-in QR scanner in this version. PNG physical scanning was not tested.
- File manager cut/copy clipboard is internal to the editor and scoped to the current workspace. Cut uses rename, not copy-delete across volumes. Existing destinations are rejected. Delete is permanent (not trash) after confirmation. Multi-item operations may partially succeed if filesystem errors occur. Open documents must be closed before moving/deleting.

## Build independently

Install the matching SDK (from the standalone package's `DoDevSDK` or the full editor source):

```sh
cmake -S DoDevSDK -B sdk-build -DCMAKE_INSTALL_PREFIX="$PWD/sdk-install"
cmake --install sdk-build
cmake -S Packager -B plugin-build -DDODEV_SDK_ROOT="$PWD/sdk-install" -DDODEV_FETCH_DEPS=ON
cmake --build plugin-build --parallel 8
ctest --test-dir plugin-build --output-on-failure
```

Windows PowerShell / Visual Studio or MinGW:

```powershell
cmake -S DoDevSDK -B sdk-build -DCMAKE_INSTALL_PREFIX="$PWD/sdk-install"
cmake --install sdk-build --config Release
cmake -S Packager -B plugin-build -DDODEV_SDK_ROOT="$PWD/sdk-install" -DDODEV_FETCH_DEPS=ON
cmake --build plugin-build --config Release --parallel 8
ctest --test-dir plugin-build -C Release --output-on-failure
```

Load `plugin-build/plugin/plugin.json` with the Alpha 18 editor. The binary is `packager.so` on Linux or `packager.dll` on Windows. SDK runtime staging copies dependency DLLs where configured. Native wxWidgets and Windows compilation are not verified in the Linux headless test environment.

## SDK additions

`workspace.selection` metadata returns consecutive length-prefixed UTF-8 paths (`<decimal byte length>:<path>`), without newline ambiguities. `capability.save_path` returns `1` for the new native save-path control. `DODEV2_SAVE_PATH` and `Context::savePath()` are additive; existing ABI layout is unchanged. The control returns the selected path; the plugin decides when and how to write. File selection is refreshed before plugin commands. The editor itself does not link Packager.
