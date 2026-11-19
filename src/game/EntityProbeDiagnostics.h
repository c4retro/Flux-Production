#pragma once
// Research-only rejection accounting for the read-only entity probe.
// Stages classify observations; they do not validate CS2 offsets or layouts.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace flux::game::research {
enum class EntityProbeStage : std::size_t {
    ListReadFailed, ListPointerInvalid,
    ControllerChunkReadFailed, ControllerChunkPointerInvalid,
    ControllerEntryReadFailed, ControllerPointerInvalid,
    PawnHandleReadFailed, PawnHandleIndexInvalid,
    PawnChunkReadFailed, PawnChunkPointerInvalid,
    PawnEntryReadFailed, PawnPointerInvalid,
    HealthReadFailed, HealthOutsideRange,
    TeamReadFailed, TeamNotPlayer,
    SceneReadFailed, ScenePointerInvalid,
    OriginReadFailed, OriginImplausible,
    Accepted, Count
};
constexpr std::size_t kEntityProbeStageCount = static_cast<std::size_t>(EntityProbeStage::Count);
constexpr std::array<std::string_view,kEntityProbeStageCount> kEntityProbeStageNames{
    "list_read_failed", "list_pointer_invalid",
    "controller_chunk_read_failed", "controller_chunk_pointer_invalid",
    "controller_entry_read_failed", "controller_pointer_invalid",
    "pawn_handle_read_failed", "pawn_handle_index_invalid",
    "pawn_chunk_read_failed", "pawn_chunk_pointer_invalid",
    "pawn_entry_read_failed", "pawn_pointer_invalid",
    "health_read_failed", "health_outside_range",
    "team_read_failed", "team_not_player",
    "scene_read_failed", "scene_pointer_invalid",
    "origin_read_failed", "origin_implausible",
    "accepted"
};
constexpr std::string_view stageName(EntityProbeStage stage) noexcept {
    const auto index=static_cast<std::size_t>(stage);
    return index<kEntityProbeStageCount?kEntityProbeStageNames[index]:"unknown_stage";
}
struct EntityProbeTally {
    std::array<std::uint64_t,kEntityProbeStageCount> counts{};
    void record(EntityProbeStage stage) noexcept {
        const auto i=static_cast<std::size_t>(stage);
        if (i<counts.size()) ++counts[i];
    }
    void merge(const EntityProbeTally& other) noexcept {
        for (std::size_t i=0;i<counts.size();++i) counts[i]+=other.counts[i];
    }
    std::uint64_t count(EntityProbeStage stage) const noexcept {
        const auto i=static_cast<std::size_t>(stage);
        return i<counts.size()?counts[i]:0;
    }
    // Only the first failure per slot is recorded, so counts don't double count
    // downstream failures that could not have been reached.
    EntityProbeStage mostCommonFailure() const noexcept {
        std::size_t best=0;
        for (std::size_t i=1;i<counts.size()-1;++i)
            if (counts[i]>counts[best]) best=i;
        return static_cast<EntityProbeStage>(best);
    }
};

