#!/usr/bin/env python3
"""Static invariants for v0.2.56 integrated auto-discovery without gameplay mutations."""
from pathlib import Path
import json,xml.etree.ElementTree as ET
root=Path(__file__).resolve().parents[1]
backend=root/'Flux_Launcher_GUI/src/backend'
probe=(backend/'ProbeCs2.cpp').read_text()
diagnosis=(backend/'Cs2Development.cpp').read_text()
auto=(backend/'AutoDiscovery.cpp').read_text()
live=(backend/'CandidateLiveResearch.cpp').read_text()
proj=root/'Flux_Launcher_GUI/Flux_Launcher_GUI.vcxproj'
p=ET.parse(proj).getroot()
ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
files={x.attrib['Include'].replace('\\','/') for x in p.findall('.//m:ClCompile',ns)}
for name in ['AutoDiscovery.cpp','CandidateLiveResearch.cpp','dumper/dumper.cpp','dumper/pattern.cpp','dumper/win_memory.cpp']:
    assert f'src/backend/{name}' in files, name
    assert (backend/name).is_file(), name
assert 'autoDiscoverCandidateData(pid,installed,profileLoaded?&profile:nullptr,log,cancel,interactiveProbe)' in probe
assert 'autoDiscoverCandidateData(pid,installed,old,log,cancel)' in diagnosis
assert 'if(!allowLoad && autoDiscoverOnMismatch && moduleInventoryReady && legacyProfileMismatch)' in diagnosis
assert 'if(!offsetReadsAllowed)' in probe
assert probe.index('if(!offsetReadsAllowed)') < probe.index('WindowsReadOnlyMemory memory(pid)')
assert 'if(discovery.candidatesWritten)' in probe
assert 'read_only' in live and '"verified_offsets",0' in live
assert 'candidate_ground' not in live or '"on_ground_bit0"' in live
for key in ['"skeleton_model_state_readable"','"skeleton_bone_array"','"target_geometry"',
            '"view_angles"','"forward_move"','"on_ground_bit0"','"controller_pawn_handle"']:
    assert key in live,key
for key in ['"native_offset_candidates"','"native_client_schema"','"native_scan_report"',
            '"feature_research"','"offset_comparison"','"latest_live_samples"',
            '"gameplay_features_auto_enabled",false','"profile_auto_modified",false']:
    assert key in auto,key
assert 'std::string folder="build-"+build+' in auto
assert 'client->sha256' in auto and 'engine->sha256' in auto
for file in [auto,live,(backend/'dumper/win_memory.cpp').read_text(),
             (backend/'dumper/dumper.cpp').read_text()]:
    assert 'WriteProcessMemory(' not in file and 'CreateRemoteThread(' not in file
    assert 'SendInput(' not in file
assert 'OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ' in (backend/'dumper/win_memory.cpp').read_text()
assert 'create_child' not in auto
assert (backend/'dumper/LICENSE-UPSTREAM-a2x.txt').is_file()
profile=json.loads((root/'offsets.json').read_text())
assert profile['game_version']['steam_build_id']=='26772654'
assert 'research/v0.2.55' not in (backend/'diagnostics/Console.h').read_text()
for path in ['Flux_DLL/src/features/esp/ExperimentalEsp.cpp','src/integration/BunnyHopRuntime.cpp',
             'src/integration/Runtime.cpp','Flux_DLL/src/menu/MenuLayout.cpp']:
    assert (root/path).is_file()
print('PASS v0.2.56 embedded native discovery, linked C++, no extra exe, guarded read-only candidate research')
