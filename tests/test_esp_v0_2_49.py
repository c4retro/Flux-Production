#!/usr/bin/env python3
"""ESP candidate and current-frame render boundaries, source only."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
esp=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.cpp').read_text()
layout=(root/'src/game/EntityProjection.h').read_text()
api=(root/'Flux_DLL/src/core/FluxApi.cpp').read_text()
assert 'espEntryPointerOffset(idx)' in esp
assert 'return probeEntryPointerOffset(idx);' in layout
assert 'kReadOnlyProbeEntryStrideCandidate = 0x70' in layout
assert 'kEntryStrideCandidate = 0x78' in layout
assert 'probeFingerprintMatches' in esp
# v0.2.51 intentionally retains normal direct/indexed equality through the
# portable helper, while allowing explicitly verified bot ownership transfer.
assert 'features::chooseControlledPawn' in esp
assert 'originalBotLinked' in esp
assert 'selected pawn dead / health unavailable' in esp
assert 'selected pawn team mismatch' in esp
assert 'LiveReader mem;' in esp and 'drawLive' in esp
assert 's.settings.espPlayers' in api
assert 'WriteProcessMemory' not in esp
print('PASS guarded 0x70 ESP linkage and direct current-frame player projection')
