# Visual features

Project scope remains private, non-VAC offline/LAN/practice testing only.

## Skittles

`Skittles.cpp` and `Skittles.h` own the static muted world-material rainbow
effect. The implementation preserves the owner-approved darker palette,
bounded material pass, authored-tint restoration, and fail-closed signature
validation.

## No Flash / No Smoke

`VisualSuppressions.cpp` and `VisualSuppressions.h` isolate the visual
suppression features. No Flash consumes the generated reflected flash-alpha
field. No Smoke consumes only the generated, exact-build scene-object gate.

These visual features remain separate from aiming, ESP, and movement code.
