# FLUX production preservation contract

## Recovery entry point

Before making any non-trivial change, read in this order:

1. `docs/PROJECT_STATE.json`
2. `docs/OPERATING_PROTOCOL.md`
3. `docs/HANDOFF_2026-12-16_FULL_PROJECT_STATE.md`
4. `docs/RECOIL_SAFE_CAP_LOCK_V4.md`
5. `docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md`
6. `docs/HANDOFF_2026-12-13_ROCK_SOLID.md`
7. `docs/PROJECT_NOTEBOOK.md`

The project-state file is machine-readable. The operating protocol preserves the evidence ladder, failure-isolation order, and candidate-promotion discipline.

## Authoritative repository state

Active production repository:

`c4retro/Flux-Production`

Authoritative current branch:

`main`

Frozen owner-tested runtime recovery branch:

`checkpoint/2026-12-13-skittles-tuned-tested`

Exact owner-tested runtime source commit:

`8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`

Current canonical research handoff:

`docs/HANDOFF_2026-12-16_FULL_PROJECT_STATE.md`

Frozen production handoff:

`docs/HANDOFF_2026-12-13_ROCK_SOLID.md`

## Preserve the tested architecture

The production solution contains exactly:

- `Flux_DLL`
- `Injector`

Do not restore retired `FLUX_Research`, `Injector_EXE`, `Flux_Launcher_GUI`, `StandaloneTest`, nested solution files, or historical embedded dumper/probe source.

Current offset flow is external and generated:

```text
c4retro/Cs2Dumper
  -> output\offsets.json
  -> output\flux\offsets.json
  -> FLUX offsets.json
  -> exact build/fingerprint validation
```

Do not introduce a second current-offset source, embedded competing dumper, historical snapshot fallback, or hidden manual fallback.

Preserve exact Steam-build and module-fingerprint compatibility checks and fail-closed behavior.

## Current owner-tested baseline

December 13, 2026:

- current Dumper source built and generated the tested profile
- current Injector source built and loaded the expected `flux.dll`
- DX11 renderer and first target frame confirmed
- ESP working
- Bunny Hop working
- Skittles working with approved darker tint
- Skittles has a brief expected settle/one-time material-pass cost, then normal sustained performance
- no observed regressions in the completed owner test
- tested profile: source build `14201`, Steam build `27215354`

Treat the frozen checkpoint above as the runtime regression reference. Repository-hygiene commits may update docs, workflows, guards, and the tracked generated profile without changing runtime feature code.

## Source integrity rules

- Build from root `FLUX.sln`; there must be exactly two `.vcxproj` files.
- Run `python3 tests/audit_projects.py`.
- Run `python3 tests/audit_repository_hygiene.py`.
- Run `python3 tools/check_ui_lock.py`.
- Source packaging must use `.github/workflows/package-source.yml`; never hard-pin an older commit in the packaging checkout.
- Keep generated binaries, build trees, logs, archives, and generated test evidence out of Git.
- Keep historical source/evidence in Git history or the historical repository, not beside current production files.
- Do not redesign the working GUI without explicit owner direction.
- Keep feature changes modular and regression-test frame pacing.

## Scope boundary

FLUX is intended only for private, non-VAC offline/LAN/practice sessions with the owner's small consenting group.

Do not add anti-cheat bypass, evasion, concealment, anti-detection, or public-matchmaking support.

## Non-blocking recovery rule

Recovery/provenance verification is **advisory only**. It may warn about drift, but it must never block the owner's normal local build, source packaging, or runtime. Optional strict diagnostics may exist for manual use only and must not be wired into the normal workflow without explicit owner approval.


## Current aim-quality warning

The current research candidate is:

`fix/recoil-safe-cap-lock-v4@909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

It is CI/build validated but **owner-runtime rejected**. Latest owner observations include
intermittent first-shot failure, chest bias, and inconsistent firing/locking behavior.

Do not promote this candidate, freeze it, or continue blind timing/recoil tuning. The next
aim phase must instrument first-shot timing, target/sample freshness, fire/shot state,
recoil-source timing, final applied angle, spread/inaccuracy, and lock transitions.

No Spread remains fail-closed after the v1 runtime path froze the game. Casual teammate
TEAM targeting remains parked.
