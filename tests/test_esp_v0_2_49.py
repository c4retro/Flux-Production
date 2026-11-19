#!/usr/bin/env python3
"""Source safety/scope assertions, not a Windows build or an in-game test."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
esp = (root / "Flux_DLL/src/features/esp/ExperimentalEsp.cpp").read_text()
layout = (root / "src/game/EntityProjection.h").read_text()
bhop = (root / "src/integration/BunnyHopRuntime.cpp").read_text()
assert "espEntryPointerOffset(idx)" in esp
assert "return probeEntryPointerOffset(idx);" in layout
assert "kReadOnlyProbeEntryStrideCandidate = 0x70" in layout
assert "kEntryStrideCandidate = 0x78" in layout
assert "probeFingerprintMatches" in esp and "inspectInstalledGame" in esp
assert "indexed pawn" in esp and "resolve(handleToIndex(localHandle))!=pawn" in esp
assert "enemies=0, origins=0, projected=0" in esp
assert "ReadOnlyMemory" in esp and "WriteProcessMemory" not in esp
assert "MOUSEEVENTF_WHEEL" not in bhop
print("PASS v0.2.49 ESP candidate layout, build gate, diagnostics and preservation assertions")
