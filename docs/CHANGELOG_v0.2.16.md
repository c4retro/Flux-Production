# Flux v0.2.16: approved menu and branding

Baseline: `Flux_v0.2.15.zip`. Keep earlier source ZIPs untouched as rollback.

## What changed

- 25-row menu in the approved order: Aimbot [Bone, Fire Key, Auto Fire,
  No Spread, No Recoil, FOV, Smoothing]; ESP [Box, Glow, Health, Weapon];
  Tools [Radar, Anti-Aim, Resolver]; Misc [Branding, Theme, Save, Load].
- Missing Aimbot functions No Spread/No Recoil are placeholder Boolean rows,
  disabled, inert and greyed out. All other unimplemented features remain disabled.
- Original FLUX title retained; smaller version `v0.2.16` adjacent to it.
- `c4retro.com` menu footer always appears when the menu is open, follows
  theme color, and has an understated black text shadow.
- `Branding=1` (default) adds an independent tinted, italic-slanted,
  underlined and shadowed screen-corner watermark. `Branding=0` removes only
  the screen watermark, including when the menu is hidden.
- Added `branding` Boolean to schema version 1 config serialization. Old
  profiles remain loadable; absent branding defaults to true. Save status
  accurately tracks branding changes. Normal Save-dot visuals retained.
- Renderer now accepts fractional glyph scale and optional text shearing for
  the small title version and watermark; existing menu text remains unchanged.
- The old experimental ESP code, offsets, injector loader and DX11 setup are
  not modified by this release.

## Known limitations

- The screenshot mockup uses a different stylized logo font. The runtime
  watermark approximates its treatment using the built-in font atlas. No
  exact pixel rendering match is claimed before testing with MSVC/DX11.
- The Box ESP still has the known entity-list linkage blocker from v0.2.14.
- Compiles and tests here target portable Linux C++ only. DLL and injector
  builds, injection, menu appearance and screen watermark require user testing
  on a private `-insecure` practice session.
