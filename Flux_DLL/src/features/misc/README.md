# Misc features

## Bunny Hop

`BunnyHop.cpp` and `BunnyHop.h` own the production Bunny Hop runtime.

The feature uses the generated `offsets.json` profile and the shared exact Steam-build/module-fingerprint compatibility gate. Build-specific addresses must not be embedded directly in Bunny Hop code.

Runtime checks preserve the established pawn identity, health/life-state, and ground-state validation before the existing Space-key behavior is emitted.

The December 12, 2026 production checkpoint is owner-tested and reported working without observed stutter.

## Configuration

Save/Load behavior remains handled through the production configuration path. There is no separate preview or research application in the production solution.

Project scope remains private, non-VAC LAN/practice testing only.
