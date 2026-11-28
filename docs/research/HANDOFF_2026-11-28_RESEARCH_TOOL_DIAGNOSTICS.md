# November 28, 2026 — Research tool diagnostics checkpoint

Branch: `review/v0.2.59.2-build26879581-candidates`
Recovery base: `d2943b9375bae65032d28ad94ba538b00adbfd13`

## Change

Diagnosis and Probe both report the separate candidate profile for build 26879581.
The build copies the archived candidate to `research-candidate.json` beside FluxResearch.exe.
The existing root `offsets.json` still targets build 26798866 and is not overwritten.
The candidate is loaded solely to report profile identity, fingerprint compatibility,
and populated/missing counts. This metadata cannot authorize offset-based reads.
The existing mismatch/discovery path and runtime fingerprint gate are not changed.

Diagnosis now writes its current JSON snapshot before automatic discovery starts and
writes it again afterward with the discovery outcome. This prevents that discovery
path from embedding a prior or absent same-PID diagnosis snapshot.

## Local validation

Open the existing FLUX.sln in Visual Studio 2026, use the same x64 configuration
as your accepted build, and rebuild FLUX_Research. Run FluxResearch.exe and use
Scan & Probe. Keep the Injector closed during the standalone research-tool check.
Observe the separate candidate status and the active legacy profile status.
A matching candidate remains unverified; do not interpret fingerprint agreement as
runtime acceptance. Use Stop to end the existing scan workflow.

The diagnosis report and probe JSONL should contain a `research_candidate_profile`
object with `metadata_only: true`, `runtime_approved: false`, and the observed and
expected build IDs. If the installed fingerprint matches the candidate, its status
should be `fingerprint_match`; otherwise it reports the reason for incompatibility.
A missing/rejected candidate is reported as unavailable and does not disable the
existing diagnostic path.

## Evidence and limitations

- Remote source/packaging inspection: PASS (10 checks, including unchanged root
  profile, legacy gate and protected UI paths).
- Supplied dump consistency: PASS (7 JSON files parsed; 33 raw candidates agree
  across JSON, header and report).
- New source regression: `python tests/test_research_candidate_reporting.py`.
  Requires a Git checkout with the recovery base available.
- Windows/MSVC compilation and native application behavior: NOT RUN here.
- No changes to gameplay files, Injector, shared guard or Cs2Dumper.

Rollback: retain or return to the review checkpoint `4b02a1f78df46f969192469738b200dfed4efa79`
or the unchanged original source branch. Do not merge into main before review.

## Owner-reported Windows build checkpoint — 2026-11-28, 4:19 PM

- Visual Studio solution build, Debug | x64: **PASS** (3 succeeded, 0 failed, 0 up-to-date, 0 skipped; 17.562 seconds).
- Flux_DLL, FLUX_Research and Injector each produced the expected binary in the review-branch-named local directory.
- Source: owner-provided build output. The exact local commit and binary hashes were not independently verified.
- Native application behavior and standalone research-candidate reporting remain pending; successful compilation alone does not establish runtime compatibility.

## Owner-supplied research diagnostics checkpoint — 2026-11-28

Reviewed the supplied reports.zip locally (raw reports not committed). Diagnosis and Probe both identify installed Steam build 26879581 and report the separate candidate profile as `fingerprint_match`, with 63 populated entries and two missing entries. The prior configuration parse error is absent. The consolidated recovery report embeds the current Diagnosis snapshot, and reports `candidate_capture_complete` with 33 signature candidates. Both tools report the legacy active profile as stale or blocked, as intended. Candidate metadata remains explicitly `metadata_only: true` and `runtime_approved: false`.

- Research diagnostics and report packaging: **PASS**, based on supplied native execution reports.
- Runtime compatibility and independent semantic verification: **NOT ESTABLISHED**.
- Active profile, shared guard, gameplay source and approved UI: unchanged.
- No raw local process reports or binaries added to Git. Exact local executable hashes were not independently verified.
