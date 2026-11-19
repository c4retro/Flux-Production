# Flux v0.2.16 handoff

- Source baseline: `Flux_v0.2.15.zip` (preserved independently).
- Scope: menu layout, version header and Branding toggle plus screen/menu
  watermarks. No gameplay logic, ESP scanner, offset or loader modifications.
- All approved row order/appearance and functionality documented in
  `docs/CHANGELOG_v0.2.16.md` and `README.md`.
- Title is simple plain `FLUX v0.2.16`, **not** the rejected bold italic logo.
- Footer `c4retro.com` is always present while menu is displayed; screen-corner
  watermark is independently controlled with Branding 0/1. Both use theme color.
- Shipping selectable rows: Box (experimental), Branding, Theme, Save, Load.
  Disabled Aimbot, Glow/Health/Weapon ESP and Tools are inert placeholders.
- Menu uses legacy config schema_version 1 with optional `branding` Boolean
  default true. All settings saved via existing ConfigStore.
- 64/64 portable release tests passed, project/offset source audits passed.
  Sanitizer build timed out; Windows/MSVC build and live drawing NOT TESTED.
- Source ZIP: `Flux_v0.2.16.zip`.
- If Windows build fails, capture exact MSVC diagnostics. Avoid unrelated
  rewrites, and preserve working v0.2.15 / earlier versions.
- Known ESP blocker: "local pawn not linked in entity list". Continue with
  the existing read-only entity probe evidence before changing entity traversal.
- Report preference: user wants PDF for standalone handoffs; no Word files.
