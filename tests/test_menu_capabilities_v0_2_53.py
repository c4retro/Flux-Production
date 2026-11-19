#!/usr/bin/env python3
"""Source-scope checks, not a Windows or in-game validation."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
api=(root/'Flux_DLL/src/core/FluxApi.cpp').read_text()
model=(root/'Flux_DLL/src/menu/MenuModel.cpp').read_text()
layout=(root/'Flux_DLL/src/menu/MenuLayout.cpp').read_text()
assert 'flux::MenuModel menu;' in api
assert 'flux::MenuModel menu{flux::MenuCapabilities::uiTest()}' not in api
assert '{"Players", RowKind::Numeric, nullptr, &Settings::espPlayers, 0, 2, 1, RowCapability::Box}' in model
assert '{"Range", RowKind::Numeric, nullptr, &Settings::espRange, 0, 5000, 1, RowCapability::Glow}' in model
assert 'const Color color=enabled?kWhite:kDisabledText;' in layout
assert 'if(i==menu.selected() && menu.canSelect(i,settings))' in layout
assert 'auto boxes = s.experimentalEsp.draw(width, height, s.settings.espPlayers);' in api
assert 's.settings.bunnyHop' not in model
print('PASS shipping menu greys placeholders, preserves working Players and locked layout')
