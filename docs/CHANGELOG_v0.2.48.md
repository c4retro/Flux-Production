# FLUX v0.2.48 — Space-only Bunny Hop test candidate

- Fixed: removed all runtime mouse-wheel events and old bind requirement from Bunny Hop.
- Changed: jump event attempt is a pair of Space scan-code key events on an observed landing, not on the initial grounded frame.
- Added: read-only outcome observation and bounded failure logging. Stop on repeated unobserved effects; no rapid retries.
- Tests: GCC & Clang 92/92 portable; console 10/10; structural audit; Space-only regression.
- Windows/MSVC and live CS2 input acceptance: **not tested**. The Windows `SendInput` events may be ignored by CS2.
- No native CS2 command-buffer writes, anti-cheat bypass, GUI redesign, profile migration, or probe/ESP changes.
