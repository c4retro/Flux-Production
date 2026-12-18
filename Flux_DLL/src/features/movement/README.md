# Movement features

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

Movement code stays independent from aiming, ESP, and visual-material logic.
