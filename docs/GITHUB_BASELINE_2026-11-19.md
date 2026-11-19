# Initial private GitHub baseline · 2026-11-19

Source: the v0.2.48 archive. C++ source and project files are unmodified by this repo preparation.
User-verified on Windows: the program compiles and the Bunny Hop repeats while Space is held.
User-approved and locked: existing in-game menu and launcher visuals.

Prior assistant-side checks for the original v0.2.48 package: 92/92 portable core tests on GCC and Clang,
10/10 console tests, structural audit passed. These are **prior session results**, not rerun as part
of this repository preparation. Live verification of other features is not implied.

Next tasks: private repository publication; optional Windows CI after runner/VS2026 toolset validation;
retain baseline tag `v0.2.48-bhop-working` following initial commit; separate dev and release builds
when ready. GitHub Actions UI-lock only checks the source SHA-256 snapshots.

Excluded from Git: build outputs, compiled binaries, per-session probe reports, secrets, archive ZIPs.
Keep full disaster-recovery backups separately: GitHub is version control, not a complete machine backup.
