# Flux v0.2.12: entity failure-path diagnostics

This is a **read-only probe diagnostic revision** of the v0.2.11 source.
No box ESP is drawn; no offsets were upgraded to VERIFIED.

## What changed

1. Every fifth sample emits an `entity_candidates` JSONL record even if the
   view matrix is unavailable. This distinguishes camera-read failures from
   entity-list failures.
2. Each controller slot (1..64) reports exactly its first failed entity
   resolution stage; compact counts and up to two examples per failed stage
   are recorded. The probe checks list pointer, controller chunk/entry,
   pawn handle/index/chunk/entry, health/team, scene pointer, origin.
3. Added independent local-player cross-checks. The known local controller
   is inspected for its player-pawn handle and local-controller flag; resolving
   that handle through the hypothesized list is compared with the direct local
   pawn pointer. The scan also reports whether local pointers appear in the
   candidate slots. An association match is evidence, NOT verification.
4. Attempt a projected local origin on each entity snapshot, irrespective of
   whether other player entities were discovered. The projection convention
   is still a hypothesis.
5. Show a low-noise `[ENTITY]` console summary every 60 samples containing
   candidate count and the leading first-failure stage. The JSONL final
   summary includes aggregate first-failure counts and local matches.
6. Transitional `Team=0` no longer counts toward `baseline_complete`.
7. Added three portable synthetic tests for stage naming, first-failure
   counters and aggregation. Console/session version changed to 0.2.12.

## Deliberately unchanged

- Flux DLL source, renderer/menu, launcher injection path, config and Save.
- Offset profile, observed build/fingerprint gate, sampling cadence, read-only
  access rules, original v0.2.11 research layouts/offsets.
- Source-only `FluxCoreTests` testing project (separate executable).
- Probe JSONL location: `<directory of injector.exe>/reports/`.

## Known limitations

The most common failure is a **diagnostic hypothesis**, not a discovery of the
correct entity-list layout. Controller chunks, entries, handles and offsets
remain unverified until observed in a real game session. Windows/MSVC and
runtime functionality must be tested on the target PC. No ESP code was added.
