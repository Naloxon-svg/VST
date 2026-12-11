---
name: Zig Windows cross-builds
description: How to cross-build and validate the Windows x64 VST3 cleanly on Replit Linux with Zig and Wine.
---

Use `llvm-windres` (with `--target=pe-x86-64` and Zig `cc -target x86_64-windows-gnu -E -xc -DRC_INVOKED` as preprocessor) for `CMAKE_RC_COMPILER` instead of `llvm-rc`. Run Wine-backed `ctest` and `validator.exe` with `WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" DISPLAY=` so `wineboot` does not stall waiting on headless GUI/Mono/Gecko prompts.

**Why:** `llvm-rc` triggers CMake's MSVC-style `cmake_llvm_rc` wrapper (which passes `--` that `zig cc` rejects) and emits a `.res` file that `lld-link` rejects inside a static object archive. `llvm-windres` emits a 64-bit COFF `.obj` resource section that links cleanly into the Windows PE32+ DLL.

**How to apply:** Keep `native-plugin/cmake/zig-windows-x64.cmake` on `llvm-windres`. Use native MSVC CI (`.github/workflows/windows-vst3.yml`) and real Windows DAWs for final release sign-off.
