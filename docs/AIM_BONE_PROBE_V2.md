# Aim Bone Probe v2 - Locked Crosshair Inspector

This diagnostic replaces the high-density per-bone label overlay.

Behavior:
- F6 toggles the read-only probe. Default is OFF.
- On enable, the probe chooses the living enemy nearest the screen center.
- The chosen pawn remains locked until F6 is toggled again or the pawn becomes invalid/dead.
- Once locked, the 64-slot player scan is skipped on normal snapshots.
- Bone data is still read in one bounded contiguous buffer.
- Candidate central-body bones are projected every frame using the current view matrix.
- Only the candidate nearest the screen center is drawn and identified.
- If the crosshair is farther than 88 pixels from every retained candidate, no bone index is drawn.
- Raw source indices remain observation-only and never auto-promote into SemanticBoneBinding.

This design exists to reduce diagnostic rendering load and eliminate target hopping while preserving exact owner-observed source-index evidence.
