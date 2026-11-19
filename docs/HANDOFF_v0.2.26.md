# FLUX v0.2.26 | Three-Way Firing Mode Exclusivity

## Goal

Preserve v0.2.25's working slimmer menu, initial selection, ungreyed UI-test options, profile dialogs, theme cycling, numpad-safe input, injector, DLL lifecycle, renderer, and offset diagnostics. Apply only the settings exclusivity correction.

## Firing options

- Selecting a non-NONE **Fire Key** clears **Auto Fire** and **Triggerbot**.
- Turning **Triggerbot ON** clears **Auto Fire** and sets **Fire Key = NONE**.
- Turning **Auto Fire ON** clears **Triggerbot** and sets **Fire Key = NONE**.
- All three OFF is valid. Turning an option OFF does not turn another ON.
- Existing profile validation continues to reject Auto Fire + Triggerbot, and Auto Fire + non-NONE Fire Key. New validation rejects Triggerbot + non-NONE Fire Key as well.
- Invalid saved profiles are rejected transactionally: no silent reassignment and no mutation of the active settings.

**Scope:** These UI-test options affect settings and profile persistence. This release does not implement Aimbot, Auto Fire, or Triggerbot gameplay behavior. Test only in controlled private offline environments.

## Changes

- `Flux_DLL/src/menu/MenuModel.cpp`: Enforce three-way UI behavior.
- `Flux_DLL/src/settings/Settings.cpp`: Reject invalid Triggerbot + Fire Key settings/profile loads.
- `tests/core_tests.cpp`: Update generated valid profiles and add regression cases for toggling, save/load, and invalid legacy JSON.
- `Flux_DLL/src/menu/MenuLayout.h`, `Injector_EXE/src/diagnostics/Console.h`: Show version 0.2.26.

## Verification and next steps

Run portable C++ tests. On Windows, extract the source in your normal build workspace, rebuild `Flux_DLL.sln` and `Injector_EXE.sln` in **Debug x64**, and verify all three toggling directions, saving/loading valid profiles, and the unchanged menu/renderer behavior. No Windows compile or live game testing is possible in this environment.

## Existing limitations

Offsets remain researched/unverified. Historical source-baseline hash audits may flag intentional earlier changes, and their results should be documented rather than suppressed. No other source files were modified.
