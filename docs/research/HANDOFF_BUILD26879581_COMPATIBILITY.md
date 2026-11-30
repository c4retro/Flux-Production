# Experimental compatibility checkpoint — build 26879581

Base: `0bafac456344cc7dad3b74575632cb3569faaf48` (review/v0.2.59.2-build26879581-candidates).

This separate branch stages the new build-specific profile for controlled private LAN compatibility testing. It is not a verified release. The November 28 archive remains unchanged. All 63 populated definitions are still unverified candidates; two entries remain missing. Prior handoff notes record build 26879581, matching module fingerprints and 33 native signature candidates. The previous compatibility note also recorded 457 research samples; the raw report was not reopened for this documentation audit. It does not establish independent semantic proof.

## Changes

- Active profile is explicitly identified as experimental and pinned to the observed build, two SHA-256 fingerprints, module sizes and PE timestamps.
- Exact build and both SHA-256 checks remain mandatory. The old build is not accepted by this branch.
- Existing build-specific constants are synchronized with the archived candidate profile; existing input, rendering, and pointer checks remain.
- ESP and the read-only probe also require the expected profile identity and exact version compatibility.
- Updated build-specific test expectations and added a source-only compatibility contract. Older historical test snapshots remain in their original branches. The historical `tests/verify_research.py` describes a November 16 profile and is not evidence for this branch.
- No changes to the Injector, DX11 renderer, menu, launcher or approved UI assets. No anti-cheat bypass, process-write or concealment functionality added.

## Validation

Remote static inspection: profile has 65 distinct entries, 63 populated, 18 values changed from prior profile, all populated module RVAs fit their declared module sizes, no verified claims. These static checks are not a Windows build or live behavior test. Existing entity layout hypotheses remain unverified; missing bone-array and navigation entries are not enabled. The later owner-reported test below establishes only the reported functional scope, not independent verification or release-level stability.

## Current development checkpoint — November 30, 2026

- Active development branch: `test/build26879581-compatibility` ([source](https://github.com/c4retro/Flux/tree/test/build26879581-compatibility)).
- Compatibility source checkpoint: `ed36eb264df4de76ea5385301e7db64df63df930`; target Steam build `26879581`.
- The owner reported a successful Visual Studio 2026 Debug | x64 build on November 29 at 2:53 PM local time: **3 succeeded, 0 failed, 0 up-to-date, 0 skipped**; 39.885 seconds.
- The owner confirmed that the compiled checkpoint is backed up in a safe location. The exact local checkout commit, binary hashes and backup integrity have not been independently checked.
- The owner reported on November 30, 2026 at approximately 3:55 PM local time that the menu, save system, ESP and Bunny Hop all work during private LAN testing. These four components are owner-reported PASS. This establishes a functional checkpoint for the reported test scope, not independent validation of the entire profile.
- The active profile still contains 65 definitions: 63 populated unverified candidates, 2 missing. Separate checks of keyboard navigation, Load, restart persistence, diagnostic reporting, performance and long-duration stability have not been individually documented. Exact local binary hashes, installed game fingerprints during this test and local checkout identity have not been independently checked.
- Recovery reference: [November 30 LAN checkpoint](https://github.com/c4retro/Flux/tree/checkpoint/2026-11-30-lan-tested-26879581). Preserve the corresponding local backup. No merge into main is required.
- Planned next milestone, **FLUX v0.3.0 — Centralized Configuration Architecture**: using the owner-reported functional checkpoint as a starting reference, review shared configuration parsing, version tracking, schema validation, status reporting, provenance and recovery. Keep research candidates separate from approved data; retain existing compatibility safeguards and the approved UI. This is a proposed milestone, not an implemented refactor.
- Defensive research direction: a separate anti-cheat project for integrity monitoring, behavioral analysis, replay-based detection experiments and false-positive measurement. Buffered aim research is a topic of interest, not a confirmed feature of the current branch. Keep experiments bounded to the private research group and document what each test actually proves.

Documentation and recovery checkpoint only; no application code, offset profiles, safeguards, repository privacy settings or branch merges changed in this update.

## Local use

The owner has already completed the Debug | x64 build and secured a backup. Do not rebuild solely for this documentation update. The owner has reported the four-component functional test results above. Preserve the working backup; no rebuild is required for this documentation update. Use only a private LAN practice environment with consenting participants, not public matchmaking. If the build or fingerprint differs, the existing strict gate must reject it. If any feature behaves incorrectly, stop and retain logs; do not weaken the gate or substitute unknown offsets.

Earlier recovery reference: return to the unchanged review branch at `0bafac456344cc7dad3b74575632cb3569faaf48`. No merge to main is part of this checkpoint.
