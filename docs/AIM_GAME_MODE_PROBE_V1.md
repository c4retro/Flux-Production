# Aim Game Mode Probe v1

This checkpoint is diagnostic only. It does not change Aim Players, target selection,
visibility enforcement, FOV, snap behavior, or any other owner-tested aim behavior.

## Purpose

Prove a reliable runtime distinction between team modes and free-for-all modes before
adding mode-aware Aim Players policy.

The generated Dumper profile adds exactly one strict dependency:

- C_CSGameRules.m_pGameModeRules

FLUX already consumes dwGameRules from the strict profile.

## Runtime

Press F8 to toggle the mode probe.

The probe:

1. requires the exact generated profile and exact game build/module fingerprints;
2. reads dwGameRules and C_CSGameRules.m_pGameModeRules;
3. reads the concrete mode-rules object's vtable;
4. attempts bounded MSVC x64 RTTI recovery from client.dll;
5. reports the recognized class plus the client.dll-relative vtable RVA.

Recognized labels are diagnostic only:

- DEATHMATCH for CCSGameModeRules_Deathmatch
- ARMSRACE for CCSGameModeRules_ArmsRace
- NOOP for CCSGameModeRules_Noop
- BASE for CCSGameModeRules
- UNKNOWN otherwise

If RTTI cannot be recovered, VTABLE_RVA is still shown for owner comparison.

## Owner proof

Record the F8 line in at least:

- Casual
- Deathmatch

Only after the owner confirms stable identities should FLUX enforce the agreed policy:

- proven team mode: disable Aim Players and force ENEMY;
- proven FFA mode: keep Aim Players enabled;
- unknown/custom/workshop: keep Aim Players enabled and preserve the user's setting.
