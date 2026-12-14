#pragma once
#include "Flux_DLL/src/features/esp/SemanticModelCapture.h"
#include <nlohmann/json.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace flux::features {

struct OwnedSemanticRule {
    SemanticBone semantic = SemanticBone::Count;
    std::vector<std::string> aliases;
    bool required = true;
};

struct OwnedSemanticParentConstraint {
    SemanticBone child = SemanticBone::Count;
    SemanticBone ancestor = SemanticBone::Count;
    std::uint16_t maxHops = 1;
};

struct SemanticProofPlan {
    int schemaVersion = 0;
    std::uint16_t hitboxSetId = 0;
    std::vector<OwnedSemanticRule> rules;
    std::vector<OwnedSemanticParentConstraint> constraints;
};

enum class ProofPlanParseStatus : std::uint8_t {
    Valid,
    MalformedJson,
    InvalidRoot,
    UnsupportedSchema,
    InvalidHitboxSet,
    InvalidRules,
    UnknownSemantic,
    DuplicateSemantic,
    InvalidAliases,
    DuplicateAlias,
    InvalidConstraint
};

struct ProofPlanParseReport {
    ProofPlanParseStatus status = ProofPlanParseStatus::Valid;
    std::size_t recordIndex = (std::numeric_limits<std::size_t>::max)();
    std::string path;

    bool valid() const noexcept { return status == ProofPlanParseStatus::Valid; }
};

inline void setProofPlanFailure(ProofPlanParseReport& report,
                                ProofPlanParseStatus status,
                                std::string path = {},
                                std::size_t recordIndex =
                                    (std::numeric_limits<std::size_t>::max)()) {
    report.status = status;
    report.path = std::move(path);
    report.recordIndex = recordIndex;
}

inline bool parseSemanticBoneLabel(std::string_view text,
                                   SemanticBone& output) noexcept {
    for (std::size_t i = 0; i < kSemanticBoneCount; ++i) {
        const auto semantic = static_cast<SemanticBone>(i);
        if (semanticBoneName(semantic) == text) {
            output = semantic;
            return true;
        }
    }
    return false;
}

inline bool planContainsSemantic(const SemanticProofPlan& plan,
                                 SemanticBone semantic) noexcept {
    for (const auto& rule : plan.rules)
        if (rule.semantic == semantic) return true;
    return false;
}

