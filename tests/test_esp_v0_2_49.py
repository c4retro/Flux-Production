#!/usr/bin/env python3
"""ESP candidate and async-render boundaries (source assertions, not live gameplay)."""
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
assert 'resolve(handleToIndex(localHandle))!=pawn' in esp
assert 'sample(memory)' in esp and 'std::jthread' in esp
assert 'setEnabled(a.box)' in api and 's.settings.espPlayers' in api
assert 'WriteProcessMemory' not in esp
print('PASS guarded 0x70 ESP lookup, async sampler and player filtering')
