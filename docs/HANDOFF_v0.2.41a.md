# FLUX v0.2.41a — MSVC scrollbar compile hotfix

Baseline: v0.2.41 source ZIP.

### Changes
- Flux_Launcher_GUI/src/main.cpp: In `positionDarkScrollbars`, cast RECT coordinate differences to int before passing to `std::max(0, ...)`. This resolves C2672 / C2737 caused by mixing int and LONG in std::max template argument deduction (source lines 444–445).
- Changed the displayed launcher version constant to v0.2.41a to identify this hotfix build.

### Preserved
No other existing project file or program logic was changed. Window layout, native Win11 theme, logo and icons, button appearance and behavior, scrollbar colors and tracking, diagnostics engine, DLL, and offset research are the same as v0.2.41.

### Build
Open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln` and choose Debug/x64 > Rebuild Solution. The portable tests are not a substitute for compiling the Win32 launcher with MSVC.
