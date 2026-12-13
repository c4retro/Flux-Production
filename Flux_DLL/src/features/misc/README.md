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
- exact Steam build plus client/engine fingerprint gate must pass before writes
- local pawn health/life-state is checked before use
- only the reflected flash maximum-alpha float is driven to zero
- flash duration/timing and unrelated gameplay state are not modified
- the original maximum-alpha value is snapshotted per local pawn and restored
  when the feature is disabled or the FLUX session is reset

No Smoke:

- the updated Dumper profile must contain the observed
  `Source2EngineToClient001` interface candidate
- runtime obtains that named interface through engine2's exported
  `CreateInterface` and requires the Dumper candidate to resolve to the same
  object directly or through one pointer
- the current ExecuteClientCmd vtable entry is checked to reside inside the
  exact matched engine2 `.text` section before use
- only two fixed commands are possible:
  `sc_setclassflags SmokeVolumeObject 8` and the restore value
  `sc_setclassflags SmokeVolumeObject 0`
- no arbitrary console-command interface is exposed
- the restore command is issued on toggle-off/reset/shutdown when an enable
  command was queued
- command dispatch does not bypass CS2's normal command/cheat restrictions;
  runtime visual testing must confirm the private test session accepts it

Both features fail closed when the updated generated profile is absent or the
exact build/fingerprint gate does not pass. The previous 70-entry profile
therefore cannot silently activate either feature.

This remains a source candidate until the owner builds the updated Dumper,
generates the new profile, builds FLUX, and validates both effects in the normal
private/offline runtime.

## Configuration

Named menu profiles are stored under the dedicated `saves\` directory beside
the built FLUX binaries. Each named profile is one JSON file. Load and Delete
operate on that same directory.
