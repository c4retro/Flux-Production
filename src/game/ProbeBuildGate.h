#pragma once
#include <string_view>

namespace flux::game::research {
// Research fingerprint for Steam build 26798866 captured by the user on 2026-11-20.
// Matching it gates experimental gameplay and probe reads to one observed build.
// A fingerprint match does NOT imply individual offsets are semantically verified.
inline constexpr std::string_view kProbeSteamBuild = "26798866";
inline constexpr std::string_view kProbeClientSha256 =
    "07103341bc9e0ae2c596b2929075c5094cb397d7e370ea00986c720ed72414e1";
inline constexpr std::string_view kProbeEngineSha256 =
    "edb6ab58c84727ce6f1ec0edbffd8155c16bebeb4ec641449a7eab5d83dfea0e";
inline bool probeFingerprintMatches(std::string_view build, std::string_view clientSha,
                                    std::string_view engineSha) noexcept {
    return build == kProbeSteamBuild && clientSha == kProbeClientSha256 &&
        engineSha == kProbeEngineSha256;
}
}
