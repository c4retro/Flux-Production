# Misc features

## Bunny Hop

`BunnyHop.cpp` and `BunnyHop.h` own the production Bunny Hop runtime.

The feature uses the generated `offsets.json` profile and the shared exact Steam-build/module-fingerprint compatibility gate. Build-specific addresses must not be embedded directly in Bunny Hop code.

Runtime checks preserve the established pawn identity, health/life-state, and ground-state validation before the existing Space-key behavior is emitted.

The December 12, 2026 production checkpoint is owner-tested and reported working without observed stutter.

## Configuration

Save/Load behavior remains handled through the production configuration path. There is no separate preview or research application in the production solution.

Project scope remains private, non-VAC LAN/practice testing only.


## Skittles

`Skittles.cpp` owns the static muted world-material rainbow candidate.

Design contract:

- one Boolean toggle only; no cycling, speed, or strength controls
- stable seven-color muted palette selected from each material name
- texture detail remains visible because the authored `g_vColorTint` is
  multiplied rather than replacing the texture
- player/character, weapon/viewmodel, Panorama/UI, particle/smoke/effect,
  sky, and developer-material families are excluded
- authored tint values are snapshotted and restored on toggle-off, profile
  load, graphics detach, or FLUX session shutdown
- streamed material enumeration waits for a stable material count and then
  rechecks at a bounded interval
- material/resource calls and parameter access are SEH-guarded
- material-system signatures must resolve uniquely inside
  `materialsystem2.dll` or the effect fails closed

The existing generated FLUX offset/profile pipeline is unchanged. Skittles
does not add manual offsets, fallback offsets, or modify
`src/flux_profile.cpp`.

This revision is a source/static-test candidate until owner-controlled CS2
runtime testing confirms visual coverage, player exclusion, and restore
behavior.

## Deferred filesystem cleanup

The desired production layout is to centralize settings, profiles, logs, and
other FLUX-owned artifacts relative to the directory containing the launched
`flux.dll`. That filesystem change is intentionally not mixed into the
Skittles material-rendering branch.
