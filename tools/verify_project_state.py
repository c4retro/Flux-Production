#!/usr/bin/env python3
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
STATE_PATH = ROOT / "docs" / "PROJECT_STATE.json"

STRICT = "--strict" in sys.argv
WARNINGS = []

def fail(message: str) -> None:
    WARNINGS.append(message)
    print(f"PROJECT_STATE=WARNING: {message}")

def main() -> None:
    state = json.loads(STATE_PATH.read_text(encoding="utf-8"))

    required = [
        "docs/PROJECT_STATE.json",
        "docs/OPERATING_PROTOCOL.md",
        "docs/HANDOFF_2026-12-16_FULL_PROJECT_STATE.md",
        "docs/HANDOFF_2026-12-13_ROCK_SOLID.md",
        "docs/PROJECT_NOTEBOOK.md",
        "AGENTS.md",
        "RETURN_TO_CHATGPT.md",
        ".github/workflows/package-source.yml",
    ]
    for rel in required:
        if not (ROOT / rel).is_file():
            fail(f"required recovery file missing: {rel}")

    frozen = state["frozen_runtime_checkpoint"]
    if not re.fullmatch(r"[0-9a-f]{40}", frozen["commit"]):
        fail("frozen runtime checkpoint commit is not a 40-hex SHA")
    if not frozen.get("immutable"):
        fail("frozen runtime checkpoint is not marked immutable")

    notebook = (ROOT / "docs" / "PROJECT_NOTEBOOK.md").read_text(encoding="utf-8")
    protocol = (ROOT / "docs" / "OPERATING_PROTOCOL.md").read_text(encoding="utf-8")
    agents = (ROOT / "AGENTS.md").read_text(encoding="utf-8")
    returning = (ROOT / "RETURN_TO_CHATGPT.md").read_text(encoding="utf-8")
    package = (ROOT / ".github" / "workflows" / "package-source.yml").read_text(encoding="utf-8")

    if "- [ ] Triggerbot" not in notebook:
        fail("Triggerbot is missing from the notebook feature ceiling")
    if "capture broadly" not in notebook.lower() or "promote narrowly" not in notebook.lower():
        print("PROJECT_STATE=WARNING: exact broad-capture wording is not present in notebook")
    if "CI/build success is not owner runtime validation" not in protocol:
        fail("operating protocol lost the CI/runtime evidence boundary")

    for text_name, text in (("AGENTS.md", agents), ("RETURN_TO_CHATGPT.md", returning)):
        if "docs/PROJECT_STATE.json" not in text:
            fail(f"{text_name} does not direct recovery through PROJECT_STATE.json")
        if "docs/OPERATING_PROTOCOL.md" not in text:
            fail(f"{text_name} does not direct recovery through OPERATING_PROTOCOL.md")

    if re.search(r"(?mi)^\s*ref:\s*[0-9a-f]{40}\s*$", package):
        fail("FLUX source packaging hard-pins a historical commit")
    if "git archive" not in package or "SOURCE_PROVENANCE.txt" not in package:
        fail("FLUX source packaging lacks exact-head archive/provenance behavior")

    dumper = state["dumper"]
    if dumper["strict_runtime_profile_expected_entries"] != 84:
        fail("unexpected current aim-mode strict Dumper profile count")
    if dumper["feature_foundation_expected_entries"] != 163:
        fail("unexpected Dumper feature foundation count")

    ceiling = state["feature_ceiling"]
    if "Triggerbot" not in ceiling["Aimbot"]:
        fail("machine-readable feature ceiling lost Triggerbot")

    print(f"FROZEN_CHECKPOINT={frozen['commit']}")
    print(f"DUMPER_STRICT_PROFILE_EXPECTED={dumper['strict_runtime_profile_expected_entries']}")
    print(f"DUMPER_FEATURE_FOUNDATION_EXPECTED={dumper['feature_foundation_expected_entries']}")
    print("PACKAGING_PINNED_COMMIT=NONE")
    if WARNINGS:
        print(f"PROJECT_STATE_WARNINGS={len(WARNINGS)}")
        if STRICT:
            print("PROJECT_STATE=STRICT_FAIL")
            raise SystemExit(1)
        print("PROJECT_STATE=ADVISORY_WARN")
    else:
        print("PROJECT_STATE=PASS")

if __name__ == "__main__":
    main()
