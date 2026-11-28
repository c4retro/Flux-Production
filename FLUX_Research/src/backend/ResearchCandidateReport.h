#pragma once
#include "src/game/Offsets.h"
#include "diagnostics/Console.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <string>

namespace launcher {
// Metadata only. Never return offset values, authorize process reads or
// substitute the candidate file for the active runtime profile.
inline nlohmann::json reportResearchCandidate(
    const std::filesystem::path& directory,
    const flux::game::GameVersion& observed,
    flux::win::Logger& log) {
    using namespace flux::game;
    const auto path=directory/L"research-candidate.json";
    nlohmann::json result={{"file","research-candidate.json"},
        {"observed_steam_build_id",observed.steamBuildId},
        {"runtime_approved",false},{"metadata_only",true}};
    OffsetProfile candidate;
    std::string reason;
    if(!loadOffsets(path,candidate,reason)) {
        result["status"]="unavailable";
        result["reason"]=reason;
        status(log,"[i] Separate research candidate unavailable: "+reason,Tone::Muted);
        return result;
    }
    const auto compatibility=compareVersions(candidate.expectedVersion,observed,reason);
    const char* label="unbound";
    switch(compatibility) {
    case Compatibility::Exact: label="fingerprint_match"; break;
    case Compatibility::Stale: label="stale"; break;
    case Compatibility::Unsupported: label="unsupported"; break;
    case Compatibility::Unbound: break;
    }
    std::size_t populated=0,missing=0;
    for(const auto& entry:candidate.offsets) {
        if(entry.value.has_value()) ++populated;
        else ++missing;
    }
    result["profile_id"]=candidate.profileId;
    result["expected_steam_build_id"]=candidate.expectedVersion.steamBuildId;
    result["status"]=label;
    result["reason"]=reason;
    result["populated_entries"]=populated;
    result["missing_entries"]=missing;
    status(log,"[i] Research candidate: "+candidate.profileId+
        " | installed="+observed.steamBuildId+
        " expected="+candidate.expectedVersion.steamBuildId+
        " | "+label+" ("+reason+")",Tone::Muted);
    if(compatibility==Compatibility::Exact)
        status(log,"[+] Candidate build fingerprints match; metadata only, runtime offsets remain unverified.",Tone::Success);
    return result;
}
}
