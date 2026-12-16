# Aim Shot Timeline v1

Date: 2026-12-16

## Purpose

This is a read-only diagnostic for the current first-shot / chest-bias investigation.

It does not change target ranking, Head binding, recoil math, visibility, FOV, lock
timers, view-angle write rules, or No Spread.

The current runtime base remains:

`fix/recoil-safe-cap-lock-v4@909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

## Toggle

`F10` toggles the diagnostic.

The diagnostic writes only to the normal FLUX integration log. There is no overlay or
menu change.

## Required profile

Use the matching Cs2Dumper branch:

`research/aim-shot-timeline-profile-v1`

The strict profile contains 89 entries.

Five read-only diagnostics are promoted from the existing Dumper foundation:

- `C_CSPlayerPawn.m_iShotsFired`
- `C_CSPlayerPawn.m_flInterpolatedInaccuracy`
- `C_CSWeaponBase.m_fAccuracyPenalty`
- `CCSPlayer_AimPunchServices.m_predictableBaseTick`
- `CCSPlayer_AimPunchServices.m_predictableBaseTickInterpAmount`

Existing strict fields already provide active weapon, clip, recoil index and AimPunch
service state.

No new runtime offset source is introduced.

## Logged timeline

Every activation edge receives a sequence number.

Lines are prefixed:

`AIMTL`

Important event types:

### READY

The 89-entry diagnostic profile is available.

### LOCK

A warm/active target identity was acquired or changed.

### EDGE

The worker observed a new Aim Key activation.

Fields include:

- worker delay from the input-side edge;
- age of the last warm Head sample at the input edge;
- target stable ID;
- current view angle;
- raw desired Head angle;
- visibility/write status;
- whether shot-state evidence had already changed before the first active worker sample;
- shots fired;
- clip;
- weapon recoil index;
- interpolated inaccuracy;
- accuracy penalty;
- camera view-punch pitch/yaw;
- predictable AimPunch pitch/yaw;
- unpredictable AimPunch pitch/yaw;
- AimPunch predictable tick/interpolation amount.

### EDGE_MISS

The Aim Key edge occurred but no valid target was acquired.

### FIRST_WRITE

The first successful FLUX view-angle write after that activation edge.

The key comparison is:

`FIRST_WRITE.dt_us`

against shot-state changes for the same sequence.

### STATE

A shot-related or accuracy-related field changed.

`shot=1` means at least one of these changed:

- shots fired;
- clip;
- recoil index.

Inaccuracy/accuracy-penalty changes are reported separately.

### DROP

The retained target was discarded, with the reason.

## Primary hypothesis

LMB is currently detected from `GetAsyncKeyState` inside the Present/input callback.

CS2 may process the attack before FLUX observes that LMB transition.

Evidence supporting that hypothesis would be either:

- `EDGE prewrite_shot_evidence=1`; or
- a `STATE shot=1` timestamp earlier than `FIRST_WRITE` for the same activation.

That would prove the first bullet can occur before FLUX applies the desired Head angle.

## Secondary questions

The same trace helps determine:

- whether the warm Head sample is stale at LMB edge;
- whether the desired raw Head angle is correct;
- whether recoil changes the final applied angle away from the raw Head solution;
- whether lock drops/reacquires during firing;
- when inaccuracy and accuracy penalty begin changing relative to the shot.

## Owner test sequence

Use a private/offline `-insecure` Practice session.

Start with:

- one frozen visible enemy;
- Aimbot = 1;
- Aim Key = LMB;
- No Recoil = 0;
- No Spread remains unavailable/fail-closed;
- F6/F7/F8 OFF.

Then:

1. Press F10 once. Log should report the shot timeline toggle and `AIMTL READY`.
2. Aim several degrees away from the enemy Head but inside the selected FOV.
3. Fire five separate single LMB clicks, allowing the weapon to settle between clicks.
4. Hold LMB for one short burst.
5. Press F10 to stop the diagnostic.
6. Preserve the integration log.

Repeat the same test with:

- Aim Key = MMB while firing manually with LMB, to compare pre-acquired/held aim timing;
- No Recoil = 1 only after the baseline trace is captured.

Do not enable multiple bots until single-target timing is understood.

## Interpretation order

1. Did `EDGE` have a valid warm target?
2. What was `warm_head_age_us`?
3. Did shot evidence already change before active processing?
4. When did `FIRST_WRITE` occur?
5. Was raw `desired` still the Head solution?
6. Did `applied` differ because of recoil?
7. Did the target `DROP` or switch?
8. When did inaccuracy/accuracy penalty change?

No behavior change should be made until these questions are answered from owner runtime
evidence.
