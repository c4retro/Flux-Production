# FLUX Full Project Handoff — 2026-12-16

## Purpose

This is the canonical full handoff for the FLUX project as of December 16, 2026.

It supersedes the older aim-mode-only handoff as the first recovery document for the
current research state. It does **not** replace the immutable owner-tested baseline.
Instead, it records the complete path from the stable production foundation through the
current aim experiments, including owner-proven behavior, CI-only candidates, failed
runtime experiments, parked work, and the exact defects that must be investigated next.

The most important evidence rule remains:

> CI/build success is not owner runtime validation.

The current aim branch is **build-clean but owner-runtime rejected for aim quality**.

---

# 1. Project scope and hard boundary

FLUX is for private, offline/LAN, `-insecure` CS2 research and play with consenting
participants.

Do not add:

- anti-cheat bypass;
- anti-detection/evasion;
- stealth/concealment;
- VAC bypass;
- public-matchmaking support.

The current work intentionally assumes a private research environment.

---

# 2. Authoritative repositories and source discipline

## FLUX

Repository:

`c4retro/Flux-Production`

Production solution:

`FLUX.sln`

Exactly two production projects are permitted:

1. `Flux_DLL/Flux_DLL.vcxproj`
2. `Injector/Injector.vcxproj`

Do not restore retired production trees such as:

- `FLUX_Research`
- `Injector_EXE`
- `Flux_Launcher_GUI`
- `StandaloneTest`
- alternate/nested production solutions.

## Cs2Dumper

Repository:

`c4retro/Cs2Dumper`

The Dumper owns build-specific discovery and FLUX profile generation.

Protected flow:

```text
c4retro/Cs2Dumper
  -> native discovery
  -> output\offsets.json
  -> strict FLUX profile builder
  -> output\flux\offsets.json
  -> FLUX runtime offsets.json
  -> exact Steam build/module fingerprint checks
  -> runtime
```

No embedded competing dumper, historical fallback profile, hidden manual fallback, or
second current-build source should be added.

The project rule remains:

**Capture broadly, promote narrowly.**

---

# 3. Immutable frozen baseline

The immutable owner-tested recovery checkpoint remains:

- branch: `checkpoint/2026-12-13-skittles-tuned-tested`
- exact commit: `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`

Owner-tested at that checkpoint:

- ESP;
- Bunny Hop;
- Skittles;
- native Injector;
- native Cs2Dumper/profile flow;
- exact-build/module-fingerprint compatibility;
- menu/config/runtime integration.

Tested game identity:

- Source build: `14201`
- Steam build: `27215354`

This checkpoint must never be moved or silently redefined.

Repository cleanup and later research branches do not alter the meaning of this frozen
baseline.

---

# 4. Current project status at a glance

## Stable production/regression reference

Frozen baseline:

`8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`

## Strong later owner-tested regression point

Diagnostic checkpoint:

`fab4d8f8515aab4d338447586fb10fc295616161`

Owner reported:

- existing ESP: PASS;
- Players=ALL missing-Box regression: PASS;
- Bunny Hop: PASS;
- Skittles: PASS;
- No Flash: PASS;
- No Smoke: PASS;
- F6 semantic probe toggle: PASS;
- performance recovery after F6 OFF: PASS.

This is a useful later regression reference even though it is not the immutable frozen
production checkpoint.

## First live Aim Head runtime milestone

Owner-tested code:

`1c318d9175100d3059c579ce172f721cffc9824b`

Owner result:

- MMB held;
- one frozen visible enemy;
- exact Phoenix/SAS model gate;
- semantic Head target;
- view snapped directly to the enemy Head;
- release behavior worked.

This is the first owner-proven live AimAssist milestone.

## Current aim research source

Current code branch before this documentation-only branch:

`fix/recoil-safe-cap-lock-v4`

Current exact source head:

`909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

CI/build result on exact source:

- source/project integrity: PASS;
- UI lock audit: PASS;
- portable regression: 145/145 PASS;
- game regressions: 37/37 PASS;
- Windows Release x64: PASS;
- exact-source package: PASS.

GitHub Actions run:

`49903643378`

Exact package artifact:

`FLUX-recoil-safe-cap-lock-v4-909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

