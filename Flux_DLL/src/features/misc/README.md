# Misc features

## Bunny Hop

`BunnyHop.cpp` / `BunnyHop.h` own Bunny Hop runtime behavior.

The feature no longer embeds build-specific offsets or the November 2026 fixed
fingerprint gate. It loads the generated `offsets.json` profile and requires an
Exact build match through the shared Steam build + client.dll / engine2.dll
fingerprint comparison.

Generated definitions used by Bunny Hop:

- `dwLocalPlayerPawn`
- `dwLocalPlayerController`
- `dwEntityList`
- `CCSPlayerController.m_hPlayerPawn`
- `C_BaseEntity.m_iHealth`
- `C_BaseEntity.m_lifeState`
- `C_BaseEntity.m_fFlags`

`FL_ONGROUND = 1` remains a semantic flag bit, not an offset. The feature still
requires consistent direct/indexed pawn identity, plausible health/life state and
fresh ground samples before emitting the existing Space release/press behavior.

## Configuration

Save and Load use the real ConfigStore through the DLL core. Their status is logged;
no separate preview application is part of this project.
