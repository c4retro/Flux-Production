# FLUX source preservation contract · current v0.2.48

## Intended use — private LAN only

The repository owner has explicitly stated (November 29, 2026) that FLUX is intended exclusively for private, non-VAC Counter-Strike 2 LAN sessions with a small group of friends. It is not intended for online play, public matchmaking, or VAC-protected servers.

Do not develop or request anti-cheat bypass, evasion, or concealment. Preserve existing build and fingerprint compatibility checks. Keep this intended-use boundary in future development handoffs and documentation.

The owner's longer-term educational goal is to learn about game security and develop defensive anti-cheat technology. The research group consists of three people, including the owner. Source code, binaries, and research material are intended to remain within this group and must not be shared outside it. The owner has expressly stated that anti-cheat bypass is neither desired nor needed.

This is the owner's declared project scope, not a claim that the software technically enforces LAN-only use.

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
