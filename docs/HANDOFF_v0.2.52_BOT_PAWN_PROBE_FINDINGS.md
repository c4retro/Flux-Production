# FLUX v0.2.52 - Bot takeover: direct-pawn owner recovery candidate

**Status:** unverified Windows candidate; do not merge until owner tests. Branch from `fix/v0.2.51-bot-takeover`.

## Evidence
Read-only `probe-7824-3290875.jsonl`, Steam build `26772654`, 274 samples, 54 entity snapshots. In eleven snapshots, the `dwLocalPlayerPawn` reference differs from the local controller's indexed pawn. At sequences 220/225/230, the direct pawn is a living 46/46/7 HP teammate indexed under bot slot 6, while the local controller's own pawn remains 0 HP. At sequences 240/245/250, direct pawn is a 100 HP teammate under bot slot 4, while the local controller pawn again remains 0 HP. Both match the screenshots of bot takeover. The original local controller pointer and its pawn handle remain unchanged. The old 0.2.51 bot path incorrectly selects that old controller pawn, so it fails the HP check and displays `controlled pawn dead / team mismatch`.

The probe does **not** directly record `m_bControllingBot`, `m_hOriginalControllerOfCurrentPawn`, or the controller's alive flag. Their meaning remains a candidate based on published schema and observed flow. Do not assert those fields are fully verified.

## Narrow fix
- Retain the bot-mode and original-controller linkage checks.
- Resolve the original bot controller's pawn handle and require it to point to the **current direct local pawn**. Reject an unrelated pointer or an unverified transition.
- Only in that verified bot ownership path, select `dwLocalPlayerPawn` rather than the human controller's old dead pawn. In normal self mode require the old strict equality.
- Preserve alive/team, build SHA, DX11 time limit and overlay filter. Split health and team error messages for useful live diagnosis.
- Do not alter Bunny Hop, rendering, launcher, configuration settings or the UI appearance.

## Live verification
In private `-insecure` practice on the pinned build: (1) spawn and check `mode=SELF`, (2) die/spectate and confirm no arbitrary spectator boxes, (3) take control of bot and check `mode=BOT` and colored enemy/team/all boxes, (4) take over a second bot or respawn; regular mode must recover. Capture the precise ESP status, not just box appearance. A `bot pawn ownership mismatch` outcome means the original-bot handle candidate did not corroborate the current controlled pawn; extend read-only probe instead of disabling ownership checks.

Portable test results do not prove Windows compilation or in-game correctness.
