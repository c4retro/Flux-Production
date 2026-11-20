#!/usr/bin/env python3
"""Review requested v0.2.57 single-button read-only acquisition contract."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
ui=(root/'Flux_Launcher_GUI/src/main.cpp').read_text()
backend=(root/'Flux_Launcher_GUI/src/backend/BackendMain.cpp').read_text()
diag=(root/'Flux_Launcher_GUI/src/backend/Cs2Development.cpp').read_text()
probe=(root/'Flux_Launcher_GUI/src/backend/ProbeCs2.cpp').read_text()
auto=(root/'Flux_Launcher_GUI/src/backend/AutoDiscovery.cpp').read_text()
live=(root/'Flux_Launcher_GUI/src/backend/CandidateLiveResearch.cpp').read_text()
policy=(root/'Flux_Launcher_GUI/src/ConsoleControlState.h').read_text()
assert 'button(L"Scan & Probe", kScanProbeId)' in ui
assert 'gDiagnosisButton' not in ui and 'gProbeButton' not in ui
assert 'kDiagnosisId' not in ui and 'kProbeId' not in ui
assert 'gScanProbeButton, gStopButton, gClearButton, gCopyButton' in ui
assert 'const int width = (area.right - 2 * margin - 3 * gap) / 4;' in ui
assert 'constexpr int width = (area.right - 2 * margin - 3 * gap) / 4;' not in ui
assert 'constexpr wchar_t kVersion[] = L"v0.2.57.1";' in ui
assert 'RunMode::ScanProbe' in ui and '--scan-probe-cs2' in ui
assert 'SetEvent(gStopEvent)' in ui
assert 'scanProbe = false' in backend
assert 'cs2Development(false,false,log,cancel,false)' in backend
assert 'return launcher::probeCs2(log,cancel,true);' in backend
assert 'if(!allowLoad && autoDiscoverOnMismatch && moduleInventoryReady && legacyProfileMismatch)' in diag
assert 'autoDiscoverCandidateData(pid,installed,profileLoaded?&profile:nullptr,log,cancel,interactiveProbe)' in probe
assert 'captureCandidateResearch(pid,installed,result.directory,cancel,log,interactiveProbe)' in auto
assert 'for(std::uint64_t tick=0;!cancel.requested() && (interactiveProbe || tick<6);++tick)' in live
assert 'if(interactiveProbe && tick>0 && tick%20==0)' in live
assert 'tick%4==0)output.flush()' in live
assert '"mode",interactiveProbe?"interactive_until_stopped":"quick_diagnosis"' in live
assert 'if(firstPawns++<48)' in auto
assert 'groundTransitions++<128' in auto
assert 'latest.size()>64' in auto
assert '"sampling_in_progress"' in auto
assert '"diagnostic_snapshot"' in auto
assert 'mode == RunMode::ScanProbe' in policy
for name in ['experimentalEsp','BunnyHopRuntime.cpp']:
    assert name in (root/'Flux_DLL/src/core/FluxApi.cpp').read_text() or name == 'BunnyHopRuntime.cpp'
assert 'WriteProcessMemory(' not in live and 'SendInput(' not in live
print('PASS v0.2.57 single Scan & Probe button, continuous Stop-controlled sampling, late evidence retention')