Known packaged source SHA-256:

`9ebbdada75c69004403a1adaf495297d2c93d8548da37dc80597bba664bc96d5`

### Current owner runtime verdict

**NOT ACCEPTED / AIM QUALITY FAILURE**

Latest owner observations:

- firing does not always snap to the target on the first shot;
- some shots/locks bias toward the chest rather than staying on Head;
- overall firing behavior feels inconsistent and “just bad”;
- aim timing, spread, recoil, and lock behavior need a dedicated deep-dive rather than
  more incremental guess-and-check tuning.

The current v4 branch is therefore a research candidate only.

Do not call it owner-runtime validated.

---

# 5. Runtime-profile state and an important recovery nuance

The repository's tracked root `offsets.json` is not the full current aim research
profile. It reflects the older stable tracked baseline.

The aim-mode work used a separately generated strict Dumper profile with:

- Source build `14201`;
- Steam build `27215354`;
- 84 strict runtime entries for the mode/visibility-era candidate;
- generated by `c4retro/Cs2Dumper`.

Matching documented Dumper commit for the 84-entry mode profile:

`d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`

The owner already generated/copied the matching runtime profile during the aim work.
Do not infer current aim capability from the tracked 70-entry root file alone.

The abandoned teammate-LOS experiment briefly expanded a Dumper profile to 87 entries,
but that experimental trace dependency path is **not part of the current v4 aim branch**.

---

# 6. Core production features and their current evidence

## ESP

Owner-tested working.

Important work completed before aim:

- shared snapshot architecture;
- bounded/cached reads;
- viewport clipping;
- distance scaling;
- weapon presentation;
- armor/name support;
- staggered slower metadata refresh;
- missing-Box regression investigation and fix.

Useful later diagnostic checkpoint:

`fab4d8f8515aab4d338447586fb10fc295616161`

Owner regression result: PASS.

## Bunny Hop

Owner-tested working and preserved through later aim work.

The generated-profile architecture is preserved; no hardcoded production fallback
should be introduced.

## Skittles

Owner-tested working.

December 13 tuning:

- darker static world tint approved;
- initial one-time material application/settle expected;
- earlier sustained performance concern resolved;
- owner reported clean full regression.

Frozen baseline contains the accepted Skittles implementation.

## No Flash

Owner-tested working.

Implementation promoted the reflected:

`C_CSPlayerPawnBase.m_flFlashMaxAlpha`

Runtime changes only the visual maximum-alpha path after exact-build/local-pawn checks.
Flash duration/timing is not the intended mechanism.

## No Smoke

Development history matters because it is a model for failure isolation.

### v1

Runtime failed.

Removed/superseded.

### v2

Moved to a render-hook-oriented smoke suppression path.

Runtime still failed.

A separate profile parser defect also occurred during this work and was fixed without
misdiagnosing the runtime smoke mechanism.

### v3

Scene-object gate targeting the current scene draw path for
`CSmokeVolumeSceneObjectDesc`.

Owner-tested PASS by the December 15 diagnostic regression cycle.

Preserved checkpoint:

`c17f13a476e968b16da643489d2939cf3d5edbc4`

Do not resurrect v1/v2 as hidden fallbacks.

---

# 7. Recovery/provenance infrastructure completed

The project gained a formal evidence/recovery system during December 14.

Completed work includes:

- machine-readable `docs/PROJECT_STATE.json`;
- `docs/OPERATING_PROTOCOL.md`;
- advisory project-state verification;
- optional recovery capsule tooling;
- exact-source package provenance;
- repository/source integrity audits;
- UI lock audit;
- branch/checkpoint discipline.

Important rule:

Recovery/provenance checks are advisory and must never block normal owner build,
packaging, or runtime.

Evidence ladder:

1. discovered/captured;
2. candidate;
3. promotion-ready;
4. CI/build validated;
5. owner runtime validated;
6. frozen checkpoint.

Do not skip levels.

---

# 8. Aim research foundation — December 14

## Semantic bones/hitboxes

A bounded semantic vocabulary and validation layer was added.

Work included:

