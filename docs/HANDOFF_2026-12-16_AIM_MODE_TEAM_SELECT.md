# FLUX Aim Mode / Team Select Handoff — 2026-12-16

## Purpose

This document is the current source of truth for the FLUX aim mode-detection,
player-filter, visibility, and Team Select work completed on 2026-12-16.

It consolidates the owner decisions, runtime proof, regressions, superseded policies,
current exact source, generated-profile dependency, validation evidence, and remaining
work. Read this before changing mode-aware aim behavior.

## Scope and invariants

- Project scope remains private offline/LAN research and play with consenting participants.
- Do not add anti-cheat bypass, evasion, concealment, anti-detection, or public-matchmaking support.
- Generated offsets remain owned by `c4retro/Cs2Dumper`.
- Exact-build/module-fingerprint validation remains fail-closed.
- FOV remains 01..25 with acquisition-only semantics.
- Head remains the owner-proven target semantic.
- MMB lock semantics and v6 guarded in-process acquisition must not be casually rewritten.
- Existing unrelated ESP/Misc features must remain unaffected.
- CI/build success is not a substitute for owner runtime validation.

## Current exact FLUX candidate

Repository:

`c4retro/Flux-Production`

Branch:

`feature/aim-team-select-policy-v7`

Exact commit:

`9a204f510edf0ec2d53c9daaa8946ed658d0184a`

Exact packaged source ZIP:

`FLUX-aim-team-select-policy-v7-9a204f510edf0ec2d53c9daaa8946ed658d0184a.zip`

ZIP SHA-256:

`e6feb7d401398bc86f8bd224f2d09bc2d93ae0d57a64e090922c07ccda5f849c`

Package provenance was verified to contain:

```text
repository=c4retro/Flux-Production
commit=9a204f510edf0ec2d53c9daaa8946ed658d0184a
branch=feature/aim-team-select-policy-v7
```

ZIP integrity check: PASS.

Validation on the exact candidate:

- repository/source integrity: PASS;
- UI lock: PASS;
- portable regression: 142/142 PASS;
- game tests: 37/37 PASS;
- Windows Release x64: PASS;
- exact-source package: PASS;
- package provenance: PASS.

This is a **candidate**, not a frozen owner-tested checkpoint.

## Matching Dumper / runtime profile

Repository:

`c4retro/Cs2Dumper`

Mode-profile branch:

`feature/aim-mode-profile-v1`

Exact Dumper commit:

`d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`

Strict FLUX runtime profile size:

`84 entries`

The mode work added:

`C_CSGameRules.m_pGameModeRules`

The user can keep using the already-generated matching 84-entry `offsets.json` for the
current v7 candidate. No Dumper rerun is required unless the game build/profile changes.

## Owner-proven game-mode identities

The F8 read-only game-mode probe was tested in-game on the exact supported build.

### Deathmatch

Owner screenshot/probe result:

```text
CLASS=DEATHMATCH
VTABLE_RVA=0x1B04D28
RTTI=.?AVCCSGameModeRules_Deathmatch@@
```

Interpretation:

- positively identified as Deathmatch / FFA for the current supported build;
- every valid non-local player is treated as hostile by runtime aim semantics.

### Casual

Owner screenshot/probe result:

```text
CLASS=NOOP
VTABLE_RVA=0x1B04A98
RTTI=.?AVCCSGameModeRules_Noop@@
```

Interpretation:

- positively identified as Casual / team mode for the current supported build;
- do not generalize `NOOP` to every future/custom mode without new owner proof.

## Current owner-approved Aimbot menu behavior

This supersedes all earlier Aim Players policy drafts.

### Casual

```text
Aimbot
  Team Select
    ENEMY
    TEAM
```

Rules:

- Team Select is enabled.
- Only ENEMY and TEAM are exposed.
- ALL is removed from the Casual Aimbot menu.
- Switching cycles directly ENEMY <-> TEAM.
- ENEMY is the effective default/fallback.
- A legacy persisted Aim value of ALL is treated as ENEMY while Casual is active.
- Stored value compatibility is preserved internally:
  - 0 = ENEMY
  - 1 = legacy ALL
  - 2 = TEAM

Important: the current menu/policy implementation is correct, but Casual TEAM targeting
is **not yet owner-runtime-correct** because teammate visibility still lacks a proven LOS signal.

### Deathmatch

```text
Aimbot
  Team Select   [greyed out]
```

Rules:

