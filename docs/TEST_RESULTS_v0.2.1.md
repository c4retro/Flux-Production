# Flux v0.2.1 — Test results

| Test | Result | Notes |
| --- | --- | --- |
| Portable C++ release suite | PASS 43/43 | Compiled and executed on Linux; menu, settings, offsets/signature logic, Save state |
| Portable sanitizer suite | PASS 43/43 | Clang AddressSanitizer + UndefinedBehaviorSanitizer |
| Visual Studio solution XML & source mapping audit | PASS | Checked separate x64 Debug/Release project definitions |
| Backward compatibility of existing `settings.json` | PASS | No `accent_color` key defaults to WHITE |
| Theme selection, save/revert indicator | PASS | New portable tests |
| Rounded panel command structure | PASS | Portable layout test (not DirectX execution) |
| Non-activating small preflight window | CODE REVIEW ONLY | `CreateWindowExW`, `ShowWindow`, and tiny resize path; requires Windows runtime verification |
| Microsoft Visual C++ native build | NOT TESTED | Windows toolchain unavailable here |
| Standalone DirectX 11 visual output | NOT TESTED | Windows GPU/runtime unavailable here |
| Actual CS2 preflight flash reduction | NOT TESTED | Requires gaming-machine run |
| Actual CS2 menu display and stability | NOT TESTED | Existing v0.2 was reportedly working before this patch; new code not yet verified |

Do not treat a portable build or project audit as proof that the DLL will render inside CS2. Test the owned standalone host first and preserve the v0.2 backup for immediate rollback.
