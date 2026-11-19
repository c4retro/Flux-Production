#!/usr/bin/env python3
"""Source assertions only; bot takeover behavior requires a real CS2 match."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
esp=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.cpp').read_text()
helper=(root/'Flux_DLL/src/features/esp/EspControlledPawn.h').read_text()
bhop=(root/'src/integration/BunnyHopRuntime.cpp').read_text()
assert 'chooseControlledPawn(' in esp
assert 'kControllingBotFieldCandidate' in esp
assert 'kOriginalBotControllerFieldCandidate' in esp
assert 'originalController!=controller' in esp
assert 'controllerTeam!=localTeam' in esp
assert 'mode=BOT' in esp and 'mode=SELF' in esp
assert 'selected pawn dead / health unavailable' in esp
assert 'selected pawn team mismatch' in esp
assert 'originalBotPawn=resolve(' in esp
assert 'bot pawn ownership mismatch' in esp
assert 'std::vector<DrawCommand> ExperimentalEsp::drawLive' in esp
assert 'kReadBudget=std::chrono::microseconds{1800}' in esp
assert 'std::jthread initWorker_' in (root/'Flux_DLL/src/features/esp/ExperimentalEsp.h').read_text()
assert 'MOUSEEVENTF_WHEEL' not in bhop and 'rearmAfterUnobservedHop(pawn)' in bhop
assert 'm_bPawnIsAlive' not in helper  # no invented data-layout semantics
print('PASS guarded bot takeover selection, ESP-only scope, and Bunny Hop preservation assertions')
