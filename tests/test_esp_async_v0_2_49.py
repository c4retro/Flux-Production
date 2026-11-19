#!/usr/bin/env python3
"""Asynchronous Box ESP scope checks; does not test Windows game graphics."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
cpp=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.cpp').read_text()
h=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.h').read_text()
api=(root/'Flux_DLL/src/core/FluxApi.cpp').read_text()
bhop=(root/'src/integration/BunnyHopRuntime.cpp').read_text()
assert 'std::jthread worker_' in h
assert 'std::jthread([this]' in cpp
assert 'Snapshot ExperimentalEsp::sample' in cpp
assert 'sample(memory)' in cpp and 'Snapshot snapshot;' in cpp
assert 'setEnabled(a.box)' in api and 'draw(width, height, s.settings.espPlayers)' in api
assert 'features::espPlayerIncluded' in cpp
assert 'probeFingerprintMatches' in cpp
assert 'espEntryPointerOffset(idx)' in cpp
assert 'suspendedUntilSpaceRelease_' in bhop and '650U' in bhop
assert 'rearmAfterUnobservedHop(pawn)' in bhop
assert 'MOUSEEVENTF_WHEEL' not in bhop and 'KEYEVENTF_SCANCODE' in bhop
print('PASS async Box worker, menu filtering and Bunny Hop recovery regression checks')
