# FLUX v0.2.36 — Compact native Windows launcher handoff

## Source baseline

Forked from `Flux_v0.2.35_REFERENCE_MATCHED_LAUNCHER_SOURCE.zip`, which contains the preserved FLUX v0.2.32 menu / DX11 / injector code. The v0.2.35 oversized skin was rejected by the user. The approved reference is the compact native-Windows-look screenshot supplied afterward (`image(5).png`).

## Exact scope of modifications

- Replaced `Flux_Launcher_GUI/src/main.cpp` with compact native Win32 window and button creation; no custom nonclient skin, no click-coordinate-only controls.
- Restored original `FluxLogo.png` as the black red/white image panel and retained `Flux.ico` as the application/taskbar icon.
- Light-silver client surface, thin red border, standard buttons, footer `c4retro.com`.
- Separate resizable native Console window with black read-only scrollable edit field, white monospaced output, red frame dividers, and actual runtime status.
- Console is not created until the Console button is used; engine starts with `CREATE_NO_WINDOW` on Launch and its stdout/stderr is piped into a bounded in-memory buffer.
- `Flux_Launcher_GUI.vcxproj` now copies only `FluxLogo.png`. Removed unused `LauncherSkin.png` and `ConsoleSkin.png` source assets.
- Updated GUI README and version label to v0.2.36.

## Preserved unchanged

- `Flux_DLL`, `Injector_EXE`, `src/game`, `Shared`, `offsets.json`, and all existing game/menu functionality.
- No offsets generated, verified, or promoted, and no fake console status or sample module addresses.

## Verification in container

- Portable tests: **84 passed / 0 failed** in strict-warning release mode.
- Offset/source provenance checks: **PASS**. These do not establish live offset correctness.
- XML parsing: GUI `.vcxproj` and `.vcxproj.filters` valid.
- Static checks: on-demand console creation, real stdout pipe, hidden process startup, native Windows controls, GDI+ include order, compact dimensions, logo asset copy.
- Windows GUI build and live behavior: **NOT TESTED** (requires user's Visual Studio and Windows machine).

## Priority Windows acceptance tests

1. Build the DLL and GUI solutions in Debug | x64; inspect **Build** error log (not IntelliSense) if any errors occur.
2. Confirm the main window is compact (~400 px client width) with native title bar, black/red logo panel, standard buttons and footer; confirm the icon in title/taskbar.
3. Click Launch: no separate console or terminal should appear. It should run the existing injector.
4. Click Console: one resizable separate Console window with real module/offset text should appear. Close and re-open it; output should persist.
5. Verify it never claims offsets verified if the actual output says UNVERIFIED. Confirm no fake PID, addresses, or success lines.
6. Check console scroll behavior, window DPI scaling and standard keyboard access to the buttons.
7. Verify the DX11 game menu, settings/profiles and session cleanup remain unchanged.
