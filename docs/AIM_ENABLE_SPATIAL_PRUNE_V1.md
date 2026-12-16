# Aim Enable + Spatial Prune + Closest First v1

Date: 2026-12-16

## User-facing changes

The production menu now exposes the existing top-level `Aimbot` row as a live
Boolean master switch:

- `1` = ON
- `0` = OFF

Default is ON so existing Aim Key behavior remains active after upgrade.

Aim Key remains:

- LMB (default)
- MMB
- CTRL

## Closest-first target policy

Production AimAssist explicitly uses distance-first ranking.

Among candidates that already pass relation, visibility, semantic Head and FOV
requirements, FLUX selects:

1. shortest world distance;
2. lower angular error as a tiebreaker;
3. lower stable slot/id as a deterministic final tiebreaker.

The generic targeting layer retains angle-first as its default so unrelated
research/tests are not silently changed.

## Early acquisition pruning

Before model-name or bone-array reads, the expensive full acquisition path rejects:

- wrong-team candidates for ENEMY or TEAM policy;
- candidates farther than 4096 world units;
- candidates more than 45 degrees left/right of current view.

These are coarse performance gates only. Final Head/FOV/visibility selection remains
authoritative.

A locked target is also dropped if it moves beyond 4096 units.

## Scheduler

Compared with prewarm v1:

- active locked tracking: 2 ms -> 1 ms
- active no-lock reacquisition: 8 ms -> 4 ms
- warm locked tracking: 4 ms -> 3 ms
- warm no-lock acquisition: 12 ms -> 8 ms
- warm best-target refresh: 32 ms -> 16 ms

All worker activity remains off the render thread.

## OFF semantics

When `Aimbot=0`:

- warm acquisition is disabled;
- active Aim Key writes are disabled;
- any retained warm/active lock is cleared by the worker;
- ESP/Misc/visual features are unaffected.

## Unchanged safety/evidence boundaries

- private/offline insecure testing only;
- no anti-cheat bypass/evasion;
- no recoil or spread compensation;
- no Auto Fire or Triggerbot behavior;
- owner-proven enemy visibility remains mandatory;
- Head remains the live semantic target;
- exact build/profile validation remains fail-closed.
