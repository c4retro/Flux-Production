#!/usr/bin/env python3
"""Source-scope assertions only. DX11 performance requires a Windows test."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
esp=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.cpp').read_text()
header=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.h').read_text()
dxgi=(root/'src/integration/Runtime.cpp').read_text()
bhop=(root/'src/integration/BunnyHopRuntime.cpp').read_text()
assert 'drawLive(width,height,filter)' in esp
assert 'kReadBudget=std::chrono::microseconds{1800}' in esp
assert 'std::jthread initWorker_' in header
assert 'struct Snapshot' not in header
assert 'std::vector<Player>' not in header
assert 'std::unordered_map' not in header
assert 'guardedCopy' in esp and 'readValue(mem,moduleBase_,o_.matrix,matrix)' in esp
assert 'if(chainIdentity!=chain)' in dxgi
assert 'if(!target)' in dxgi
assert 'targetWidth=dimensions.Width;targetHeight=dimensions.Height;' in dxgi
assert 'check(api.render(session,targetWidth,targetHeight)' in dxgi
assert 'PERF DX11 frames=' in dxgi
assert 'SwapDeviceContextState(clean,&original)' in dxgi
assert 'rearmAfterUnobservedHop(pawn)' in bhop
for f in ('Flux_DLL/src/menu/MenuLayout.cpp','Flux_DLL/src/renderer/Dx11Renderer.cpp'):
    assert (root/f).exists()
print('PASS source-only: live Box reads, DXGI caching/profiling, no Bunny Hop/renderer redesign')
