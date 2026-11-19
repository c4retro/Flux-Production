# Flux v0.2.8a — Visual Studio linker hotfix

## Problem

Flux DLL Debug x64 build failed with `LNK2019` / `LNK1120`:
`flux::game::preflightOffset(...)` was called from `OffsetManager.cpp` but its
implementation in `src/game/OffsetPreflight.cpp` was not compiled by
`Flux_DLL.vcxproj`. The injector and tests already compiled that file.

## Fix

- Added `OffsetPreflight.cpp` and `OffsetPreflight.h` to `Flux_DLL.vcxproj`.
- Added the .cpp entry to `Flux_DLL.vcxproj.filters` for IDE visibility.
- Renamed a local `context` variable to `gameContext` in `Runtime.cpp`
  to address the unrelated C4458 shadowing warning (no behavior change).
- Extended `tests/audit_projects.py` to catch the same project-file omission
  in any future project compiling `OffsetManager.cpp`.

No changes to CS2 injection logic, game offset values, menu, renderer APIs, or
startup behavior.

## Windows verification (not executed here)

1. Open `Flux_DLL/Flux_DLL.sln` in Visual Studio 2026.
2. Set `Debug | x64`, use **Build > Clean Solution**, then **Build > Rebuild Solution**.
3. Check that `flux.dll` links with zero unresolved externals.
4. Rebuild `Injector_EXE/Injector_EXE.sln` only if needed to restore missing binaries.
5. Run `injector.exe --diagnose-cs2` before testing in-game; preserve v0.2.7 backup.

Portable tests and XML checks are not a substitute for an MSVC build.
