# FLUX v0.2.24 | Triggerbot / Auto Fire Exclusive Settings

**Baseline:** `Flux_v0.2.23_UI_TEST_BACKSPACE_THEME_SOURCE.zip`. This is a minimal menu/settings maintenance release; no gameplay cheats or new hooks have been added.

## Changes

1. Triggerbot ON automatically switches Auto Fire OFF.
2. Auto Fire ON automatically switches Triggerbot OFF **and** retains the existing rule that Fire Key is set to NONE.
3. Both Triggerbot and Auto Fire OFF is permitted. Triggerbot may coexist with a selected Fire Key; this preserves the prior independent control semantics.
4. Settings validation rejects profiles with both Triggerbot and Auto Fire ON, explaining the conflict. JSON profile loading is **transactional**: invalid profiles are rejected, with the active settings left untouched. Conflicting profiles are **not silently guessed or rewritten** because they do not reveal which toggle the user intended to take priority.
5. The runtime continues to create `MenuModel(MenuCapabilities::uiTest())`. **All UI controls remain selectable and ungreyed** for menu/persistence tests. Only the experimental Box ESP renderer is wired to gameplay observation; unlocking menu rows does not implement the other options.
6. Menu title and injector console banner are both `v0.2.24`.

## Scope and cautions

- No change to injector loading, DX11 hook lifecycle, offset research data, Save/Load dialogs, Backspace repeat, Theme cycling, NumPad navigation, or shutdown hotkey.
- No schema bump (schema_version=1), compatible with profiles where at most one exclusive feature is ON. Existing invalid profiles that have both features ON will be rejected with an actionable error, preserving active settings.
- Source ZIP kept versioned for the user's workflow: copy ZIP from Downloads to Desktop, then extract. Do not delete archived ZIPs in Downloads.
- Portable Linux/Clang testing is not a substitute for Debug x64 MSVC compilation or a live private CS2 `-insecure` session. `tests/audit_projects.py` contains a legacy baseline hash pin for `KeyGate.h` modified in an earlier release; a mismatch there is not introduced by this patch.

## Verification performed on Linux (2026-11-17)

- Portable Clang 17 **C++20**, strict warnings (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror`), unoptimized compile and execution: **70 passed, 0 failed** (36 core + 34 game tests).
- `tests/verify_research.py`: **PASS**, source/provenance only; this is not live offset verification.
- `tests/audit_projects.py`: Visual Studio project XML, referenced paths, solution mappings and offset-linkage checks all **PASS**. The overall audit still **FAILS** on the historical `KeyGate.h` SHA-256 pin, as in v0.2.23; this patch does not modify `KeyGate.h`.
- New regression coverage: both toggle directions, both OFF, Fire Key interaction, valid profile roundtrip, rejection of invalid conflicting profiles without state mutation, and valid filesystem Save/Load.
- **Not run:** MSVC x64 build, Code Integrity policy check, real CS2 session, or actual game behavior.

## Windows test plan

Rebuild **Flux_DLL.sln** and **Injector_EXE.sln** in Debug x64. Verify version `v0.2.24` in both. Turn Triggerbot ON, then Auto Fire ON: Triggerbot should change to 0. Turn Triggerbot ON again: Auto Fire should change to 0. Turn both OFF. Save profiles for each valid state, load them, and confirm the exclusion is maintained. Check Backspace, Theme wrap, and other ungreyed controls continue to work.
