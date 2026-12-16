# Recoil Safe Cap + Lock Recovery v4

Date: 2026-12-16

## Owner observations

- Head targeting itself is correct again.
- Enabling No Recoil can pitch the view violently upward.
- Aim lock still feels slightly sticky/odd when the user moves the mouse.

## Recoil diagnosis

v3 intentionally prevented recoil from ever moving below the semantic Head solution,
but it used:

`abs(punchPitch) * 2.25`

That means a negative/noisy AimPunch pitch was mirrored into a positive upward
correction. A sufficiently large but still accepted sample could therefore push the
view dramatically toward the sky.

## Recoil v4

The recoil scale is slightly stronger:

`2.25 -> 2.35`

but the application is much more conservative:

- only positive AimPunch pitch contributes to vertical compensation;
- negative pitch contributes zero vertical correction;
- vertical correction is capped at 4 degrees per application;
- yaw correction is capped to +/-4 degrees;
- AimPunch samples above 10 degrees on either axis are rejected as implausible;
- the semantic Head solution remains the vertical floor.

This preserves the request for slightly stronger recoil control without allowing one
bad sample to dominate the aim solution.

## Aim Lock v12

The previous visibility retention was intentionally generous:

- 200 ms write grace;
- 1000 ms retained target.

That removed expensive reacquisition stalls, but could make the lock feel stubborn.

v12 uses:

- 120 ms write grace;
- 400 ms retained target.

Additionally, if local visibility is missing and the user moves beyond the configured
acquisition FOV, FLUX immediately discards that stale retained target and performs
normal closest-first reacquisition in the same worker pass.

This keeps short spotted-mask flicker cheap while allowing deliberate mouse movement
to switch targets quickly.

## Unchanged

- Head semantic source index remains 7;
- closest-first ranking;
- 4096-unit acquisition/tracking cap;
- +/-45 degree coarse acquisition cone;
- 1 ms active locked tracking;
- LMB/MMB/CTRL Aim Key;
- Aimbot 1/0;
- No Spread remains fail-closed/non-interactive;
- private/offline `-insecure` scope.
