# FLUX feature source layout

Date: 2026-12-18

## Purpose

Each production feature category now has an obvious source home and a primary
`.cpp` implementation. This refactor changes organization only; it does not
change runtime behavior or the protected Cs2Dumper/profile flow.

```text
Flux_DLL/src/features/
|-- aiming/
|   |-- Aimbot.h
|   |-- Aimbot.cpp
|   |-- AimMath.h
|   |-- AimTargeting.h
|   |-- AimRuntimeAcquisition.h
|   |-- AimRecoil.h
|   `-- diagnostics/
|-- esp/
|   |-- Esp.h
|   `-- Esp.cpp
|-- movement/
|   |-- BunnyHop.h
|   `-- BunnyHop.cpp
`-- visuals/
    |-- Skittles.h
    |-- Skittles.cpp
    |-- VisualSuppressions.h
    `-- VisualSuppressions.cpp
```

## Ownership rules

- `Aimbot.cpp` owns production aim activation, acquisition, tracking, recoil
  application, and final view-angle writes.
- `Esp.cpp` owns production player ESP acquisition and rendering data.
- `BunnyHop.cpp` owns movement automation for the existing Space-key behavior.
- `Skittles.cpp` owns the static world-material tint.
- `VisualSuppressions.cpp` owns No Flash and No Smoke.
- Read-only aiming probes remain under `aiming/diagnostics` and do not own
  production target behavior.

`Runtime.cpp` remains the coordinator. It reads settings/input and calls each
category's public entry point; feature implementations do not move into
`DllMain.cpp`.

## Behavior-preservation boundary

This refactor intentionally does not change:

- offsets or the external generated-profile architecture;
- Aim Key behavior, FOV, target ranking, Head binding, visibility, or lock timing;
- recoil or spread behavior;
- F10 shot-timeline fields or test sequence;
- ESP, Bunny Hop, Skittles, No Flash, or No Smoke behavior;
- the owner-approved menu or Injector UI.

The branch must pass project/hygiene/UI audits, portable regressions, Windows
Release x64 compilation, and then the normal private/offline owner regression
before promotion.
