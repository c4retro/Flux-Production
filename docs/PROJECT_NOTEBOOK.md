# FLUX Project Notebook

> # MANDATORY: DO NOT UNDER ANY CIRCUMSTANCES CHANGE THE FLOW OF THE OFFSET SYSTEM.
>
> The established offset flow is a protected project invariant. New discovery, capture, diagnostics, research output, catalogs, or feature support must be additive and must sit beside or after the existing flow unless the owner explicitly authorizes a redesign.

## Project scope and intent

- FLUX is a **private, insecure, offline/LAN research project**.
- It is not intended to harm, steal from, interfere with, or target anyone.
- The project is for offline/private research and play with consenting participants.
- **Live offsets obtained by the dumper are not to be modified, suppressed, locked out, or replaced simply because they are live/current values.** Preserve the observed output and provenance.
- No VAC2, VAC, or other anti-cheat bypass/evasion work is needed or wanted.
- Do not add stealth, concealment, anti-cheat bypass, anti-detection, or evasion features.
- The focus is local research, diagnostics, reverse-engineering study, and private offline/LAN gameplay.

Living notes for FLUX development. This file is intentionally informal and current. Use the dated production handoff for frozen recovery facts; use this notebook for active ideas, decisions, pending tests, and feature planning.

## Current working baseline

- Active production repository: `c4retro/Flux-Production`
- Canonical local workspace: `C:\Users\chadh\Desktop\Flux`
- Current owner-tested recovery checkpoint: `checkpoint/2026-12-13-skittles-tuned-tested`
- Exact owner-tested runtime source commit: `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`
- Fully working owner-tested feature set: ESP, Bunny Hop, and Skittles
- Injector and native Cs2Dumper/profile pipeline were verified in the same test cycle
- Skittles approved behavior: about a one-second settle before the tint appears, a very small temporary FPS dip during the one-time material pass, then normal sustained performance
- Current tested generated profile: source build `14201`, Steam build `27215354`
- The source-hygiene cleanup changes repository metadata, packaging, stale historical files, and the tracked generated profile; it does not change the owner-tested runtime feature code
- Historical repository `c4retro/Flux` is archive/history only

## Non-negotiable offset-flow invariant

Do not change the established profile flow casually:

```text
Cs2Dumper
  -> output\offsets.json
  -> schema/interface extraction
  -> existing FLUX profile builder
  -> output\flux\offsets.json
  -> copy to C:\Users\chadh\Desktop\Flux\offsets.json
  -> exact build/module-fingerprint validation
  -> FLUX runtime
```

Anything experimental or broader should sit beside or after this pipeline. Do not silently add fallback offsets or manual current-build values.

## Cs2Dumper verified max-capture state

Repository: `c4retro/Cs2Dumper`

Verified development branch:
- `feature/max-capture-snapshot`

Verified December 13, 2026 test:
- owner-built current Dumper source successfully
- `FLUX_PROFILE_EXPORT=PASS`
- `FLUX_BINDING=PASS`
- `MAX_CAPTURE=PASS`
- generated profile identified source build `14201` / Steam build `27215354`
- supplied max-capture snapshot passed archive-integrity review
- snapshot recorded 163 loaded/hashed modules, 1,046 schema classes, 8,625 typed schema fields, 111 interfaces, and 33 focused offset candidates
- snapshot explicitly preserved `offset_flow_unchanged=true` and `read_only=true`
- owner rebuilt and runtime-tested FLUX with the generated profile successfully

The protected profile flow remains unchanged. Do not copy snapshot catalogs directly into FLUX runtime behavior. Snapshot data remains archive/reference/research material until individual candidates are deliberately validated.

## Feature-first dumper planning

Before further expanding the dumper, define the FLUX feature roadmap.

For every desired feature, map:

```text
feature
-> runtime data required
-> already captured?
-> reflected schema candidate?
-> new signature/interface/registry discovery needed?
-> max-capture catalog needed?
-> runtime semantic validation needed?
```

Then perform one deliberate dumper expansion instead of adding one-off captures repeatedly.

## Aiming-related capture needs already identified

### Skeleton / model / hitbox
- model identity
- skeleton
- bone names
- bone count
- bone parent relationships
- bone indices
- hitbox sets
- hitbox names / IDs
- hitbox-to-bone mapping
- hitbox bounds when trustworthy

Current FLUX profile already carries `CSkeletonInstance.m_modelState`, `CModelState.m_hModel`, and a derived `CModelState.bone_array` candidate at `+0x80`, intentionally unverified.

Goal: reduce reliance on magic bone indices and preserve enough model structure to target semantic locations such as head/chest after validation.

### Visibility / target validity candidates
- spotted
- visible
- occlusion
- smoke
- flash
- visibility state

Do not guess field semantics. Discover, preserve, then verify.

### Recoil / aim state
- aim punch
- view punch
- shots fired
- recoil index
- recoil history/cache
- accuracy penalty
- spread
- inaccuracy

### Weapon state
- weapon type
- range
- zoom level
- scoped state
- spread / inaccuracy
- cycle time
- next attack / fire readiness

### Player / controller state candidates
- money
- ping
- helmet
- defuser
- scoped
- flash duration / flash state
- observer mode / observer target
- shots fired
- duck state
- velocity
- ground state

### Grenade / smoke / tracer capture needs
For the planned Nade / Flash / Smoke / Tracer visuals and No Flash / No Smoke behavior, preserve candidates around:
- grenade/projectile entity classes and handles
- projectile type / item identity
- projectile origin and velocity
- thrower/owner handles
- detonation / lifetime / spawn-time state where exposed
- flashbang projectile/state and player flash duration/state
- smoke projectile/state, smoke effect timing, and relevant smoke/material/particle candidates
- weapon-fire / bullet-impact / shot-event candidates useful for tracer visualization
- game-event catalogs if trustworthy
- material/particle/render interfaces relevant to smoke suppression or world effects

Do not assume exact field names or semantics. Capture and catalog candidates first, then runtime-verify them.

### Deeper future capture ideas
- reliable schema field type names
- class size/alignment
- game-event catalog
- ConVar catalog
- weapon/entity metadata catalogs
- additional engine registries

## FLUX Lab concept

Working name: **FLUX Lab**

Purpose:
- combine Dumper, Probe, and Diagnostic into one developer/research utility
- keep each engine modular
- Probe + Diagnostic run concurrently
- main UI parses output into a clean dashboard
- optional raw Console window mirrors the same event/output stream

### UI direction
- dark charcoal / black
- minimal
- restrained red accents
- no unnecessary panel borders
- spacing and typography do most of the separation
- green reserved for success/completion
- `c4retro.com` bottom-right
- FLUX Lab uses a distinct X-style identity/icon rather than the injector syringe identity
- buttons along the bottom

Expected bottom controls:
- Run Dumper
- Run Probe + Diagnostic
- Stop
- Console
- Open Output

### Console behavior
- separate optional console window, not permanently embedded in main dashboard
- raw real-time output from Dumper / Probe / Diagnostic
- source-tagged lines such as `[DUMPER]`, `[PROBE]`, `[DIAG]`
- main dashboard continues consuming the same stream
- console can close without stopping the job
- likely controls: Clear, Auto-scroll, Copy, Save Log

## Injector design decisions

### Window
- preserve current size
- fixed-size
- no mouse resize
- no maximize
- title bar only needs minimize + close

### Main logo
- no shield
- syringe-based FLUX logo
- transparent around artwork
- artwork blends directly into window background
- no image border/frame
- embed the image in `FluxInjector.exe` as a resource

### Status text
- `Waiting for CS2`
- `Found CS2`
- `Injecting`
- `Ready!`

Color: white for all intermediate states; green only for `Ready!`.

### App icon
Use the approved FLUX Injector icon concept as the executable icon and embed proper Windows multi-size ICO resources.

## Feature wishlist

This is the current intended FLUX feature ceiling. Keep it focused; do not add extra controls merely because they are possible.

### Aimbot
- [ ] Aimbot
- [ ] Auto Fire
- [ ] Triggerbot
- [ ] FOV
- [ ] Smoothing
- [ ] Sensitivity
- [ ] Aim Radius
- [ ] Show Radius
- [ ] Target Bone:
  - Head
  - Neck
  - Chest
  - Dick
  - Leg
- [ ] Visibility Check
- [ ] Team Check / Enemy Only
- [ ] Aim Key / Hold Key
- [ ] No Spread
- [ ] No Recoil

#### Aimbot control semantics
- **FOV** is the target-acquisition limit.
- **Aim Radius** is intended as part of the smoothing behavior, not as a duplicate acquisition FOV. Treat it as the radius/zone used by the smoothing behavior and keep its implementation distinct from FOV.
- **Show Radius** draws the Aim Radius visualization.
- **Triggerbot** is part of the intended feature ceiling. Prefer a validated trace/target check plus existing team/health and weapon-readiness data rather than introducing an unexplained crosshair magic offset.
- The deliberately unserious bone label **Dick** is intentional UI wording; do not silently rename it to a clinical label.
- Bone choices should resolve through validated model/skeleton/hitbox data where practical rather than relying forever on unexplained magic bone indices.

### ESP / visual
- [ ] Box
- [ ] Weapon
- [ ] Name
- [ ] Health
- [ ] Armor
- [ ] Nade
- [ ] Flash
- [ ] Smoke
- [ ] Tracer

### Misc
- [x] Bunny Hop
- [ ] Skittles
- [ ] No Flash
- [ ] No Smoke

#### Skittles historical definition
Recovered from the historical repository document `docs/research/MILESTONE_V030_VISUAL_DEVELOPMENT.md` at commit `53ef4f1a5d17a132334adb13081e66f1d7c87f0c`.

Skittles means:
- static muted rainbow **world tint**
- not player coloring
- 0 = normal
- 1 = static color effect
- no speed control
- no strength control
- no cycling
- no animation
- world texture details remain visible
- player art, ESP annotations, and menu colors remain unaffected

The historical design placed Skittles under Misc after Bunny Hop. Preserve the behavior definition even if the final menu ordering changes.

### Advanced
Implement only after the core Aimbot / ESP / Misc feature set is stable and tested.
- [ ] Anti Aim
- [ ] Resolver

These are last-phase research features because they may require broader animation, angle, timing, and network-state capture/validation.

### Config
- [ ] Save
- [ ] Load

### Diagnostics / research
- [ ] FLUX Lab
- [ ] Dumper + Probe + Diagnostic integration
- [ ] Optional raw console view

### Quality-of-life / UI
- [ ] Injector visual refresh
- [ ] FLUX Lab UI

## FLUX in-game menu decisions

