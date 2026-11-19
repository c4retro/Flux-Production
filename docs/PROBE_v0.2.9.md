# Flux v0.2.9 - Read-only local-player offset probe

## Purpose

Introduce an explicit diagnostic command, `injector.exe --probe-cs2`, to sample candidate local-player pawn, health, team and origin fields **without injecting** `flux.dll` or writing to game memory. This is a diagnostics-only extension to v0.2.8a. Normal launcher flow remains unchanged.

## Source / build guard

A Hexui published dump dated 2026-11-11 lists Steam build **26598758** and the same module-level candidate offsets that Flux already carries. This is source corroboration, **not local semantic verification**. See https://hexui.com/offsets/ and https://hexui.com/offsets/api/?file=offsets . The probe refuses to read if the local installed Steam build is different or cannot be identified. The profile still lacks expected client.dll and engine2.dll SHA256 fingerprints; no offset is marked VERIFIED.

## Exact workflow

1. Preserve current verified v0.2.8a source and binaries. Extract v0.2.9 in a separate folder.
2. In Visual Studio 2026, build `Injector_EXE.sln` in `Debug | x64`. The source patch changes only the launcher, help text, banner version, and documentation. `flux.dll` remains unchanged.
3. Copy existing `offsets.json` next to the rebuilt injector if it is not already present. Avoid mixing Debug and Release folders.
4. Launch CS2 with `-insecure`, start Aim Botz and join the map as a player.
5. From that build folder, run `./injector.exe --probe-cs2` in PowerShell. The command does not start the CS2 injection workflow.
6. Compare the displayed `Health` and `Team` against the HUD. Move around to see whether `Origin` changes. Take controlled damage (where possible) and confirm the health reading changes as expected.
7. Press `Q` or Escape in the probe console to stop. Save `%LOCALAPPDATA%\Flux\logs\injector-*.log` for comparison.
8. If readings are plausible, record observations with timestamps and build/module hashes. Promote no offset to VERIFIED until independent semantics and exact binary fingerprints have been established.

## Boundaries

No process injection, Windows protection bypasses, signature scanning, memory writes, aim/ESP features, and no changes to existing settings.json or menu. No live Windows/CS2 test was possible in this environment. If Windows denies VM_READ or the game build differs, report it and stop; do not attempt to bypass protection.

## Build check

Portable tests can check the existing core logic but cannot exercise this Win32-specific diagnostic. Windows compilation, runtime operation and source-symbol checks must be validated on the gaming PC.
