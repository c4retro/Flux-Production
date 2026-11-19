# Start here: FLUX v0.2.48

**This is an experimental test build.** The Space-key path replaces the v0.2.47 mouse-wheel workaround, but successful consecutive jumps have NOT been observed in CS2 yet. It is not a verified game-native movement feature.

1. Extract into a NEW folder. Open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln` in Visual Studio 2026.
2. Build **Debug | x64** so all project components match. Do not mix DLLs or injectors from other versions.
3. CS2 must be build 26772654 with matching DLL fingerprints; test only in a local `-insecure` practice game.
4. Space must be bound to the standard `+jump`. **No mouse-wheel binding is required.** If you previously changed wheel-up for v0.2.47 and want your old behavior back, restore it in CS2 with `bind mwheelup invprev` (only if that was your original preference).
5. In FLUX, enable `Misc > Bunny Hop`, hide the menu, hold Space through several landings.
6. Note whether jumps repeat. If not, share the FLUX log messages starting `Bunny Hop:`. `SendInput` being accepted by Windows does not mean the game accepted it.

Full details: `docs/HANDOFF_v0.2.48.md`.
