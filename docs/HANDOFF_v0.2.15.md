# Flux v0.2.15 development handoff

- Starting point: `Flux_v0.2.14.zip` (preserve it as rollback).
- Purpose: User-specified in-game menu rows and feature availability; **no** new gameplay features.
- New menu: Aimbot [Fire Key, Auto Fire, Smoothing, FOV, Bone]; ESP [Box, Glow, Health, Weapon]; Tools [Resolver, Anti-Aim, Radar]; Misc [Theme, Save, Load].
- Only Box, Theme, Save and Load selectable in shipping configuration. Everything unimplemented gray and inert.
- Fire Key = NONE/LMOUSE/MIDMOUSE/SHIFT; Bone = Head/Body/Dick/Feet, both stored but inactive. Aimbot-capability unit tests cover mutual Fire Key/Auto Fire disabling.
- Load is implemented on Enter; missing/invalid file must be nonfatal; Save dot unchanged.
- Compatibility: Existing schema_version 1 profiles accepted; legacy keys retained.
- Unchanged: `ExperimentalEsp.cpp`, `ExperimentalEsp.h`, `Dx11Renderer.cpp`, game offset profile, injector, hooks, loader.
- Remaining known issue: live v0.2.14 ESP reported local pawn not linked into entity list. Obtain short 30-60-second `--probe-cs2` JSONL from private `-insecure` bot session to diagnose; no ESP accuracy claim yet.
- Validation: Portable 61 tests pass; Windows/MSVC compilation and live visual/menu interaction pending.
- Next task after testing: Analyze entity diagnostics, make targeted linkage correction only with evidence.