- semantic bone vocabulary;
- semantic capture contract;
- semantic proof plan;
- model/hitbox validation;
- exact-build/exact-model binding;
- deterministic target-selection math.

Key commits:

- semantic foundation: `e7f28442aca8d7ed3800bc09fc69e0124619b705`
- explicit bindings: `cab3b400685cdff3944ddca6671842f3ab89f1f9`
- semantic validation: `92704d3c1289a7b651cc24b1b06bbebcae62b454`
- Aim Math v1: `957fba42be0f7bdea0fa7cb2cac6f1ad87b38387`
- deterministic targeting: `752e2dea58428ad5764b2db927cd41c1a0e28b27`
- bounded runtime acquisition: `419cce3755aceda87a92de11212ae63aa1bdf1ba`
- exact model binding: `b22d6b29164c7503b203c22d09c13bf0e7efff50`

## F6 semantic bone probe

A read-only semantic/index probe was added to prove model-specific bone indices before
allowing live aim writes.

The original probe caused severe slowdown and noisy/trailing labels.

It was optimized through:

- one bounded contiguous bone-buffer read;
- lower world-state refresh rate;
- per-frame projection from cached world positions;
- target-stable crosshair-focused selection;
- F6 ON/OFF control;
- probe state reset on transitions.

Owner reported:

- F6 ON/OFF works;
- performance returns to normal when disabled;
- existing features remained functional.

---

# 9. Owner-proven semantic mappings

Owner-observed exact model evidence:

## Phoenix T

Model:

`agents/models/tm_phoenix/tm_phoenix.vmdl`

Observed:

- Head = 7
- Neck = 12
- Upper chest = 34
- Center chest = 4
- Pelvis = 20
- Left upper leg = 79
- Right upper leg = 75

## SAS CT

Model:

`agents/models/ctm_sas/ctm_sas.vmdl`

Observed:

- Head = 7
- Neck = 12
- Upper chest = 34
- Center chest = 3
- Pelvis = 20
- Left upper leg = 87
- Right upper leg = 82

Only unambiguous semantics were promoted.

The live AimAssist path intentionally uses:

**Head = raw source index 7**

The current chest-behavior problem is therefore not explained by a deliberate switch
from Head to a chest bone. The semantic Head binding itself remains unchanged.

---

# 10. First live Aim Head — December 15

Branch:

`feature/aim-head-v1`

Owner-tested code:

`1c318d9175100d3059c579ce172f721cffc9824b`

Initial constraints:

- exact Source/Steam build;
- exact Phoenix/SAS model identity;
- enemy-only;
- Head-only;
- MMB hold;
- initial fixed acquisition cone;
- no smoothing;
- no Auto Fire;
- no Triggerbot;
- no recoil compensation;
- no spread manipulation;
- no target persistence at the earliest checkpoint.

Owner result:

**PASS**

The view snapped directly to the validated enemy Head.

This checkpoint proves the basic chain:

```text
exact build
-> exact model
-> semantic Head binding
-> target acquisition
-> deterministic desired angle
-> bounded view-angle write
```

That basic Head path is the most important known-good aim reference.

---

# 11. FOV and acquisition performance evolution

## FOV v1

Live FOV exposed.

Owner found:

- Head aim still worked;
- holding MMB caused severe lag.

## Performance v2

Acquisition moved off the render thread.

Production FOV was temporarily constrained while performance was investigated.

## FOV v3

Owner requested 1..25.

Result:

- FOV range 01..25;
- full acquisition still expensive;
- short-lived target cache introduced.

## Aim Lock v4

Key change:

- FOV became acquisition-only;
- once a valid target was acquired, target lock persisted until invalid/release;
- fast-track locked reads avoided repeatedly scanning all 64 slots;
- redundant angle writes were skipped.

Owner result:

- persistent lock worked;
- aim remained functional;
- held aim still had some performance concerns.

Key commit:

`f41b71465801ea6565ff4a29f137855cd3d2bc54`

## v5/v6 acquisition work

Added:

- player policy;
- guarded in-process reads;
- further write-pressure reduction;
- bounded failed-acquisition cadence.

This work became the base for visibility and mode-aware aim.

---

# 12. Enemy visibility proof — December 16

