"""Source-only compatibility contract; no process access or semantic proof."""
from pathlib import Path
import json
import hashlib

root = Path(__file__).resolve().parents[1]
def read(path):
    return (root / path).read_text(encoding="utf-8-sig")

profile = json.loads(read("offsets.json"))
archive = json.loads(read("docs/research/offsets-build26879581-20261128-candidate.json"))
gate = read("src/game/ProbeBuildGate.h")
bh = read("src/integration/BunnyHopRuntime.cpp")
esp = read("Flux_DLL/src/features/esp/ExperimentalEsp.cpp")
probe = read("FLUX_Research/src/backend/ProbeCs2.cpp")
assert profile["game_version"]["steam_build_id"] == "26879581"
assert profile["profile_id"] == "flux-experimental-local-dump-20261128-build26879581-unverified"
assert profile["profile_id"] in gate
assert '"26879581"' in gate
assert "return build == kProbeSteamBuild && clientSha == kProbeClientSha256 &&" in gate
assert "engineSha == kProbeEngineSha256;" in gate
assert len(profile["offsets"]) == 65
entries = {e["name"]: e for e in profile["offsets"]}
assert len(entries) == 65
assert sum(e["value"] is not None for e in entries.values()) == 63
assert all(e["verified_at"] is None and e["verification_evidence"] is None for e in entries.values())
assert all(e["verification_status"] == ("missing" if e["value"] is None else "unverified") for e in entries.values())
assert [(e["name"], e["value"]) for e in profile["offsets"]] == [(e["name"], e["value"]) for e in archive["offsets"]]
for m in profile["game_version"]["modules"]:
    if m["name"] in ("client.dll", "engine2.dll"):
        assert m["sha256"] in gate
        assert m["pe_timestamp"] is not None
assert 'compareVersions(expectedVersion_,installed.version,compatibilityReason)' in esp
assert 'compareVersions(profile.expectedVersion,installed.version,profileCompatibilityReason)' in probe
assert 'probeFingerprintMatches(installed.version.steamBuildId' in esp
assert 'probeFingerprintMatches(installed.version.steamBuildId' in bh
assert 'const bool offsetReadsAllowed=fingerprintsMatch && profileMatches;' in probe
assert 'WriteProcessMemory(' not in probe
for path, expected in json.loads(read("docs/UI_LOCK_SHA256.json"))["files"].items():
    assert hashlib.sha256((root / path).read_bytes()).hexdigest() == expected, path
print("PASS source compatibility contract; runtime semantics NOT VERIFIED")
