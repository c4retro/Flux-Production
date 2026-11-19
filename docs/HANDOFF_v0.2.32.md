# FLUX v0.2.32 | Load Profile Delete Hotkey

**Date:** November 17, 2026  
**Baseline:** FLUX v0.2.31 source ZIP  
**Scope:** Save/Load UX, exact profile-file deletion, key routing, tests, release labels.

## Requested behavior

- In **Load Profile**, press **Delete (Del)** to **immediately** remove the currently highlighted profile's `.json` file. No confirmation dialog, as requested. This is a permanent file deletion (not moved to Recycle Bin).
- Only the selected profile file within the dedicated `profiles` directory is eligible; the default `settings.json` is untouched. Profile file stems are validated against the existing whitelist; a symlink or directory is not accepted as a regular file.
- Profile list refreshes after successful removal. The selection stays at the old position if available, otherwise moves to the last remaining entry. If the last profile is deleted, the dialog displays **No saved profiles**.
- A **held** Delete key must not repeat through the list; only a fresh key press deletes another entry.
- The dialog stays open for further loads/deletions or Esc, and errors are logged while preserving remaining files.
- If the deleted profile was last loaded or saved in this session, the circular saved indicator turns red without altering current settings. Otherwise the saved-state indicator remains unchanged.
- Existing mixed-case profile filenames can be deleted by their original filename, while the list still displays names in lowercase.

## Footer

`Enter: load  Esc: go back  Del: remove`

Single centered line at 80% of normal text size, 38 characters × 10-px glyph width × 0.80 = **304 px**, within the 350-px dialog and with at least 18-px insets on each side. The main panel remains 376 px wide.

## Source changes

- `Shared/Interfaces/FluxApi.h`: Append `FluxKey::Delete` after `Digit9`, preserving all prior enum values and ABI layout.
- `Flux_DLL/src/input/KeyGate.h`: Add `Key::Delete` as an edge-only key; **no held-key repeat**.
- `src/integration/Runtime.cpp`: Poll `VK_DELETE` only while target focused, including proper focus-gain priming; preserve existing navigation and intentional shutdown shortcut.
- `Flux_DLL/src/settings/ProfileFiles.h`: Add strict name-validation and safe single-file delete helper (new header).
- `Flux_DLL/src/core/FluxApi.cpp`: Handle Delete in Load Profile only; update list and selection on success, log any errors, track active named profile for saved-state semantics.
- `Flux_DLL/src/settings/SaveState.h`: Add clear() operation to reset the green dot after deleting the active named profile.
- `Flux_DLL/src/menu/MenuLayout.h`, `Injector_EXE/src/diagnostics/Console.h`: Release version v0.2.32, compact footer wording and scale.
- `tests/core_tests.cpp`: Add regression checks for key ID compatibility, no key repeat, selected file removal, refusal of missing and malicious filenames, legacy mixed-case profile removal, and saved-dot reset.

## Unchanged

- Main FLUX menu width, selection, colors, positioning, Save popup, lowercase profile names, profile serialization format, mouse/numpad key behavior, firing-mode exclusivity, theme cycling.
- DX11 renderer, offset research, injector loading logic, experimental ESP. **No new gameplay features or offsets.**

## Verification and limitations

- Linux portable C++20 compilation with strict warnings (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror`): PASS.
- Portable test suite: **84 passed, 0 failed** (50 core + 34 game).
- Research provenance check: PASS (offsets **not** verified for installed CS2 build).
- Historical repository audit: configuration/project mapping PASS, but pre-existing `KeyGate.h` baseline SHA-256 mismatch remains and causes audit failure. It is **not** a full pass.
- Package CRC, unchanged-file byte comparison, and source-only content checked at packaging.
- **Windows Visual Studio Debug x64 compilation and CS2 live tests were not run here**. The physical Del mapping and file deletion must be verified on the target Windows machine.

## Windows smoke test

1. Keep your ZIP archive in Downloads; copy the new ZIP to Desktop, then extract (your successful development workflow).
2. Rebuild the DLL and injector in **Debug x64**.
3. Save three different profiles; open Load Profile; highlight the middle one and tap Del once. It must disappear immediately and the other two remain.
4. Hold Del: the remaining profiles must not be deleted repeatedly. Release and press again to remove the next highlighted profile.
5. Confirm Enter still loads, Esc still closes, and the footer fits in White and Red themes.
6. Delete the profile currently loaded/saved; current feature settings remain intact but the save dot becomes red.
