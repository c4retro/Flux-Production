# November 28, 2026: build 26879581 candidate review

## Scope and provenance

- Base commit: `d2943b9375bae65032d28ad94ba538b00adbfd13` (v0.2.59.2).
- User-provided Steam Properties screenshot: app 730, installed build 26879581, installed content updated November 24, 2026 at 4:00 PM local time.
- User-provided dump timestamp: 2026-11-28T20:27:46Z; reported tool version 0.1.0. Executable provenance not independently established.
- The previous November 24 candidate profile on `update/v0.2.56-build26879581-candidates` matches both supplied module fingerprints and all 63 populated mapped candidate values.
- The archived profile in this directory is **unverified**, is not the root runtime profile, and is not copied to application output. The historical three signature definitions are retained, not independently rescanned in this review.

## Static checks

- All seven JSON files parsed; 33/33 raw offset values agree among the supplied JSON, header and scan report.
- Existing 65-entry profile: 18 changed, 45 populated unchanged, two missing; 31 raw candidate names and 32 populated schema fields mapped.
- Two additional raw names (`dwServerConfirmedReservation` and `dwNetworkGameClient_isBackgroundMap`) are not in the existing profile contract and have not been assigned a new typed entry.
- Both missing entries remain null. No verification status has been promoted.
- No Windows compilation or live runtime semantic verification performed. Historical test results are not new test results.

## Input hashes (SHA-256)

| File | SHA-256 |
| --- | --- |
| offsets(1).json | f8912b875ba294c7cb18f8db5173257c018f57c080834908450ef9155f45098a |
| offsets.hpp | d51809e1c992e561a3a417e52f36e1d929bde1951a4bae87e998f172733ff7f9 |
| client_dll(1).json | 94bf7cd11b3a6e9630aa2ccf2719cc097738ea150b04256b2c26eaab00b5a10f |
| engine2_dll.json | 40843fb248bc3f661d9f34b30def52072a24dc25d260ed231f756c391dd87b3c |
| modules.json | 89f44c3873cf96b48412c13027c90dd51b44f587fbe7e7ba6d0a4a4b5429cd79 |
| buttons.json | f9c3994d61bcf01ce3b49346cf91a9bbee2768e5c08c1f0c2bffff67654a7004 |
| interfaces.json | 1f4224a08086f251c3699b4899437412627af78c95006ca2f277d281e895423f |
| scan_report.json | 5c0e48da6b806c5006303cf28b8d31cf332ef433affcdd7e4253948921064b9e |

## Integration boundary

The root profile, game-facing runtime, fingerprint gates, UI files, build scripts and historical branches remain unchanged. The runtime still targets the older 26798866 baseline and contains build-specific hardcoded constants. The archived profile alone does not establish runtime compatibility for the new game build. Raw reports and process addresses are not committed. No changes were made to Cs2Dumper.

Rollback: discard the review branch; the base commit is unchanged.
