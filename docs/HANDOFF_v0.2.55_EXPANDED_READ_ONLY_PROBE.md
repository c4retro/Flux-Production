# FLUX v0.2.55 - Expanded read-only research probe

## Status and purpose

**Source candidate for Windows/MSVC and live private-session verification.** Branch to be published separately from the validated gameplay checkpoints. Starting point is FLUX v0.2.54 two-project structure (`45406437057b438693e4e9660475a3f060b3677d`). This change ONLY expands the GUI's read-only Probe backend and portable test helpers. It does not restore Box ESP or Bunny Hop after a new CS2 update, make the aimbot work, change process injection, update offsets, or change the appearance of the approved menu.

The CS2 update reportedly broke Box ESP and Bunny Hop. At source baseline, the probe's only permissible active offset sampling is for **Steam build 26772654** paired with pinned `client.dll` and `engine2.dll` hashes. A different build or DLL fingerprint means **unknown offset compatibility**, regardless of which values remain unchanged across dumps.

## Key change: never lose update fingerprints

The old probe returned immediately on an unknown build, before opening its JSONL report. v0.2.55 opens `bin/x64/Debug/reports/probe-<pid>-<tick>.jsonl` as soon as game module inventory is ready and writes:

- `session` with actual Steam build, hashes, image sizes, timestamps, module bases, exact old research fingerprint, old profile ID, and relevant offset candidate inventory.
- `compatibility` with `blocked_no_offset_reads` and a specific reason if the build, hashes or profile do not match.
- `summary` with `samples=0`, `offset_reads_attempted=0`, and `new_fingerprint_captured=true`.

**Build mismatch exits with status 4 after saving the report.** This is an intentional, truthful non-success status. No module-relative/field offset reads are performed on an unknown build. The launcher still presents the status in its existing console UI. The user should send this report together with a fresh CS2 Dumper snapshot before changing any offsets or compatibility gate.

## New sampled diagnostics (ONLY when full old-build gate matches)

The pinned-build live sampling retains the v0.2.48 probe sample, entity_candidate, local_link, projection, event and summary formats. The following fields are added without changing the game's memory:

| Field / block | Research function and limitations |
| --- | --- |
| `sample.movement_flags_candidate` | Read-only `m_fFlags` as an unverified `uint32`. |
| `sample.on_ground_bit0_candidate` | Raw bit zero interpretation; candidate only, not proof of grounded status. |
| `sample.movement_services_pointer_candidate` | Checks plausibility of movement service pointer. |
| `sample.forward_move_candidate` | Bounded float read if both corresponding fields exist. |
| `entity_candidates.local_cross_check.controlling_bot_candidate` | Reads pinned-build bot-control flag alongside `controller_alive_candidate` and original bot controller handle. |
| `candidate_players[].bone_research` | Checks that scene+`CSkeletonInstance.m_modelState` is readable; if an explicit pointer64 bone array field is available in a **future** build-matched profile, records up to 24 candidate translations, using hypothesized 0x20 transform stride and +0x10 translation offset. No claimed bone identity, world-space convention or verified head position. |
| `candidate_players[].target_geometry_dry_run` | Pure calculations of tentative distance, pitch, yaw, angular deltas and 5-degree diagnostic FOV using **pawn origin+72**. Not a bone or automated aim target. |
| `entity_candidates.target_geometry` | Diagnostic lowest angular error and candidate slot, not an aim selection action. |

Skeleton transform sampling is bounded to **two candidate players per entity snapshot** (snapshots every fifth 1-second sample). `CModelState.bone_array` is currently **missing/null** in `offsets.json` and is deliberately NOT guessed or auto-filled. The v0.2.55 probe therefore captures `bone_array_offset_missing` rather than inventing anatomical positions. Even where translations are later readable, bone indices and model-local versus world-space coordinates must be validated visually before any head/neck/chest labels are assigned.

No writing to game memory, no camera control, no `SendInput`, and no gameplay changes occur in Probe. Head/neck bone mapping, aimbot and any aim automation remain unimplemented and greyed out.

## How to build and run

1. Keep the verified v0.2.52 gameplay folder and v0.2.54 source backup intact. Extract the v0.2.55 source to a **new** directory.
2. Open **`FLUX.sln`** in Visual Studio 2026, select **Debug | x64**, and **Rebuild Solution**. There are exactly two production projects: `Flux_DLL` and `Flux_Launcher_GUI`. The launcher backend is embedded in the GUI binary; do not look for `injector.exe`.
3. Launch a private/offline `-insecure` CS2 practice session. Open `FluxLauncher.exe` and press **Console -> Probe**. The new build will almost certainly block old offset reads, but it should still save the session/compatibility/summary JSONL.
4. Open `bin/x64/Debug/reports/` and find the newest `probe-*.jsonl`. Use GUI **Copy** to capture console diagnostics if it failed to write the file.
5. Run **Diagnosis** separately and run the native CS2 Dumper against the updated game. Send the JSONL, diagnosis result and fresh dumper offsets/schema. Avoid mixing previous-build `offsets.json` into a new fingerprinted profile.
6. Once build and schema are established, a separate reviewed update can refresh offset candidates and enable the expanded sample path. Then test standing, crouching, jumping, walking, spectating, bot takeover and respawn to validate semantics.

## Boundaries, integrity, and recovery

- No changes to `Flux_DLL/src/features/esp/ExperimentalEsp.cpp`, `src/integration/BunnyHopRuntime.cpp`, `src/integration/Runtime.cpp`, menu layout, menu capability mapping, GUI UI or DX11 renderer.
- No modifications to `offsets.json` or pinned research hashes; the branch does not claim compatibility with the newly updated game.
- Adds portable `src/game/ProbeAimDiagnostics.h` and corresponding tests. The geometry helper never reads or writes another process.
- Existing protected UI SHA manifest remains immutable; the 2-project audit must still pass.
- Last owner-confirmed gameplay branch: `fix/v0.2.52-bot-pawn-ownership` at `2561c3c82f6e2a6a0e63c5406f5d32edaa0961e3` (old CS2 build). Last structure branch: `refactor/v0.2.54-two-project-structure` at `45406437057b438693e4e9660475a3f060b3677d` (Windows consolidation unverified).
- Source tests, static checks, and GitHub workflow do **not** prove Windows/MSVC compilation or safe live behavior. Those require the owner's test.

## Follow-on priorities

1. Restore compatibility evidence for ESP and Bunny Hop: new build ID, both module hashes, `dwLocalPlayerPawn`, `dwLocalPlayerController`, `dwEntityList`, `dwViewMatrix`, scene/origin/flags, pointer resolution and on-ground transitions.
2. Validate skeleton field layout and bone array offset by reproducible, bounded observation, not offset guessing.
3. Map bone transforms visually with model/animation variations. Only after successful validation consider aim-selection geometry driven by actual bone positions. All aim behavior remains a future, separate milestone.