F7 read-only visibility probe established the current enemy visibility semantics.

Visible enemy:

```text
SPOTTED=1
BIT[L]=0
BIT[L-1]=1
```

Same enemy behind solid wall:

```text
SPOTTED=0
BIT[L]=0
BIT[L-1]=0
```

Promoted production mapping:

- generated `EntitySpottedState_t.m_bSpottedByMask`;
- local controller bit = `controller slot - 1`.

Visibility-enforcement candidate:

`ca6a529c6ed08ced2db1add0a68367ad04a5a763`

Enemy acquisition requires the owner-proven visibility bit.

This enemy visibility path remains one of the strongest runtime-proven components of the
aim system.

---

# 13. Game-mode proof and Team Select policy

F8 read-only mode probe established:

## Deathmatch

```text
CLASS=DEATHMATCH
VTABLE_RVA=0x1B04D28
RTTI=.?AVCCSGameModeRules_Deathmatch@@
```

## Casual

```text
CLASS=NOOP
VTABLE_RVA=0x1B04A98
RTTI=.?AVCCSGameModeRules_Noop@@
```

Current accepted policy from Team Select v7:

### Casual

Aimbot Team Select exposes:

- ENEMY
- TEAM

Legacy ALL is not exposed for Aimbot in Casual.

### Deathmatch

Team Select is visible but greyed/blank.

Runtime uses automatic ALL-player FFA semantics.

Exact v7 candidate:

`9a204f510edf0ec2d53c9daaa8946ed658d0184a`

CI/build:

- 142/142 portable PASS;
- 37/37 game PASS;
- Windows Release x64 PASS.

---

# 14. Casual teammate visibility and parked TEAM targeting

Owner tested the same Casual teammate:

1. visible;
2. behind a solid wall.

Both states produced:

```text
T=4 L=1
SPOTTED=0
MASK=00000000:00000000
BIT[L]=0
BIT[L-1]=0
```

Conclusion:

The enemy spotted-mask mechanism is not a valid teammate LOS signal in Casual.

TEAM targeting therefore could not be safely completed using the existing visibility
path.

A direct teammate LOS/F9 research path was attempted later.

It ran into unresolved `InitTraceEntitiesOnly` discovery/runtime issues.

Because the feature only existed to support teammate targeting in Casual, the owner
decided to park it.

Current decision:

**Casual TEAM LOS work is deferred.**

Do not disable visibility checks merely to make teammate aim appear functional.

---

# 15. Aim Key — LMB / MMB / CTRL

Branch lineage introduced a separate persisted Aim Key:

- LMB
- MMB
- CTRL

Default:

**LMB**

Runtime mapping:

- LMB -> `VK_LBUTTON`
- MMB -> `VK_MBUTTON`
- CTRL -> `VK_CONTROL`

The legacy/future Fire Key setting remains separate.

Exact build-clean candidate:

`2527cae534b73a5d560c655ba89eae8c6e0c6ece`

Validation:

- 142/142 portable PASS;
- 37/37 game PASS;
- Windows Release x64 PASS.

Owner runtime observation:

- key selection worked;
- switching default to LMB exposed a serious timing/accuracy problem;
- MMB had previously allowed aim acquisition before firing;
- LMB fires at the same moment AimAssist becomes active.

This observation triggered the prewarm work.

---

# 16. LMB prewarm / fast-lock work

Goal:

Move expensive target acquisition before the click while keeping key-up behavior
read-only.

Prewarm v1:

- warm visible Head target while key is UP;
- no view-angle write until Aim Key is pressed;
- immediate worker wake on key transition;
- active locked cadence reduced;
- warm target refreshed periodically.

Key code commit:

`e575d1076e1eaf716a67767f7919e12236010bdc`

Build/package head:

`22ec5e0f3637f63d3b241f11aec3498eef0390bd`

Owner result:

- better than the first LMB version;
- still not fast/accurate enough.

This proved that first-shot timing is a real subsystem and should not be treated as a
simple hotkey change.

---

# 17. Aimbot master switch, spatial pruning, and closest-first targeting

Production Aimbot row became a real Boolean control:

- 1 = ON
- 0 = OFF
- default = ON