- Team Select remains visible.
- It is disabled/non-selectable.
- No ENEMY / TEAM / ALL value is displayed.
- Runtime automatically uses ALL-player semantics internally because Deathmatch is FFA.
- The temporary Deathmatch override does not overwrite the stored selection used outside DM.

### Unknown / custom / workshop

- Do not assume unknown means team mode.
- Unknown may be FFA.
- Preserve existing stored semantics until the mode is positively classified.
- Do not silently force ENEMY merely because the mode is unknown.

## Current ESP player-filter behavior

The latest Aimbot Team Select v7 change did **not** redesign the ESP selector.

Inherited current policy:

### Deathmatch

- ESP Players is forced to ALL.
- ESP Players is greyed/locked.

### Casual

ESP Players remains selectable with:

- ALL
- TEAM
- ENEMY

ESP stored values remain:

- 0 = ALL
- 1 = ENEMY
- 2 = TEAM

Do not accidentally apply the Aimbot ENEMY/TEAM-only rule to ESP unless the owner explicitly
changes the ESP policy.

## Visibility evidence

### Enemy visibility: proven mapping

Earlier F7 owner proof on the exact supported build established the local spotted-mask mapping.

Visible enemy target:

```text
SPOTTED=1
BIT[L]=0
BIT[L-1]=1
```

Same locked enemy behind a solid wall:

```text
SPOTTED=0
BIT[L]=0
BIT[L-1]=0
```

Current enemy visibility enforcement therefore uses:

- generated `EntitySpottedState_t.m_bSpottedByMask`;
- owner-observed local-controller bit mapping `controller slot - 1`.

This remains the proven enemy path.

### Casual teammate visibility: disproven spotted-state path

Owner tested the **same Casual teammate** in two states:

1. clearly visible;
2. same teammate occluded behind a solid wall.

Both states reported:

```text
T=4 L=1
SPOTTED=0
MASK=00000000:00000000
BIT[L]=0
BIT[L-1]=0
```

Conclusion:

- `m_bSpotted` is not a usable teammate LOS signal in Casual;
- `m_bSpottedByMask` local-controller bits are not a usable teammate LOS signal in Casual;
- the enemy-proven spotted-mask path must not be reused for TEAM visibility.

This directly explains the owner-observed v5 behavior:

- TEAM found same-team candidates but rejected them at visibility;
- ALL appeared enemy-only because enemy candidates could pass the proven enemy visibility gate while teammates could not.

Do **not** "fix" TEAM by disabling wall checks. That would reintroduce through-wall teammate aim.

## Movement / acquisition stall regression

Owner runtime symptom on the v5 filter candidate:

- approaching groups of bots could make movement feel frozen/stuck;
- firing still worked;
- TEAM did not lock teammates;
- ALL behaved effectively like enemy-only in Casual.

Diagnosis:

- failed TEAM/ALL acquisition repeatedly entered the expensive bounded 64-slot acquisition path;
- with no visibility-approved teammate, failed acquisition could repeat at the normal 8 ms cadence;
- around several bots this created unnecessary scan pressure.

Short-term hotfix:

- healthy locked-target tracking remains 8 ms;
- failed acquisition backs off to 24 ms.

The current v7 source contains this hotfix:

```text
locked target      -> 8 ms
failed acquisition -> 24 ms
```

The hotfix reduces repeated failed-scan pressure. It does **not** solve teammate visibility.

Relevant hotfix package checkpoint:

- branch: `fix/aim-casual-filter-stall-v6`
- package head: `ed350b2bb749191fac1e04294e7132cfcf10298f`
- packaged source SHA-256:
  `da6c063349adecfa5d0c1450ea1d62c1fd1a1462edb3b20b75f3c62de34eb7bb`

The current v7 branch inherited this cadence change.

## Runtime-failed / superseded candidates

Do not treat older mode/filter packages as current production candidates merely because CI passed.

### Mode-policy v1

Initial interpretation:

- Casual forced ENEMY / selector disabled;
- Deathmatch selector enabled.

Superseded.

### Mode-policy v2

Intermediate interpretation:

- all known modes locked.

Superseded.

### Mode-policy v3

Intermediate interpretation:

- DM locked to displayed ENEMY;
- Casual selectable.

Superseded.

### Mode-policy v4

Intermediate interpretation:

- DM locked to ALL;
- Casual ENEMY/ALL selectable.

Superseded.

### Player-filter v5

