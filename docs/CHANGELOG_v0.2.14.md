# Flux v0.2.14: Opt-in experimental box ESP visualization

Built from v0.2.13 with no changes to the offset catalog, injector loader, signature scanner, or GUI layout. Normal menu presentation stays unchanged.

Changes:
- Adds `ExperimentalEsp` to `Flux_DLL`, gated by the **existing** Box setting, default OFF.
- `Runtime` renders even with the menu hidden when Box is enabled.
- Reads candidate local and other-player controller/pawn data, protects memory reads, validates the local pawn handle linkage, and uses the existing projection hypothesis to draw bounded red rectangle outlines for candidate opponents.
- Displays `ESP TEST / ...` debug status to distinguish empty entity enumeration from hidden menu, dead pawn, unavailable list, and projection failure.
- Throttles read-only entity sampling to 10Hz and bounds candidate controller slots to 64.
- Keeps the offset profile **unverified**; this is a first experimental visual pass, not a confirmed ESP implementation.

Live limitations:
- Cannot be Windows-compiled or run with CS2 here. The Visual Studio Debug x64 build and real test are pending.
- The project previously discovered zero entity candidates in v0.2.11. If this continues, the HUD will show why, and no false ESP success is claimed.
- Approximate standing head location (+72 units) will not adapt to crouching or model hitbox heights.
- Real-world projection convention remains to be verified. No anti-cheat bypass or security protection disabling is implemented.

Testing:
1. Extract to a new directory and rebuild the DLL and injector in VS 2026 Debug x64.
2. Start CS2 in a **private -insecure** practice session with bots; launch normal `injector.exe` after game initialization.
3. Press Insert, select ESP > Box and change to 1 with Left/Right. Press Insert to hide menu. Look for `ESP TEST / ...` in top right.
4. Check candidate boxes against enemy bots. If the HUD reports `local pawn not linked in entity list`, inspect `probe-*.jsonl` from `--probe-cs2` to isolate handle/list assumptions; do not claim successful ESP.
5. Capture the HUD text/screenshot and integration log; switch Box OFF before exiting. Preserve v0.2.13 as rollback.