Spatial optimization was added before expensive model/bone work.

Coarse early rejection:

- wrong team for active policy;
- farther than 4096 world units;
- more than +/-45 degrees horizontally from current view.

Final selection still uses the real Head/FOV/visibility gates.

Production target ranking changed to:

1. closest valid world-space distance;
2. lower angular error as tiebreaker;
3. stable slot/id as final deterministic tiebreaker.

Scheduler at this stage:

- active locked: 1 ms;
- active no-lock reacquire: 4 ms;
- warm locked: 3 ms;
- warm no-lock: 8 ms;
- best warm target refresh: 16 ms.

Exact build-clean spatial candidate:

`d281ed19baab4a8f6641e5417fc647465d5201a1`

Validation:

- 143/143 portable PASS;
- 37/37 game PASS;
- Windows Release x64 PASS.

This reduced wasted work but did not by itself solve first-shot accuracy.

---

# 18. No Spread / No Recoil experiment history

## v1 combined experiment

Exact build-clean candidate:

`0fe4499f8bf86c8280091bfb0ace578e8f14fb65`

Validation:

- 144/144 portable PASS;
- 37/37 game PASS;
- Windows Release x64 PASS.

### No Spread v1 design

Attempted to use the engine-owned:

`weapon_accuracy_nospread`

through `VEngineCvar007`.

Owner runtime result:

**FAILED**

Selecting No Spread froze the game.

Decision:

- production No Spread was immediately fail-closed;
- the row became non-interactive;
- runtime request is forced OFF;
- the v1 CVar path is not treated as a working mechanism.

Do not retry it blindly.

### No Recoil v1 design

Used:

`C_CSPlayerPawn.m_pAimPunchServices`

and:

`CCSPlayer_AimPunchServices.m_predictableBaseAngle`

with approximately 2.0x angle compensation.

Owner result:

- no obvious useful effect.

This triggered broader recoil-source investigation.

---

# 19. Aim recovery + recoil v2

Exact handoff head:

`7faebdd8e8b234eb4cd91ce09b5619b18ce58a29`

## Recoil v2

Attempted source order:

1. camera view punch;
2. unpredictable base angle;
3. predictable base angle.

## Aim Lock v11

Owner had reported:

- aim could lock;
- moving the mouse could cause a noticeable delay before lock returned.

Diagnosis:

A single enemy visibility-bit miss destroyed the hot lock and forced a fresh full
acquisition.

v11 added visibility hysteresis:

- 200 ms write grace;
- retained target up to 1000 ms;
- if visibility returned, fast tracking resumed without a 64-slot reacquisition.

Owner result:

- recovery improved;
- lock still felt somewhat odd/sticky;
- recoil still needed work.

---

# 20. Recoil Head Anchor v3

Exact head:

`4d86328536e2644b56cbea7acc3a91e65d5bc15a`

Owner had reported chest bias.

Diagnosis:

Camera view punch should not have been treated as interchangeable with AimPunch for
direct steering.

v3 changed source priority to:

1. unpredictable base angle;
2. predictable base angle.

Camera view punch was removed as the primary steering source.

Recoil scale increased:

`2.00 -> 2.25`

A vertical Head floor was added.

Owner runtime result:

- Head target returned;
- enabling No Recoil could pitch the view violently upward, described as aiming toward
  the sky.

Root cause:

v3 used:

`abs(punchPitch) * 2.25`

A negative/noisy pitch therefore became a positive upward correction.

---

# 21. Recoil Safe Cap + Aim Lock v12

Current exact source head:

