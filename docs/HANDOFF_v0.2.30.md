# FLUX v0.2.30 | Save Profile Polish

**Date:** 2026-11-17  
**Base:** FLUX v0.2.29 Bone Circular Choices ZIP  
**Scope:** Save Profile text field, lowercase naming, and circular save-status indicator. No gameplay features or loader changes.

## Changes

1. Save Profile now opens with a completely empty edit field (without a default value or underscore placeholder). Reopening resets the field, rather than prefilling `My Configuration`.
2. Typing A-Z into a profile name inserts lowercase `a-z`; names are normalized to lowercase again before writing a new profile file. Digits and spaces behave as before; names remain limited to 32 characters, and empty/whitespace-only names cannot be saved.
3. Existing saved profiles are listed visually in lowercase but their original filesystem spelling is preserved for loading. No existing profile files are renamed or migrated.
4. The Save status indicator is now a 10x10 rounded fill with radius 5, rendering as a circular red/green dot rather than a square. Color and placement are unchanged.
5. Menu/launcher release labels are updated to v0.2.30.

## Preserved

- Three-way Fire Key / Auto Fire / Triggerbot exclusivity and existing Save/Load storage semantics.
- Bone, Theme, Players, and Fire Key circular choices; all UI-test options remain ungreyed.
- Slim menu geometry, fonts, layout, DLL injection, DX11 integration, offset research, experimental ESP and shutdown controls.
- No extra gameplay feature has been implemented.

## Verification and limitations

- Portable C++20 strict-warning test suite covers name-edit helper rules and circular dot geometry. See current test output for count.
- ZIP CRC and unchanged-source integrity verified separately.
- Windows Visual Studio Debug x64 compilation, CS2 integration and GUI runtime behavior must be tested on Windows.
- The old source baseline hash check for `Flux_DLL/src/input/KeyGate.h` remains a historical mismatch, not a newly introduced change.

## User installation procedure

Copy this source ZIP from Downloads to Desktop before extracting, build the DLL and injector solutions Debug x64, then verify the empty Save input, lowercase typed and displayed profile names, and circle-shaped red/green indicator. Existing mixed-case profiles should still load.
