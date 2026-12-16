# Return to FLUX

Read first:

1. `docs/PROJECT_STATE.json`
2. `docs/OPERATING_PROTOCOL.md`
3. `docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md`
4. `docs/AIM_TEAM_SELECT_POLICY_V7.md`
5. `docs/HANDOFF_2026-12-13_ROCK_SOLID.md`
6. `docs/PROJECT_NOTEBOOK.md`

Do not begin by choosing the newest-looking feature branch or by treating candidate discovery as runtime validation.

Authoritative repository:

`c4retro/Flux-Production`

Authoritative current branch:

`main`

Frozen owner-tested runtime checkpoint:

`checkpoint/2026-12-13-skittles-tuned-tested`

Exact owner-tested runtime source commit:

`8e2262bd745d9e2c66c221a5d5aad57d20cad8d8`

Current handoff:

`docs/HANDOFF_2026-12-13_ROCK_SOLID.md`

Current production solution contains exactly:

- `Flux_DLL`
- `Injector`

Current working owner-tested features:

- ESP
- Bunny Hop
- Skittles

Current tested generated profile:

- source build `14201`
- Steam build `27215354`

Offset generation belongs only to:

`c4retro/Cs2Dumper`

Do not use old feature/package/test branches as source-download shortcuts. Do not restore retired source trees, historical offset snapshots, embedded dumpers, or hidden offset fallbacks.

Preserve the private offline/LAN scope, generated-profile architecture, exact-build/module-fingerprint validation, and the UI/source integrity guards.

## Optional recovery capsule

If a saved recovery capsule is available, read `docs/RECOVERY_CAPSULE.md` and inspect its `FLUX_RECOVERY_MANIFEST.json` for SHA-256 file identity. A capsule is optional evidence only and is never required to build or run FLUX.


## Current aim-mode research candidate

Current candidate branch:

`feature/aim-team-select-policy-v7`

Exact candidate commit:

`9a204f510edf0ec2d53c9daaa8946ed658d0184a`

Matching Dumper profile:

- `c4retro/Cs2Dumper@d2267a22b6fa5bde3f625f8eae80a9bf74f4e638`
- 84 strict runtime entries.

Current owner-approved Aimbot mode behavior:

- Casual: `Team Select = ENEMY / TEAM`;
- Deathmatch: `Team Select` greyed with no displayed value; runtime uses automatic ALL-player FFA semantics.

Important unresolved item:

- Casual TEAM targeting still requires a separately proven teammate LOS mechanism.
- The spotted-state path is proven unusable for teammate LOS in Casual.
- Do not disable visibility checks to make TEAM appear functional.

Performance hotfix inherited by the current candidate:

- locked tracking: 8 ms;
- failed acquisition: 24 ms.

Read `docs/HANDOFF_2026-12-16_AIM_MODE_TEAM_SELECT.md` before changing this workstream.
