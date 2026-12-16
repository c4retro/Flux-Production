# Aim Prewarm Fast Lock v1

Date: 2026-12-16

## Goal

Improve LMB first-shot timing and live Head tracking without changing the proven aim
math, visibility gate, FOV semantics, Team Select policy, or the selected Aim Key.

## Runtime design

When CS2 is focused and the FLUX menu is hidden, AimAssist keeps one candidate warm.

Warm mode is read-only:

- exact-build/model checks still apply;
- owner-proven enemy visibility still applies;
- Head remains the only consumed semantic bone;
- the current production FOV remains the acquisition cone;
- no view-angle write occurs while the Aim Key is up.

Warm locks are not persistent gameplay locks. While the key is up:

- a target is dropped when it leaves the current FOV;
- the best candidate is refreshed every 32 ms;
- validated fast-track reads run every 4 ms once a warm target exists;
- failed/no-target acquisition is bounded to a 12 ms cadence.

When the selected Aim Key is pressed:

- the worker is awakened immediately rather than waiting for its next timer tick;
- an already-warm target skips the expensive full 64-slot acquisition scan;
- locked tracking runs at a 2 ms cadence;
- a missing lock reacquires at an 8 ms cadence;
- after activation, FOV returns to the existing acquisition-only semantics and the
  target remains persistent until key release or target/local/visibility invalidation.

## Why this targets the LMB accuracy problem

MMB previously gave the worker time to acquire a target before the user fired. LMB
starts weapon fire at the same time the Aim Key becomes active, so the old design could
begin its expensive acquisition after the shot had already started.

Prewarm moves that expensive selection work before the click while keeping warm mode
strictly read-only.

## Unchanged

- Aim Key choices remain LMB / MMB / CTRL, default LMB;
- no Auto Fire;
- no Triggerbot behavior;
- no recoil compensation;
- no spread modification;
- no teammate-LOS/F9 experiment;
- no offset-flow change;
- no menu redesign.

## Owner runtime proof

Verify in private/offline insecure mode:

1. LMB acquires/snap-tracks immediately on a visible enemy Head;
2. first-shot accuracy improves versus Aim Key v1;
3. MMB and CTRL still behave normally;
4. moving off a target before pressing LMB does not snap back to the stale target;
5. visibility loss still drops the active lock;
6. no meaningful FPS/frame-pacing regression while the key is up or held.
