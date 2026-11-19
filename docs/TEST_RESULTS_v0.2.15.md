# Flux v0.2.15 test report

- Source baseline: `Flux_v0.2.14.zip`.
- Portable C++ compiler: g++ 14.2.0, `-std=c++20 -O0 -Wall -Wextra -Wpedantic -Werror -pthread`.
- Suite: **61 tests passed, 0 failed**.
- New tests: exact requested menu order; disabled/unselectable options; Box as sole enabled feature toggle; Theme cycling; hypothetical Aimbot mutual-exclusion + Bone option cycling; Save and Load actions; grayscale appearance; old schema acceptance and conflict rejection; Save dot shape and layout.
- Sanitizer-enabled build: timed out in this execution environment; not counted as a pass.
- Still pending: Windows Visual Studio 2026 / MSVC Debug x64 build, in-game menu placement and interaction, explicit Load in game's rendering loop, ESP entity resolution.
- No claim of live ESP success or Windows-build verification.
