# ESP

`Esp.cpp` and `Esp.h` own the production ESP runtime.

The feature consumes the generated `offsets.json` profile. Build-specific addresses and fingerprints must not be hard-coded into the ESP implementation.

Before runtime use, the shared compatibility path requires the generated profile's Steam build and module fingerprints to match the installed game. The ESP path also rejects implausible pointers, handles, health/team values, origins, matrices, and related runtime data before drawing.

Current production behavior is the owner-tested December 12, 2026 baseline. The status panel is intentionally positioned below the game's top-right FPS counter.

Future ESP additions such as health bars, armor, weapon names, or player names should remain modular and be added one at a time with frame-pacing regression tests.

Project scope remains private, non-VAC LAN/practice testing only.