### Menu input capture
- Current runtime polls menu/profile keys with `GetAsyncKeyState`; those keys are not consumed, so CS2 can respond to the same keyboard/mouse input while the FLUX menu is open.
- Observed example: typing `H` while naming/saving a profile also triggered CS2's left-hand weapon binding.
- Desired behavior: when the FLUX menu or Save/Load dialog is open, FLUX should capture the relevant keyboard and mouse input so gameplay does not react to it.
- When the menu is closed, FLUX must immediately stop consuming normal gameplay input.
- Keep only the controls needed to operate/close the menu and the deliberate shutdown shortcut active while input capture is engaged.
- Implement this as an isolated menu-input change; do not alter the offset system or unrelated runtime features.

- Only show controls for features that are actually implemented and usable.
- Do not display placeholder rows, inactive future features, or misleading disabled entries for work that has not shipped yet.
- Remove the outer rounded menu border/outline. Keep the dark panel body and clean spacing without the heavy frame.
- Remove the Theme setting entirely. A theme picker is unnecessary for a utility menu intended to be configured, saved, closed, and ignored during play.
- Save and Load remain important because the intended workflow is: configure once, save, close the menu, play.
- Future features should appear in the menu only when their implementation and required runtime dependencies are ready for testing.

## Decision log

### 2026-12-13 Max-capture runtime test
- Cs2Dumper branch: `feature/max-capture-snapshot`
- Configuration observed: **Debug | x64**
- Attached successfully to CS2; 163 modules observed.
- Steam build ID: `27215354`
- `FLUX_PROFILE_EXPORT=PASS`
- `FLUX_BINDING=PASS`
- `MAX_CAPTURE=PASS`
- Dumper exit code: `0`
- Snapshot archive generated successfully.
- This proves the dumper-side max-capture runtime path in Debug x64 for the observed build.
- FLUX rebuild and normal private/offline regression subsequently **PASS** per owner report.
- **Release | x64** remains desirable as the final build-configuration confirmation because the planned test procedure called for Release.

### 2026-12-13
- Full FLUX regression after max-capture offsets: **PASS** (owner-reported).
- Newly observed menu-input issue: while FLUX menu/profile dialog is open, keyboard/mouse input still reaches CS2; add isolated input capture/suppression for menu-open state.
- Locked the initial FLUX feature set: Aimbot, ESP, Misc, Advanced, Save/Load.
- Locked target bone UI labels: Head, Neck, Chest, Dick, Leg.
- Clarified Aim Radius as a smoothing-related radius/zone, distinct from acquisition FOV; Show Radius visualizes it.
- Recovered and preserved the historical Skittles definition from the archived repository.
- Agreed Anti Aim and Resolver come last, after the core feature set is stable.
- Chose feature-first planning before further dumper expansion.
- Locked future max-capture focus around skeleton/hitbox, visibility, recoil, and weapon state.
- Chose working utility name **FLUX Lab**.
- Chose optional separate Console window for raw output while preserving parsed dashboard UI.
- Locked injector fixed-size behavior, minimize + close only.
- Locked injector status text and green-only-on-`Ready!` behavior.
- Locked new injector main logo direction: syringe + FLUX, no shield.
- Agreed to keep detailed notes in this GitHub notebook.
- Menu will hide all unimplemented/future features instead of showing inactive placeholders.
- Removed Theme from the intended menu design.
- Removed the outer menu border/outline from the intended visual design.
- Reaffirmed Save/Load as the intended configure-save-close workflow.
- Added Nade, Flash, Smoke, and Tracer to the planned ESP/visual feature set.
- Added No Flash and No Smoke to Misc.
- Added grenade/projectile, flash/smoke-state, shot-event, and material/particle capture needs to the future max-capture plan.

## Menu input cleanup candidate

### 2026-12-13 Release x64 menu-cleanup build
- Branch: `fix/menu-input-cleanup`
- Candidate head: `eab8f0b43f62662981bda316a25413f5829dea45`
- Configuration: **Release | x64**
- `Flux_DLL`: rebuild succeeded
- `Injector`: rebuild succeeded
- Final Visual Studio result: **2 succeeded, 0 failed, 0 skipped**
- Build time reported by owner: 15.284 seconds
- Runtime regression remains pending.


Branch: `fix/menu-input-cleanup`

Scope:
- capture/suppress gameplay keyboard, mouse, and raw-input messages while the FLUX menu is visible
- keep Insert dedicated to FLUX menu toggle
- restore normal game input immediately when the menu closes
- remove the full-panel outer border while keeping the existing dark rounded body and selected-row treatment
- remove Theme from the in-game menu
- hide unimplemented feature rows and empty headings/separators in production
- preserve future rows in the model/UI-test plumbing so they can appear when their capabilities are actually implemented
- retain legacy `accent_color` profile compatibility without exposing Theme in the menu

Protection / audit:
- `offsets.json` unchanged from main
- `src/game/OffsetManager.cpp` unchanged from main
- `src/game/OffsetManager.h` unchanged from main
- GitHub UI-lock workflow PASS after refreshing the stale lock manifest for the current production tree
- no merge until local Windows build and private/offline runtime regression pass

Runtime test checklist:
1. Build `fix/menu-input-cleanup`.
2. Open FLUX and confirm only implemented rows are visible.
3. Confirm the outer menu border is gone and the existing FLUX visual style remains.
4. Confirm Theme is absent.
5. With menu closed, verify normal CS2 keyboard and mouse input.
6. With menu open, verify movement, firing, weapon binds, mouse movement/clicks, and other gameplay binds do not react.
7. Open Save Profile and type letters/numbers/space/backspace; verify the profile name edits while CS2 does not react to those keys.
8. Close the menu and verify gameplay input returns immediately.
9. Re-test ESP, Players filter, Bunny Hop, Save, and Load.
10. Watch for FPS loss, stutter, focus problems, or shutdown/teardown problems.

### 2026-12-13 Profile dialog placement refinement
- Owner approved mockup with Save/Load dialogs docked beside the main FLUX menu.
- Dialog anchor changed from `x=464, y=645` to `x=432, y=34`.
- Position is derived from the current main-menu geometry: `40 + 376 + 16 = 432`, so the dialog sits 16 px to the right and shares the menu top edge.
- Full Save/Load dialog outer outline removed.
- Internal input-field and selection outlines retained for readability.
- Dialog palette fixed to the retired-Theme neutral white/gray FLUX palette.
- Runtime/build regression pending.

### Injector lifecycle refinement
- Desired behavior: when the tracked `cs2.exe` process exits, the FLUX Injector should close automatically.
- Reason: the injector is easy to leave open after a play session.
- Scope: lifecycle/UX only; do not change injection behavior, offset flow, or runtime feature logic.
- Keep existing fixed-size injector behavior and status model intact.
- Implementation should monitor the already-tracked CS2 process handle/PID and exit the injector cleanly when that process terminates.

### Menu cleanup status
- Owner considers the FLUX menu work wrapped.
- Approved final direction:
  - borderless main menu body
  - only implemented rows shown
  - empty sections hidden
  - Theme removed
  - Save/Load dialogs docked beside the menu
  - Save/Load dialog outer borders removed
  - existing FLUX font, spacing, header, divider, selection treatment, and general visual identity preserved
  - gameplay input captured while menu/dialog is open and restored when closed
- Treat this UI as locked unless a real runtime defect requires a targeted change.
- Next major work item: final Cs2Dumper expansion for the full planned feature set.

### 2026-12-13 Combined-source owner runtime test and Skittles follow-up
- Owner built the verified current Cs2Dumper, FLUX DLL, and Injector sources successfully.
- Owner reported the combined runtime as otherwise perfect: current Injector/UI source was correct, ESP adjustments behaved correctly, and the current FLUX baseline remained stable.
- Skittles was functional but appeared lighter than the owner's remembered historical look and was observed to cost approximately 20 FPS.
- Supplied Injector evidence confirmed the guarded current `flux.dll` load, file fingerprint match, DX11 renderer readiness, first menu frame, and clean Injector shutdown with the CS2 session.
- Supplied core profile and max-capture snapshot both identify source build `14201` / Steam build `27215354`.
- Snapshot archive integrity was checked successfully. Manifest reports 163 loaded/hashed modules, 1,046 schema classes, 8,625 typed schema fields, 111 interfaces, and 33 focused offset candidates. The manifest explicitly records `offset_flow_unchanged=true`, `read_only=true`, and candidate-only focused catalogs.
- Follow-up branch `fix/skittles-dark-performance-2026-12-13` starts from exact tested combined-source commit `164c499932c19dfae60cccffa6d8c0fd123c0927`.
- Skittles follow-up changes are intentionally isolated: darken the static seven-hue world palette and stop unconditional two-second full material-table rescans. Material count is polled at a lower frequency and a full reapply is triggered only after the material table changes and settles; failed applies retry slowly.
- Build/runtime validation of this Skittles follow-up: **PASS (owner-tested, 2026-12-13)**.
- Owner reports the revised Skittles appearance is approved, the earlier performance issue is gone, and the full test was clean with no observed regressions.
- Exact tested Skittles-tuned source commit: `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`.
- Freeze this tested source separately before any further feature work.

### 2026-12-13 Rock-solid FLUX baseline milestone
- FLUX now has a stable, owner-tested production base with a small set of fully working features rather than a broad set of half-finished ones.
- Known-good tested feature set: ESP, Bunny Hop, and Skittles, with the current Injector and native Cs2Dumper/profile pipeline also verified in the same test cycle.
- Skittles now uses the approved darker static world tint. On enable, it may take roughly a second to settle and can cause a very small temporary FPS dip while the one-time material pass applies; performance returns to normal after a few seconds with no sustained issue observed.
- Owner reports the complete current build is clean and stable with no observed regressions.
- Frozen known-good source checkpoint: `checkpoint/2026-12-13-skittles-tuned-tested`, exact tested source commit `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`.
- Treat this checkpoint as the recovery baseline for future feature work. New features should be added incrementally and tested against this baseline before promotion.


