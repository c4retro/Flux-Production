# FLUX v0.2.51: controlled bot pawn transition (experimental)

Base: `perf/v0.2.50-dx11-live` (live-verified by user for ordinary Box ESP, ENEMY/TEAM/ALL, and Bunny Hop). The previous stable development branch, `main`, and v0.2.48 Bunny Hop tag remain unchanged.

## Problem and evidence

During a bot takeover after death, the live Box ESP has been reported to stop drawing. The v0.2.50 ESP requires `dwLocalPlayerPawn == resolve(localController->m_hPlayerPawn)` and `health > 0`. These assumptions are correct for the normal player path but can fail when a human controller takes over a bot pawn while their previous pawn is dead. This is a source-level explanation, not yet a verified diagnosis of the user's game state.

The pinned CS2 **client** schema for build **26772654** lists:

- `CCSPlayerController.m_bControllingBot` at `0x920` (`bool`)
- `CCSPlayerController.m_hPlayerPawn` at `0x92c` (existing profile field)
- `CCSPlayerController.m_bPawnIsAlive` at `0x934` (`bool`)
- `CCSPlayerController.m_hOriginalControllerOfCurrentPawn` at `0x950` (entity handle)

Source reference: https://cs2opendev.github.io/CS2OpenDev-Docs/schemas/client/CCSPlayerController/ (client, build 26772654). The newly used offsets are *research candidates*; passing a published schema check is not live offset validation.

## Implementation

- **Normal player**: retain strict direct-pawn == controller-handle-pawn identity and controller-alive check.
- **Taken-over bot**: only use the controller-handle pawn when `m_bControllingBot` is exactly 1 and `m_hOriginalControllerOfCurrentPawn` resolves to a distinct original controller. Unlike normal play, the direct pawn can be the dead original pawn. Verify the controlled pawn is alive, has a T/CT team, and matches the local controller team before drawing.
- **Death/spectating/transition**: fail closed and show a specific diagnostic. Never use an arbitrary observer target, camera view, or unrelated bot as the local player.
- **Respawn/next round**: ownership is re-evaluated each frame with no cached selected pawn. Player filtering and Box geometry are unchanged; both the ordinary and takeover pawn are excluded from drawing as a local player.
- The one-time build + client/engine SHA guard remains mandatory; live ESP reads remain in process and bounded by the existing 1.8 ms frame budget. No changes to the DX11 state protection, renderer, GUI, injector, or Bunny Hop.

## Windows validation (required)

1. Download this fix branch to a new folder and build the GUI solution with Visual Studio 2026 (Debug | x64). Use matching binaries only, in a private `-insecure` practice match.
2. Join as CT/T, enable Box and confirm `mode=SELF` with valid boxes. Test ENEMY, TEAM, ALL.
3. Die and *spectate* a player: Box should not invent control of the spectated pawn; expect a dead/spectating or transition status.
4. Take over a living bot: expect `mode=BOT` and appropriately filtered boxes. If not, report the exact `ESP TEST / ...` status; do not remove validation based on guesses.
5. Die/restart the next round: ordinary mode and boxes should recover automatically. Confirm Bunny Hop remains unaffected in normal play.
6. Compare frame-time behavior against v0.2.50 and capture the `PERF DX11` integration logs if there are spikes.

## Validation limits

Portable C++ policy tests can verify selection decisions, and structural/source tests can catch scope drift. They do not prove takeover state is replicated as assumed, native MSVC builds, DX11 frame-timing, or actual bot takeover behavior. Do not merge or tag as working until live confirmation.
