# Aiming features

`Aimbot.h` is the small public interface used by the integration runtime.
`Aimbot.cpp` owns the complete production aimbot implementation, including the
worker lifecycle, target acquisition, persistent lock, Head-angle calculation,
optional recoil compensation, and validated view-angle application.

Pure helpers remain separate:

- `AimMath.h` — angle, FOV, distance, and smoothing math;
- `AimTargeting.h` — deterministic target filtering and ranking;
- `AimRuntimeAcquisition.h` — bounded runtime player/model/bone acquisition;
- `AimRecoil.h` — validated recoil sample selection and compensation;
- `NoSpreadCvar.h` — fail-closed spread research path;
- `diagnostics/` — F6/F7/F8/F10 read-only probes and timeline definitions.

Moving the implementation from the former monolithic `AimAssist.h` into
`Aimbot.cpp` is a source-layout change only. It does not alter the active F10
timeline contract, target policy, timing, recoil math, visibility rules, or
offset/profile flow.

Project scope remains private, non-VAC offline/LAN/practice testing only.
