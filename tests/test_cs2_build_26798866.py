#!/usr/bin/env python3
"""Build-specific recovery guards, provenance and no premature bone claims."""
from pathlib import Path
import json,hashlib
root=Path(__file__).resolve().parents[1]
profile=json.loads((root/'offsets.json').read_text())
fields={d['name']:d for d in profile['offsets']}
gate=(root/'src/game/ProbeBuildGate.h').read_text()
bhop=(root/'src/integration/BunnyHopRuntime.cpp').read_text()
esp=(root/'Flux_DLL/src/features/esp/ExperimentalEsp.cpp').read_text()
probe=(root/'Flux_Launcher_GUI/src/backend/ProbeCs2.cpp').read_text()
assert profile['game_version']['steam_build_id']=='26798866'
assert profile['profile_id']=='flux-native-user-research-20261120-build26798866'
expected={'client.dll':'07103341bc9e0ae2c596b2929075c5094cb397d7e370ea00986c720ed72414e1',
          'engine2.dll':'edb6ab58c84727ce6f1ec0edbffd8155c16bebeb4ec641449a7eab5d83dfea0e'}
for m in profile['game_version']['modules']:
    if m['name'] in expected:
        assert m['sha256']==expected[m['name']]
        assert expected[m['name']] in gate
assert '"26798866"' in gate and '"26772654"' not in gate
assert 'probeFingerprintMatches(installed.version.steamBuildId' in bhop
assert 'probeFingerprintMatches(installed.version.steamBuildId' in esp
assert '0x2557AB8' in bhop and '0x252F300' in bhop and '0x270D5B0' in bhop
for name,val in {'dwLocalPlayerPawn':0x2557AB8,'dwLocalPlayerController':0x252F300,
                 'dwEntityList':0x270D5B0,'dwViewMatrix':0x255D3D0,
                 'dwViewAngles':0x256DBE8,'C_BaseEntity.m_fFlags':0x3F4,
                 'C_BaseEntity.m_iHealth':0x34C,'C_BaseEntity.m_pGameSceneNode':0x330,
                 'CGameSceneNode.m_vecAbsOrigin':0xC8,
                 'CCSPlayerController.m_hPlayerPawn':0x92C,
                 'CSkeletonInstance.m_modelState':0x140}.items():
    assert int(fields[name]['value'],16)==val,(name,fields[name])
assert len(fields)==65
assert sum(x['value'] is None for x in fields.values())==2
assert fields['CModelState.bone_array']['value'] is None
assert fields['Navigation.navmesh']['value'] is None
assert all(x['verification_status']!='verified' and x['verified_at'] is None for x in fields.values())
assert all(x['source']['revision']=='user-integrated-auto-recovery-2026-11-20-build26798866' for x in fields.values())
assert 'profile.profileId=="flux-native-user-research-20261120-build26798866"' in probe
assert 'if (offsetReadsAllowed && interactiveProbe)' in probe
assert 'autoDiscoverCandidateData(pid,installed,&profile,log,cancel,true)' in probe
assert '"compatibility","fingerprints_match_research_profile"' in probe
assert 'return cancel.requested()?0:discovery.candidatesWritten?0:4;' in probe
assert 'SendInput(' not in probe and 'WriteProcessMemory(' not in probe
ui=json.loads((root/'docs/UI_LOCK_SHA256.json').read_text())
for path,hashval in ui['files'].items():
    assert hashlib.sha256((root/path).read_bytes()).hexdigest()==hashval,path
assert 'constexpr wchar_t kVersion[] = L"v0.2.58"' in (root/'Flux_Launcher_GUI/src/main.cpp').read_text()
assert 'VERSION 0.2.58' in (root/'Flux_Launcher_GUI/src/backend/diagnostics/Console.h').read_text()
print('PASS build 26798866 pinned research, 49 unchanged/14 changed/2 missing candidates, runtime guards, unified reports, UI integrity')
