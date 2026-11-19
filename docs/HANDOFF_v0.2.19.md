# FLUX v0.2.19 focused menu polish (source candidate)

Based on v0.2.18 TEST CANDIDATE. No injector, offset, probe, ESP, persistence, or keyboard-input behavior changed.

- Increased menu row pitch from 23 to 24 logical pixels; adjusted bottom padding to keep the overall panel size similar.
- Normalized label/value text baselines and aligned ESP values against a shared right edge.
- Load Profile now displays up to five profile names as a compact selectable list with a highlighted selection, scrolling window, and a small `Press Enter to load` footer. Existing Up/Down, Enter, and Escape behavior is preserved.
- Updated menu version to v0.2.19.
- Added portable layout regression test.

Windows DX11 runtime and Visual Studio build must be verified on the user's machine.
