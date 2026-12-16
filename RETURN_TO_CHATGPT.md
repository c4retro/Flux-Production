# Return to FLUX

Read first:

1. `docs/PROJECT_STATE.json`
2. `docs/OPERATING_PROTOCOL.md`
3. `docs/HANDOFF_2026-12-16_FULL_PROJECT_STATE.md`
4. `docs/RECOIL_SAFE_CAP_LOCK_V4.md`
5. `docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md`
6. `docs/HANDOFF_2026-12-13_ROCK_SOLID.md`
7. `docs/PROJECT_NOTEBOOK.md`

Do not begin by choosing the newest-looking feature branch or by treating CI/build success as runtime validation.

Authoritative repository:

`c4retro/Flux-Production`

Authoritative production branch remains:

`main`

Frozen owner-tested runtime checkpoint:

`checkpoint/2026-12-13-skittles-tuned-tested`

Exact frozen owner-tested source:

`8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`

Current research candidate:

`fix/recoil-safe-cap-lock-v4@909f66c49e0f8b4a6282dd1a7105529901b5b6e3`

Current research status:

- CI/build clean;
- 145/145 portable PASS;
- 37/37 game regressions PASS;
- Windows Release x64 PASS;
- **owner runtime rejected for aim quality**.

Latest owner-reported aim defects:

- intermittent failure to snap on the first shot;
- intermittent chest bias despite Head semantic target;
- inconsistent firing/locking behavior;
- timing, spread, recoil and lock behavior require a measured deep dive before further tuning.

No Spread status:

- v1 runtime path froze the game;
- production path is fail-closed/non-interactive;
- do not re-enable blindly.

Casual TEAM targeting status:

- parked;
- teammate spotted-state LOS disproven;
- F9 direct trace/InitTrace work remains experimental and is not part of the current v4 aim candidate.

Known-good aim anchor:

`feature/aim-head-v1@1c318d9175100d3059c579ce172f721cffc9824b`

Owner proved that exact build/model/Head path could snap directly to Head with MMB.

Current protected profile architecture remains external through `c4retro/Cs2Dumper`.

Important profile nuance:

- tracked root `offsets.json` is the older stable 70-entry baseline;
- current aim-mode testing used the separately generated 84-entry strict profile;
- do not infer current aim runtime capability from the tracked root file alone.

Preserve the private offline/LAN scope, generated-profile architecture, exact-build/module-fingerprint validation, and UI/source integrity guards.

The next aim work must begin with instrumentation of first-shot timing, sample age, shot transition, recoil source timing, final applied angle, spread/inaccuracy state, and lock transitions. Do not start by changing another recoil multiplier or scheduler delay.
