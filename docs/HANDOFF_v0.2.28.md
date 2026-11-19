# FLUX v0.2.28 | Players-Only ESP Selection and Visibility Removal

**Date:** 2026-11-17  
**Base:** v0.2.27 source ZIP  
**Purpose:** Simplify the ESP menu's player eligibility specification while preserving every existing working menu/dialog/injection behavior.

## User-approved design

- ESP **Players** is the only inclusion filter, with **ALL**, **TEAM**, and **ENEMY**.
- Right arrow cycles **ALL -> TEAM -> ENEMY -> ALL**; Left cycles in reverse.
- ALL means both teams, TEAM means teammates only, ENEMY means opponents only.
- Obstruction/line of sight **must not remove** an otherwise eligible player. Once player discovery/projection is verified, Box and any later X-Ray rendering are intended to show eligible players whether occluded or not.
- Remove the separate **Visibility** row from the interface completely.
- Leave the other UI-test options ungreyed and preserve the existing profile dialogs, slim width, colors, keyboard controls, firing-mode exclusion, and DX11/injector implementation.
- **No actual new gameplay feature is implemented by this release.** ESP Players is still a menu/persistence preference, not a live filter. The experimental Box path is unchanged and has no new occlusion support.

## Exact changes

1. `Flux_DLL/src/menu/MenuModel.cpp` and `MenuModel.h`: 29 rows -> 28; remove Visibility; Players cycles in the requested order, preserving the old numeric assignments (`0=ALL, 1=ENEMY, 2=TEAM`). No other menu interaction behavior changed.
2. `Shared/Types/Settings.h`: remove the obsolete `espVisibility` setting. Preserve `espPlayers`' persisted values and default ENEMY.
3. `Flux_DLL/src/settings/Settings.cpp`: remove `esp_visibility` from newly serialized files, but accept legacy schema-1 `esp_visibility` integers from 0 to 2 and ignore them. Legacy unknown/duplicate/wrong-type settings still reject transactionally. Schema version remains 1. Valid old profiles preserve `esp_players` meaning.
4. `Flux_DLL/src/menu/MenuLayout.h`, `Injector_EXE/src/diagnostics/Console.h`: update version to v0.2.28 / 0.2.28.
5. `tests/core_tests.cpp`: update shifted row indices and smaller panel geometry, plus tests for removed Visibility, Players display order, old profile compatibility and valid saves. Keep existing firing-option and input tests.

## Verification from this Linux-based development environment

- **Portable strict-warning C++20 compile: PASS** (`g++ -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -O0`).
- **Portable tests: 78 PASSED / 0 FAILED**, including 34 game-data/offset unit cases and 44 core/menu cases.
- **Research provenance validation: PASS** (unchanged offsets remain unverified in-game).
- **Project XML / solution mapping portions of audit: PASS.** Entire historical audit remains **FAIL** on an existing v0.2.27-vs-baseline hash mismatch at `Flux_DLL/src/input/KeyGate.h`, which is unchanged in this release. Do not describe the full audit as passed.
- **Optional AddressSanitizer/UndefinedBehaviorSanitizer compile: NOT COMPLETED** due to build execution limit; not counted as tested.
- **Windows Visual Studio Debug x64 compile and CS2 live runtime: NOT TESTED** in this Linux environment.
- ZIP archive CRC / preservation / source diff checks: performed during packaging (see package-time outputs).

## Windows test checklist

1. Use the established local development extraction workflow, open both VS2026 solutions and rebuild **Debug x64**.
2. With ungreyed UI-test controls, verify the Players row cycles ALL -> TEAM -> ENEMY -> ALL and reverses correctly, while the separate Visibility row is absent and the menu is one row shorter.
3. Verify Save/Load, theme wrap, held Backspace, NumPad navigation, and Fire Key/Triggerbot/Auto Fire exclusivity still behave identically.
4. Load an older profile with `esp_visibility`; it should load successfully, ignore that retired field, and preserve `esp_players` (old numeric 1=ENEMY, 2=TEAM). New saves should not emit `esp_visibility`.
5. Verify that no real ESP Players/team/occlusion behavior is claimed: only experimental Box has a prototype renderer, whose offsets and entity discovery still require live validation.
6. If a launch is blocked, inspect Windows CodeIntegrity Event 3077 and confirm build paths before attributing it to source code; do not bypass code integrity protections.

## Missing pieces before game-feature implementation

- Bind the research offset profile to the **actually installed** CS2 build and establish module/image fingerprints and explicit semantic verification. A preflight 'in image' result is not functional verification.
- Confirm local controller and pawn identity, test controller/pawn entity-list linkage, validate entity iteration slots/handles, and collect controlled proof data for player team and alive state.
- Prove stable in-world origins and camera/view-projection results against game states before drawing overlays on other entities. Confirm projection, clipping, and stale-entity handling.
- Once player discovery works, apply **ALL/TEAM/ENEMY** selection independently of visibility/obstruction; keep UI settings separate from the actual render implementation.
- Test DX11 hook lifecycle, shutdown, device loss/recovery, and rendering in the sanctioned offline/insecure development environment. Do not assume the live game or offsets are already validated.

## Source preservation

The previous v0.2.27 source ZIP is retained unchanged. The only changed source files in v0.2.28 are those itemized above. Historical documents remain retained as received. A new handoff file is added.
