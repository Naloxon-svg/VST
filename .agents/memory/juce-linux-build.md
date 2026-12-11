---
name: JUCE Linux builds
description: Replit Linux CMake/JUCE builds may need system include paths exposed explicitly.
---

When JUCE's nested CMake build cannot find installed system headers, check
`NIX_CFLAGS_COMPILE` and expose its `-isystem` directories through `CPATH` for
the build command. Do not bake Nix store paths into the project CMake files.

Release builds can also fail at archive/link time when JUCE enables LTO:
Replit's wrapped `ar`/`ranlib` may report that it cannot handle LTO objects.
Use a Debug build for local verification, or a toolchain with LTO plugin support;
do not remove the project's release optimization just to work around the sandbox.

**Why:** JUCE configuration succeeded after Replit installed the required
packages, but nested compile processes still missed X11 headers until the
include paths were forwarded. The Nix archive wrapper also failed to process
Release LTO objects, while the Debug VST3 linked successfully.

**How to apply:** Use this only for local JUCE builds in the Replit Linux
environment. Keep Windows builds on the native Windows toolchain.

After Replit environment refreshes, an older CMake build directory may still
reference compiler, `make`, or JUCE source paths that have been removed. Start a
new build directory for the same target rather than trying to repair a cache
that points into an expired runtime or `/tmp`. Use the current compiler wrappers
exposed in `/nix/store`; an older wrapper can also be linked against a Nix
glibc too old for the currently installed system libraries.

**Why:** A stale Linux cache referenced a missing Replit compiler, and the
available GCC 12 wrapper could not link libraries requiring GLIBC 2.38 symbols;
the current GCC 16 wrapper worked. The old Windows cache also referenced a
deleted JUCE checkout and make wrapper, while a fresh Windows-targeted directory
configured and built successfully.

**How to apply:** When configure reports a missing cached tool, check the live
`PATH` and `/nix/store`, then configure a fresh target-specific build directory
with the compiler already available in the current runtime.
