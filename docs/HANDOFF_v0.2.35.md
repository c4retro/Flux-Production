# FLUX v0.2.35 — launcher visual fidelity rebuild

Date: 2026-11-17 (development milestone; verify build timestamps locally)

## Why this release exists

The v0.2.34 and v0.2.34a launchers were only red-accented standard Win32 forms.
They did not match the user's approved dark red/black metallic mockup with a
custom title bar, beveling, logo panel, chrome-like border, and integrated
separate console window. The user specifically requested a faithful rebuild.

## Changes in this source revision

1. Replaced generic Win32 window chrome with custom frameless Win32 painting
   using `LauncherSkin.png` and `ConsoleSkin.png` extracted from the exact
   user-approved concept screenshot.
2. Added click regions for Launch, Console and custom window close/drag controls;
   console supports minimize and expand/restore.
3. Made main Launch + Console actions operate as before, with no automatic
   console popup. Console output remains real redirected injector stdout/stderr.
4. Removed invented mockup offset strings from ConsoleSkin; a read-only EDIT
   provides scrollable diagnostic text with a dark background. Red separators
   and a real status footer match the reference's visual hierarchy.
5. Dynamic version `v0.2.35` and truthful status appear in the main footer.
6. Updated Visual Studio project to deploy both PNG skins to the output folder.
7. The chosen red shield/syringe application icon remains embedded.

## Preserved components

- Original `injector.exe` runtime and its module/offset diagnostics.
- `Flux_DLL` and in-game menu v0.2.32 baseline, including profiles and controls.
- The old research-only offset definitions and provenance checks.
- No new CS2 gameplay feature, offset validation, or anti-cheat circumvention.

## Verification

- Source includes both PNG skin assets and the updated `.vcxproj` copy target.
- `python3 tests/run_portable.py release`: **84 passed, 0 failed**.
- `python3 tests/verify_research.py`: passed, with offset data still unverified.
- Windows C++ GUI and live launcher operation: **NOT verified here**.

## Windows test instructions

1. Copy ZIP from Downloads onto Desktop, then extract.
2. Build `Flux_DLL.sln` (Debug x64).
3. Build `Flux_Launcher_GUI.sln` (Debug x64, includes injector).
4. Verify both skin PNG assets were copied next to `FluxLauncher.exe`.
5. Run GUI. Check visual match, drag/close/minimize hitboxes and input.
6. Click Console before Launch: should show no synthetic offsets.
7. Click Launch: no separate Windows console should appear.
8. Check the on-demand Console window receives authentic verbose injector output.
9. Confirm DLL/menu operation separately, using a private offline test session.

## Remaining risk

The custom image-backed windows have not been compiled or rendered on Windows;
Visual Studio may uncover Win32 API or DPI issues. The generated PNGs are derived
from a user-approved raster mockup and are therefore fixed-resolution artwork.
Treat this as a **Windows test candidate**, not a proven production release.
