# FLUX ESP snapshot visuals handoff

Branch: `feature/esp-snapshot-visuals`  
Base: `a014eb3469f8ba2dbaf2849716f62b644a1821f6` (`feature/generated-profile-feature-wiring`)

## Goal

Restore the approved Box / Health / Armor / Player Name / Weapon visual stack without
recreating the earlier per-feature hot-path risk. The implementation remains read-only
and keeps generated-profile exact-build binding. No anti-cheat bypass, concealment, or
memory writes are added.

## Runtime architecture

All enabled ESP layers share one bounded entity acquisition pass per Present:

1. Resolve local controller/pawn and entity list once.
2. Scan controller slots into a fixed-size raw snapshot array.
3. Project accepted snapshots once into a fixed-size screen snapshot array.
4. Render enabled layers from those screen snapshots.

No visual layer performs its own entity rescan.

Current-frame data:
- position / projection
- health
- armor
- team

Cached slow-changing data:
- Player Name: refresh at most every 250 ms per controller slot.
- Weapon identity: refresh at most every 125 ms per pawn slot.
- Slow metadata refreshes share a quota of four per frame, so expirations are
  staggered instead of creating synchronized 125/250 ms bursts.

The scan retains the existing 1800 microsecond budget, now checked on every slot rather
than once per eight slots. Name and weapon refresh work counts against the same budget.

## Timing diagnostics

The ESP status line reports:
- `ESP_SCAN_US`
- `ESP_PROJECT_US`
- `ESP_TEXT_US`
- `ESP_TOTAL_US`
- `ENTITIES_SCANNED`
- `VISIBLE`
- `SLOW_REFRESHES`
- `BUDGET_HIT`

This is intended to make frame-time regressions attributable during the staged feature test.

## Visual behavior

- Box: existing team/enemy outline.
- Health: left bottom-up bar, health gradient, separate number.
- Armor: right blue bottom-up bar, separate number.
- Player Name: centered above the box, separate from bar numbers.
- Weapon: centered below the box.
- Players filter: existing ALL / ENEMY / TEAM behavior.

Health reuses the health sample already required by enumeration. Armor adds one int32 read
when enabled. Player names and weapon identity use the bounded caches above.

## Generated-profile dependencies

New dumper branch: `c4retro/Cs2Dumper:feature/esp-visual-dependencies`

New curated profile entries:
- `CBasePlayerController.m_iszPlayerName` (inline `char[128]`, exported as opaque field offset)
- `C_CSPlayerPawn.m_ArmorValue` (int32)

The Weapon layer uses definitions already present in the generated profile:
- `C_BasePlayerPawn.m_pWeaponServices`
- `CPlayer_WeaponServices.m_hActiveWeapon`
- `C_EconEntity.m_AttributeManager`
- `C_AttributeContainer.m_Item`
- `C_EconItemView.m_iItemDefinitionIndex`

The weapon entity path is refreshed on the cache interval, not every frame. Item definition
IDs are converted to a small static display-name table; unknown IDs display `UNKNOWN`.

New visual dependencies are optional at ESP construction so Box continues to initialize
with an older profile. Enabling a layer whose required generated definition is absent fails
that requested overlay closed with a status message.

## Raw-schema opportunities not yet wired

The raw native schema dumper can expose substantially more than the curated FLUX profile.
The bundled upstream schema snapshot demonstrates reflected candidates including:

- `CCSPlayerController.m_iPing` (uint32)
- `CCSPlayerController.m_iPawnHealth` (uint32)
- `CCSPlayerController.m_iPawnArmor` (int32)
- `CCSPlayerController.m_bPawnHasDefuser` (bool)
- `CCSPlayerController.m_bPawnHasHelmet` (bool)
- `CCSPlayerController.m_iScore` (int32)
- `CCSPlayerController.m_iMVPs` (int32)
- `CCSPlayerController.m_pInGameMoneyServices` plus
  `CCSPlayerController_InGameMoneyServices.m_iAccount`
- `C_CSPlayerPawn.m_bIsScoped` (bool)
- `C_CSPlayerPawn.m_bIsDefusing` (bool)
- `C_CSPlayerPawn.m_iShotsFired` (int32)
- `C_CSPlayerPawn.m_bInBombZone` / `m_bInBuyZone` (bool)
- `C_CSPlayerPawn.m_bGunGameImmunity` (bool)
- `C_CSPlayerPawn.m_entitySpottedState` plus `EntitySpottedState_t.m_bSpotted`
- `C_CSPlayerPawnBase.m_flFlashDuration` / `m_flFlashMaxAlpha`
- `C_BasePlayerPawn.m_pItemServices` plus helmet/defuser item-service fields

These are research candidates from schema reflection, not semantic proof. Add them to the
curated profile only when a feature actually needs them, then regenerate against the live
installed build.

## Validation order

1. Build and run `Cs2Dumper` branch `feature/esp-visual-dependencies`.
2. Require `FLUX_PROFILE_EXPORT=PASS` and `FLUX_BINDING=PASS`.
3. Confirm generated FLUX profile contains 70 definitions and both new visual entries.
4. Copy generated `output\flux\offsets.json` over FLUX `offsets.json`.
5. Build `FLUX.sln` Debug | x64.
6. Establish Box-only performance baseline.
7. Enable Health only; record timing diagnostics and play/relaunch behavior.
8. Add Armor, then Player Name, then Weapon one at a time, recording the same diagnostics.
9. Exit CS2 completely between relaunch checks; confirm no reboot is needed and no choppy
   second launch appears.

No Windows/MSVC or live-CS2 PASS is claimed by this source change until owner testing records it.
