#pragma once
#include <string_view>

namespace flux::game::research {
// Research fingerprint for Steam build 26879581 captured by the user on 2026-11-28.
// Matching it gates experimental gameplay and probe reads to one observed build.
// A fingerprint match does NOT imply individual offsets are semantically verified.
inline constexpr std::string_view kProbeSteamBuild = "26879581";
inline constexpr std::string_view kProbeProfileId =
    "flux-experimental-local-dump-20261128-build26879581-unverified";
inline constexpr std::string_view kProbeClientSha256 =
    "afe9cf1ffd9770831bedb0e6fc51e3f217b77358b8b537539ba1a1cd38502493";
inline constexpr std::string_view kProbeEngineSha256 =
    "c525a3f56b3eb6be6de5efaeb4fed753c11689cc60cf7eb3bfa6e38730611c74";
inline bool probeFingerprintMatches(std::string_view build, std::string_view clientSha,
                                    std::string_view engineSha) noexcept {
    return build == kProbeSteamBuild && clientSha == kProbeClientSha256 &&
        engineSha == kProbeEngineSha256;
}
}
