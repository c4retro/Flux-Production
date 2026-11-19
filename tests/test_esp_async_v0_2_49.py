#!/usr/bin/env python3
"""Regression contract: v0.2.50 removes *player position* snapshots.
This checks source structure, not Windows compilation/gameplay.
"""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
cpp=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.cpp').read_text()
h=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.h').read_text()
api=(root/'Flux_DLL/src/core/FluxApi.cpp').read_text()
bhop=(root/'src/integration/BunnyHopRuntime.cpp').read_text()
assert 'struct Snapshot' not in h and 'smooth_' not in h
assert 'sample(memory)' not in cpp and 'std::jthread worker_' not in h
assert 'drawLive(width,height,filter)' in cpp
assert 'guardedCopy' in cpp and 'EXCEPTION_EXECUTE_HANDLER' in cpp
assert 'std::jthread initWorker_' in h and 'inspectInstalledGame' in cpp
assert 'draw(width, height, s.settings.espPlayers)' in api
assert 'features::espPlayerIncluded' in cpp
assert 'probeFingerprintMatches' in cpp
assert 'espEntryPointerOffset(idx)' in cpp
assert 'suspendedUntilSpaceRelease_' in bhop and '650U' in bhop
assert 'MOUSEEVENTF_WHEEL' not in bhop and 'KEYEVENTF_SCANCODE' in bhop
print('PASS current-frame Box ESP path, guarded live reads, filter and Bunny Hop source preservation')
