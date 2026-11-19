# FLUX GUI and menu: appearance LOCKED

**Approved by owner on 2026-11-19.** Base version: FLUX v0.2.48.

## Do not alter without explicit approval
- Existing menu background, borders, red highlighting, typography, spacing, navigation, section layout and selected-row behavior.
- Existing Windows launcher appearance: logo, visual styling, colors, spacing, buttons, dark scrollbars, tab/console arrangement and resource artwork.
- Current DX11 menu rendering presentation and assets.

Future features may add their **necessary functionality** without changing this design language.
Before changing protected files, obtain approval, review the intended visual delta, update
`docs/UI_LOCK_SHA256.json` in the same separately approved patch, and require a live visual check.

## Automatic guard
Run `python tools/check_ui_lock.py`. CI runs it on commits and pull requests.
It checks source-file fingerprints for accidental edits, **not** actual pixels, layout at every DPI,
or runtime behavior. Hashes are a change detector, not a substitute for Windows UI testing.

## Technical baseline
- This repository originated from `Flux_v0.2.48_EXPERIMENTAL_SPACE_ONLY_BUNNY_HOP_SOURCE.zip`.
- User reported Bunny Hop working and approved both GUI appearances after local Windows testing.
- Preserve an archival copy of this original source ZIP outside Git for disaster recovery.
