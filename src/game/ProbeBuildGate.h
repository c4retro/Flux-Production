#pragma once
#include <string_view>

namespace flux::game::research {
// Fingerprints observed by FLUX v0.2.44 Diagnosis on Steam build 26772654.
// Independently matched on-disk by the user's v0.1.1 native dumper.
// Matching these permits only the read-only research probe. It does not verify offsets.
inline constexpr std::string_view kProbeSteamBuild = "26772654";
inline constexpr std::string_view kProbeClientSha256 =
    "9e0fd6aa19a8cb491c45ae5e9ce3d13716892a42c578e0c4911cf9c3ffaa67ee";
inline constexpr std::string_view kProbeEngineSha256 =
    "604e3d5420023826991c7c0ac575229b39e505912f7ae0d5ea5b82900970f79e";
inline bool probeFingerprintMatches(std::string_view build, std::string_view clientSha,
                                    std::string_view engineSha) noexcept {
    return build == kProbeSteamBuild && clientSha == kProbeClientSha256 &&
        engineSha == kProbeEngineSha256;
}
}
