# FLUX source preservation contract · experimental build 26879581

## Intended use — private LAN only

The repository owner has explicitly stated (November 29, 2026) that FLUX is intended exclusively for private, non-VAC Counter-Strike 2 LAN sessions with a small group of friends. It is not intended for online play, public matchmaking, or VAC-protected servers.

Do not develop or request anti-cheat bypass, evasion, or concealment. Preserve existing build and fingerprint compatibility checks. Keep this intended-use boundary in future development handoffs and documentation.

The owner's longer-term educational goal is to learn about game security and develop defensive anti-cheat technology. The research group consists of three people, including the owner. Source code, binaries, and research material are intended to remain within this group and must not be shared outside it. The owner has expressly stated that anti-cheat bypass is neither desired nor needed.

The group seeks hands-on, controlled research to understand game-security risks and evaluate defensive detection methods rather than relying exclusively on theoretical reading. All participants must know and consent to the experiments. No online play or distribution outside the three-person group is within scope.

This is the owner's declared project scope, not a claim that the software technically enforces LAN-only use.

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


- Continue the **existing** Windows Visual Studio 2026 C++20 codebase. Never rebuild from scratch.
- User approved the **exact in-game menu style and launcher appearance** on Nov 19, 2026.
  Do not redesign them, change colors/layout/nav aesthetics, or replace assets unless the owner explicitly requests it.
- Before changing any UI/renderer code, run `python tools/check_ui_lock.py`.
  The SHA-256 snapshot intentionally requires an explicit review and baseline update for styling-file edits.
- Preserve working Bunny Hop behavior (Space-held, repeated jumps in the user's local CS2 test).
  Do not reintroduce mouse-wheel workarounds.
- Preserve launcher, injector, DLL lifecycle, probe and diagnostics behavior unless the owner explicitly asks for changes.
- Current v0.2.59 source has one FLUX.sln with three projects: Flux_DLL, Injector (automatic wait/load GUI), and FLUX_Research (read-only Scan & Probe GUI and hidden --flux-engine research subprocess). The v0.2.58 gameplay checkpoint remains protected in history.
- Treat all discovered offsets as research candidates unless independently validated for the exact installed game build.
- Do not bypass build/fingerprint guard checks, protective security mechanisms or anti-cheat.
- Probe/Diagnosis must keep read-only research behavior; avoid mixing dev-only capabilities into future release builds.
- Save diagnostic reports beside FluxResearch.exe under its `reports/` directory. Keep generated reports, secrets and binaries out of Git.
- Keep release/dev targets separately packaged and audited when that milestone arrives.
- Portable tests do not prove Windows build or live game behavior. Document test scope honestly.
