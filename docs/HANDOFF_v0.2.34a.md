# FLUX v0.2.34a — MSVC GUI build hotfix

## Trigger

The first Windows Debug x64 attempt for `Flux_Launcher_GUI` failed with 104 errors starting in SDK `GdiplusBitmap.h`, `GdiplusFlat.h` and related headers (`IStream` undefined, `PROPID` undefined, C7550 constructor confusion).

## Changes from v0.2.34

1. `Flux_Launcher_GUI/src/main.cpp`: include `<objidl.h>` **before** `<gdiplus.h>` so GDI+ has its COM interfaces under `WIN32_LEAN_AND_MEAN`.
2. `Flux_Launcher_GUI/src/main.cpp`: replace invalid adjacent concatenation of string literal / array `kVersion` with a constructed `std::wstring`.
3. `Flux_Launcher_GUI/src/main.cpp`: add explicit `msimg32.lib` linkage for `GradientFill`.
4. `Flux_Launcher_GUI/Flux_Launcher_GUI.vcxproj`: add `msimg32.lib` and `uxtheme.lib` to link inputs.
5. Launcher version text set to `v0.2.34a`.

## Preserved

No changes to the existing injector engine, DLL, DX11 menu, offset profile, configuration storage, experimental ESP, or the separate on-demand Console behavior. Red/white/black GUI and selected icon preserved.

## Validation and limits

- Portable test suite: 84/84 passed on existing core source (the platform-independent code is unchanged).
- Windows/MSVC compilation could **not** be run in the Linux build environment. Have the user rebuild `Flux_Launcher_GUI.sln` in **Debug | x64**, and report any new first error or link error.
- After successful compilation, verify Launch and Console in a private/offline test session; output must consist of actual injector diagnostics, not example/mockup data.

## Build instruction

Copy the downloaded ZIP to Desktop before extracting, matching the user-tested workflow. Build `Flux_DLL/Flux_DLL.sln`, then `Flux_Launcher_GUI/Flux_Launcher_GUI.sln` as Debug x64. The launcher solution references the injector project.
