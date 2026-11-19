# Flux v0.2.14 test status

- Source baseline: Flux v0.2.13, unchanged `offsets.json` SHA256 `e5e18d5066f77483915142901e8977542d3f70cee7e93ecfa5bceb6fa36fc585c`.
- Structural project audit: PASS (DLL/Injector/CoreTests source references and x64 configuration).
- Offset source/provenance check: PASS (65 definitions, 31 supplied repository values).
- Unchanged portable core tests: 59/59 PASS, executed from known-good v0.2.13 core-test binary with exactly matching offset profile. **Not a test of the new Windows ESP implementation.**
- Full portable recompile attempted in this limited container but timed out. No compiled test result from that recompile.
- New `ExperimentalEsp.cpp` Windows/MSVC compile: **NOT RUN**, no Windows SDK/toolchain available.
- CS2 runtime and actual ESP alignment: **NOT TESTED**.
- File integrity and ZIP extraction: inspect manifest `docs/SOURCE_SHA256.txt` and release package verification.
