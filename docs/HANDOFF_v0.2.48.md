# FLUX v0.2.48 — Space-only experimental Bunny Hop correction

Baseline: v0.2.47. Scope: replace mouse-wheel output, tighten ground-transition logic, preserve everything else.

## Implementation
- Removes all runtime mouse-wheel generation and mouse-wheel binding requirements.
- Uses `SendInput` with a pair of **Space scan-code key events** (release, then press) only upon a *verified airborne-to-grounded* transition. The very first jump must come from the user's physical Space press.
- No mouse-wheel bind, alternate jump key, console commands or game-memory writes are required. Existing saved profiles and menu toggle are unchanged; Bunny Hop remains OFF by default.
- The guarded local-pawn/handle/health/life-state/ground checks and build+SHA constraints remain unchanged.
- Records when a Space request is sent and whether an airborne state subsequently appears. Disables further injections after three consecutive unobserved responses or an OS SendInput error.
- Input runs on the existing DXGI presentation callback. It does **not** intercept CS2's user-command pipeline, cannot guarantee the game will process synthetic keyboard edges, and does not bypass game security.

## Test procedure
1. From fresh extracted ZIP, build `Flux_Launcher_GUI.sln` Debug | x64 in Visual Studio 2026.
2. Use CS2 `-insecure`, private practice with bots, installed Steam build 26772654 and the recorded module SHA256. After game updates, this feature fails closed.
3. Ensure Space is bound to normal jump in CS2. If you followed v0.2.47 and want to restore wheel-up weapon cycling, enter `bind mwheelup invprev` in CS2 console; this is just cleanup of the previous version.
4. Inject FLUX, enable Misc > Bunny Hop, hide menu, and hold Space through at least three consecutive landing cycles.
5. Inspect logs for `Space release/press sent`, `airborne after Space pulse`, or `Space pulse did not yield an observed jump`. A log event is not equivalent to proof of continuous Bunny Hop. Report actual gameplay.

## Honest limitations
- Windows/MSVC and live CS2 tests cannot be run in this environment.
- `SendInput` keyboard events may be ignored when CS2 uses Raw Input or distinguishes physical from injected key edges. If it does, the correct next step is careful research of the *native* game input pipeline, not a new hotkey/scroll-wheel workaround.
- The game is server authoritative; there is no guarantee of consistent hopping, even if CS2 consumes the Space edge.
- No anti-cheat bypass or attempt to hide input injection is included. Private `-insecure` session only.
- No changes to ESP entity traversal, GUI, projection, profile persistence, or resource/shutdown life cycle.
