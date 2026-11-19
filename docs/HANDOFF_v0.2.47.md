# FLUX v0.2.47 — Experimental Bunny Hop (Windows live validation pending)

Baseline: v0.2.46. Scope: Bunny Hop only; preserve launcher, injector, DX11, ESP, probe, offsets.

## How it works
- Added `Misc > Bunny Hop` (0/1), off by default, persists under `bunny_hop` in schema v1. Existing profiles default to off.
- Hold **Space** while moving. The controller reads local pawn, health, life state, and ground flag from a pinned CS2 build. The controller-to-pawn indexed handle must match the direct pawn pointer using the v0.2.46 read-only probe layout (`chunk 0x10`, `entry 0x70`).
- On an airborne-to-grounded transition the adapter issues **one synthetic mouse-wheel-UP event** with Windows `SendInput` (not memory writes). No wheel spam while staying grounded; no action on focus loss, menu open, release Space, invalid player data or death/respawn.
- **One-time CS2 binding required:** open the CS2 developer console and enter `bind mwheelup +jump`. This overwrites any existing wheel-up binding, so preserve it if needed. `sv_cheats` is **not** required.
- Experimental input method: synthetic wheel input may be ignored by CS2 or Windows protection. No assertion of live function until Windows test.

## Guardrails
- Only Steam build `26772654` with recorded `client.dll` and `engine2.dll` SHA256 passes startup. Different builds fail closed.
- No writes into CS2 memory and no anti-cheat bypass. Test only in a local private `-insecure` bot session.
- All pointers, offsets, flag semantics are **research candidates**. The runtime performs additional cross-checks but does not certify semantic correctness.
- Key state sampled by the existing rendering/presentation input path, not an independent high-rate scheduler. FPS/ground state timing may impact success.
- The DLL’s `FluxStateV1` appends one field. Build the entire solution together and do not mix an old injector/DLL binary.

## Test protocol
1. Build `Flux_Launcher_GUI.sln` **Debug | x64** from this source.
2. Launch CS2 with `-insecure` and use a private bot/practice session.
3. Run CS2 console `bind mwheelup +jump` once, then inject via FLUX.
4. Open the FLUX menu, set `Misc > Bunny Hop` to `1`, then hide the menu. Hold Space and test landing/repeated jumps.
5. If nothing happens: check `%LOCALAPPDATA%/Flux/logs` (or the configured FLUX log location) for Bunny Hop compatibility or input messages. No need to run Probe.
6. Stop on game update/fingerprint mismatch; do not bypass guard.

## Limitations
- Portable C++ tests do not establish Windows/MSVC or live CS2 behavior.
- Safe external-input approach might not generate actual jumps if CS2 ignores SendInput wheel events.
- This is not a memory-write or command-buffer implementation.
