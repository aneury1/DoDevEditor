# Alpha 15 — Native GTK compilation correction and Windows build checks

## Corrected regression

Alpha 14 contained two malformed GTK function identifiers in `DoDevEditor/src/WxV2Theme.h`. The calls are now `gtk_style_context_add_provider_for_screen` and `gtk_style_context_remove_provider_for_screen`. Both were confirmed to exist in the local GTK3 shared library. The native palette implementation explicitly excludes `_WIN32`; its non-GTK implementation returns false and the portable wxWidgets/AUI theme path remains active. CMake does not select GTK on Windows. The Alpha 14 notebook art provider reuse and Remote Journal features are retained.

## Windows (native, not WSL)

Install CMake 3.21+ and Visual Studio 2022 with Desktop development with C++, or MinGW-w64 with Ninja. Run from the project root using the compiler's native environment. Dependencies are resolved installed-first and automatically fetched when needed. Use a fresh build directory per compiler.

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc --parallel 8
ctest --preset windows-msvc
```

In a MinGW-w64 native shell with gcc, g++, Ninja and CMake available:

```sh
cmake --preset windows-mingw
cmake --build --preset windows-mingw --parallel 8
ctest --preset windows-mingw
```

Alternatively use `powershell -ExecutionPolicy Bypass -File .\build.ps1 -Generator "Visual Studio 17 2022" -Architecture x64 -Jobs 8` or `powershell -ExecutionPolicy Bypass -File .\build.ps1 -Generator Ninja -BuildDir build-mingw -Jobs 8` in the corresponding compiler environment. GTK is not a Windows dependency. Native GUI test executables are compiled by default, even when execution is disabled. To run them on an interactive desktop, reconfigure with `-DDODEV_RUN_GUI_TESTS=ON` and run CTest again.

## Automated native builds

`.github/workflows/native-build.yml` defines Linux GTK3 (with native tests under Xvfb), Windows MSVC, and Windows MinGW-w64 builds. Each compiles the full GUI, all twelve plugins and regression test targets. Windows GUI tests are compiled but not executed by the workflow; the remaining tests run. The workflow is included in source, not executed or certified in this environment.

## Validation and limitations

Linux Debug headless: all twelve plugins compiled, 25/25 CTest regressions passed. The GTK runtime exports both corrected API symbols. Native wxWidgets headers and Windows compilers are unavailable locally; the native GUI compilation, flicker verification, Windows execution and new workflow remain unverified. Remote Journal compiles with a Windows stub but its actual SSH capture backend remains POSIX-only, as in Alpha 14. This is a compilation hotfix, not a new Windows SSH transport implementation.
