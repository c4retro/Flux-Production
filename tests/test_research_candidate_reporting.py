#!/usr/bin/env python3
"""Source/packaging regression for separate research-candidate diagnostics.
Does not run the Windows application or access any other process.
"""
from pathlib import Path
import json
import subprocess
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
def read(path):
    return (root / path).read_text(encoding="utf-8-sig")

candidate_path = "docs/research/offsets-build26879581-20261128-candidate.json"
candidate = json.loads(read(candidate_path))
active = json.loads(read("offsets.json"))
assert candidate["game_version"]["steam_build_id"] == "26879581"
assert active["game_version"]["steam_build_id"] == "26879581"
assert active["profile_id"] != candidate["profile_id"]
assert [(x["name"], x["value"], x["verification_status"]) for x in active["offsets"]] == [(x["name"], x["value"], x["verification_status"]) for x in candidate["offsets"]]
assert all(x["verified_at"] is None and x["verification_evidence"] is None for x in active["offsets"])
assert len(candidate["offsets"]) == 65
assert sum(e["verification_status"] == "unverified" for e in candidate["offsets"]) == 63
assert sum(e["verification_status"] == "missing" for e in candidate["offsets"]) == 2
assert all(e["verified_at"] is None and e["verification_evidence"] is None for e in candidate["offsets"])

ns = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
project = ET.parse(root / "FLUX_Research/FLUX_Research.vcxproj")
copies = project.findall(".//m:Copy", ns)
assert any(c.get("DestinationFiles") == "$(OutDir)research-candidate.json"
           and c.get("SourceFiles") == "$(FluxRoot)" + candidate_path.replace("/", "\\") for c in copies)
assert any(c.get("DestinationFiles") == "$(OutDir)offsets.json" for c in copies)
ET.parse(root / "FLUX_Research/FLUX_Research.vcxproj.filters")
header = read("FLUX_Research/src/backend/ResearchCandidateReport.h")
diagnosis = read("FLUX_Research/src/backend/Cs2Development.cpp")
probe = read("FLUX_Research/src/backend/ProbeCs2.cpp")
assert 'compareVersions(candidate.expectedVersion,observed,reason)' in header
assert '{"runtime_approved",false},{"metadata_only",true}' in header
assert 'entry.value.has_value()' in header
for forbidden in ("ReadProcessMemory", "WriteProcessMemory", "snapshotSection", "OffsetManager"):
    assert forbidden not in header, forbidden
assert 'report["research_candidate_profile"]=reportResearchCandidate(' in diagnosis
assert 'session["research_candidate_profile"]=reportResearchCandidate(' in probe
assert diagnosis.count("    saveReport();") == 2
assert diagnosis.index("    saveReport();") < diagnosis.index("const auto recovery=autoDiscoverCandidateData(")
assert 'const bool offsetReadsAllowed=fingerprintsMatch && profileMatches;' in probe
assert 'Active legacy profile blocked:' in probe

base = "0bafac456344cc7dad3b74575632cb3569faaf48"
# Experimental compatibility checkpoint deliberately changes the active profile
# and build pins. The archive, research metadata boundary, injection mechanism,
# and approved UI remain protected against changes.
protected = [candidate_path, "FLUX_Research/src/backend/ResearchCandidateReport.h",
             "Injector/src/process/ModuleLoader.cpp", "docs/UI_LOCK_SHA256.json"]
protected += list(json.loads(read("docs/UI_LOCK_SHA256.json"))["files"])
for path in dict.fromkeys(protected):
    old = subprocess.check_output(["git", "show", f"{base}:{path}"], cwd=root)
    # Git may normalize line endings in Windows checkouts. Compare normalized
    # text bytes for source files; preserve binary files byte-for-byte.
    new = (root / path).read_bytes()
    if Path(path).suffix.lower() not in (".png", ".ico"):
        old, new = old.replace(b"\r\n", b"\n"), new.replace(b"\r\n", b"\n")
    assert old == new, f"protected file changed: {path}"
print("PASS separate candidate metadata, project packaging, snapshot ordering, exact guard and protected archive/UI")
