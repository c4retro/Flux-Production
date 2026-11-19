# Flux v0.2.15: Requested menu layout and availability gates

Baseline: `Flux_v0.2.14.zip`. Source-only update. No change to the existing
experimental ESP entity scanner, game offsets, DX11 renderer implementation,
or the normal injector loader.

## Menu structure

- **Aimbot:** Fire Key, Auto Fire, Smoothing, FOV, Bone
- **ESP:** Box, Glow, Health, Weapon
- **Tools:** Resolver, Anti-Aim, Radar
- **Misc:** Theme, Save, Load

All unfinished features are visible but muted-gray and cannot be selected.
Only **Box** (existing experimental visualizer), **Theme**, **Save**, and
**Load** are interactive. Aimbot and Tools headings are muted as a reminder
that their features do not yet exist. Insert/End/navigation, the translucent
black panel, rounded border, selection highlight, theme palette, and the
Save dot geometry are unchanged.

Fire Key options: NONE / LMOUSE / MIDMOUSE / SHIFT.
Bone options: Head / Body / Dick / Feet.
Smoothing remains zero-padded to 2 digits and FOV to 3 digits.
When Aimbot capability is enabled in a later release, Fire Key != NONE
prevents enabling Auto Fire and Auto Fire enabled prevents Fire Key selection.
This behavior is unit-tested with an injected hypothetical capability but
**the shipping DLL enables no Aimbot capability**.

Load invokes the existing transactional `ConfigStore::load` and only updates
saved state on a successful read. A missing/rejected profile is nonfatal.
Existing settings schema version remains 1. Legacy keys are retained
and untouched to allow historical profile loading.

Version banner and JSONL probe session metadata set to 0.2.15 for traceability.
Probe data collection, ESP implementation, and offsets remain unchanged.

## Status

Linux portable C++ tests pass; Windows/MSVC and in-game menu appearance
need validation on the user's gaming PC. v0.2.14 remains rollback.
