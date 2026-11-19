# Flux v0.1.5 - Menu Margins + Temporary Load Removal

Minimal update to the user-tested v0.1.4 foundation:

- Adds one full 21px blank row below the FLUX title before Aimbot.
- Adds one full 21px blank row after Save, before the bottom border.
- Removes only the visible Load menu item, pending future profiles.
- Keeps Save and its red/green status indicator unchanged.
- Preserves automatic loading of `settings.json` at startup, with defaults when missing/rejected.
- Preserves JSON format, file location, keyboard repeat, menu group gaps, and DLL lifecycle.
- Manual Load action is no longer exposed; storage-layer loading remains functional for startup.

Tests: portable optimized and ASan/UBSan suite, Visual Studio project audit. Windows build/rendering to be verified locally.
