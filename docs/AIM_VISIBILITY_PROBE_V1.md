# Aim Visibility Probe v1

- F7 toggles a read-only visibility diagnostic. Default is OFF.
- Requires the matching generated 83-entry strict runtime profile.
- Locks one living player near the crosshair and keeps that target through occlusion.
- Reports `m_bSpotted`, the two-word `m_bSpottedByMask`, and both local-controller slot-bit interpretations.
- This probe does not change aim target selection or view-angle writes.
- Owner validation: compare the same locked player in clear line of sight and fully behind a solid wall.
