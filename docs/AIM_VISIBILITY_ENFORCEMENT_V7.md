# Aim Visibility Enforcement v7

Owner runtime evidence on the exact supported build established the local visibility mapping:

- visible target: SPOTTED=1, BIT[L]=0, BIT[L-1]=1
- same locked target behind a solid wall: SPOTTED=0, BIT[L]=0, BIT[L-1]=0

v7 therefore uses the generated `EntitySpottedState_t.m_bSpottedByMask` field and the
owner-observed local-controller mapping `controller slot - 1`.

Behavior:

- acquisition requires the target's local visibility bit to be set;
- a retained MMB lock is dropped when that bit clears;
- FOV remains acquisition-only;
- Aim Players ENEMY/ALL behavior is unchanged;
- Head remains source index 7;
- v6 guarded in-process acquisition and 8 ms locked cadence are unchanged;
- F7 visibility probe remains available as a diagnostic;
- exact build and module fingerprint checks remain fail-closed.

No trace/ray signature, hardcoded live offset, smoothing, triggerbot, autofire,
recoil/spread change, or anti-cheat behavior is introduced.
