# ESP feature

`Esp.cpp` / `Esp.h` own the runtime Box ESP logic. Build-specific offsets and
fingerprints are not compiled into the feature.

The feature loads the generated `offsets.json` beside the FLUX runtime files and
requires the profile's Steam build plus client.dll / engine2.dll fingerprints to
match the installed game through the shared `compareVersions()` gate.

Required generated definitions currently include:

- `dwLocalPlayerPawn`
- `dwLocalPlayerController`
- `dwEntityList`
- `dwViewMatrix`
- `CCSPlayerController.m_hPlayerPawn`
- `CCSPlayerController.m_bControllingBot`
- `CCSPlayerController.m_bPawnIsAlive`
- `CCSPlayerController.m_hOriginalControllerOfCurrentPawn`
- `C_BaseEntity.m_iHealth`
- `C_BaseEntity.m_iTeamNum`
- `C_BaseEntity.m_pGameSceneNode`
- `CGameSceneNode.m_vecAbsOrigin`

The current Box visualizer remains read-only and uses bounded player/entity reads.
The Players selector (ALL / ENEMY / TEAM) is wired. Health, Weapon, Glow and X-Ray
remain separate menu placeholders on this branch.

Box height still uses the preserved +72 unit candidate. The generated profile now
also contains `CSkeletonInstance.m_modelState` and `CModelState.bone_array` for
future bone-based geometry, but this refactor does not silently promote those
candidates into a new visual behavior.

A profile match is necessary but does not by itself prove every field semantically.
The live ESP path continues to reject implausible pointers, health, teams, handles,
origins and matrix values before drawing.

Use only in the project's private `-insecure` test scope.