Added true Aim TEAM state and mode-aware ESP filtering.

Exact final v5 candidate:

`c2a9fec2ae449741e4e550c2e0272dafeb6368f5`

CI/build status:

- source/UI PASS;
- portable 140/140 PASS;
- game tests 37/37 PASS;
- Windows Release x64 PASS.

Owner runtime status:

**FAILED / NOT ACCEPTED**

Reasons:

- Casual TEAM did not lock teammates;
- Casual ALL effectively behaved enemy-only;
- movement/stall symptom appeared around bots.

The failure was runtime-semantic, not a CI/build failure.

### Stall hotfix v6

Reduced failed-acquisition scan cadence from 8 ms to 24 ms while preserving 8 ms locked tracking.

This is inherited by v7.

### Aimbot Team Select v7

Current candidate:

`9a204f510edf0ec2d53c9daaa8946ed658d0184a`

Current purpose:

- simplify Casual Aimbot choices to ENEMY / TEAM;
- disable and blank Team Select in DM;
- preserve automatic ALL semantics in DM;
- preserve stall hotfix;
- keep teammate visibility as explicitly unresolved work.

## Key source checkpoints

- Rock-solid pre-aim owner-tested FLUX checkpoint:
  `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`
- Aim acquisition performance v6:
  `602418ec2571bf9942fb9ff29545646292c6afa6`
- Visibility probe:
  `c9bd80396cf60c674c0abc5ce8cddeaed7dd0830`
- Visibility enforcement v7 code candidate:
  `ca6a529c6ed08ced2db1add0a68367ad04a5a763`
- Mode probe corrected source:
  `d05cf049d1c96f4b1b61eae56e5d58900de91a03`
- Matching 84-entry Dumper:
  `d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`
- Player-filter v5 runtime-failed candidate:
  `c2a9fec2ae449741e4e550c2e0272dafeb6368f5`
- Stall-hotfix v6 package head:
  `ed350b2bb749191fac1e04294e7132cfcf10298f`
- Current Team Select v7 candidate:
  `9a204f510edf0ec2d53c9daaa8946ed658d0184a`

## Current diagnostics

### F7

Visibility probe.

Use only as a diagnostic. It has already proven:

- enemy local spotted-mask mapping;
- Casual teammate spotted-state is unusable for LOS.

### F8

Game-mode probe.

Current owner-proven identities:

- DEATHMATCH -> `CCSGameModeRules_Deathmatch`
- Casual -> `CCSGameModeRules_Noop`

The production mode policy samples mode automatically; F8 is not required for normal mode behavior.

## Next safe technical step

The unresolved blocker is **teammate line of sight in Casual**.

Required sequence:

1. Do not change the current enemy spotted-mask visibility path.
2. Do not disable TEAM visibility checks.
3. Build a read-only teammate LOS mechanism/probe.
4. Prefer a bounded direct client-side trace/raycast or another independently proven LOS signal.
5. Validate the same teammate:
   - clearly visible;
   - behind a solid wall.
6. Only after the owner proves visible vs occluded behavior should the TEAM runtime path use it.
7. Retest:
   - Casual ENEMY locks enemies only;
   - Casual TEAM locks teammates only;
   - neither mode aims through solid walls;
   - DM remains automatic all-player FFA behavior;
   - no movement stall near groups of bots.
8. Only then consider freezing a new owner-tested checkpoint.

## Current owner test expectations

For the v7 menu-policy candidate:

### Casual

- Aimbot row says `Team Select`.
- Only ENEMY and TEAM cycle.
- ALL is absent.
- TEAM is expected to remain functionally limited until teammate LOS is implemented.
- ENEMY should continue using the proven enemy visibility path.

### Deathmatch

- Team Select is visible but greyed.
- No value is displayed on the row.
- It cannot be selected/changed.
- Runtime automatically targets all valid non-local players.

### Performance

- Failed acquisition should no longer hammer the full scan at 8 ms.
- Locked target tracking remains 8 ms.
- If the movement-stall symptom persists even with the 24 ms failed-acquisition backoff,
  treat it as a separate performance regression and profile before changing targeting logic again.

## Documentation precedence

For aim mode/filter work, use this order:

1. `docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md`
2. `docs/AIM_TEAM_SELECT_POLICY_V7.md`
3. `docs/PROJECT_NOTEBOOK.md`
4. historical policy documents only for decision history.

Older policy documents are historical evidence and may intentionally contradict the current v7 policy.
