# FLUX v0.2.18 TEST CANDIDATE - 2026-11-17

Source based on the user-tested v0.2.17 STAGED snapshot, preserving the original archives.

## Changes
- Menu footer c4retro.com removed. Branding menu toggle already absent; deprecated JSON key remains readable for backward compatibility.
- Menu panel now darker, white rounded outline in WHITE theme, larger header and aligned monospaced rows. Menu is a visual approximation of the approved mockup, not pixel-perfect validated.
- Font atlas rasterization doubled from 160x120 to 320x240 and Consolas glyphs from 16 to 32 logical GDI units; text draws at original on-screen sizes to avoid upscaling low-resolution glyphs.
- Save now opens an in-game modal with editable ASCII name; A-Z, 0-9, space, Backspace; Enter confirms, Left/Right changes Save/Cancel focus, Escape cancels. Names are limited to 32 characters.
- Load opens a modal that enumerates profile JSON files, navigated with Up/Down and confirmed with Enter. Escape cancels.
- Profiles are saved atomically using the existing ConfigStore under <settings directory>/profiles/<name>.json. Older settings.json remains readable; no existing settings are overwritten by profile saves.
- Existing Box ESP, injector, settings serialization, and offset research code preserved.

## Evidence and limits
- Portable GCC C++20 strict warning regression suite: 63 passed, 0 failed.
- tests/verify_research.py: PASS.
- tests/audit_projects.py: intentionally FAILS old frozen-baseline hash assertion because input/KeyGate.h changed for modal key support. Structural solution and project XML checks preceding that assertion passed. Baseline hashes were NOT rewritten.
- No Windows/MSVC build, CS2 run, DX11 glyph appearance or interactive profile verification has been performed on this candidate.
- Existing tests exercise menu layout and ConfigStore but do not exercise the new Win32 input adapter or interactive modal flow. Treat those as unverified until Windows testing.

## Windows smoke test
1. Extract into new version directory. Clean+Rebuild Flux_DLL and Injector_EXE Debug x64. Do not mix with previous DLL/EXE.
2. Start private CS2 -insecure, launch matching injector.exe, press Insert.
3. Set Theme WHITE; inspect font sharpness, panel opacity, alignment, no footer.
4. Navigate to Save, press Enter. Edit name with keyboard, press Enter; check profiles directory for JSON.
5. Change Theme or Box, navigate to Load, Enter, select profile, Enter; verify previous values return.
6. Test Escape/Cancel, no profiles, and reopening dialogs; check console logs for errors.
7. If any crash or build failure, return to v0.2.16 known menu-loading baseline and report exact error.
