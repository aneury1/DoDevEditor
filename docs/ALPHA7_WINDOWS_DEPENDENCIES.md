# Alpha 7 — Windows dependency preparation

The Windows desktop and the independently compiled V2 plugins can resolve their
native libraries from installed CMake packages first. If a library is absent,
CMake fetches the pinned GitHub release archive, verifies its SHA-256, extracts it
and compiles it with the same compiler, architecture and build configuration.
Linux retains installed-first behavior without automatic downloads by default.
The V2 ABI and all twelve plugin entry points remain unchanged.

## Required build tools

- Windows 10/11, Visual Studio 2022 with Desktop development with C++ (including
  a current Windows SDK), or a recent MinGW-w64 compiler and Ninja on PATH.
- CMake 3.21 or later (a recent 3.x is recommended). First-time source builds
  require network access to GitHub release assets, unless supplied locally.
- Python 3 and Git enable optional integration tests; not required to compile
  the native libraries. External runtime programs such as clang-format, GDB,
  Docker, SSH, Git, clang, PDF/diagram renderers and a local AI model/server are
  not library dependencies and are not installed automatically by CMake.

## Dependencies and sources

| Library / provider | Source fallback | Consumers |
|---|---|---|
| wxWidgets | wxWidgets/wxWidgets 3.2.6 full official release | desktop core |
| libcurl | curl/curl 8.23.0, static HTTP(S), native Windows Schannel | HTTP Client, AI Assistant |
| SQLite | freeswitch/sqlite 3.53.3 generated amalgamation (unofficial GitHub distribution of SQLite's generated sources) | HTTP Client, Journal, File Preview |
| zlib | madler/zlib 1.3.2 static | QR Code |
| Expat | libexpat/libexpat 2.8.5 static | File Preview |
| OpenSSL-compatible Crypto | installed OpenSSL::Crypto first; libressl/portable 4.2.2 static fallback | QR Code |

LibreSSL is an API-compatible source fallback for the existing EVP/PBKDF2 API,
not an OpenSSL ABI replacement. It is not OpenSSL itself. Specify
`OPENSSL_ROOT_DIR` to use an installed OpenSSL development package. The QR wire
format was not changed; interoperability with the actual fallback build still
needs Windows validation. The SQLite fallback uses the generated amalgamation
from the FreeSWITCH GitHub distribution rather than the canonical SQLite source
mirror, which would require an additional generation toolchain.

Fetched wxWidgets uses its bundled codecs/XML/regex libraries; media/webview
are not used by the current V2 core. Fetched curl uses Schannel and the OS
certificate trust store on Windows; certificate and hostname verification in
both plugins is unchanged. The fallback intentionally omits non-HTTP protocols,
optional HTTP/2/3 and compression dependencies, so it does not pull in more
libraries. Third-party sample programs/tests/install rules are excluded. Fetched
libraries are static to minimize runtime DLL requirements. Imported shared
library targets with known DLL locations are copied beside consumers at build
and install; library packages exposing only import libraries and MinGW runtime
DLLs may still require PATH configuration. The host searches plugin-adjacent DLLs.

Source URLs and SHA-256 pins are in `DoDevSDK/cmake/DoDevDependencies.cmake`
(and `DoDevEditor/cmake/WxDependency.cmake` for wxWidgets). All URLs point to
GitHub release assets; the pin values were taken from the GitHub asset metadata.
These are fixed build baselines, not a promise of the latest security updates.

## Build

From the V2 root (PowerShell):

```powershell
.\build.ps1 -Generator "Visual Studio 17 2022" -Architecture x64 -Jobs 8 -BuildDir build-msvc
.\build-msvc\DoDevEditor\Release\DoDevEditorV2.exe
```

MinGW-w64 (run in an environment where gcc, g++, Ninja and CMake are on PATH):

```powershell
.\build.ps1 -Generator Ninja -BuildDir build-mingw -Jobs 8 -CMakeArgs @("-DCMAKE_C_COMPILER=gcc","-DCMAKE_CXX_COMPILER=g++")
.\build-mingw\DoDevEditor\DoDevEditorV2.exe
```

Alternatively, `cmake --preset windows-msvc`, `cmake --build --preset windows-msvc
--parallel 8`, `ctest --preset windows-msvc` (or the `windows-mingw` preset).
The first build may take considerably longer than subsequent incremental builds;
CMake preserves downloaded/extracted sources in the build tree's `_deps/` and
uses normal incremental compilation. Separate toolchains/configurations should
use separate build directories. Script logs are under `<build>/logs/`.

## Dependency controls

| CMake option | PowerShell argument / meaning |
|---|---|
| `DODEV_FETCH_DEPS=ON` | automatic source fallback (default on Windows) |
| `DODEV_FORCE_FETCH_DEPS=ON` | `-ForceFetchDependencies`, skip installed libraries; also forces wxWidgets on Windows |
| `DODEV_FETCH_DEPS=OFF`, `DODEV_FETCH_WXWIDGETS=OFF` | `-NoFetchDependencies`, installed libraries only (optional features may be omitted) |
| `DODEV_DEPS_ARCHIVE_DIR=C:/archives` | `-DependencyArchiveDir C:/archives`, use locally supplied original pinned archives when present |
| `DODEV_DEPS_PROGRESS=ON` | show download progress |
| `FETCHCONTENT_SOURCE_DIR_DODEV_CURL`, `..._DODEV_SQLITE`, `..._DODEV_ZLIB`, `..._DODEV_EXPAT`, `..._DODEV_LIBRESSL`, `..._WXWIDGETS` | developer override with extracted sources (not hash-verified; force fetch to bypass installed packages) |
| `CMAKE_PREFIX_PATH`, `OPENSSL_ROOT_DIR`, `wxWidgets_ROOT_DIR` | point to existing native SDKs |

`-NoFetchDependencies` controls the resolver (explicit source overrides and
additional CMake arguments can change that policy). `-ForceFetchDependencies`
is best used in a fresh build directory. `-SkipTests` skips test compilation and
execution; it does not skip building plugins. No administrator privileges are
needed to compile. Install to a writable prefix with `-InstallPrefix`.

## Standalone SDK and plugins

Reinstall the updated SDK to get the shared dependency module:

```powershell
cmake -S DoDevSDK -B sdk-build
cmake --install sdk-build --prefix C:/dodev-sdk
cmake -S DoDevPlugins -B plugins-build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:/dodev-sdk
cmake --build plugins-build --config Release --parallel 8
```

A single plugin uses the same resolver with its own CMake project. This does not
require editor sources or wxWidgets. All plugins remain dynamically loaded.

## Verification scope

The Linux installed-dependency build, CTest suite, independent installed-SDK
plugin suite, and offline resolver fixtures are exercised locally. The fixture
simulates Windows selection with small local C libraries; it verifies installed
selection, automatic missing-package fallback, forced source selection, neutral targets, static policy, duplicate
requests and parent flag isolation, not actual upstream Windows compilation.
The execution environment cannot resolve github.com and has no Windows toolchain
or wxWidgets development package. Real first-time GitHub source builds, native
wxWidgets compilation, Windows runtime execution and the PowerShell script must
be verified on Windows. The earlier V2 Remote Journal SSH backend remains
POSIX-only; compiling the module is not a claim that its SSH feature runs on
Windows. See the previous alpha documentation for other incomplete plugin features.
