# Aim Bone Probe Hotkey

Diagnostic branch behavior:

- Insert: FLUX menu toggle.
- F6: read-only aim bone semantic probe toggle.
- Probe default: OFF.
- Probe state is independent of menu visibility.
- When the probe is OFF, no probe sampling or probe labels are produced.
- F6 is edge-triggered and consumed by FLUX while the game window is focused.
- Raw source indices remain observation-only and never auto-promote into a trusted semantic binding.
