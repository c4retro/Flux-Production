# FLUX production handoff — December 12, 2026

## Purpose

This document is the authoritative recovery/handoff point for the FLUX production code after the December 2026 cleanup and native-dumper migration.

The historical repository remains available for audit and recovery, but it is no longer intended to be the long-term active development home after the new production repository is created.

## Scope boundary

FLUX is intended only for private, non-VAC Counter-Strike 2 LAN/practice sessions with the owner's small consenting group.

Do not add anti-cheat bypass, evasion, concealment, or public-matchmaking support. Preserve exact-build/module-fingerprint validation and fail-closed behavior.

## Exact tested production checkpoint

Owner-tested source branch:

- `fix/status-overlay-fps`
- tested commit: `d362f666ede30210fd55111e8174529a3551652a`

Immutable recovery branch created from that exact tested source:

- `checkpoint/2026-12-12-clean-production-tested`

Documentation/archive branch:

- `archive/handoff-2026-12-12`

The checkpoint branch exists specifically so later documentation edits cannot change the exact code snapshot that was tested.

## Current solution

Open:

`FLUX.sln`

Visual Studio configuration:

- Visual Studio 2026
- `Debug | x64`

The cleaned solution contains exactly two projects:

1. `Flux_DLL` -> `flux.dll`
2. `Injector` -> `FluxInjector.exe`

The retired in-repository `FLUX_Research` project is no longer part of production FLUX.

## Native dumper separation

The native C++20 dumper is maintained separately in:

- repository: `c4retro/Cs2Dumper`

The intended update pipeline is:

```text
Cs2Dumper
  -> output\offsets.json
  -> output\flux\offsets.json
  -> FLUX offsets.json
  -> exact game-build/module-fingerprint validation
  -> runtime
```

FLUX should not regain an internal competing dumper or a second current-offset source.

The generated FLUX profile is the source of current game offsets. Current feature code should continue to consume that profile and fail closed when the installed game build/fingerprints do not match.

## Cleanup completed before this checkpoint

Cleanup work was performed from the previously validated readability branch and isolated on:

- `cleanup/dead-file-purge`

Cleanup commits:

- `f105fb24235ca53adac76491e0910aa9d1506e3d` — remove retired research project and historical test scaffolding
- `033d7715df0a39ebfe6f216cb3b9893a422907e8` — finish cleanup of production regression tooling

Compared with `cleanup/readability-pass`, the cleanup removed 59 files and modified 5 support/project/test files.

Major removals included:

- entire old `FLUX_Research` project and its embedded dumper/probe UI
- old research-only game helpers such as:
  - `BoneResearchMath.h`
  - `EntityProbeDiagnostics.h`
  - `ProbeAimDiagnostics.h`
  - `ProbeBuildGate.h`
  - `ProbeEvents.h`
  - `ResearchFieldCatalog.h`
- obsolete version-specific research/probe/dumper tests
- empty future-feature README-only stubs under `features/advanced` and `features/aimbot`

Production ESP, Bunny Hop, renderer, configuration, integration/runtime, shared interfaces/types, generated-profile validation, and Injector source were intentionally preserved.

## FPS overlay follow-up

After cleanup validation, the owner found that the ESP status panel covered the in-game FPS readout.

A single cosmetic change moved the status panel downward:

- old panel Y: 12
- new panel Y: 42
- commit: `d362f666ede30210fd55111e8174529a3551652a`

No offset, feature-selection, scanner, build-validation, or gameplay logic was changed by this fix.

## Build verification

The cleaned production solution was rebuilt by the owner on December 12, 2026 using Visual Studio 2026, `Debug | x64`.

Observed result:

```text
Rebuild All: 2 succeeded, 0 failed, 0 skipped
```

The solution correctly displayed two projects: `Flux_DLL` and `Injector`.

## Runtime verification

Before the dead-file purge, the owner tested the native-dumper -> FLUX profile pipeline through three separate play/exit/relaunch cycles. Each cycle included multiple rounds.

Reported result:

- native C++20 dumper profile generation: PASS
- raw offsets output: PASS
- FLUX-ready converted profile: PASS
- exact-build validation: PASS
- repeated launch/exit/relaunch: PASS
- ESP baseline: PASS
- Bunny Hop: PASS
- no stuttering observed

After the dead-file purge and two-project rebuild, the owner performed another broad runtime regression.

Reported result on December 12, 2026:

- all tested FLUX functionality behaved as expected
- no visible glitches
- no noticeable stutter
- gameplay described as smooth
- approximately 250-300 FPS on an older Intel system with an RTX 2060-class GPU
- FPS/status-overlay positioning fix confirmed good

This is owner-reported runtime evidence, not independent laboratory validation, but it is the strongest known current production checkpoint.

## Local workspace convention

Use normal local desktop paths. The laptop OneDrive Desktop redirect was removed on December 12, 2026.

Recommended layout:

```text
C:\Users\chadh\Desktop\Flux
C:\Users\chadh\Desktop\Cs2Dumper
```

Do not use the former:

`C:\Users\chadh\OneDrive\Desktop\...`

A temporary `Flux-old` folder may exist as the pre-clone safety copy. It is not the canonical repository.

## Recovery instructions if the chat/context is lost

For the exact tested production source:

```powershell
git clone https://github.com/c4retro/Flux.git
cd Flux
git fetch origin
git switch checkpoint/2026-12-12-clean-production-tested
```

Then:

1. open `FLUX.sln`
2. select `Debug | x64`
3. rebuild the solution
4. build/run the separate `Cs2Dumper`
5. use its generated `output\flux\offsets.json` as the FLUX profile
6. preserve exact-build/fingerprint validation
7. perform a short private-LAN runtime regression before new feature work

If a change causes stutter or instability, compare against the checkpoint branch before changing architecture.

## Feature state and development guidance

Current working production features include the existing ESP and Bunny Hop baseline.

Previously heavier ESP additions had been associated with stuttering in older builds. Any future visual additions such as health bars, armor, player names, or weapon names should remain modular and performance-conscious. Add them incrementally and regression-test frame pacing after each meaningful change.

Do not redesign the working GUI or change the generated-profile architecture without a concrete reason.

## Repository transition plan

The historical `c4retro/Flux` repository should remain available as an archive/audit/recovery source.

The next active repository should be a fresh private production repository created from the December 12 tested checkpoint, not from historical `main`.

Recommended new repository name:

`c4retro/Flux-Production`

Seed the new repository from:

`checkpoint/2026-12-12-clean-production-tested`

The new repo should start with the cleaned two-project production tree and this handoff documentation, while the old repository retains the long branch/experimental history.

## Current next step

Create the fresh private production repository, import the exact December 12 checkpoint, make the imported state the new default branch, and continue all normal FLUX development there.

The old `c4retro/Flux` repository then becomes recovery/history only.