`909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

## Recoil v4 design

Scale:

`2.35`

Safety policy:

- only positive AimPunch pitch contributes vertically;
- negative pitch is ignored vertically;
- vertical correction capped at 4 degrees per application;
- yaw correction capped to +/-4 degrees;
- AimPunch samples above 10 degrees on either axis are rejected;
- raw semantic Head solution remains the vertical floor.

## Aim Lock v12

Visibility hysteresis reduced:

- write grace: 120 ms;
- retained target: 400 ms.

Additional stale-lock behavior:

If local visibility is missing and angular error moves outside the configured
acquisition FOV, FLUX drops the stale retained target and performs closest-first
reacquisition in the same worker pass.

## CI/build result

PASS:

- 145/145 portable;
- 37/37 game regressions;
- source integrity;
- UI lock;
- Windows Release x64;
- exact-source package.

## Latest owner runtime result

**FAILED / NOT ACCEPTED**

Reported behavior:

- firing does not consistently snap on the first shot;
- some engagements go to chest instead of Head;
- behavior feels inconsistent;
- incremental recoil/lock tuning is no longer considered sufficient.

This is the current stopping point.

---

# 22. Current known-good aim facts

These should be treated as anchors during the next investigation.

## Proven

- exact Source/Steam build gating works;
- exact Phoenix/SAS model identity works;
- Head raw source index 7 was owner-observed;
- first Aim Head v1 could snap directly to Head;
- deterministic angle math can produce the desired Head angle;
- direct bounded view-angle writes can work;
- F7 enemy visibility mapping is owner-proven;
- LMB/MMB/CTRL input selection works;
- Aimbot ON/OFF plumbing is build-validated;
- closest-first/spatial pruning is build-validated;
- current tests prove the intended math contracts, but not real firing timing.

## Not proven enough

- exact relationship between Aim Key edge, weapon fire, game input processing and the
  first view-angle write;
- whether the prewarm target/desired angle is fresh enough on the exact firing tick;
- whether recoil compensation is being applied to the correct aim state at the correct
  time;
- whether AimPunch values are pre-shot, same-tick, or post-shot relative to the direct
  view-angle write;
- how spread/inaccuracy evolves across the exact shot sequence;
- whether current visibility hysteresis interacts with mouse input in a way that
  preserves a stale target too long;
- whether distance-first selection is desirable at the instant of a first shot when
  another target is more centered;
- whether the Head world position used for the first shot is sampled at the right
  simulation/render time;
- whether the 1 ms worker cadence actually maps to meaningful game-tick timing.

These are deep-dive questions, not tuning-slider questions.

---

# 23. No Spread current status

**Disabled / fail-closed / unresolved**

Do not describe No Spread as working.

Known failed mechanism:

- `VEngineCvar007` / `weapon_accuracy_nospread` v1 path;
- owner observed game freeze when selecting it.

The current production candidate forces this path OFF.

Future No Spread research should begin with diagnostics and controlled offline tests,
not by re-enabling the failed setter.

Potential future categories to investigate include:

- exact server/client ownership of the CVar in the owner test mode;
- whether a server-side private-session setting is safer than an in-process client CVar
  mutation;
- current weapon inaccuracy/spread accessors already discoverable by the Dumper;
- deterministic shot-seed behavior only if exact-build semantics can be proven;
- whether “No Spread” should be treated as a session/server setup feature rather than a
  per-frame AimAssist feature.

No implementation should be promoted until owner runtime proof exists.

---

# 24. Diagnostics/hotkeys preserved

## F6

Semantic bone/index probe.

Use only as a read-only diagnostic.

Owner-proven useful behavior:

- toggle works;
- performance returns to normal after OFF;
- produced the Phoenix/SAS semantic evidence.

## F7

Enemy visibility probe.

Established the current spotted-mask mapping.

## F8

Game-mode RTTI probe.

Established current Casual/Deathmatch identities.

## F9

Experimental teammate LOS probe.

Parked.

The trace/InitTrace experiment never reached the required owner proof and is unrelated to
the current enemy aim-quality problem.

---

# 25. Failed and parked mechanisms that must stay documented

## Failed

- No Smoke v1;
- No Smoke v2;
- Casual teammate spotted-state LOS;
- initial TEAM/ALL Casual targeting behavior;
- No Spread VEngineCvar007 v1 runtime path;
- camera-view-punch-first recoil steering;
- v3 absolute-value vertical recoil correction.

## Parked

- Casual teammate TEAM targeting;
- direct teammate LOS / F9 trace work;
- InitTraceEntitiesOnly discovery work.

## Not yet enabled

- Auto Fire;
- Triggerbot runtime behavior;
- smoothing;
- broader target-bone choices;
- working No Spread.

Do not quietly restore failed paths as fallbacks.

---

# 26. Current aim menu intent

Current production/research Aimbot section conceptually contains:

- Aimbot: 0/1
- Aim Key: LMB / MMB / CTRL
- FOV: 01..25
- Team Select according to proven game-mode policy
- No Recoil: experimental
- No Spread: visible/persisted history but production path fail-closed

Not active as production behavior:

- Bone selector;
- Auto Fire;
- Triggerbot;
- Smoothing.

The GUI should not be redesigned while the aim runtime is under investigation.

---

# 27. Current performance architecture

Current AimAssist architecture includes:

- worker-thread acquisition rather than render-thread full scans;
- guarded in-process reads;
- prewarm target while Aim Key is up;
- no angle writes during warm-only mode;
- immediate worker wake on Aim Key edge;
- 1 ms active locked scheduler;
- 4 ms active no-lock reacquisition scheduler;
- 3 ms warm locked scheduler;
- 8 ms warm no-lock acquisition scheduler;
- 16 ms warm best-target refresh;
- early team/distance/yaw pruning;
- 4096-unit max acquisition/tracking distance;
- +/-45 degree coarse horizontal candidate gate;
- closest-first target ranking;
- exact-model Head binding;
- enemy visibility gate;
- active-lock visibility hysteresis.

Important:

These timer values are scheduling intentions, not proof that writes occur at the ideal
CS2 command/simulation tick.

That distinction is central to the upcoming deep dive.

---

# 28. Why the next step must be a deep dive

The current symptoms show that the remaining problem crosses subsystem boundaries.

Observed failures include:

- first shot sometimes occurs before a correct Head snap;
- chest bias appears intermittently;
- recoil tuning can destabilize the Head solution;
- lock retention/reacquisition can feel inconsistent;
- spread remains unresolved;
- CI math tests are green while owner runtime behavior is poor.

Therefore the next work should **not** start with another arbitrary recoil multiplier or
another timer reduction.

The next phase should instrument and separate:

1. Aim Key transition timing;
2. target acquisition timing;
3. warm-target age;
4. Head position sample age;
5. desired-angle calculation time;
6. first view-angle write time;
7. weapon fire state / shots-fired transition;
8. recoil sample timing and source;
9. recoil-compensated angle;
10. visibility state changes;
11. target-lock changes;
12. weapon inaccuracy/spread state.

The goal is to build a timeline for one shot rather than guessing from final screen
behavior.

---

# 29. Planned aim deep-dive sequence

This section records the intended next investigation but does not claim it has been
performed yet.

## Phase A — establish clean baselines

Test separate modes:

1. AimAssist ON, No Recoil OFF, single tap;
2. AimAssist ON, No Recoil OFF, held fire;
3. AimAssist ON, No Recoil ON, single tap;
4. AimAssist ON, No Recoil ON, held fire;
5. MMB as Aim Key versus LMB as Aim Key.

Use one frozen enemy first.

Do not test multiple bots until single-target timing is understood.

## Phase B — instrument first-shot timing

Add read-only timestamps/counters around:

- LMB edge observed by FLUX;
- warm target identity;
- warm target age;
- current target Head sample;
- worker wake;
- desired angle ready;
- first angle write;
- shot counter/fire state change;
- recoil source/sample;
- visibility state.

The purpose is to answer:

**Does the first bullet happen before FLUX has applied the intended Head angle?**

## Phase C — separate target-selection quality from firing timing

Freeze target selection and record:

- raw Head desired angle;
- applied angle before recoil;
- final applied angle after recoil;
- current game view angles;
- target stable ID;
- distance/angular error.

If raw Head desired angle is correct but final applied angle is chest-biased, recoil or
write timing is responsible.

If raw Head desired angle itself is wrong, investigate sample freshness/bone position.

## Phase D — recoil semantics

Do not tune multiplier first.

Determine:

- which AimPunch source moves during a real burst;
- sign convention;
- value units;
- timing relative to shot counter;
- whether the direct view-angle write already includes some camera/punch contribution;
- whether compensation should use current punch, previous punch delta, or shot-indexed
  punch.

Only then choose a scale.

## Phase E — spread/inaccuracy

Keep No Spread fail-closed while measuring.

Investigate current exact-build:

- weapon `GetSpread`;
- weapon `GetInaccuracy`;
- recoil index / shots fired;
- private-server setting ownership;
- shot randomness/seed only if necessary.

Do not re-enable the freezing CVar path without a new isolated proof.

## Phase F — lock behavior

Measure lock transitions rather than tuning retention blindly.

Record:

- retained target ID;
- visibility bit;
- angular error;
- FOV;
- reason for drop;
- reason for reacquire;
- reacquisition duration.

Then tune hysteresis from real evidence.

---

# 30. Current validation discipline

For every candidate:

1. source/project audit;
2. repository hygiene audit;
3. UI lock audit;
4. portable regressions;
5. game regressions;
6. Windows Release x64 build;
7. exact-source package/provenance;
8. owner private/offline runtime test.

A feature is not “working” until step 8 passes.

---

# 31. Current recovery read order

For future recovery, read:

1. `docs/PROJECT_STATE.json`
2. `docs/OPERATING_PROTOCOL.md`
3. `docs/HANDOFF_2026-12-16_FULL_PROJECT_STATE.md`
4. `docs/RECOIL_SAFE_CAP_LOCK_V4.md`
5. `docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md`
6. `docs/HANDOFF_2026-12-13_ROCK_SOLID.md`
7. `docs/PROJECT_NOTEBOOK.md`
8. `AGENTS.md`
9. `RETURN_TO_CHATGPT.md`

Do not recover by choosing the newest-looking feature branch.

---

# 32. Key branch/commit map

## Frozen production/regression

- owner-tested frozen baseline:
  `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`
- diagnostic/full-feature owner regression:
  `fab4d8f8515aab4d338447586fb10fc295616161`

## Aim foundations

- bounded aim runtime acquisition:
  `419cce3755aceda87a92de11212ae63aa1bdf1ba`
- exact model semantic binding:
  `b22d6b29164c7503b203c22d09c13bf0e7efff50`
- first live Aim Head owner PASS:
  `1c318d9175100d3059c579ce172f721cffc9824b`
- persistent/FOV acquisition-only lock:
  `f41b71465801ea6565ff4a29f137855cd3d2bc54`
- enemy visibility enforcement:
  `ca6a529c6ed08ced2db1add0a68367ad04a5a763`
- Team Select v7:
  `9a204f510edf0ec2d53c9daaa8946ed658d0184a`

## Current aim-quality lineage

- Aim Key:
  `2527cae534b73a5d560c655ba89eae8c6e0c6ece`
- Prewarm fast lock:
  `22ec5e0f3637f63d3b241f11aec3498eef0390bd`
- spatial/closest-first:
  `d281ed19baab4a8f6641e5417fc647465d5201a1`
- No Recoil/No Spread v1:
  `0fe4499f8bf86c8280091bfb0ace578e8f14fb65`
- aim recovery/recoil v2:
  `7faebdd8e8b234eb4cd91ce09b5619b18ce58a29`
- recoil Head-anchor v3:
  `4d86328536e2644b56cbea7acc3a91e65d5bc15a`
- recoil-safe/lock v4:
  `909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

---

# 33. Current owner decisions

The following owner decisions should be treated as current:

- quality over speed;
- documentation/provenance remain critical;
- preserve known-good baselines;
- GitHub is the source of truth;
- private/offline scope only;
- do not redesign the menu without explicit request;
- Casual teammate targeting is parked;
- No Spread v1 is rejected because it froze the game;
- current aim quality is rejected despite green CI;
- next work is a deep technical investigation of timing, spread, recoil and lock behavior,
  not another superficial tuning pass.

---

# 34. Exact current stopping point

Current code under investigation:

`fix/recoil-safe-cap-lock-v4@909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

Current build status:

**CI/build clean**

Current owner runtime status:

**FAILED / NOT ACCEPTED**

Current symptoms:

- intermittent failure to snap on first shot;
- intermittent chest bias;
- aim behavior feels inconsistent;
- recoil/spread/timing interactions are not yet understood.

No further aim behavior should be promoted until the deep-dive instrumentation establishes
a reliable single-shot timeline.

This document is the handoff boundary before that investigation begins.
