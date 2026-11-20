#!/usr/bin/env python3
"""Check read-only expansion, schemas, bone hypotheses, and old feature protection."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
a=(root/'FLUX_Research/src/backend/AutoDiscovery.cpp').read_text()
b=(root/'FLUX_Research/src/backend/CandidateLiveResearch.cpp').read_text()
h=(root/'src/game/ResearchFieldCatalog.h').read_text()
assert 'kResearchTargets' in h and 'kResearchTargets' in a
assert 'allSchemaInventory' in a and 'additional_schema_field_candidates' in a
assert 'bone_pointer_search' in a and 'bone_pointer_search' in b
assert 'findBonePointerHypotheses' in b
assert 'kBonePointerScanPeriodSamples' in b
assert 'kBonePointerScanMaxOffset' in b
assert 'if(interactiveProbe && tick>0 && tick%20==0)' in b
assert 'for(std::uint64_t tick=0;!cancel.requested() && (interactiveProbe || tick<6);++tick)' in b
assert 'candidate_capture_complete' in a
assert '"runtime_verified",false' in a
assert '"automatic_offset_promotion",false' in b
assert '"automatic_feature_enable",false' in a
assert '"profile_auto_modified",false' in a
assert '"gameplay_features_auto_enabled",false' in a
assert 'boneResearchFrames++<24' in a
for fld in ['on_ground_last_tick','duck_amount','ducked','observer_mode','original_controller_handle',
            'eye_angles','is_scoped','active_weapon_handle']:
    assert '"'+fld+'"' in b
for code in [a,b]:
    for token in ['WriteProcessMemory(', 'VirtualProtectEx(', 'CreateRemoteThread(', 'SendInput(',
                  'SetWindowLongPtrW(', 'MH_CreateHook(']:
        assert token not in code,token

out=root/'out'/'portable';out.mkdir(parents=True,exist_ok=True)
cmd=['g++','-std=c++20','-O2','-Wall','-Wextra','-Wpedantic','-Wconversion','-Wsign-conversion','-Werror',
    '-I',str(root),str(root/'tests/research_catalog_tests.cpp'),'-o',str(out/'research_catalog_tests')]
subprocess.run(cmd,check=True)
subprocess.run([str(out/'research_catalog_tests')],check=True)
print('PASS research catalog / bounded bones / no injection and no game writes')
