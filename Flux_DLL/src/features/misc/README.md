# Misc features

Project scope remains private, non-VAC offline/LAN/practice testing only.

## Bunny Hop

`BunnyHop.cpp` and `BunnyHop.h` own the production Bunny Hop runtime.

The feature uses the generated `offsets.json` profile and the shared exact
Steam-build/module-fingerprint compatibility gate. Build-specific addresses
must not be embedded directly in Bunny Hop code.

Runtime checks preserve the established pawn identity, health/life-state, and
ground-state validation before the existing Space-key behavior is emitted.

The December 13, 2026 owner-tested checkpoint reports Bunny Hop working without
observed stutter or regressions.

## Skittles

`Skittles.cpp` owns the static muted world-material rainbow effect.

Design contract:

- one Boolean toggle only; no cycling, speed, or strength controls
- stable seven-color muted palette selected from each material name
- texture detail remains visible because authored `g_vColorTint` is multiplied
- player/character, weapon/viewmodel, Panorama/UI, particle/smoke/effect, sky,
  and developer-material families are excluded
- authored tint values are snapshotted and restored on toggle-off, graphics
  detach, or FLUX session shutdown
- streamed material enumeration waits for a stable material count and performs
  only the bounded one-time pass needed for the static effect
- material/resource calls and parameter access are SEH-guarded
- material-system signatures must resolve uniquely or the effect fails closed

The darker/performance-tuned revision is owner-tested and belongs to the frozen
December 13 checkpoint.

## No Flash / No Smoke candidate

`VisualSuppressions.cpp` and `VisualSuppressions.h` isolate the two visual
suppression features.

No Flash:

- build-specific `C_CSPlayerPawnBase.m_flFlashMaxAlpha` comes only from the
  generated FLUX profile
- exact Steam build plus client/module fingerprint gate must pass before writes
- local pawn health/life-state is checked before use
- only the reflected flash maximum-alpha float is driven to zero
- flash duration/timing and unrelated gameplay state are not modified
- the original maximum-alpha value is snapshotted per local pawn and restored
  when the feature is disabled or the FLUX session is reset

No Smoke v3:

- v1 command dispatch and v2 `RenderSmokes` hook both failed owner runtime testing and have been removed
- updated Dumper profile must provide:
  - `C_CSPlayerPawnBase.m_flLastSmokeOverlayAlpha`
  - `Scene.DrawSceneData`
  - `Scene.CSmokeVolumeSceneObjectDesc_vtable`
  - `Scene.CBaseSceneData.sceneObject`
  - `Scene.CSceneObject.m_pDesc`
- `scenesystem.dll` is fingerprinted and checked independently for No Smoke
- FLUX hooks only the generated `DrawSceneData` function in the exact matched scene-system build
- each scene-data call is inspected through the two generated layout offsets
- only objects whose descriptor vtable equals the generated
  `CSmokeVolumeSceneObjectDesc` vtable are skipped
- local inside-smoke overlay alpha is separately driven to zero
- no projectile state, smoke timing, voxel data, arbitrary console command, or
  cheat-permission path is modified
- disabling No Smoke immediately resumes the original scene-data draw function;
  the trampoline remains installed under FLUX's existing pinned-DLL policy

Both features fail closed when the updated generated profile is absent or the
exact build/fingerprint gate does not pass. The previous profile therefore
cannot silently activate the v2 No Smoke path.

This remains a source candidate until the owner builds the updated Dumper,
generates the new profile, builds FLUX, and validates both effects in the normal
private/offline runtime.

## Configuration

Named menu profiles are stored under the dedicated `saves\` directory beside
the built FLUX binaries. Each named profile is one JSON file. Load and Delete
operate on that same directory.
