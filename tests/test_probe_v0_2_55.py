#!/usr/bin/env python3
"""Source-only invariants for the new read-only diagnostic probe."""
from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
probe=(root/'Flux_Launcher_GUI/src/backend/ProbeCs2.cpp').read_text()
geometry=(root/'src/game/ProbeAimDiagnostics.h').read_text()
project=(root/'Flux_Launcher_GUI/Flux_Launcher_GUI.vcxproj').read_text()
assert 'const bool offsetReadsAllowed=fingerprintsMatch && profileMatches;' in probe
assert probe.index('const auto reportDir=')<probe.index('if(!offsetReadsAllowed)')<probe.index('WindowsReadOnlyMemory memory(pid)')
assert '"new_fingerprint_captured",true' in probe
assert '"offset_reads_attempted",0' in probe
assert '"reason","build_compatibility_guard_blocked"' in probe
assert 'return 4;' in probe
assert '"module_inventory",moduleInventory' in probe
assert '"baseline_fingerprint"' in probe
assert '"research_offset_inventory",featureOffsetInventory' in probe
assert '"movement_flags_candidate"' in probe and '"on_ground_bit0_candidate"' in probe
assert '"controlling_bot_candidate"' in probe
assert '"model_state_readable"' in probe
assert '"bone_array_offset_missing"' in probe
assert '"bounded_transform_hypotheses_only"' in probe
assert 'std::uint64_t i=0;i<24;++i' in probe
assert 'boneSamplesThisSnapshot<2' in probe
assert 'probeAimGeometry(from,target,angles)' in probe
assert '"target_geometry_dry_run"' in probe
assert '"hypothetical_closest_enemy_slot"' in probe
assert '"reference","pawn_origin_plus_72_units_NOT_a_bone"' in probe
assert 'loadFlux(' not in probe
assert 'WriteProcessMemory(' not in probe and 'CreateRemoteThread(' not in probe
assert 'SendInput(' not in probe
assert 'read_only' in probe and 'estimated_body_position_not_bone' in probe
assert 'std::optional<ProbeAimGeometry> probeAimGeometry' in geometry
assert 'std::remainder(yaw,360.0)' in geometry
assert 'ProbeAimDiagnostics.h' in project
profile=json.loads((root/'offsets.json').read_text())
assert profile['game_version']['steam_build_id']=='26772654'
bone=next(x for x in profile['offsets'] if x['name']=='CModelState.bone_array')
assert bone['value'] is None and bone['verification_status']=='missing'
for path in ['Flux_DLL/src/features/esp/ExperimentalEsp.cpp',
             'src/integration/BunnyHopRuntime.cpp','Flux_DLL/src/menu/MenuLayout.cpp']:
    assert (root/path).is_file()
print('PASS v0.2.55 read-only incompatibility capture, skeleton gating, bounded geometry, no gameplay edits')
