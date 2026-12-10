# Generated-profile ESP and Bunny Hop feature wiring

Date: 2026-12-09

FLUX branch: `feature/generated-profile-feature-wiring`

Companion dumper branch: `c4retro/Cs2Dumper:feature/feature-offset-dependencies`

## Goal

Make gameplay feature source depend on the generated `offsets.json` profile
instead of compiling build-specific addresses and fixed November fingerprints
into the feature implementation.

## Feature layout

```text
Flux_DLL/src/features/
├── esp/
│   ├── Esp.cpp
│   └── Esp.h
└── misc/
    ├── BunnyHop.cpp
    ├── BunnyHop.h
    └── BunnyHopDecision.h
```

The superseded `ExperimentalEsp.{h,cpp}` and
`src/integration/BunnyHopRuntime.{h,cpp}` files are removed.

## ESP

`Esp.cpp` loads the runtime `offsets.json`, caches its required named
definitions and stores the profile's expected game version. Initialization calls
`inspectInstalledGame()` and requires `compareVersions(...)=Exact`.

The old `kProbeProfileId` and `probeFingerprintMatches()` gameplay gates are no
longer used by ESP. The fixed probe gate remains available to the research/probe
tool where historical baseline comparison is still useful.

The three previous hard-coded bot-control fields are now generated profile entries:

- `CCSPlayerController.m_bControllingBot`
- `CCSPlayerController.m_bPawnIsAlive`
- `CCSPlayerController.m_hOriginalControllerOfCurrentPawn`

The current Box renderer and ALL/ENEMY/TEAM filter behavior are preserved.
Health/Weapon/Glow/X-Ray remain inactive menu capabilities on this branch.

## Bunny Hop

`BunnyHop.cpp` loads these values by name:

- `dwLocalPlayerPawn`
- `dwLocalPlayerController`
- `dwEntityList`
- `CCSPlayerController.m_hPlayerPawn`
- `C_BaseEntity.m_iHealth`
- `C_BaseEntity.m_lifeState`
- `C_BaseEntity.m_fFlags`

The previous hard-coded values `0x255EAB8`, `0x2536300`, `0x27145B0`,
`0x92C`, `0x34C`, `0x354` and `0x3F4` are no longer present in Bunny Hop
feature source.

`FL_ONGROUND = 1` remains as a semantic bit mask. It is not a memory offset.

The existing Space release/press behavior, landing sampler, pawn consistency
checks and fail-closed behavior are preserved.

## FLUX Research

`FluxResearch.exe` now uses the same generated profile compatibility gate.
`ProbeCs2.cpp` no longer includes `ProbeBuildGate.h`, checks a fixed
`kProbeProfileId`, or compares against hard-coded November fingerprints.

The probe loads the runtime `offsets.json` and permits offset-based read-only
sampling only when `compareVersions(profile.expectedVersion, installed.version)`
returns `Exact`. A stale or missing generated profile still fails closed and
triggers candidate recovery/research instead of gameplay reads.

## Dumper inventory

The companion C++20 dumper exporter now emits 68 offset definitions and 3
signatures. The increase from 65 to 68 is intentional and consists solely of the
three ESP bot-control schema dependencies above.

The exporter still includes:

- `CModelState.bone_array` as the derived +0x80 candidate
- `Navigation.NavSystem001` from `navsystem.dll`
- Steam build ID
- Source build number
- on-disk module SHA256 values
- PE timestamps and image sizes

Fresh candidates remain `unverified` until runtime evidence supports them.

## Validation performed in this change

Source-level audit confirms:

```text
DUMPER_FLUX_OFFSET_SPECS=68
DUMPER_BONE_ARRAY_ENTRY=PRESENT
DUMPER_NAVSYSTEM001_ENTRY=PRESENT
DUMPER_BOT_CONTROL_FIELDS=3/3_PRESENT

FLUX_ESP_SOURCE=Esp.cpp
FLUX_BUNNYHOP_SOURCE=BunnyHop.cpp
OLD_EXPERIMENTAL_ESP_FILES=REMOVED
OLD_BUNNYHOP_RUNTIME_FILES=REMOVED
BUNNYHOP_BUILD_SPECIFIC_ADDRESS_CONSTANTS=REMOVED
ESP_FIXED_PROBE_GATE=REMOVED
BUNNYHOP_FIXED_PROBE_GATE=REMOVED
RESEARCH_FIXED_PROBE_GATE=REMOVED
```

Windows/MSVC compilation and live CS2 operation were not run in the authoring
environment and must not be represented as PASS until tested locally.