### 2026-12-13 Dedicated menu profile `saves` folder
- Owner finalized the named menu-profile storage layout: every Save operation writes one JSON file under a dedicated `saves\` folder beside the FLUX binaries.
- Candidate branch: `fix/profile-saves-folder-2026-12-13`.
- Example Release layout:
  - `bin\x64\Release\FluxInjector.exe`
  - `bin\x64\Release\flux.dll`
  - `bin\x64\Release\settings.json`
  - `bin\x64\Release\offsets.json`
  - `bin\x64\Release\saves\myprofile.json`
- The `saves` folder is created automatically by the existing atomic config writer on the first named save.
- Each profile name maps to its own `<name>.json` file. Load and Delete enumerate/use only that same `saves\` directory.
- No named menu profile is written into the output root.
- Offset flow, Injector behavior, ESP, Bunny Hop, Skittles, renderer, and menu layout are unchanged.
- Added unit coverage verifying two differently named profiles create two separate JSON files in `saves\`, that the folder is created automatically, that profiles do not leak into the output root, and that a saved profile loads back correctly.
- Owner build/runtime validation remains pending.


### 2026-12-13 No Flash / No Smoke implementation candidate
- FLUX candidate branch: `feature/no-flash-no-smoke-2026-12-13`, based on the current `saves\`/embedded-logo candidate rather than the frozen checkpoint directly.
- Matching Cs2Dumper branch: `feature/no-flash-no-smoke-profile-2026-12-13`, based on exact final-capture package commit `18b0423bdf8ab2aed8c505ad5984159a2326b6c2`.
- Snapshot evidence used for candidate selection came from the owner-tested final-capture v2 snapshot for source build `14201` / Steam build `27215354`.
- No Flash promotes only reflected `C_CSPlayerPawnBase.m_flFlashMaxAlpha` into the normal FLUX profile. Runtime writes only that visual maximum-alpha field after exact build/fingerprint and local-pawn health/life-state checks. Flash duration/timing is left untouched.
- No Smoke promotes only the observed `Source2EngineToClient001` interface candidate. Runtime resolves the named interface through engine2 `CreateInterface`, cross-checks it against the generated candidate, validates the current command vtable entry inside engine2 `.text`, and can dispatch only the fixed SmokeVolumeObject hide/restore commands.
- No generic game-memory writer or arbitrary console-command interface was added.
- Old 70-entry profiles fail closed and leave both features unavailable; the updated Dumper profile is required.
- Runtime keeps suppression-only frames off the normal backbuffer/overlay setup path to avoid unnecessary sustained rendering cost.
- Source-invariant CI passes on intermediate FLUX commits. Dumper exporter and final Windows/runtime validation remain pending at this entry.
- Required runtime test order: updated Dumper -> copy only `output\flux\offsets.json` -> rebuild FLUX -> test No Flash -> test No Smoke -> test each OFF restore -> regression ESP/Bunny Hop/Skittles/Save-Load -> check FPS/stutter/shutdown.


### 2026-12-13 No Smoke v1 runtime failure -> v2 render-hook replacement
- Owner runtime result: No Smoke v1 failed.
- The failed v1 path used the generated `Source2EngineToClient001` candidate plus fixed `sc_setclassflags SmokeVolumeObject` command dispatch.
- That command/interface path has been removed from the candidate rather than retained as a fallback.
- No Smoke v2 now depends on generated `client.RenderSmokes`, discovered by Cs2Dumper from a unique executable-section signature in the exact observed `client.dll`.
- FLUX verifies the RVA is inside the exact matched client `.text` section, installs one MinHook detour on that renderer, calls the original while OFF, and skips only the smoke render call while ON.
- No projectile, voxel, smoke timing, or console/cheat-permission state is modified.
- No Flash implementation is unchanged by the No Smoke v2 correction.
- Matching Dumper branch remains `feature/no-flash-no-smoke-profile-2026-12-13`; matching FLUX branch remains `feature/no-flash-no-smoke-2026-12-13`.
- Windows/MSVC Release x64 CI was added to both candidate branches before the next owner runtime test.


### 2026-12-13 No Smoke v2 profile parser correction
- Owner runtime screenshot showed `ESP / missing core offset definitions` immediately after following the normal updated-Dumper -> FLUX profile-copy workflow.
- Root cause was a FLUX profile-contract bug introduced by No Smoke v2, not owner procedure.
- Cs2Dumper correctly exported `client.RenderSmokes` with `data_type="function"`, but FLUX's strict offsets parser did not yet accept the `function` data type. The parser rejected the whole profile before ESP could consume otherwise-valid core definitions.
- FLUX now has an explicit `DataType::Function`, accepts `data_type="function"`, treats it as an x64 code-address-sized type, and has a regression test proving a function module RVA parses without weakening rejection of unknown types.
- Both production projects now copy root `offsets.json` to the output directory on every build instead of relying on `SkipUnchangedFiles`, eliminating stale-profile survival through timestamp heuristics.
- No Flash and No Smoke v2 runtime logic are otherwise unchanged by this correction.


### 2026-12-13 No Smoke v2 runtime failure -> v3 scene-object gate
- Owner runtime result: all tested candidate features worked except No Smoke v2.
- No Flash remained working; ESP/Bunny Hop/Skittles/profile behavior were not implicated.
- Investigation against current Source 2 tooling confirmed the six-argument `RenderSmokes` signature was correct, but that function is used for smoke color/constant-buffer work rather than the actual scene-object hide gate.
- The v2 `client.RenderSmokes` dependency and detour were removed.
- No Smoke v3 now targets the current scene draw path used to classify `CSmokeVolumeSceneObjectDesc`.
- Updated Cs2Dumper discovers:
  - unique `scenesystem.dll` `Scene.DrawSceneData` RVA
  - `CSmokeVolumeSceneObjectDesc` vtable through read-only MSVC RTTI
  - explicit current scene layout offsets for `CBaseSceneData.sceneObject` and `CSceneObject.m_pDesc`
  - reflected `m_flLastSmokeOverlayAlpha`
- `scenesystem.dll` was added to the generated profile module binding and runtime fingerprint observation.
- FLUX v3 skips only scene-data calls whose descriptor vtable matches the generated smoke-volume descriptor, while separately suppressing only the local smoke overlay alpha.
- No smoke projectile state, voxel state, smoke timing, console command, or cheat-permission path is modified.
- Updated generated profile size is 76 entries.
- Candidate remains pending owner Windows/runtime validation.


### 2026-12-14 Broad Cs2Dumper feature-foundation milestone
- Matching Cs2Dumper branch: `feature/no-flash-no-smoke-profile-2026-12-13`.
- Exact validated Dumper source head: `f78516e692c9898b3fd4d1a0e9047fba87a24d97`.
- Final-head portable FLUX-profile/foundation exporter test: **PASS**.
- Final-head Windows MSVC Release x64 Dumper build: **PASS**.
- The protected offset flow remains unchanged. The Dumper now emits three deliberately separate data tiers:
  1. strict runtime `output\flux\offsets.json` — current No Smoke v3 candidate remains 76 runtime-consumed entries;
  2. candidate-only `output\flux\feature_foundation.json` — 163 explicit roadmap dependencies plus a machine-readable feature-to-dependency matrix;
  3. full `output\snapshot\` max-capture material — broad raw discovery and focused catalogs.
- The feature foundation now preserves roadmap data for entity identity, semantic aiming/bones/hitboxes, visibility/trace, weapon runtime, recoil, grenade/flash/smoke visuals, tracer/bullet state, input/usercmd/subtick research, Weapon VData, game events, animation/controller/layer state, and the interfaces/functions that feed those systems.
- Candidate-only unique signature discovery was added for the high-value roadmap functions/globals rather than promoting them directly into FLUX runtime. This includes bone/hitbox helpers, trace functions/manager, CreateMove/user-command access, view-angle helpers, Weapon VData/inaccuracy/spread helpers, aim-punch/shoot-position helpers, game-event manager/listener paths, RNG/subtick helpers, and animation update/sequence candidates.
- Weapon VData foundation now preserves both reflected `C_BaseEntity.m_nSubclassID` and an explicit candidate `m_nSubclassID + 0x8` derived pointer, plus an independently discovered direct VData accessor candidate so the relationship can be cross-validated instead of assumed.
- Captured schema inheritance proves `C_CSPlayerPawn -> C_CSPlayerPawnBase -> C_BasePlayerPawn -> CBaseAnimGraph`; the foundation therefore preserves `CBaseAnimGraph.m_pMainGraphController`, useful graph-controller sequence/timing state, and the reflected `CAnimationLayer` layout for later Resolver validation.
- Max capture now attempts a bounded read-only installed-build game-event registry walk using a consensus `pGameEventManager` candidate and writes `snapshot\gameevents.json` with status/event count plus event IDs and typed fields when sanity checks pass.
- Max capture is now self-contained when FLUX artifact generation succeeds: it copies the strict runtime profile to `snapshot\flux_profile.json` and the broad foundation to `snapshot\feature_foundation.json`.
- Triggerbot was subsequently restored to the roadmap after the owner noticed it had been omitted. It is represented in the Dumper feature matrix using the existing visibility-trace, target-validity, weapon-readiness, and input foundations; no new speculative crosshair offset was added.
- Core rule remains: **capture broadly, promote narrowly**. A captured candidate means it was found on the exact installed build; it does not become a runtime dependency until its ABI/semantics are deliberately validated.


### 2026-12-14 Semantic Bones / Hitboxes v1 foundation
- Branch: `feature/semantic-bones-hitboxes-v1`, based exactly on owner-tested No Smoke v3 checkpoint `c17f13a476e968b16da643489d2939cf3d5edbc4`.
- This first pass is deliberately data-only and does not consume offsets, game memory, model pointers, or live runtime state.
- Added bounded semantic bone vocabulary for head/neck/chest/pelvis and bilateral arm/leg landmarks.
- Added validated semantic skeleton snapshots with explicit source-index identity and duplicate-index rejection.
- Added bounded hitbox descriptors for box/capsule geometry, semantic association, local bounds, radius validation, deterministic local-center calculation, and ID/semantic lookup.
- Added an explicit semantic binding table and fail-closed materialization step: validated source indices can be attached to semantic bones and converted from caller-supplied position arrays without guessing names or partially committing failed input.
- Hitboxes can now be cross-checked against the explicit semantic binding before downstream code accepts them.
- Added portable regression tests for naming/lookup, non-finite and invalid indices, duplicate source indices, hitbox bounds/radius validation, capacity, and deterministic center geometry.
- Offset/profile flow, ESP runtime, Injector, No Flash, No Smoke, Bunny Hop, Skittles, renderer, and menu are unchanged.
- Added pure metadata semantic validation for captured model skeletons: exact caller-supplied aliases, unique-match requirements, parent-index/cycle checks, and explicit ancestor constraints.
- Semantic resolution is atomic: ambiguous/missing/structurally invalid candidates never partially update the accepted binding.
- Added model-hitbox validation that verifies bone-index range and geometry, promotes only hitboxes attached to already-bound semantic bones, and keeps failure/capacity handling atomic.
- Added dedicated branch CI for sanitized + release portable tests and Windows Release x64 compilation so this foundation is checked beyond source-integrity audits.
- First CI compile exposed and isolated a source-patch serialization typo (literal `\\n` text in include/project entries); corrected without changing validator semantics.
- Follow-up CI showed the project XML was fixed but one C++ include-line escape remained; corrected that residue separately, again with no validator-logic change.
- Next promotion step is to feed exact captured model metadata into these validators and record which semantic mappings are proven for the observed build before any runtime consumer is allowed to depend on them.
- Final CI after the include/project serialization corrections:
  - source-integrity workflow: PASS
  - sanitized portable suite: 98/98 PASS
  - release portable suite: 98/98 PASS
  - Windows MSVC Release x64 solution build: PASS, 0 warnings, 0 errors
- Saved project/library artifacts were checked for real model semantic evidence. They preserve the current structural candidates but do not contain an exact bone-name/parent or hitbox-to-bone capture, so no real model mapping has been falsely promoted.
- Added `docs/SEMANTIC_MODEL_CAPTURE_CONTRACT.md` to lock the exact metadata/provenance format needed for the next observed-build proof step.


### 2026-12-14 Aim Math v1
- Branch: `feature/aim-math-v1`, based exactly on semantic-bones/hitboxes validated head `1c69204b4f36de672c106e6c7d4ef2efc7e2eadf`.
- Added a pure C++20 aim-math layer with no game-entity access, offsets, runtime hooks, input writes, or renderer dependency.
- Added world-point -> pitch/yaw conversion, shortest-path yaw normalization/delta, angular-distance calculation, explicit FOV and Aim Radius predicates, deterministic smoothing, world-distance calculation, and candidate scoring/ranking.
- Candidate ranking is deterministic: angular error first, then world distance, then stable ID.
- All mutation-style helpers are fail-closed/atomic: invalid geometry, smoothing, or FOV rejection leaves caller output unchanged.
- Existing menu FOV/Smoothing placeholders remain untouched and unavailable in production. This pass does not enable the Aimbot capability.
- Added dedicated sanitized/release portable CI and Windows Release x64 build validation for this branch.
- Aim Math v1 CI result:
  - source-integrity workflow: PASS
  - sanitized portable suite: 105/105 PASS
  - release portable suite: 105/105 PASS
  - Windows MSVC Release x64 solution build: PASS, 0 warnings, 0 errors

## Notes

Add anything here freely. This file is intentionally allowed to be messy while ideas are forming. Promote only tested, stable facts into the dated production handoff.


### 2026-12-14 Aim Target Selection v1 candidate
- Branch: `feature/aim-target-selection-v1`
- Base: validated Aim Math v1 head `ecd764abbdb699343b694678a0d8cb0069047f85`.
- Added a pure, read-only target-selection layer on top of `AimMath.h` and semantic skeleton data.
- Selection policy explicitly gates requested semantic bone, acquisition FOV, enemy-only filtering, visibility filtering, and alive state.
- Ranking remains deterministic: angular error first, world distance second, stable entity ID third.
- The selector performs no process-memory reads, no view-angle writes, no input synthesis, and no cross-frame target retention.
- Added atomic/fail-closed tests for filtering, requested-bone availability, relaxed team/visibility policy, deterministic ties, and malformed policy input.
- Added dedicated portable sanitized/release validation and Windows Release x64 build workflows for this branch.
- Next step after CI/build validation: wire a read-only runtime acquisition adapter that supplies local eye position/current view angles plus semantic enemy candidates to this selector. Do not enable menu controls or write view angles until that acquisition path is validated.


### 2026-12-14 Aim Runtime Acquisition v1 CI checkpoint
- FLUX branch: `feature/aim-runtime-acquisition-v1`.
- Profile-contract commit: `89e741887908ce0ce4e1405aaf2b780f62668fe8`.
- Acquisition commit: `419cce3755aceda87a92de11212ae63aa1bdf1ba`.
- Frozen CI checkpoint: `checkpoint/2026-12-14-aim-runtime-acquisition-ci` at `419cce3755aceda87a92de11212ae63aa1bdf1ba`.
- Matching Dumper candidate: `c4retro/Cs2Dumper:feature/aim-runtime-profile-v1` at `9e96b6a6fc4fa776b48dcd5bcf4cc2adbdc585a2`.
- Dumper candidate exports 79 strict-runtime profile entries, including `C_BaseModelEntity.m_vecViewOffset`, `CModelState.bone_joint_stride`, and `CModelState.bone_joint_position_offset`.
- Fixed the FLUX parser/manager contract so `layout_constant` values are build-bound data values and can never be promoted as process addresses.
- Added bounded read-only local eye/current-view acquisition and semantic-bone target snapshots.
- Bone reads require an explicit `SemanticBoneBinding`; no hard-coded or guessed semantic indices were introduced.
- Unknown visibility remains fail-closed. A policy with Visibility Check enabled selects no target until a separately validated visibility reader exists.
- Validation for exact acquisition commit `419cce3`:
  - source-integrity workflow: PASS
  - sanitized portable suite: PASS
  - release portable suite: PASS
  - Windows MSVC Release x64 solution build: PASS
- This is CI/build validation only, not owner runtime validation.
- The next live gate is to generate a fresh 79-entry profile with the matching Dumper branch and supply/prove an exact semantic model binding for the observed player model before enabling any aim-write path.


### 2026-12-14 Exact runtime model binding CI checkpoint
- FLUX candidate: `feature/aim-runtime-model-binding-v1` at `b22d6b29164c7503b203c22d09c13bf0e7efff50`.
- Frozen FLUX checkpoint: `checkpoint/2026-12-14-aim-runtime-model-binding-ci`.
- Matching Dumper candidate: `feature/aim-runtime-model-identity-v1` at `70d89e4b47fb6e8d73aea854c92e370f9e0054bd`.
- Frozen Dumper checkpoint: `checkpoint/2026-12-14-aim-runtime-model-identity-ci`.
- Strict generated runtime profile now contains 80 entries and includes `CModelState.m_ModelName` through normal schema extraction.
- FLUX reads the bounded live `.vmdl` model name and only accepts a semantic binding whose source build, Steam build, and exact model name match.
- Duplicate model proof entries are treated as ambiguous and rejected.
- Source invariants: PASS.
- Portable sanitized tests: PASS.
- Portable release tests: PASS.
- Windows MSVC Release x64 build: PASS.
- Dumper exporter validation: PASS.
- Dumper Windows MSVC Release x64 build: PASS.
- No view-angle write, input synthesis, firing behavior, visibility bypass, or anti-cheat behavior exists in this checkpoint.
- Remaining live gate: prove semantic source indices for the observed player model(s). Prior project records contain no exact head/neck/chest/etc. index mapping, so no mapping has been invented or promoted.


### 2026-12-14 Read-only aim bone semantic probe CI checkpoint
- Diagnostic branch: `feature/aim-bone-semantic-probe-v1`.
- Exact probe commit: `dc81f6c05393e9a063cc37f36af44574bed2388d`.
- Frozen probe checkpoint: `checkpoint/2026-12-14-aim-bone-semantic-probe-ci`.
- Required matching Dumper checkpoint: `checkpoint/2026-12-14-aim-runtime-model-identity-ci` at `70d89e4b47fb6e8d73aea854c92e370f9e0054bd`.
- Required generated strict-runtime profile size: 80 entries.
- Model-binding regression reference remains `checkpoint/2026-12-14-aim-runtime-model-binding-ci` at `b22d6b29164c7503b203c22d09c13bf0e7efff50`.
- Probe behavior: identify one living on-screen enemy; show exact bounded `.vmdl` model path; scan at most 128 source bone records; reject non-finite/implausible positions; project surviving positions; draw raw source indices.
- Raw probe results are observation only and can never auto-populate `SemanticBoneBinding`.
- Validation on exact probe commit:
  - source integrity: PASS
  - portable release regression: PASS
  - Windows MSVC Release x64 build: PASS
- The next owner action is a private/offline runtime pass using a fresh 80-entry profile. Record model path plus visible indices for Head, Neck, Chest, Pelvis and desired leg/lower-body target points.
- Only after that runtime evidence is recorded should a model-specific semantic binding be promoted and the aim application layer be enabled.


### 2026-12-14 Aim bone semantic probe performance correction
- Owner runtime observation on the first probe reported severe slowdown and visibly glitchy/trailing labels.
- Root causes identified in the diagnostic implementation:
  - one protected memory read was performed for each of up to 128 candidate bones,
  - already-projected screen coordinates were cached for 100 ms, so labels visibly lagged during camera motion.
- Corrected commit: `a107950f54282e43dca071397f67474d8bd45f2b`.
- Frozen optimized checkpoint: `checkpoint/2026-12-14-aim-bone-semantic-probe-optimized-ci`.
- Correction:
  - one bounded contiguous bone-buffer read per world snapshot,
  - world snapshot refresh at 4 Hz,
  - cached data is world-space only,
  - current view matrix is read and cached world points are re-projected every rendered frame.
- Validation on corrected commit:
  - source integrity: PASS
  - portable release regression: PASS
  - Windows MSVC Release x64 diagnostic build: PASS
- The older probe checkpoint remains historical evidence only and should not be used for further owner runtime testing.


### 2026-12-14 Aim bone probe menu/render correction
- Owner runtime test found the diagnostic labels appeared only while the FLUX menu was open.
- Root cause: the production integration intentionally skips the backbuffer render path when the menu is hidden and Box/Skittles are disabled. The diagnostic probe had not been added to that branch-only render decision.
- Corrected the diagnostic branch so the probe keeps the overlay render path alive with the menu closed.
- Reduced diagnostic draw load by retaining only plausible central-body bones within a bounded 34-unit horizontal radius and -4..92 vertical range from pawn origin.
- This filtering is diagnostic-only and does not change semantic proof, target selection, production ESP, or the frozen clean aim-runtime checkpoints.


## 2026-12-15 — ESP completeness follow-up after probe-v2 owner test
- Owner confirmed existing production features still work, F6 probe toggles correctly, and performance returns to normal when the probe is disabled.
- Owner observed two bots simultaneously while Players=ALL where one bot had a Box and the other did not.
- Test bundle provenance matched probe-v2 commit d4daca238f7d18ef92a2c3dbbcdf524dab0d322d and the exact 80-entry build-14201 / Steam-27215354 profile.
- Root-cause review found two deterministic ESP omission paths:
  1. the 1.8 ms read budget broke out of the bounded 64-slot core scan, allowing later slots to be skipped;
  2. projected players were rejected when the full computed rectangle crossed the viewport or exceeded 90% of screen height, even when part of the player remained visible.
- Fix: core player discovery now always visits the bounded 64 player slots; the 1.8 ms budget only suppresses optional slow name/weapon refresh work after it is exceeded.
- Fix: intersecting player boxes are clipped to the viewport instead of being discarded solely for partial visibility or close-up height.
- Added portable viewport-clipping regression coverage. No menu, probe, Bunny Hop, Skittles, No Flash, or No Smoke behavior changed.


## 2026-12-15 — Probe v2 refresh-spike follow-up
- Owner runtime logs from the exact d4daca2 probe-v2 test confirmed clean build/profile matching and normal recovery when F6 was disabled.
- Performance evidence showed probe-on refresh spikes despite low average cost: repeated 18–30 ms maxima plus larger outliers, while probe-off returned to the normal ~80–90 us FLUX frame cost.
- Root cause review found readBoundedAimModelName performing one process-memory read per character. WindowsReadOnlyMemory validates every read with VirtualQueryEx before ReadProcessMemory, multiplying kernel transitions for every periodic probe refresh.
- Fix: model names are now captured with one bounded 384-byte snapshot and parsed locally.
- Fix: AimBoneSemanticProbe caches the validated model identity for the lifetime of a locked pawn and does not reread it every 400 ms.
- Added regression coverage requiring one model-name memory read for a valid bounded string.


## 2026-12-15 — Daily development report: F6 semantic probe stabilization, ESP completeness fix, and owner runtime validation

### Starting point
- Continued from the exact runtime-model-binding / semantic-probe work established on 2026-12-14.
- Preserved the clean pre-probe FLUX rollback baseline at commit `b22d6b29164c7503b203c22d09c13bf0e7efff50`.
- Preserved the matching 80-entry Cs2Dumper model-identity checkpoint at commit `70d89e4b47fb6e8d73aea854c92e370f9e0054bd`.
- Owner independently backed up both clean source packages before continuing diagnostic work.
- The strict runtime profile remained the exact 80-entry Source build 14201 / Steam build 27215354 profile throughout today's tests.

### F6 probe control
- Added a dedicated F6 runtime toggle for the read-only aim bone semantic probe at commit `946ecea561035c5f1e59d6df538f7998bc16b102`.
- Probe defaults OFF.
- F6 is consumed by FLUX input handling, independent of Insert/menu visibility.
- Toggle state is focus-safe and does not alter any production feature setting.
- Menu-hidden rendering stays active only while the diagnostic probe is enabled.
- Existing production features remain independent from the diagnostic toggle.

### First owner F6 runtime test and observed problems
- Owner confirmed F6 ON/OFF worked and existing production features still worked.
- With the original F6 probe enabled, the game became choppy and only one or two players received large clouds of changing raw bone-number labels.
- Code review found two probe-design problems:
  1. target acquisition used the first eligible on-screen enemy, allowing apparent target hopping as slot/order/visibility changed;
  2. every retained raw bone label was rendered, creating unnecessary text draw load.
- The new test logs were not initially available through the conversation file interface, so no log contents were invented or assumed before they were later supplied.

### Probe v2 target-stability / crosshair-inspector rewrite
- Commit: `d4daca238f7d18ef92a2c3dbbcdf524dab0d322d`.
- F6 still controls the probe and defaults OFF.
- Each real F6 transition resets diagnostic acquisition state.
- On enable/reacquire, the probe chooses the living enemy nearest screen center rather than the first eligible entity slot.
- Once chosen, the exact pawn is locked until F6 is toggled or the target becomes invalid/dead.
- While locked, the normal refresh path validates only that pawn rather than rescanning all 64 player slots.
- World snapshot cadence changed from 250 ms to 400 ms.
- Bone data remains one bounded contiguous read for up to 128 raw records.
- Central-body filtering tightened to a 28-unit horizontal radius and -8..92 vertical range from pawn origin.
- Rendering changed from a wall of labels to one highlighted raw bone index nearest the crosshair, limited to an 88-pixel pick radius.
- Raw source indices remain diagnostic observations only and never auto-promote into semantic bindings.
- Source integrity, portable regression, and Windows Release x64 validation passed.

### Owner probe-v2 regression test
- Owner confirmed:
  - all existing production features still worked;
  - F6 ON/OFF worked;
  - performance returned to normal immediately after F6 was disabled.
- During this pass, owner observed an unrelated ESP anomaly: with `Players = ALL`, two bots were visible but only one had a Box.

### ESP missing-Box investigation and fix
- Source review found two deterministic omission paths in the production ESP:
  1. the 1.8 ms read budget could `break` out of the bounded 64-slot player scan, so later valid player slots were never examined that frame;
  2. projected players were rejected when the full computed rectangle crossed the viewport or exceeded the old close-range height limit, even when part of the player remained visible.
- Fix commit: `8c35461cb6f44c2f0dcea1737378339ebcdc0f0c`.
- Core player discovery now visits all bounded 64 player slots.
- The 1.8 ms budget is now advisory for optional slow name/weapon metadata refreshes only.
- Partially visible player rectangles are clipped to the viewport instead of being discarded solely for crossing an edge.
- Close-range oversized intersecting boxes are clipped instead of rejected by the previous 90%-of-screen-height condition.
- Added portable regression coverage for viewport clipping.
- No menu, F6-probe, Bunny Hop, Skittles, No Flash, or No Smoke behavior was changed by the ESP fix.

### Runtime-log location clarification
- Injector logs are written beside the build output under `bin\x64\Release\logs`.
- DLL/integration runtime logs currently use `%LOCALAPPDATA%\Flux\logs`.
- The split is valid for installed/runtime use but inconvenient for development diagnostics.
- Future cleanup should route all development-build logs into a single build-output `logs` directory rather than the literal source root, keeping runtime artifacts out of tracked source.

### Probe-v2 runtime log analysis
- Owner supplied the complete runtime logs after locating `%LOCALAPPDATA%\Flux\logs`.
- The relevant probe-v2 session was isolated without mixing older historical sessions.
- Logs showed no profile rejection, build mismatch, integration failure, or Skittles fault.
- Probe OFF FLUX frame cost was typically about 80–90 microseconds.
- Probe ON average cost was only a few hundred microseconds, but periodic refreshes showed repeated 18–30 ms spikes plus larger outliers.
- One large enable-time spike was also observed.
- Root-cause review found `readBoundedAimModelName` reading the live `.vmdl` path one byte at a time; with `WindowsReadOnlyMemory`, each character caused its own validation/read path and unnecessary kernel transitions.

### Probe v3 refresh-spike optimization
- Commit: `fab4d8f8515aab4d338447586fb10fc295616161`.
- Model names are now acquired with one bounded 384-byte process-memory snapshot and parsed locally.
- Once a pawn is locked, its validated model identity is cached for the lifetime of that lock instead of being reread every 400 ms.
- Added regression coverage requiring the bounded model-name reader to complete a valid string with one underlying memory read.
- This commit includes the earlier ESP completeness fix.
- Validation on the exact commit:
  - source integrity: PASS
  - portable regression: PASS
  - Windows MSVC Release x64 build: PASS
  - exact source packaging: PASS

### Final owner runtime validation for today
- Owner tested the `fab4d8f8515aab4d338447586fb10fc295616161` source and reported all production features working with no observed functional regressions.
- Owner did not reproduce the prior missing-Box issue while testing `Players = ALL`.
- F6 probe enabled/disabled correctly and normal performance returned immediately when disabled.
- The supplied runtime bundle matched the expected 80-entry Source build 14201 / Steam build 27215354 profile and showed normal injector/DX11 initialization with no runtime failure/rejection/fault events in the relevant test session.
- Compared with the prior probe-v2 long run, the v3 logs showed materially lower steady diagnostic cost:
  - average probe cost reduced by roughly one third;
  - typical refresh spikes fell from about 20 ms to about 15 ms;
  - high-end recurring spikes were substantially reduced;
  - the worst steady spike dropped from roughly 77 ms to roughly 25 ms.
- A one-time first-enable spike remains because the diagnostic path still performs initial exact-build/runtime initialization. It did not repeat as a steady-state probe cost.
- Current status for today's tested branch:
  - existing ESP features: OWNER TEST PASS
  - `Players = ALL` missing-Box regression: OWNER TEST PASS
  - Bunny Hop: OWNER TEST PASS
  - Skittles: OWNER TEST PASS
  - No Flash: OWNER TEST PASS
  - No Smoke: OWNER TEST PASS
  - F6 probe toggle: OWNER TEST PASS
  - probe-off performance recovery: OWNER TEST PASS

### Current exact checkpoint and next task
- Current tested FLUX diagnostic head: `fab4d8f8515aab4d338447586fb10fc295616161`.
- Matching strict runtime profile remains the 80-entry Source build 14201 / Steam build 27215354 profile.
- Do not keep changing production ESP/general feature code without new evidence; today's owner test is a clean regression point.
- The semantic probe has now served its stabilization purpose well enough to return to the original goal: prove exact model-specific semantic source indices.
- Next owner test should use one frozen living enemy at a time and record the raw index nearest the crosshair for:
  - Head
  - Neck
  - Upper chest
  - Center chest
  - Pelvis
  - Left/right upper leg
- Start with the already observed Phoenix T and SAS CT models.
- Only observed model-specific indices may be promoted into `SemanticBoneBinding`; never invent or generalize raw bone mappings across models.
- After exact model bindings are proven, retire the diagnostic probe from the production path and continue the planned aim-runtime integration sequence.


## 2026-12-15 — Owner semantic-index observations and normal-map ESP diagnostic follow-up
- Owner completed the first raw semantic-index observation pass with the F6 crosshair probe.
- Exact owner-observed model/index notes (observation evidence only; not yet promoted into semantic binding):
  - `agents/models/tm_phoenix/tm_phoenix.vmdl`
    - Head=7
    - Neck=12
    - Upper chest=34
    - Center chest=4
    - Pelvis=20
    - Left upper leg=79
    - Right upper leg=75
  - `agents/models/ctm_sas/ctm_sas.vmdl`
    - Head=7
    - Neck=12
    - Upper chest=34
    - Center chest=3
    - Pelvis=20
    - Left upper leg=87
    - Right upper leg=82
- Owner also captured a normal-map ESP anomaly while Box was enabled:
  - one screenshot showed ESP `ENTITIES_SCANNED=64 VISIBLE=3 BUDGET_HIT=0`;
  - another showed `ENTITIES_SCANNED=64 VISIBLE=0 BUDGET_HIT=0` while the F6 probe remained visibly locked to a Phoenix target directly in front of the player.
- The screenshots rule out the old 1.8 ms scan-budget early-exit as the immediate cause because `BUDGET_HIT=0`.
- Code review found no direct F6 -> ESP mutation path. Probe enable/disable only updates probe-local atomic state/generation and does not modify ESP settings, caches, view matrix, or entity-list state.
- Important behavioral difference under investigation:
  - once acquired, the probe validates its exact locked pawn directly;
  - ESP reconstructs every remote player from controller -> pawn every rendered frame.
- This difference is especially relevant on normal/Deathmatch play where respawns and controller/pawn relationships change, while aimbotz is comparatively static.
- Added diagnostic-only ESP status counters so the next screenshot can identify exactly where a player disappears:
  - `CTRL` resolved non-local controller candidates;
  - `PAWNS` valid living team-2/team-3 pawn candidates;
  - `ENEMIES` valid pawns on the opposing team before player-filter rejection;
  - `ORIGINS` accepted scene-node origins after player filtering;
  - `RAW` accepted world snapshots queued for projection;
  - `VISIBLE` snapshots that survive world-to-screen projection/clipping;
  - `FILTER` current ALL/ENEMY/TEAM selection.
- No ESP acquisition/projection behavior was changed in this diagnostic commit. The intent is to isolate controller/pawn/filter/origin/projection failure before another production fix is attempted.


## 2026-12-15 — Aim Head v1 implementation candidate
- New branch: `feature/aim-head-v1`, based on ESP diagnostic head `e6782606a7c9d176dc55b09bc47c376915ac5d1c`.
- This is the first live aim-application checkpoint. It is intentionally narrower than the final Aimbot roadmap.
- Promoted only owner-observed semantic mappings that are unambiguous in the existing semantic vocabulary:
  - Phoenix T exact model `agents/models/tm_phoenix/tm_phoenix.vmdl`: Head=7, Neck=12, Pelvis=20.
  - SAS CT exact model `agents/models/ctm_sas/ctm_sas.vmdl`: Head=7, Neck=12, Pelvis=20.
- Did NOT promote:
  - Phoenix center chest=4 / upper chest=34;
  - SAS center chest=3 / upper chest=34;
  - Phoenix upper legs=79/75;
  - SAS upper legs=87/82.
  Those observations remain evidence only because the current semantic enum has one Chest label and Hip/Knee/Foot labels, so silently mapping upper-leg observations to Hip would be a guess.
- Added `AimObservedBindings.h` with an explicit Source build 14201 + Steam build 27215354 gate and exact Phoenix/SAS model-name matching.
- Added portable regression coverage proving the observed mappings cannot cross Source/Steam builds and proving ambiguous chest/upper-leg data is not promoted.
- Added `AimAssist.h` as the first exact-model runtime aim application:
  - temporary Aimkey: hold middle mouse (MMB);
  - Head only;
  - fixed 30-degree acquisition FOV;
  - enemy-only target selection;
  - visibility check remains disabled because runtime visibility is still unknown/fail-closed elsewhere;
  - target ranking uses the existing deterministic AimTargeting/AimMath pipeline;
  - the selected view angle is written only after exact build, exact profile, exact model, semantic-binding, target, pitch/yaw and writable-address validation.
- The feature does not add Auto Fire, Triggerbot, smoothing, recoil/spread changes, target persistence, visibility inference, anti-cheat behavior or public-match support.
- Runtime integration is deliberately outside the owner-approved menu layout for this first checkpoint: MMB is polled only while the game is focused and the FLUX menu is hidden. No UI-lock source was changed.
- First owner test should use one frozen visible Phoenix or SAS enemy, F6 probe OFF, and hold MMB while the crosshair starts within roughly 30 degrees of the target. Verify Head snap/release behavior before any additional Aimbot feature is enabled.


## 2026-12-15 — FIRST LIVE AIMBOT MILESTONE: Aim Head v1 owner runtime PASS
- Exact owner-tested code commit:
  - `1c318d9175100d3059c579ce172f721cffc9824b`
- Branch:
  - `feature/aim-head-v1`
- CI / build status for the exact implementation:
  - source integrity: PASS
  - portable regression: PASS
  - Windows Release x64: PASS
  - exact source package generated with provenance and SHA256
- Runtime profile:
  - Source build: 14201
  - Steam build: 27215354
  - known-good generated FLUX profile: 80 entries
- Exact model-specific semantic evidence used by Aim Head v1:
  - `agents/models/tm_phoenix/tm_phoenix.vmdl`
    - Head = raw index 7
  - `agents/models/ctm_sas/ctm_sas.vmdl`
    - Head = raw index 7
- Additional owner-observed semantic evidence preserved but not required by Aim Head v1:
  - Phoenix: Neck=12, Upper chest=34, Center chest=4, Pelvis=20, Left upper leg=79, Right upper leg=75
  - SAS: Neck=12, Upper chest=34, Center chest=3, Pelvis=20, Left upper leg=87, Right upper leg=82
- Important semantic safety decision:
  - only unambiguous Head/Neck/Pelvis observations were promoted into strict model bindings;
  - ambiguous chest and upper-leg observations remain evidence only and are not silently re-labeled.
- Aim Head v1 runtime behavior:
  - temporary Aimkey = hold middle mouse button (MMB)
  - enemy-only target selection
  - Head-only semantic target
  - fixed 30-degree acquisition FOV
  - exact Phoenix/SAS model identity required
  - exact build/profile match required
  - existing deterministic target ranking reused
  - no smoothing
  - no Auto Fire
  - no Triggerbot
  - no recoil/spread modification
  - no target persistence
  - no inferred visibility
- Owner test environment:
  - private Practice session
  - one enemy bot
  - bot frozen for deterministic validation
  - F6 semantic probe OFF
  - target started within the fixed 30-degree acquisition cone
- Owner runtime result:
  - PASS
  - user report: "it worked!!!! snapped right to the dome"
  - holding MMB caused the view to snap directly to the validated enemy Head target
  - releasing MMB stopped the temporary Aimkey action
- This is the first confirmed end-to-end live aim pipeline:
  - exact build -> exact model -> semantic Head binding -> runtime target acquisition -> deterministic target ranking -> desired aim angles -> bounded view-angle application
- Status:
  - Aim Head v1 is now an owner-validated working runtime checkpoint.
  - Do not casually replace this baseline while adding later Aimbot features.
- Next planned development step:
  1. replace the temporary fixed 30-degree acquisition FOV with the existing configurable FOV setting;
  2. expose/enable FOV for the production Aimbot path without changing the proven Head aim behavior;
  3. validate narrow/medium/wide FOV behavior;
  4. add Smoothing only after FOV passes.


## 2026-12-15 — Aim FOV v1 implementation candidate
- New branch: `feature/aim-fov-v1`.
- Based on documentation head `14668687191a45916ab5aab69e1e97903d6e0ac7`; underlying owner-tested Aim Head v1 code remains `1c318d9175100d3059c579ce172f721cffc9824b`.
- Goal: preserve the proven Head=7 Phoenix/SAS runtime path while replacing the temporary hardcoded 30-degree acquisition cone with the existing live `Settings::fov` value.
- Runtime:
  - integration passes `FluxStateV1.settings.fov` directly into AimAssist;
  - AimAssist rejects values outside the existing validated 1..360 range;
  - target selection uses that exact value for `TargetSelectionPolicy::acquisitionFovDegrees`;
  - temporary Aimkey remains hold-MMB;
  - Head-only exact-model behavior remains unchanged;
  - no smoothing, Auto Fire, Triggerbot, recoil/spread, visibility inference or target persistence was added.
- Production menu:
  - added a dedicated `AimFov` capability;
  - Aimbot now exposes only FOV;
  - Bone, Fire Key/Aimkey, Auto Fire, Triggerbot, No Spread, No Recoil and Smoothing remain hidden/unselectable;
  - existing ESP and Misc controls remain available.
- No protected MenuLayout, renderer, or Injector UI-lock file was modified.
- Regression coverage:
  - production menu must render Aimbot + FOV and no unfinished aim controls;
  - a 45-degree target must fail at FOV=30 and pass at FOV=60.
- Owner test after CI:
  1. one frozen Phoenix or SAS enemy, F6 OFF;
  2. set FOV=10 and start clearly outside that narrow cone: MMB must not snap;
  3. move inside FOV=10: MMB should snap;
  4. set FOV=30 and confirm the previously proven behavior;
  5. set FOV=90 and verify a much wider acquisition angle;
  6. release MMB and confirm aim application stops;
  7. smoke-test existing ESP/Misc features.


## 2026-12-15 — Aim FOV v1 owner runtime findings and performance-v2 response
### Owner runtime findings on `ed16a1f7224d7798d230061c2c9ad697e9027377`
- Existing/original FLUX features: PASS. Owner reported all original features remained good.
- Aim Head path: functional. The MMB aim still acquires and snaps as expected.
- FOV tuning finding:
  - owner reported values above roughly 20 degrees grab too much;
  - owner preference is a practical production FOV range of 1..10.
- Performance finding:
  - while MMB is held, the game becomes severely laggy.
- No other runtime issue was reported.

### Root cause identified from exact source
- Aim FOV v1 called `acquireAimRuntimeFrame` directly from the integration input/render path.
- While MMB was held, that path could run roughly every 12 ms.
- Each acquisition performs the full bounded player/controller scan and exact model/bone reads.
- Therefore expensive 64-slot/model/bone process-memory work was occurring synchronously on the presentation/input thread.

### Aim FOV performance v2
- Branch: `feature/aim-fov-performance-v2`.
- Production FOV:
  - new default = 5;
  - interactive production range = 1..10;
  - legacy schema still accepts historical 1..360 values so old profiles are not rejected;
  - loaded production settings normalize any legacy value above 10 down to 10.
- Performance architecture:
  - Present/input no longer performs target/model/bone acquisition;
  - the render thread only publishes MMB-active state and the normalized FOV through atomics;
  - a dedicated `std::jthread` performs acquisition/selection/application off the render thread;
  - heavy acquisition is capped to a 25 ms cadence (~40 Hz maximum before acquisition cost);
  - an MMB release during an in-flight scan cancels the pending write before angle application;
  - exact-build, exact-model, Head=7, writable-address, enemy-only and visibility-unknown behavior remain unchanged.
- Scope intentionally unchanged:
  - no smoothing;
  - no Auto Fire;
  - no Triggerbot;
  - no recoil/spread work;
  - no target persistence;
  - no anti-cheat/evasion behavior.
- Next owner test:
  1. one frozen Phoenix or SAS enemy, F6 OFF;
  2. verify FOV menu is bounded 1..10 and defaults to 5;
  3. verify MMB snap works at 5 and 10;
  4. hold MMB continuously for several seconds and compare frame smoothness to FOV v1;
  5. verify releasing MMB stops aim;
  6. smoke-test existing ESP/Misc features again.


## 2026-12-15 — Aim FOV performance v2 owner findings and tuning v3
### Owner runtime findings on `575f42904a4501acba311d4330c4ef368872a4df`
- Aim behavior: PASS. Owner reported the aimbot is still snapping normally.
- FOV 1..10 was judged too tight in practice.
- Requested production FOV range: 1..25.
- Requested menu formatting: two digits only, e.g. `01`, `05`, `25`; no three-digit zero padding.
- Performance: improved enough to keep testing, but still described as "a bit slow" while held.
- Known limitation from the same owner test sequence remains unchanged: visibility is not implemented yet, so a target may still be selected through walls when its Head is inside the FOV.

### Aim FOV tuning/performance v3
- Branch: `feature/aim-fov-tuning-v3`.
- Base: performance-v2 exact head `575f42904a4501acba311d4330c4ef368872a4df`.
- FOV:
  - production range changed from 1..10 to 1..25;
  - default remains 5;
  - legacy schema compatibility remains 1..360;
  - legacy values above 25 normalize to 25 when loaded for production use;
  - menu formatting is exactly two digits for the production range.
- Performance:
  - full 64-slot target selection is no longer repeated on every worker sample;
  - full scans occur about every 125 ms (~8 Hz);
  - between full scans, FLUX revalidates and updates only the currently selected controller slot;
  - cached-slot updates run around 16 ms cadence (~60 Hz before read cost);
  - if the cached slot becomes invalid, dies, changes model, or leaves the FOV, the cache is dropped and a full scan is performed;
  - releasing MMB clears the short-lived slot cache;
  - the cache is deliberately short-lived and periodically re-ranked, so it is a performance cache rather than a permanent target lock.
- Live runtime semantic reads:
  - Aim Head v3 materializes only the Head semantic bone used by the aimbot;
  - owner-observed Neck/Pelvis mappings remain preserved as evidence but are not read on every live aim update.
- Unchanged:
  - exact build/profile gate;
  - exact Phoenix/SAS model gate;
  - Head raw index 7;
  - enemy-only target selection;
  - no inferred visibility;
  - no smoothing, Auto Fire, Triggerbot, recoil/spread changes or anti-cheat/evasion behavior.
- Next owner test:
  1. use the same one-bot Practice setup with F6 OFF;
  2. confirm FOV displays `01` through `25`;
  3. compare practical acquisition at 5, 10, 15, 20 and 25;
  4. hold MMB continuously and judge whether the remaining slowdown is gone or materially reduced;
  5. release/re-press MMB and verify target selection re-acquires normally;
  6. smoke-test the original FLUX features again.


## 2026-12-15 — Aim Lock performance v4
### Owner finding that triggered v4
- FOV 01..25 is now considered good enough and is frozen for this iteration.
- v3 regression in live Deathmatch/Practice testing:
  - held MMB became slow again;
  - after the aim snapped, manual mouse movement could break the apparent lock;
  - after the user stopped moving, the aim took a noticeable moment to snap back;
  - Head snap itself remained functional.
- Root cause from exact v3 source:
  - v3 still applied the acquisition FOV to the cached target every update;
  - moving the view outside FOV discarded the cached target;
  - FLUX then performed another full target scan before reacquiring;
  - even the v3 one-slot path rebuilt controller/pawn/model/bone state through
    `WindowsReadOnlyMemory`, which performs readability checks and
    `ReadProcessMemory` for every read.

### v4 architecture
- Branch: `feature/aim-lock-performance-v4`.
- FOV is unchanged:
  - production range remains 01..25;
  - default remains 05;
  - two-digit menu formatting remains unchanged.
- FOV semantics are now acquisition-only:
  - MMB begins with a normal exact-build/exact-model full scan;
  - the best enemy Head inside the configured FOV is acquired;
  - once acquired, ordinary view/mouse movement does NOT reapply FOV and does
    not discard the target;
  - the lock ends only when MMB is released or the cached local/target state
    becomes invalid (death, team change, invalid pawn/scene/head address, etc.).
- Performance path:
  - full 64-slot scan is used only for acquisition/reacquisition;
  - the validated acquisition frame exposes local pawn/scene plus the selected
    target pawn/scene/Head address;
  - locked updates use guarded in-process reads rather than repeatedly walking
    entity/controller/model/bone structures through the diagnostic memory layer;
  - view-angle writability is validated once during exact-build initialization;
  - locked update cadence is approximately 5 ms (~200 Hz before execution cost);
  - MMB release is checked before every write and clears the lock.
- Validation retained:
  - local and target health must stay 1..100;
  - local/target teams must remain sane and enemy-relative;
  - local and target origins remain plausibility checked;
  - view offset remains bounded;
  - Head position must remain plausible and near the target origin;
  - view angles and desired aim angles must remain finite and pitch-bounded.
- Known limitations intentionally unchanged:
  - same-team Deathmatch bots are still rejected because `enemyOnly=true`;
  - visibility is still unknown, so through-wall tracking remains possible;
  - no smoothing yet;
  - no sniper crosshair yet;
  - no Auto Fire, Triggerbot, recoil/spread changes or anti-cheat/evasion work.

### v4 owner test
1. Keep the known-good 80-entry `offsets.json`.
2. FOV should still show 01..25. Do not retune it for this test.
3. Acquire one valid enemy with MMB.
4. Keep MMB held and deliberately move the mouse away from the target.
5. The aim should fight the movement / return immediately instead of dropping
   the target and waiting to reacquire through FOV.
6. Hold MMB for several seconds while moving and judge frame/input performance.
7. Release MMB; the lock must stop immediately.
8. Kill/respawn the target or local player and verify FLUX can reacquire instead
   of retaining a stale pointer.
9. Smoke-test Box/ESP, Bunny Hop, Skittles, No Flash and No Smoke.


## 2026-12-16 — Aim Players + held-aim performance v5
### Owner validation of v4
- Exact v4 source: `f41b71465801ea6565ff4a29f137855cd3d2bc54`.
- Owner runtime result:
  - persistent MMB target lock: PASS;
  - FOV 01..25: PASS / acceptable, leave unchanged;
  - original FLUX features: PASS;
  - same-team bots in Deathmatch still rejected;
  - held-MMB runtime still feels slow.
- Interpretation:
  - lock semantics are now proven and should be preserved;
  - same-team Deathmatch behavior is the explicit `enemyOnly=true` policy;
  - remaining performance pressure is likely dominated by the 5 ms (~200 Hz)
    locked read/write loop rather than target reacquisition.

### v5 changes
- Branch: `feature/aim-players-performance-v5`.
- FOV is unchanged:
  - 01..25;
  - default 05;
  - acquisition-only semantics preserved.
- Lock behavior is unchanged:
  - acquired target stays locked until MMB release or target/local invalidation.
- New production control:
  - `Aim Players = ENEMY / ALL`;
  - default is ENEMY;
  - ALL permits same-team pawns for private Deathmatch/FFA-style testing;
  - acquisition still excludes the local pawn;
  - switching back to ENEMY invalidates a same-team lock on its next validation.
- Persistence/API:
  - new schema-v1 optional key `aim_players`, default ENEMY when absent;
  - additive `FluxStateV1.aim_players` transports the setting to integration;
  - old profiles remain readable because missing fields use defaults.
- Performance:
  - locked update cadence reduced from 5 ms (~200 Hz) to 8 ms (~125 Hz);
  - locked tracking computes angular delta after each valid sample;
  - if the view is already within 0.01 degree of the desired Head angle,
    the redundant view-angle write is skipped;
  - full 64-slot acquisition remains absent from the healthy locked hot path.
- Known limitations unchanged:
  - visibility remains unknown, therefore through-wall aim is still possible;
  - no smoothing yet;
  - no sniper crosshair yet;
  - no Auto Fire / Triggerbot / recoil / spread changes.
- Owner test:
  1. verify menu shows `FOV` and `Aim Players` under Aimbot;
  2. leave FOV at the already accepted value;
  3. ENEMY mode must ignore same-team Deathmatch bots;
  4. ALL mode must acquire same-team Deathmatch bots but never the local pawn;
  5. hold MMB on a target for several seconds and compare game/input smoothness
     against v4;
  6. deliberately move the mouse while locked and confirm v4 lock behavior remains;
  7. smoke-test the original FLUX features.

## 2026-12-16 — Owner-proven game-mode identities and Aim Players policy
### Runtime proof
- F8 game-mode probe source: `d05cf049d1c96f4b1b61eae56e5d58900de91a03`.
- Matching 84-entry Dumper profile: `c4retro/Cs2Dumper@d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`.
- Owner supplied in-game screenshots from the exact supported build:
  - Deathmatch: `CLASS=DEATHMATCH`,
    `VTABLE_RVA=0x1B04D28`,
    `RTTI=.?AVCCSGameModeRules_Deathmatch@@`.
  - Casual: `CLASS=NOOP`,
    `VTABLE_RVA=0x1B04A98`,
    `RTTI=.?AVCCSGameModeRules_Noop@@`.
- These identities are now runtime-proven for the current supported build.
- `NOOP` is specifically proven as Casual on this build; do not assume it represents
  every possible team mode in future builds or custom servers.

### Owner-approved Aim Players behavior
- **Proven team mode**
  - current proven mapping: Casual / `CLASS=NOOP`;
  - disable `Aim Players` in the menu;
  - force runtime target policy to `ENEMY`;
  - do not let a persisted `ALL` continue operating under a disabled UI.
- **Proven FFA mode**
  - current proven mapping: Deathmatch / `CLASS=DEATHMATCH`;
  - keep `Aim Players` enabled;
  - allow `ENEMY` / `ALL`;
  - preserve the user's selected value.
- **Unknown/custom/workshop/unproven mode**
  - keep `Aim Players` enabled;
  - preserve and use the user's current `ENEMY` / `ALL` choice;
  - do **not** default unknown to `ENEMY`, because unknown could be FFA.
- Persisted preference should survive temporary team-mode forcing. Example:
  `ALL` in Deathmatch -> Casual temporarily operates as `ENEMY` -> returning to
  Deathmatch restores access to the user's `ALL` preference.

### Implementation requirement
- Apply the policy in both UI and runtime.
- UI-only disabling is not sufficient; AimAssist must receive forced `ENEMY` when
  the mode is positively identified as Casual/team mode.
- Unknown must not be inferred from team IDs, teammate targetability, scoreboard layout,
  or similar indirect behavior.
- Detailed frozen policy: `docs/AIM_GAME_MODE_POLICY_V1.md`.

### Scope guard
- Do not alter v7 visibility behavior, v6 snap/acquisition performance, FOV 01..25,
  acquisition-only FOV semantics, Head binding, MMB lock semantics, or unrelated
  production features while implementing mode policy.

## 2026-12-16 — Aim Players mode-policy correction v2
- Owner corrected the first mode-policy interpretation after runtime inspection.
- Known modes should not expose a manual `ENEMY / ALL` choice.
- Proven Deathmatch:
  - `Aim Players` visible but non-selectable;
  - display `ENEMY` only;
  - runtime still uses ALL semantics internally because every non-local player is hostile in FFA.
- Proven Casual:
  - `Aim Players` visible but non-selectable;
  - display `ENEMY`;
  - runtime enemy-team only.
- Unknown/custom/workshop:
  - keep `ENEMY / ALL` selectable;
  - preserve stored owner choice.
- Known-mode locking must not overwrite the stored preference.
- Detailed policy: `docs/AIM_GAME_MODE_POLICY_V2.md`.

## 2026-12-16 — Aim Players mode-policy correction v3
- Owner clarified the intended asymmetry after the v2 interpretation:
  - Deathmatch should NOT be selectable.
  - Casual SHOULD remain selectable.
- Proven Deathmatch / FFA:
  - display `ENEMY` only;
  - lock the Aim Players row;
  - internally use ALL semantics because every non-local player is hostile.
- Proven Casual / team:
  - keep `ENEMY / ALL` selectable;
  - default remains ENEMY;
  - honor owner selection.
- Unknown/custom:
  - keep `ENEMY / ALL` selectable;
  - honor persisted owner selection.
- Deathmatch locking must not overwrite the stored preference.
- Detailed policy: `docs/AIM_GAME_MODE_POLICY_V3.md`.

## 2026-12-16 — Aim Players mode-policy clarification v4
- Final owner clarification:
  - Deathmatch: `Aim Players = ALL`, locked/non-selectable.
  - Casual: `ENEMY / ALL` both available and selectable; default ENEMY.
  - Unknown/custom: `ENEMY / ALL` both available and selectable.
- Deathmatch runtime already uses ALL semantics; v4 changes the locked menu display to match that actual target pool.
- Deathmatch lock does not overwrite the stored preference used by Casual/unknown modes.
- Detailed policy: `docs/AIM_GAME_MODE_POLICY_V4.md`.

## 2026-12-16 — Final Aim + ESP player-filter mode policy v5
- Owner finalized both selectors together.
- Deathmatch / proven FFA:
  - Aim Players = ALL only, locked/greyed out.
  - ESP Players = ALL only, locked/greyed out.
  - runtime forces ALL semantics for both.
- Casual / proven team mode:
  - Aim Players = ALL / TEAM / ENEMY selectable.
  - ESP Players = ALL / TEAM / ENEMY selectable.
  - defaults remain ENEMY.
- Unknown/custom:
  - both selectors remain ALL / TEAM / ENEMY selectable.
- Aim stored values preserve compatibility: 0=ENEMY, 1=ALL, new 2=TEAM.
- ESP stored values remain 0=ALL, 1=ENEMY, 2=TEAM.
- Deathmatch overrides never overwrite stored Casual/unknown preferences.
- Detailed current policy: `docs/PLAYER_FILTER_MODE_POLICY_V5.md`.

## 2026-12-16 — Casual teammate visibility proof
- Owner tested F7 visibility probe on the same Casual teammate in two states:
  - teammate clearly visible;
  - same teammate occluded behind a solid wall.
- Both states reported the same values:
  ```text
  T=4 L=1 SPOTTED=0 MASK=00000000:00000000 BIT[L]=0 BIT[L-1]=0
  ```
- Conclusion:
  - `C_CSPlayerPawn.m_entitySpottedState` is not a usable local teammate line-of-sight signal in Casual.
  - `m_bSpotted` does not distinguish visible vs occluded teammate.
  - `m_bSpottedByMask` local-controller bits do not distinguish visible vs occluded teammate.
- This explains the observed v5 behavior:
  - TEAM acquisition rejects teammates at the visibility gate;
  - ALL effectively collapses toward enemy-only targets because enemies use the owner-proven spotted-mask path.
- Do not solve this by disabling teammate wall visibility checks.
- Next required work: add a separately proven direct line-of-sight mechanism for teammate targets.
- Performance note:
  - v5 also repeatedly ran the expensive full acquisition scan when no eligible TEAM target could pass visibility;
  - stall hotfix branch `fix/aim-casual-filter-stall-v6` backs failed acquisition from 8 ms to 24 ms while preserving 8 ms locked-target tracking.

## 2026-12-16 — Aimbot Team Select policy v7
- Owner simplified Aimbot team selection:
  - Casual: Team Select exposes ENEMY and TEAM only.
  - Casual ALL is removed from the menu/runtime policy.
  - Deathmatch: Team Select stays visible but greyed out with no displayed choice.
  - Deathmatch runtime still automatically uses ALL-player semantics.
- Legacy persisted Casual ALL collapses to ENEMY while Casual is active.
- This policy change does not claim TEAM visibility/locking is fixed; teammate LOS remains separate work.
- Stall hotfix remains 24 ms failed acquisition / 8 ms locked tracking.
- Detailed policy: `docs/AIM_TEAM_SELECT_POLICY_V7.md`.

## 2026-12-16 — Aim mode / Team Select documentation consolidation
- Added comprehensive current handoff:
  `docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md`.
- Updated recovery flow so this handoff and `docs/AIM_TEAM_SELECT_POLICY_V7.md`
  are read before the older Dec. 13 handoff.
- Updated `docs/PROJECT_STATE.json` from the stale 80-entry bone-probe stage to the
  current 84-entry mode-profile / Team Select v7 candidate.
- Current exact FLUX candidate:
  `9a204f510edf0ec2d53c9daaa8946ed658d0184a`.
- Current exact source ZIP SHA-256:
  `e6feb7d401398bc86f8bd224f2d09bc2d93ae0d57a64e090922c07ccda5f849c`.
- Matching Dumper:
  `d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`, 84 entries.
- Final current Aimbot menu policy:
  - Casual: ENEMY / TEAM only;
  - Deathmatch: Team Select greyed, no displayed value, automatic ALL-player runtime semantics.
- Current ESP policy remains inherited from v5:
  - DM Players locked ALL;
  - Casual ALL / TEAM / ENEMY selectable.
- v5 is explicitly marked historical for Aimbot but still current for ESP.
- Owner-proven teammate visibility failure is preserved:
  visible and occluded teammate both reported
  `T=4 L=1 SPOTTED=0 MASK=00000000:00000000 BIT[L]=0 BIT[L-1]=0`.
- Current unresolved blocker remains a separately proven teammate LOS mechanism.
- Failed acquisition remains backed off to 24 ms; locked tracking remains 8 ms.



## 2026-12-16 — Aim Key LMB / MMB / CTRL v1
- Branch: `feature/aim-key-lmb-mmb-ctrl-v1`, based on `feature/aim-team-select-policy-v7`.
- Casual TEAM targeting / direct teammate LOS is parked for later; this feature does not consume the experimental F9 trace work.
- Production Aimbot now exposes `Aim Key` with exactly three choices:
  - `LMB` (default)
  - `MMB`
  - `CTRL`
- New persisted profile field: `aim_key` with values 0/1/2 respectively.
- Existing profiles without `aim_key` default to LMB.
- Historical/future `fire_key` remains separate and retains its Auto Fire / Triggerbot conflict semantics.
- Runtime activation mapping:
  - LMB -> `VK_LBUTTON`
  - MMB -> `VK_MBUTTON`
  - CTRL -> `VK_CONTROL`
- Existing Ctrl+Shift+F12 shutdown behavior remains authoritative and returns before the AimAssist tick.
- Menu-visible state still suppresses AimAssist, including when LMB is selected.
- No changes to aim math, Head semantic binding, FOV, target policy, enemy visibility, acquisition cadence, persistent lock, offsets, or unrelated features.
- Owner runtime proof requested: LMB default, MMB selection, CTRL selection, menu suppression, save/load persistence.


## 2026-12-16 — Full documentation checkpoint before aim timing/spread/recoil deep dive

### Current exact aim candidate
- Branch: `fix/recoil-safe-cap-lock-v4`
- Exact head: `909f66c49e0f8b4a6282dd1a7105529901b5b6e3`
- CI/build validation:
  - source/project integrity PASS
  - UI lock PASS
  - portable 145/145 PASS
  - game regressions 37/37 PASS
  - Windows Release x64 PASS
  - exact-source package PASS
- Package SHA-256:
  `9ebbdada75c69004403a1adaf495297d2c93d8548da37dc80597bba664bc96d5`

### Latest owner runtime result
- **NOT ACCEPTED**
- Firing does not always snap correctly on the first shot.
- Some engagements bias toward chest instead of preserving the proven Head solution.
- Overall firing/locking behavior remains inconsistent.
- Owner requested a full deep dive into aim timing, spread, recoil and lock behavior rather than another incremental tuning pass.

### Important evidence anchors
- Frozen owner-tested baseline remains:
  `8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`
- Strong later diagnostic regression point remains:
  `fab4d8f8515aab4d338447586fb10fc295616161`
- First live Aim Head owner PASS remains:
  `1c318d9175100d3059c579ce172f721cffc9824b`
- Head semantic raw source index remains owner-observed as `7`.
- Enemy visibility controller-slot-minus-one mapping remains owner-proven.

### No Spread
- v1 `VEngineCvar007 / weapon_accuracy_nospread` path froze the game when selected.
- Current production/research path is fail-closed/non-interactive.
- Do not re-enable the v1 mechanism without a new isolated proof.

### Recoil lineage
- v1 predictable-base-angle-only compensation showed no obvious useful owner effect.
- v2 broadened live sample sources and added long visibility hysteresis.
- v3 removed camera view punch as direct steering source, raised scale to 2.25, then owner observed skyward pitch.
- v4 uses 2.35 scale with negative vertical punch ignored, 4-degree vertical/yaw caps, 10-degree sample plausibility bound and Head pitch floor.
- Despite clean CI, latest owner test still reports first-shot inconsistency/chest bias. Recoil must now be investigated by timing/source instrumentation rather than multiplier tuning.

### Aim-lock lineage
- Prewarm moved expensive acquisition before LMB press.
- Spatial pruning rejects wrong-team, >4096-unit and >45-degree coarse-yaw candidates before model/bone work.
- Production ranking is closest valid target first with angular error as tiebreak.
- Active locked scheduler is 1 ms.
- v11 added 200 ms write grace / 1000 ms retained target after visibility flicker.
- v12 reduced that to 120 ms / 400 ms and drops a non-visible retained target immediately when mouse movement places it outside configured acquisition FOV.
- Owner still reports inconsistent first-shot/lock quality.

### Documentation refresh
New canonical full handoff:

`docs/HANDOFF_2026-12-16_FULL_PROJECT_STATE.md`

`docs/PROJECT_STATE.json`, `RETURN_TO_CHATGPT.md` and `AGENTS.md` are refreshed to point recovery at the current aim-quality workstream.

### Next technical phase
Do not begin with another scheduler or recoil multiplier change.

Instrument a single-shot timeline covering:
1. Aim Key/LMB edge;
2. warm target ID and age;
3. Head sample age;
4. worker wake;
5. desired Head angle ready;
6. first view-angle write;
7. weapon fire / shots-fired transition;
8. recoil source/value and sample time;
9. final compensated angle;
10. visibility changes;
11. target-lock changes;
12. spread/inaccuracy state.

The next goal is to determine exactly which state is late or wrong on the first bullet.