inline bool parseSemanticProofPlan(std::string_view text,
                                   SemanticProofPlan& output,
                                   ProofPlanParseReport& report) {
    const auto root = nlohmann::json::parse(text.begin(), text.end(), nullptr, false, true);
    if (root.is_discarded()) {
        setProofPlanFailure(report, ProofPlanParseStatus::MalformedJson);
        return false;
    }
    if (!root.is_object()) {
        setProofPlanFailure(report, ProofPlanParseStatus::InvalidRoot);
        return false;
    }

    SemanticProofPlan next;

    if (!root.contains("schema_version") || !root["schema_version"].is_number_integer() ||
        root["schema_version"].get<int>() != 1) {
        setProofPlanFailure(report, ProofPlanParseStatus::UnsupportedSchema,
                            "schema_version");
        return false;
    }
    next.schemaVersion = 1;

    if (!root.contains("hitbox_set_id") ||
        !root["hitbox_set_id"].is_number_unsigned()) {
        setProofPlanFailure(report, ProofPlanParseStatus::InvalidHitboxSet,
                            "hitbox_set_id");
        return false;
    }
    const auto rawHitboxSet = root["hitbox_set_id"].get<std::uint64_t>();
    if (rawHitboxSet > static_cast<std::uint64_t>(
            (std::numeric_limits<std::uint16_t>::max)())) {
        setProofPlanFailure(report, ProofPlanParseStatus::InvalidHitboxSet,
                            "hitbox_set_id");
        return false;
    }
    next.hitboxSetId = static_cast<std::uint16_t>(rawHitboxSet);

    if (!root.contains("rules") || !root["rules"].is_array() ||
        root["rules"].empty()) {
        setProofPlanFailure(report, ProofPlanParseStatus::InvalidRules, "rules");
        return false;
    }

    next.rules.reserve(root["rules"].size());
    for (std::size_t r = 0; r < root["rules"].size(); ++r) {
        const auto& item = root["rules"][r];
        if (!item.is_object() ||
            !item.contains("semantic") || !item["semantic"].is_string() ||
            !item.contains("aliases") || !item["aliases"].is_array() ||
            item["aliases"].empty()) {
            setProofPlanFailure(report, ProofPlanParseStatus::InvalidRules,
                                "rules", r);
            return false;
        }

        SemanticBone semantic = SemanticBone::Count;
        const auto semanticText = item["semantic"].get<std::string>();
        if (!parseSemanticBoneLabel(semanticText, semantic)) {
            setProofPlanFailure(report, ProofPlanParseStatus::UnknownSemantic,
                                "rules.semantic", r);
            return false;
        }
        for (const auto& prior : next.rules) {
            if (prior.semantic == semantic) {
                setProofPlanFailure(report, ProofPlanParseStatus::DuplicateSemantic,
                                    "rules.semantic", r);
                return false;
            }
        }

        bool required = true;
        if (item.contains("required")) {
            if (!item["required"].is_boolean()) {
                setProofPlanFailure(report, ProofPlanParseStatus::InvalidRules,
                                    "rules.required", r);
                return false;
            }
            required = item["required"].get<bool>();
        }

        OwnedSemanticRule rule;
        rule.semantic = semantic;
        rule.required = required;
        rule.aliases.reserve(item["aliases"].size());

        for (std::size_t a = 0; a < item["aliases"].size(); ++a) {
            const auto& aliasJson = item["aliases"][a];
            if (!aliasJson.is_string()) {
                setProofPlanFailure(report, ProofPlanParseStatus::InvalidAliases,
                                    "rules.aliases", r);
                return false;
            }
            const auto alias = aliasJson.get<std::string>();
            if (alias.empty()) {
                setProofPlanFailure(report, ProofPlanParseStatus::InvalidAliases,
                                    "rules.aliases", r);
                return false;
            }
            for (const auto& priorAlias : rule.aliases) {
                if (priorAlias == alias) {
                    setProofPlanFailure(report, ProofPlanParseStatus::DuplicateAlias,
                                        "rules.aliases", r);
                    return false;
                }
            }
            rule.aliases.push_back(alias);
        }
        next.rules.push_back(std::move(rule));
    }

    if (root.contains("constraints")) {
        if (!root["constraints"].is_array()) {
            setProofPlanFailure(report, ProofPlanParseStatus::InvalidConstraint,
                                "constraints");
            return false;
        }
        next.constraints.reserve(root["constraints"].size());
        for (std::size_t c = 0; c < root["constraints"].size(); ++c) {
            const auto& item = root["constraints"][c];
            if (!item.is_object() ||
                !item.contains("child") || !item["child"].is_string() ||
                !item.contains("ancestor") || !item["ancestor"].is_string() ||
                !item.contains("max_hops") || !item["max_hops"].is_number_unsigned()) {
                setProofPlanFailure(report, ProofPlanParseStatus::InvalidConstraint,
                                    "constraints", c);
                return false;
            }

            SemanticBone child = SemanticBone::Count;
            SemanticBone ancestor = SemanticBone::Count;
            if (!parseSemanticBoneLabel(item["child"].get<std::string>(), child) ||
                !parseSemanticBoneLabel(item["ancestor"].get<std::string>(), ancestor) ||
                child == ancestor) {
                setProofPlanFailure(report, ProofPlanParseStatus::InvalidConstraint,
                                    "constraints", c);
                return false;
            }

            const auto rawHops = item["max_hops"].get<std::uint64_t>();
            if (rawHops == 0 ||
                rawHops > static_cast<std::uint64_t>(
                    (std::numeric_limits<std::uint16_t>::max)())) {
                setProofPlanFailure(report, ProofPlanParseStatus::InvalidConstraint,
                                    "constraints.max_hops", c);
                return false;
            }

            next.constraints.push_back({
                child,
                ancestor,
                static_cast<std::uint16_t>(rawHops)
            });
        }
    }

    for (std::size_t c = 0; c < next.constraints.size(); ++c) {
        const auto& constraint = next.constraints[c];
        if (!planContainsSemantic(next, constraint.child) ||
            !planContainsSemantic(next, constraint.ancestor)) {
            setProofPlanFailure(report, ProofPlanParseStatus::InvalidConstraint,
                                "constraints.semantic", c);
            return false;
        }
    }

    output = std::move(next);
    report = {};
    return true;
}

struct SemanticProofBinding {
    SemanticBone semantic = SemanticBone::Count;
    bool required = true;
    bool bound = false;
    std::uint16_t sourceIndex = kInvalidBoneIndex;
    std::string sourceName;
    std::vector<std::uint16_t> hitboxIds;
};

struct SemanticProofReport {
    int schemaVersion = 1;
    std::int64_t sourceBuildNumber = 0;
    std::string steamBuildId;
    std::string modelName;
    std::uint16_t hitboxSetId = 0;
    std::size_t promotedHitboxCount = 0;
    std::vector<SemanticProofBinding> bindings;
};

enum class SemanticProofFailureStatus : std::uint8_t {
    None,
    CaptureParseFailed,
    PlanParseFailed,
    BoneMetadataRejected,
    BindingRejected,
    HitboxSetRejected,
    HitboxPromotionRejected
};

struct SemanticProofFailure {
    SemanticProofFailureStatus status = SemanticProofFailureStatus::None;
    CaptureParseReport capture{};
    ProofPlanParseReport plan{};
    ModelValidationReport model{};

    bool valid() const noexcept { return status == SemanticProofFailureStatus::None; }
};

