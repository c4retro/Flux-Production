# FLUX production preservation contract

## Current repository

Active production repository:

`c4retro/Flux-Production`

Default branch:

`main`

Frozen owner-tested recovery branch:

`checkpoint/2026-12-12-clean-production-tested`

Authoritative handoff:

`docs/HANDOFF_2026-12-12_PRODUCTION.md`

## Preserve the tested architecture

The production solution contains exactly:

- `Flux_DLL`
- `Injector`

The retired `FLUX_Research` project must not be restored to the production solution.

Current offset flow is external and generated:

```text
c4retro/Cs2Dumper
  -> output\offsets.json
  -> output\flux\offsets.json
  -> FLUX offsets.json
  -> exact build/fingerprint validation
```

Do not introduce a second current-offset source, embedded competing dumper, or hidden fallback.

Preserve exact Steam-build and module-fingerprint compatibility checks and fail-closed behavior.

## Tested baseline

The owner reported on December 12, 2026:

- Visual Studio 2026 `Debug | x64` rebuild: 2 succeeded, 0 failed
- ESP: working
- Bunny Hop: working
- repeated runtime/relaunch testing: working
- no observed stutter or glitches
- approximately 250-300 FPS on the tested system
- FPS/status-overlay positioning fix: working

Treat `checkpoint/2026-12-12-clean-production-tested` as the recovery reference when evaluating regressions.

## Development rules

- Do not redesign the working GUI without explicit owner direction.
- Keep feature changes modular and small.
- Regression-test frame pacing after meaningful ESP changes.
- Do not silently promote unvalidated generated fields into runtime behavior.
- Portable/unit tests do not substitute for a Windows build and live private-LAN regression.
- Keep generated binaries, secrets, and transient reports out of Git.
- Keep documentation current when architecture or recovery procedures change.

## Scope boundary

FLUX is intended only for private, non-VAC LAN/practice sessions with the owner's small consenting group.

Do not add anti-cheat bypass, evasion, concealment, or public-matchmaking support.
