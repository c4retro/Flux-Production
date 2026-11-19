# FLUX v0.2.25 | Initial Selection + Slim Menu

**Baseline:** `Flux_v0.2.24_TRIGGERBOT_AUTOFIRE_EXCLUSIVE_SOURCE.zip`. This is a scoped menu-only revision, not a new gameplay feature release.

## Changes

1. **Initial selector chooses first available interactive option:** the `MenuModel` constructor walks menu rows using the same `canSelect` capability gate as navigation. In the currently active UI-test mode (`MenuCapabilities::uiTest()`), the default row is **Aimbot > Bone** (index 1). When Aimbot is greyed out under the conservative default capability configuration, it starts at the first enabled option, **ESP > Box** (index 11). Section headings remain non-selectable. Existing navigation and profile dialogs are unchanged.
2. **Slightly slimmer main menu:** reduced the panel width from **416 to 392 pixels**, preserving the fixed text scale, 24-pixel row height, 12-pixel section separator height, text/value alignment, and panel opacity. The title and version text are shifted 12 pixels left so the header remains visually balanced. Save-dot and value column derive their position from the panel width. The Save/Load dialog position and behavior are unchanged.
3. **Release labels:** displayed menu and injector banners read **0.2.25**.
4. **Regression tests:** default and UI-test starting selections, partial capability selection, normal initial navigation, the narrower border, all displayed text staying inside the panel, save-dot alignment, and v0.2.25 version label. The old hard-coded value-column test was updated to reflect the narrower panel.

## Visibility vs Players

The source currently represents **Players** (`ALL`, `ENEMY`, `TEAM`) as intended team/category filtering and **Visibility** (`ALL`, `VISIBLE`, `HIDDEN`) as intended line-of-sight/occlusion filtering. These are separate concepts, not duplicate rows. **Neither setting is wired to filtering the experimental ESP renderer in this version.** They can be edited and saved in UI-test mode but must not be represented as working gameplay features. The experimental Box ESP currently looks only at opposing pawns and does not perform actual visibility checks.

## Preserved behavior and limitations

- Triggerbot/Auto Fire exclusion and Fire Key/Auto Fire exclusion.
- All UI-test options remain ungreyed in the active DLL session; greyed-out default mode is retained and regression-tested as an available capability configuration.
- Backspace repeat, circular Theme navigation, NumPad support, Ctrl+Shift+F12 explicit shutdown, Save/Load profiles, existing offset/probe tooling, and experimental Box ESP source are unchanged.
- The live app currently uses UI-test mode to make the unfinished options selectable for interaction and persistence testing. Unimplemented features have no newly added gameplay behavior.

## Verification

- Portable Clang 17 C++20 strict-warning (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror`) release-mode compile and execution: **72/72 passed** (38 core + 34 game tests). This validates the portable component only, not MSVC or CS2.
- `tests/verify_research.py`: PASS (research/source/provenance only; not actual live offset verification).
- `tests/audit_projects.py`: source/solution references and MSVC project mappings PASS; **overall FAIL** due to the existing pinned SHA-256 for `Flux_DLL/src/input/KeyGate.h`, modified in earlier keyboard revisions (no new edit to that file here).
- Windows Visual Studio Debug x64 build, CS2 runtime, and Smart App Control behavior **not tested in this environment**.

## Windows smoke test

1. Preserve archived ZIP in Downloads. As already established, copy the ZIP to Desktop before extraction, then extract as your normal workflow requires. This workflow has helped avoid a local Smart App Control block previously, but it is not a substitute for code-signing or verification of file origin.
2. Rebuild both solutions as **Debug x64**. Verify version labels match 0.2.25.
3. Open menu using Insert. Current ungreyed UI-test selection should appear at `Bone`. Down moves to `Fire Key`.
4. Verify displayed values, profile dialogs, color cycling, and other controls still fit the smaller width without clipping.
5. On a future greyed-out build, selector should start at `ESP > Box`, skipping disabled Aimbot rows automatically.
6. Keep v0.2.24 ZIP for instant rollback; collect `%LOCALAPPDATA%\Flux\logs` for any unexpected shutdowns.
