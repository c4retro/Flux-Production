# Experimental compatibility checkpoint — build 26879581

Base: `0bafac456344cc7dad3b74575632cb3569faaf48` (review/v0.2.59.2-build26879581-candidates).

This separate branch stages the new build-specific profile for controlled private LAN compatibility testing. It is not a verified release. The November 28 archive remains unchanged. All 63 populated definitions are still unverified candidates; two entries remain missing. The supplied recovery report identifies build 26879581, matching module fingerprints, 33 native signature candidates, and 457 research samples. It does not establish independent semantic proof.

## Changes

- Active profile is explicitly identified as experimental and pinned to the observed build, two SHA-256 fingerprints, module sizes and PE timestamps.
- Exact build and both SHA-256 checks remain mandatory. The old build is not accepted by this branch.
- Existing build-specific constants are synchronized with the archived candidate profile; existing input, rendering, and pointer checks remain.
- ESP and the read-only probe also require the expected profile identity and exact version compatibility.
- Updated build-specific test expectations and added a source-only compatibility contract. Older historical test snapshots remain in their original branches. The historical `tests/verify_research.py` describes a November 16 profile and is not evidence for this branch.
- No changes to the Injector, DX11 renderer, menu, launcher or approved UI assets. No anti-cheat bypass, process-write or concealment functionality added.

## Validation

Remote static inspection: profile has 65 distinct entries, 63 populated, 18 values changed from prior profile, all populated module RVAs fit their declared module sizes, no verified claims. This is not a Windows build or live behavior test. Existing entity layout hypotheses remain unverified; missing bone-array and navigation entries are not enabled. Do not present this branch as stable or independently verified.

## Local use

Open root `FLUX.sln` in Visual Studio 2026, select Debug | x64, Rebuild Solution. Use only a private LAN practice environment with consenting participants, not public matchmaking. If the build or fingerprint differs, the existing strict gate must reject it. If any feature behaves incorrectly, stop and retain logs; do not weaken the gate or substitute unknown offsets.

Rollback: return to the unchanged review branch at `0bafac456344cc7dad3b74575632cb3569faaf48`. No merge to main is part of this checkpoint.
