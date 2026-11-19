# Offset report - Flux v0.2

**Installed game verification: NOT TESTED. Verified CS2 offsets: 0.**

Research was retrieved on 2026-11-13 from a2x/cs2-dumper commit `cb01076744f3554324d76b7a4830f0fcdfde95fb` (commit date 2026-11-13T03:40:21Z). The upstream dump reports engine build **14197**, timestamp `2026-11-12T13:07:45.363725600+00:00`. This is a public snapshot, not identification of the locally installed game, and not a Steam build ID.

The supplied profile has **40 available but unverified values** and **2 explicitly missing definitions**. All verified dates/evidence are null. Expected installed Steam build and client/engine SHA256 values are deliberately null. No definition is usable as verified game data.

## Source and discovery methods

| Source | Evidence | Method |
| --- | --- | --- |
| G | [Pinned offsets.json](https://raw.githubusercontent.com/a2x/cs2-dumper/cb01076744f3554324d76b7a4830f0fcdfde95fb/output/offsets.json) | Public generated module-relative RVA output; upstream pattern analysis, not executed here |
| S | [Pinned client_dll.json](https://raw.githubusercontent.com/a2x/cs2-dumper/cb01076744f3554324d76b7a4830f0fcdfde95fb/output/client_dll.json) | Public generated Source 2 schema field offsets; generator not executed here |
| T | [Pinned client_dll.hpp](https://raw.githubusercontent.com/a2x/cs2-dumper/cb01076744f3554324d76b7a4830f0fcdfde95fb/output/client_dll.hpp) | Published field type declarations; 32 selected fields checked against matching declarations |

The copied source files, SHA256 provenance and published declarations are under `docs/research/`. `tests/verify_research.py` checks copied hashes and every supplied value against those files. This verifies provenance only.

## Definition inventory

Every row has the same compatibility limit: reported upstream engine build 14197 only; the installed Steam build and loaded-module fingerprints have not been matched. Retrieval date is 2026-11-13 for every entry. **Date verified is Never for every row.** Field types are interpreted from published declarations; opaque inline structures are not treated as pointers.

| Name | Module / structure | Kind | Type | Value | Source | Status | Date verified |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `dwLocalPlayerController` | `client.dll` / `module` | module_rva | pointer64 | `0x252b0c8` | G | unverified | Never |
| `dwLocalPlayerPawn` | `client.dll` / `module` | module_rva | pointer64 | `0x2553d38` | G | unverified | Never |
| `dwEntityList` | `client.dll` / `module` | module_rva | pointer64 | `0x2709010` | G | unverified | Never |
| `dwGameEntitySystem` | `client.dll` / `module` | module_rva | pointer64 | `0x2709010` | G | unverified | Never |
| `dwViewAngles` | `client.dll` / `module` | module_rva | vec3 | `0x256a4b8` | G | unverified | Never |
| `dwViewMatrix` | `client.dll` / `module` | module_rva | matrix4x4 | `0x2559640` | G | unverified | Never |
| `dwViewRender` | `client.dll` / `module` | module_rva | pointer64 | `0x255a008` | G | unverified | Never |
| `dwBuildNumber` | `engine2.dll` / `module` | module_rva | int32 | `0x6b2d18` | G | unverified | Never |
| `CCSPlayerController.m_hPlayerPawn` | `client.dll` / `CCSPlayerController` | field_offset | handle32 | `0x92c` | S/T | unverified | Never |
| `CBasePlayerController.m_hPawn` | `client.dll` / `CBasePlayerController` | field_offset | handle32 | `0x6bc` | S/T | unverified | Never |
| `CBasePlayerController.m_bIsLocalPlayerController` | `client.dll` / `CBasePlayerController` | field_offset | uint8 | `0x790` | S/T | unverified | Never |
| `C_BasePlayerPawn.m_hController` | `client.dll` / `C_BasePlayerPawn` | field_offset | handle32 | `0x14bc` | S/T | unverified | Never |
| `C_BaseEntity.m_iHealth` | `client.dll` / `C_BaseEntity` | field_offset | int32 | `0x34c` | S/T | unverified | Never |
| `C_BaseEntity.m_iMaxHealth` | `client.dll` / `C_BaseEntity` | field_offset | int32 | `0x348` | S/T | unverified | Never |
| `C_BaseEntity.m_iTeamNum` | `client.dll` / `C_BaseEntity` | field_offset | uint8 | `0x3e7` | S/T | unverified | Never |
| `C_BaseEntity.m_lifeState` | `client.dll` / `C_BaseEntity` | field_offset | uint8 | `0x354` | S/T | unverified | Never |
| `C_BaseEntity.m_pGameSceneNode` | `client.dll` / `C_BaseEntity` | field_offset | pointer64 | `0x330` | S/T | unverified | Never |
| `CGameSceneNode.m_vecAbsOrigin` | `client.dll` / `CGameSceneNode` | field_offset | vec3 | `0xc8` | S/T | unverified | Never |
| `C_BasePlayerPawn.m_vOldOrigin` | `client.dll` / `C_BasePlayerPawn` | field_offset | vec3 | `0x14a4` | S/T | unverified | Never |
| `C_BasePlayerPawn.v_angle` | `client.dll` / `C_BasePlayerPawn` | field_offset | vec3 | `0x13a8` | S/T | unverified | Never |
| `C_CSPlayerPawn.m_angEyeAngles` | `client.dll` / `C_CSPlayerPawn` | field_offset | vec3 | `0x3630` | S/T | unverified | Never |
| `C_BasePlayerPawn.m_pCameraServices` | `client.dll` / `C_BasePlayerPawn` | field_offset | pointer64 | `0x1328` | S/T | unverified | Never |
| `CPlayer_CameraServices.m_vecCsViewPunchAngle` | `client.dll` / `CPlayer_CameraServices` | field_offset | vec3 | `0x48` | S/T | unverified | Never |
| `C_BasePlayerPawn.m_pWeaponServices` | `client.dll` / `C_BasePlayerPawn` | field_offset | pointer64 | `0x12f0` | S/T | unverified | Never |
| `CPlayer_WeaponServices.m_hActiveWeapon` | `client.dll` / `CPlayer_WeaponServices` | field_offset | handle32 | `0x60` | S/T | unverified | Never |
| `C_EconEntity.m_AttributeManager` | `client.dll` / `C_EconEntity` | field_offset | opaque | `0x1290` | S/T | unverified | Never |
| `C_AttributeContainer.m_Item` | `client.dll` / `C_AttributeContainer` | field_offset | opaque | `0x50` | S/T | unverified | Never |
| `C_EconItemView.m_iItemDefinitionIndex` | `client.dll` / `C_EconItemView` | field_offset | uint16 | `0x1ba` | S/T | unverified | Never |
| `C_BasePlayerWeapon.m_iClip1` | `client.dll` / `C_BasePlayerWeapon` | field_offset | int32 | `0x1928` | S/T | unverified | Never |
| `C_BasePlayerWeapon.m_nNextPrimaryAttackTick` | `client.dll` / `C_BasePlayerWeapon` | field_offset | int32 | `0x1918` | S/T | unverified | Never |
| `C_CSWeaponBase.m_flRecoilIndex` | `client.dll` / `C_CSWeaponBase` | field_offset | float32 | `0x1a68` | S/T | unverified | Never |
| `CSkeletonInstance.m_modelState` | `client.dll` / `CSkeletonInstance` | field_offset | opaque | `0x140` | S/T | unverified | Never |
| `CModelState.m_hModel` | `client.dll` / `CModelState` | field_offset | opaque | `0xa0` | S/T | unverified | Never |
| `C_CSPlayerPawn.m_pAimPunchServices` | `client.dll` / `C_CSPlayerPawn` | field_offset | pointer64 | `0x1598` | S/T | unverified | Never |
| `CCSPlayer_AimPunchServices.m_predictableBaseAngle` | `client.dll` / `CCSPlayer_AimPunchServices` | field_offset | vec3 | `0x50` | S/T | unverified | Never |
| `CCSPlayer_AimPunchServices.m_unpredictableBaseAngle` | `client.dll` / `CCSPlayer_AimPunchServices` | field_offset | vec3 | `0xa4` | S/T | unverified | Never |
| `C_BasePlayerPawn.m_pMovementServices` | `client.dll` / `C_BasePlayerPawn` | field_offset | pointer64 | `0x1330` | S/T | unverified | Never |
| `C_BaseEntity.m_fFlags` | `client.dll` / `C_BaseEntity` | field_offset | uint32 | `0x3f4` | S/T | unverified | Never |
| `C_BaseEntity.m_vecVelocity` | `client.dll` / `C_BaseEntity` | field_offset | vec3 | `0x430` | S/T | unverified | Never |
| `CPlayer_MovementServices.m_flForwardMove` | `client.dll` / `CPlayer_MovementServices` | field_offset | float32 | `0x1c0` | S/T | unverified | Never |
| `CModelState.bone_array` | `client.dll` / `CModelState` | field_offset | opaque | null | S/T | missing | Never |
| `Navigation.navmesh` | `client.dll` / `Navigation` | field_offset | opaque | null | S/T | missing | Never |

## Relationships and unresolved data

- Local controller and pawn globals are pointer-storage candidates. Controller `m_hPlayerPawn` / `m_hPawn` and pawn `m_hController` are entity handles, not pointers. No guessed entity bucket stride, handle mask or serial-number algorithm is implemented.
- Health/team/life state belong to C_BaseEntity. Position is represented by scene-node absolute origin and the pawn old-origin field; those are distinct semantics and are not substituted for each other.
- Camera-service pointers, view angles and the view matrix have separate definitions. No projection or camera mutation feature is enabled.
- Weapon identification needs the verified weapon-service handle, a separately validated entity resolver, then inline attribute-manager/item members and a uint16 item-definition index. Opaque inline members are not dereferenced as pointer64.
- A scene node is not automatically a CSkeletonInstance. Model state is an inline structure. No bone-array address, stride, transform format or semantic bone mapping was found/validated. The missing bone-array entry is explicitly null.
- Aim-punch services and recoil-index fields are research data only. No compensation or writes are implemented.
- Movement services, flags, velocity and a movement-service field are inventoried read-only. No navmesh/provider address or pathfinding interface was verified; the navigation definition is null. There is no automated navigation.

## Runtime manager and promotion policy

`src/game/OffsetManager.*` is the common access point. Module RVAs and object fields are separate kinds; fields require an explicit instance. Checked addition, canonical user ranges, module extents and readable-page checks reject invalid resolutions. Unavailable definitions never fall back to old constants.

| Diagnostic | Meaning |
| --- | --- |
| available_verified | Exact build/fingerprints, local semantic proof for this process/base/instance, and live recheck pass |
| available_unverified | Value exists but profile binding or local proof is absent; no usable address returned |
| missing | Definition/value absent, including explicit null bone/nav entries |
| stale | Known expected Steam build or module fingerprint mismatches observed state |
| invalid_address | Bad base, overflow, out-of-image storage, unreadable/guarded bytes or failed read |
| unsupported_version | Unsupported platform or required installed identity/module information unavailable |

A `verified` claim in JSON cannot promote a value. The manager additionally requires a successful local read plus caller-supplied semantic verification and evidence. Proofs are scoped to process creation identity, module hashes/bases, object address and profile generation; reload revokes them and changed data is rechecked. No CS2 semantic verifier was installed or run in this milestone. Controlled-buffer tests are not game verification.

Do not set the Steam build to 14197 merely to match the source engine number. Capture the real manifest build, on-disk module hashes and relevant runtime observations first. No source profile is automatically refreshed or trusted after an update. Updating validated JSON definitions does not require feature modules to copy offsets.

## Native verification still required

Run `--diagnose-cs2` on Windows to identify the actual build/modules/backend. The optional section scans produce candidate matches only. Record a reviewed exact profile, controlled in-game semantic observations and verification date/evidence before using any data. No memory modification or active gameplay feature is included.
