# FLUX v0.2.34 — GUI Launcher Visual Rebuild

## Summary

This revision preserves the v0.2.33 GUI-launcher architecture but rebuilds its look around the approved red/white/black concept image.

## Included changes

- Main launcher window restyled to a darker red/white/black palette.
- Launch and Console buttons now use custom owner-drawn styling to match the concept.
- Console window background and framing updated to a darker red-accented look.
- Chosen red concept icon (`Flux_Icon_Red_Concept.ico`) now embedded as the launcher icon.
- Existing injector capture path preserved: Launch runs `injector.exe` hidden; Console remains hidden until explicitly opened.

## Not changed

- Injector diagnostics and actual offset output logic remain in `injector.exe`.
- `flux.dll`, DX11 menu code, ESP research, and offset definitions are unchanged.
- No new bypass, policy, or signing logic added.

## Validation performed here

- Portable release test suite rerun successfully: **84 passed, 0 failed**.
- Resource/icon files updated in source tree.
- Windows GUI compile and live rendering remain to be tested on the user's machine.

## Next user test

1. Copy ZIP from Downloads to Desktop, then extract.
2. Build `Flux_DLL.sln` and `Flux_Launcher_GUI.sln` in **Debug | x64**.
3. Launch `FluxLauncher.exe`.
4. Confirm:
   - Main window follows the new red theme.
   - No console opens until **Console** is clicked.
   - Clicking **Launch** starts the injector quietly.
   - Clicking **Console** reveals the live diagnostic stream, including offset/status output.
