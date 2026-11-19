#!/usr/bin/env python3
"""Source guard only: test CS2 takeover in Windows to confirm behavior."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
helper=(root/'Flux_DLL/src/features/esp/EspControlledPawn.h').read_text()
esp=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.cpp').read_text()
bhop=(root/'src/integration/BunnyHopRuntime.cpp').read_text()
assert 'return {directPawn, ControlledPawnMode::BotTakeover}' in helper
assert 'directPawn != originalBotControllerPawn' in helper
assert 'return {controllerPawn, ControlledPawnMode::BotTakeover}' not in helper
assert 'originalBotPawn=resolve(' in esp
assert 'bot pawn ownership mismatch' in esp
assert 'mode=BOT' in esp and 'mode=SELF' in esp
assert 'kReadBudget=std::chrono::microseconds{1800}' in esp
assert 'rearmAfterUnobservedHop(pawn)' in bhop
print('PASS v0.2.52 direct bot pawn selection and preservation source assertions')
