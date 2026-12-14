# Aim bone semantic probe

This branch is a temporary, read-only owner-validation aid.

It requires a fresh `offsets.json` from:

- `c4retro/Cs2Dumper`
- branch/checkpoint `feature/aim-runtime-model-identity-v1` / `checkpoint/2026-12-14-aim-runtime-model-identity-ci`
- exact exporter commit `70d89e4b47fb6e8d73aea854c92e370f9e0054bd`
- expected strict-runtime entry count: 80

## Behavior

When FLUX sees the exact matching build/profile, the diagnostic:

1. identifies one living enemy currently on screen,
2. reads that pawn's exact bounded `.vmdl` model name,
3. reads at most 128 source bone records using only the generated stride/position layout,
4. rejects non-finite or implausibly distant positions,
5. projects surviving positions with the existing view matrix,
6. draws the raw source index beside each surviving point.

It does not:

- write view angles,
- synthesize input,
- fire,
- select an aim target,
- promote a bone index automatically,
- bypass visibility or anti-cheat systems.

## Owner validation

For each model shown in the probe header, record the visible source indices that
sit on the desired semantic points, especially Head, Neck, Chest, Pelvis and
lower-body/leg targets. The model name and observed index are the evidence pair.

Do not treat an index observed on one `.vmdl` as valid for another model.
