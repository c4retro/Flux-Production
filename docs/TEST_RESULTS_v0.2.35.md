# FLUX v0.2.35 verification notes

- Portable regression suite (`tests/run_portable.py release`): **84 passed, 0 failed**.
- `tests/verify_research.py`: **passed** (research offsets still not live-verified).
- Launcher project XML: parsed successfully.
- `LauncherSkin.png` and `ConsoleSkin.png`: valid PNG assets.
- Launcher source checks: backend stdout piping remains, console is on-demand,
  and no fictional offset values were inserted into the UI source.
- **Not performed**: MSVC compilation, Windows GUI runtime test, live injector behavior,
  CS2 session testing. This is a Windows source test candidate.
