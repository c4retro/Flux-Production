# FLUX v0.2.53: Grey out unimplemented menu entries

**Source branch:** `ui/v0.2.53-grey-unimplemented`, based on `fix/v0.2.52-bot-pawn-ownership` (user-confirmed working Box ESP, player filters, bot takeover recovery, and Bunny Hop).

## User requirement

The exact approved menu mechanics, order, geometry, colors and style are preserved. Inert feature rows must appear grey and be unselectable. The user confirmed menu mechanics working and does not want them redesigned.

## Why the old UI looked enabled

The runtime constructed `MenuModel` with `MenuCapabilities::uiTest()`, intentionally unlocking all feature rows to test the settings and persistence. Although `MenuModel` and `MenuLayout` already support disabled/grey rows, the actual shipping session was not using those capabilities. Additionally `Players` was incorrectly associated with the disabled `Glow` feature although its filter is implemented and live-confirmed in Box ESP.

## Exact changes

- Instantiate `MenuModel` with default shipping capabilities in `Flux_DLL/src/core/FluxApi.cpp`; update the startup log/status to be accurate.
- Assign the implemented `Players` filter to `RowCapability::Box` in `Flux_DLL/src/menu/MenuModel.cpp`.
- Aimbot subfeatures, X-Ray, Glow, Health, Weapon, Range, Radar, Anti-Aim, Resolver remain grey and skipped by keyboard navigation. The default `Tools` and `Aimbot` headings are grey as their contents have no active features.
- Box, Players, Bunny Hop, Theme, Save, Load remain active. ESP and Misc headings remain white.
- Keep the UI-test capability override for **offline test harnesses only**. Settings schema, config persistence, menu row order, drawing primitives, highlighting, and all game code are unchanged.
- Update regression tests to reflect the extra working `Players` row; test actual text color and key navigation.

## Validation and release boundaries

Run `python3 tools/check_ui_lock.py`, `python3 tests/audit_projects.py`, `python3 tests/test_menu_capabilities_v0_2_53.py`, and the portable core tests. The UI lock manifest must be unchanged; no protected layout or renderer file is edited. Compile and visually test with Visual Studio 2026 Debug | x64 before merging. Do not tag as live verified before the owner confirms.