inline bool runSemanticProof(const SemanticModelCapture& capture,
                             const SemanticProofPlan& plan,
                             SemanticProofReport& output,
                             SemanticProofFailure& failure) {
    std::vector<ModelBoneMetadata> bones;
    if (!buildModelBoneMetadataViews(capture, bones)) {
        failure = {};
        failure.status = SemanticProofFailureStatus::BoneMetadataRejected;
        return false;
    }

    std::vector<std::vector<std::string_view>> aliasViews;
    aliasViews.reserve(plan.rules.size());
    std::vector<SemanticBoneRule> rules;
    rules.reserve(plan.rules.size());

    for (const auto& owned : plan.rules) {
        aliasViews.emplace_back();
        auto& aliases = aliasViews.back();
        aliases.reserve(owned.aliases.size());
        for (const auto& alias : owned.aliases)
            aliases.push_back(alias);
        rules.push_back({
            owned.semantic,
            std::span<const std::string_view>(aliases.data(), aliases.size()),
            owned.required
        });
    }

    std::vector<SemanticParentConstraint> constraints;
    constraints.reserve(plan.constraints.size());
    for (const auto& owned : plan.constraints)
        constraints.push_back({owned.child, owned.ancestor, owned.maxHops});

    SemanticBoneBinding binding;
    ModelValidationReport modelReport;
    if (!resolveSemanticBoneBinding(bones, rules, constraints, binding, modelReport)) {
        failure = {};
        failure.status = SemanticProofFailureStatus::BindingRejected;
        failure.model = modelReport;
        return false;
    }

    std::vector<ModelHitboxMetadata> hitboxMetadata;
    if (!buildModelHitboxMetadata(capture, plan.hitboxSetId, hitboxMetadata)) {
        failure = {};
        failure.status = SemanticProofFailureStatus::HitboxSetRejected;
        return false;
    }

    SemanticHitboxSet<256> semanticHitboxes;
    if (!collectSemanticHitboxes(binding, hitboxMetadata, capture.bones.size(),
                                 semanticHitboxes, modelReport)) {
        failure = {};
        failure.status = SemanticProofFailureStatus::HitboxPromotionRejected;
        failure.model = modelReport;
        return false;
    }

    SemanticProofReport next;
    next.sourceBuildNumber = capture.sourceBuildNumber;
    next.steamBuildId = capture.steamBuildId;
    next.modelName = capture.modelName;
    next.hitboxSetId = plan.hitboxSetId;
    next.promotedHitboxCount = semanticHitboxes.count;
    next.bindings.reserve(plan.rules.size());

    for (const auto& rule : plan.rules) {
        SemanticProofBinding record;
        record.semantic = rule.semantic;
        record.required = rule.required;
        record.sourceIndex = binding.sourceIndex(rule.semantic);
        record.bound = record.sourceIndex != kInvalidBoneIndex;
        if (record.bound) {
            const auto index = static_cast<std::size_t>(record.sourceIndex);
            if (index >= capture.bones.size()) {
                failure = {};
                failure.status = SemanticProofFailureStatus::BindingRejected;
                return false;
            }
            record.sourceName = capture.bones[index].name;
        }

        for (std::size_t h = 0; h < semanticHitboxes.count; ++h) {
            const auto& hitbox = semanticHitboxes.hitboxes[h];
            if (hitbox.semantic == rule.semantic)
                record.hitboxIds.push_back(hitbox.id);
        }
        next.bindings.push_back(std::move(record));
    }

    output = std::move(next);
    failure = {};
    return true;
}

inline bool runSemanticProof(std::string_view captureJson,
                             std::string_view planJson,
                             SemanticProofReport& output,
                             SemanticProofFailure& failure) {
    SemanticModelCapture capture;
    CaptureParseReport captureReport;
    if (!parseSemanticModelCapture(captureJson, capture, captureReport)) {
        failure = {};
        failure.status = SemanticProofFailureStatus::CaptureParseFailed;
        failure.capture = std::move(captureReport);
        return false;
    }

    SemanticProofPlan plan;
    ProofPlanParseReport planReport;
    if (!parseSemanticProofPlan(planJson, plan, planReport)) {
        failure = {};
        failure.status = SemanticProofFailureStatus::PlanParseFailed;
        failure.plan = std::move(planReport);
        return false;
    }

    return runSemanticProof(capture, plan, output, failure);
}

inline std::string serializeSemanticProofReport(const SemanticProofReport& report) {
    nlohmann::json root;
    root["schema_version"] = report.schemaVersion;
    root["evidence_level"] = "capture_validated";
    root["runtime_validated"] = false;
    root["source_build_number"] = report.sourceBuildNumber;
    root["steam_build_id"] = report.steamBuildId;
    root["model_name"] = report.modelName;
    root["hitbox_set_id"] = report.hitboxSetId;
    root["promoted_hitbox_count"] = report.promotedHitboxCount;
    root["bindings"] = nlohmann::json::array();

    for (const auto& binding : report.bindings) {
        nlohmann::json item;
        item["semantic"] = std::string(semanticBoneName(binding.semantic));
        item["required"] = binding.required;
        item["bound"] = binding.bound;
        if (binding.bound) {
            item["source_index"] = binding.sourceIndex;
            item["source_name"] = binding.sourceName;
        } else {
            item["source_index"] = nullptr;
            item["source_name"] = nullptr;
        }
        item["hitbox_ids"] = binding.hitboxIds;
        root["bindings"].push_back(std::move(item));
    }

    return root.dump(2);
}

} // namespace flux::features
