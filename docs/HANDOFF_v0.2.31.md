# FLUX v0.2.31 | Slim Menu + Load Profile Hint

**Date:** 2026-11-17  
**Source baseline:** FLUX v0.2.30 Save Profile Polish source ZIP  
**Scope:** Main menu width, Load Profile footer text, release labels, regression tests.

## Changes

1. Main menu panel width reduced from **392 px to 376 px**. The left edge (40 px), font, header, row heights, section spacing, palette, Save status circle, and overall vertical geometry are unchanged. The right-aligned value column and highlight width follow the panel's right edge.
2. Load Profile footer changed to **`Press Enter to load or Esc to go back`** in small, muted type at **75% text scale**. It is centered dynamically within the existing **350 px** dialog. ESC was already functional; no input behavior changes.
3. DLL menu version and injector console version updated to **v0.2.31**.
4. Portable regression suite updated for the new width and checked the exact hint wording, scale, centering and dialog fit.

## Unchanged

- All enabled UI-test options, Bone/Fire Key/Theme/Players wrapping, triple-exclusive firing control, Save/Load storage and lowercase profile names.
- Existing experimental ESP, DX11 integration, injector, offset data and provenance, and NumPad-safe shutdown.
- No new gameplay features and no offset changes.

## Verification

- **Portable C++20 strict-warning build:** PASS (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror`, unoptimized, g++ on Linux).
- **Portable test suite:** **81 passed, 0 failed** (47 core + 34 game tests).
- Source patch uses 5 edited files; ZIP integrity and unchanged-source byte comparisons must pass at packaging.
- This environment cannot run the Windows Visual Studio Debug x64 build or test CS2 runtime drawing. The visual result, rendering scale, DLL load and Save/Load need Windows validation.
- The historical baseline-hash discrepancy in `KeyGate.h` remains outside the scope of this version.

## Windows test

1. Copy the ZIP from Downloads to Desktop, then extract it there (the workflow that has worked for this machine's Windows application-control settings).
2. Build **Flux_DLL** and **Injector_EXE** in **Debug | x64**.
3. In private/offline `-insecure` testing, check that menu says `v0.2.31`, panel is slightly slimmer, and values remain visible.
4. Open Load Profile with saved and empty profile lists. Confirm centered small footer, no clipping, Enter loads selected profile, and Esc closes the dialog.
5. Recheck Save Profile, theme cycling and the circular Save status indicator.
