# FLUX v0.2.57 - combined Scan & Probe, interactive until Stop

## User-facing workflow

Open `FLUX.sln`, **Debug | x64**, Rebuild Solution. Start CS2 in a private/offline `-insecure` session. Open **Console**, click **Scan & Probe**, join a match and play as long as needed. The run has **no fixed duration/sample cutoff**. Move, crouch, jump, die/respawn, and try bot takeover. Return to Console and click **Stop**. The child flushes files and exits without terminating CS2.

The GUI now has **four buttons**: Scan & Probe, Stop, Clear, Copy. It uses the same owner-drawn button style and preserved overall console layout; the main launcher and FLUX DLL are unchanged.

## Implementation

* The GUI hidden child now supports `--scan-probe-cs2` and first saves `reports/cs2-<pid>.json` from read-only Diagnosis without performing duplicate auto-discovery, then calls the existing read-only Probe.
* On updated builds, Probe runs the embedded Dumper (or reuses same-hash cached candidates), persists preliminary `recovery.json`, and observes candidate pawn, ground, movement, skeleton/model state and dry-run target geometry every 500 ms until Stop or CS2 exit.
* The full JSONL is incrementally flushed. The final `recovery.json` embeds the initial Diagnosis snapshot, scan result, bounded earliest valid pawn readings, on-ground transitions and latest 64 samples; no longer only the first 32 before joining a match.
* The legacy CLI `--diagnose-cs2` and `--probe-cs2` remain available for script compatibility. **Only one GUI button** runs the normal combined workflow.
* Old `offsets.json` remains untouched and new candidates never automatically enable ESP/Bunny Hop or aim controls. Bone indices and pointers remain unverified unless independently validated.

## Deliverable and expected status

Upload **one file** from `bin/x64/Debug/reports/auto-recovery/build-.../recovery.json` after clicking Stop. Additional raw evidence is in the same folder. A complete, user-stopped capture is `stopped_by_user`; `game_exited` means CS2 ended during collection. `sampling_in_progress` inside recovery.json means a scan was performed but the interactive session had not finished when the file was read.

## Verification and rollback

Portable C++ core, GUI control policy, structural audit, user-approved UI lock, and explicit source checks should pass before shipping. Windows MSVC build and live CS2 observations remain to be verified by the owner. Branch from v0.2.56.1 hotfix, preserving v0.2.52 live gameplay baseline and all subsequent experimental branches. Do not merge into main until verified.