// A diagnostic classification for an independent controller -> handle -> entity-list
// -> pawn cross-check. It never promotes a research candidate to verified.
// The caller records the raw observations and can use this result to explain
// exactly which dependency prevented the final comparison.
enum class LocalLinkOutcome : std::size_t {
    ControllerUnavailable, PawnUnavailable,
    ListReadFailed, ListPointerInvalid,
    HandleReadFailed, HandleIndexInvalid,
    IndexedLookupFailed, PawnPointerMismatch, ConsistentCandidate,
    Count
};
constexpr std::size_t kLocalLinkOutcomeCount = static_cast<std::size_t>(LocalLinkOutcome::Count);
constexpr std::array<std::string_view,kLocalLinkOutcomeCount> kLocalLinkNames{
    "local_controller_unavailable", "local_pawn_unavailable",
    "entity_list_read_failed", "entity_list_pointer_invalid",
    "controller_pawn_handle_read_failed", "pawn_handle_index_invalid",
    "indexed_pawn_lookup_failed", "indexed_pawn_differs_from_direct_pawn",
    "direct_and_indexed_pawn_agree_unverified"
};
constexpr std::string_view localLinkName(LocalLinkOutcome outcome) noexcept {
    const auto i=static_cast<std::size_t>(outcome);
    return i<kLocalLinkNames.size()?kLocalLinkNames[i]:"unknown_local_link_status";
}
struct LocalLinkEvidence {
    bool controllerAvailable=false;
    bool pawnAvailable=false;
    bool listReadable=false;
    bool listValid=false;
    bool handleReadable=false;
    bool handleIndexValid=false;
    bool indexedPawnResolved=false;
    bool indexedPawnMatches=false;
};
constexpr LocalLinkOutcome diagnoseLocalLink(const LocalLinkEvidence& e) noexcept {
    if (!e.controllerAvailable) return LocalLinkOutcome::ControllerUnavailable;
    if (!e.pawnAvailable) return LocalLinkOutcome::PawnUnavailable;
    if (!e.listReadable) return LocalLinkOutcome::ListReadFailed;
    if (!e.listValid) return LocalLinkOutcome::ListPointerInvalid;
    if (!e.handleReadable) return LocalLinkOutcome::HandleReadFailed;
    if (!e.handleIndexValid) return LocalLinkOutcome::HandleIndexInvalid;
    if (!e.indexedPawnResolved) return LocalLinkOutcome::IndexedLookupFailed;
    if (!e.indexedPawnMatches) return LocalLinkOutcome::PawnPointerMismatch;
    return LocalLinkOutcome::ConsistentCandidate;
}
constexpr std::string_view localLinkNextCheck(LocalLinkOutcome stage) noexcept {
    switch (stage) {
    case LocalLinkOutcome::ControllerUnavailable:
        return "Recheck candidate local-controller pointer and the guarded build; no controller observed";
    case LocalLinkOutcome::PawnUnavailable:
        return "Recheck candidate direct-pawn pointer and game state; no direct pawn available";
    case LocalLinkOutcome::ListReadFailed:
        return "Recheck candidate entity-list RVA and read availability; no list pointer read";
    case LocalLinkOutcome::ListPointerInvalid:
        return "Recheck entity-list pointer validity; do not dereference an invalid pointer";
    case LocalLinkOutcome::HandleReadFailed:
        return "Recheck the candidate controller pawn-handle field and object instance";
    case LocalLinkOutcome::HandleIndexInvalid:
        return "Recheck handle value and proposed index-mask rules";
    case LocalLinkOutcome::IndexedLookupFailed:
        return "Inspect indexed lookup's exact chunk/entry failure before changing layout hypotheses";
    case LocalLinkOutcome::PawnPointerMismatch:
        return "Compare direct and indexed pawn references; handle and layout assumptions remain unverified";
    case LocalLinkOutcome::ConsistentCandidate:
        return "One candidate pointer consistency check passed; repeat across game states before verification";
    case LocalLinkOutcome::Count:
        return "Unknown local-link stage";
    }
    return "Unknown local-link stage";
}
struct LocalLinkTally {
    std::array<std::uint64_t,kLocalLinkOutcomeCount> counts{};
    void record(LocalLinkOutcome outcome) noexcept {
        const auto i=static_cast<std::size_t>(outcome);
        if (i<counts.size()) ++counts[i];
    }
    std::uint64_t count(LocalLinkOutcome outcome) const noexcept {
        const auto i=static_cast<std::size_t>(outcome);
        return i<counts.size()?counts[i]:0;
    }
    std::uint64_t unresolvedCount() const noexcept {
        std::uint64_t result=0;
        for (std::size_t i=0;i<counts.size()-1;++i) result+=counts[i];
        return result;
    }
    LocalLinkOutcome mostCommonUnresolved() const noexcept {
        std::size_t best=0;
        for (std::size_t i=1;i<counts.size()-1;++i)
            if (counts[i]>counts[best]) best=i;
        return static_cast<LocalLinkOutcome>(best);
    }
};

} // namespace flux::game::research
