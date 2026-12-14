#pragma once
#include "Flux_DLL/src/features/esp/SemanticModelValidation.h"
#include <nlohmann/json.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace flux::features {

struct CapturedBone {
    std::uint16_t index = kInvalidBoneIndex;
    std::string name;
    std::int32_t parentIndex = -1;
};

struct CapturedHitbox {
    std::uint16_t id = 0;
    std::string name;
    std::uint16_t boneIndex = kInvalidBoneIndex;
    HitboxShape shape = HitboxShape::Box;
    SemanticVec3 min{};
    SemanticVec3 max{};
    float radius = 0.0f;
};

struct CapturedHitboxSet {
    std::uint16_t id = 0;
    std::string name;
    std::vector<CapturedHitbox> hitboxes;
};

struct SemanticModelCapture {
    int schemaVersion = 0;
    std::string game;
    std::int64_t sourceBuildNumber = 0;
    std::string steamBuildId;
    std::string modelName;
    std::size_t declaredBoneCount = 0;
    std::vector<CapturedBone> bones;
    std::vector<CapturedHitboxSet> hitboxSets;
};

enum class CaptureParseStatus : std::uint8_t {
    Valid,
    MalformedJson,
    InvalidRoot,
    UnsupportedSchema,
    InvalidGame,
    InvalidProvenance,
    InvalidModel,
    InvalidBoneTable,
    InvalidBoneIndex,
    InvalidBoneParent,
    InvalidHitboxSet,
    InvalidHitbox,
    InvalidHitboxShape,
    DuplicateHitboxSet,
    DuplicateHitboxId
};

struct CaptureParseReport {
    CaptureParseStatus status = CaptureParseStatus::Valid;
    std::size_t recordIndex = (std::numeric_limits<std::size_t>::max)();
    std::string path;

    bool valid() const noexcept { return status == CaptureParseStatus::Valid; }
};

inline void setCaptureParseFailure(CaptureParseReport& report,
                                   CaptureParseStatus status,
                                   std::string path = {},
                                   std::size_t recordIndex =
                                       (std::numeric_limits<std::size_t>::max)()) {
    report.status = status;
    report.path = std::move(path);
    report.recordIndex = recordIndex;
}

inline bool parseCaptureVec3(const nlohmann::json& value, SemanticVec3& output) noexcept {
    if (!value.is_array() || value.size() != 3) return false;
    for (std::size_t i = 0; i < 3; ++i)
        if (!value[i].is_number()) return false;
    SemanticVec3 next{
        value[0].get<float>(),
        value[1].get<float>(),
        value[2].get<float>()
    };
    if (!next.finite()) return false;
    output = next;
    return true;
}

inline bool buildModelBoneMetadataViews(const SemanticModelCapture& capture,
                                        std::vector<ModelBoneMetadata>& output) {
    std::vector<ModelBoneMetadata> next;
    next.reserve(capture.bones.size());
    for (const auto& bone : capture.bones)
        next.push_back({bone.name, bone.parentIndex});

    ModelValidationReport report;
    if (!validateModelSkeletonMetadata(next, report)) return false;
    output = std::move(next);
    return true;
}

inline bool buildModelHitboxMetadata(const SemanticModelCapture& capture,
                                     std::uint16_t setId,
                                     std::vector<ModelHitboxMetadata>& output) {
    const CapturedHitboxSet* selected = nullptr;
    for (const auto& set : capture.hitboxSets) {
        if (set.id != setId) continue;
        if (selected != nullptr) return false;
        selected = &set;
    }
    if (selected == nullptr) return false;

    std::vector<ModelHitboxMetadata> next;
    next.reserve(selected->hitboxes.size());
    for (const auto& hitbox : selected->hitboxes) {
        const ModelHitboxMetadata converted{
            hitbox.id,
            hitbox.boneIndex,
            hitbox.shape,
            hitbox.min,
            hitbox.max,
            hitbox.radius
        };
        if (!validateModelHitboxMetadata(converted, capture.bones.size())) return false;
        next.push_back(converted);
    }
    output = std::move(next);
    return true;
}

inline bool parseSemanticModelCapture(std::string_view text,
                                      SemanticModelCapture& output,
                                      CaptureParseReport& report) {
    const auto root = nlohmann::json::parse(text.begin(), text.end(), nullptr, false, true);
    if (root.is_discarded()) {
        setCaptureParseFailure(report, CaptureParseStatus::MalformedJson);
        return false;
    }
    if (!root.is_object()) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidRoot);
        return false;
    }

    SemanticModelCapture next;

    if (!root.contains("schema_version") || !root["schema_version"].is_number_integer() ||
        root["schema_version"].get<int>() != 1) {
        setCaptureParseFailure(report, CaptureParseStatus::UnsupportedSchema, "schema_version");
        return false;
    }
    next.schemaVersion = 1;

    if (!root.contains("game") || !root["game"].is_string() ||
        root["game"].get<std::string>() != "cs2") {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidGame, "game");
        return false;
    }
    next.game = "cs2";

    if (!root.contains("source_build_number") ||
        !root["source_build_number"].is_number_integer()) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidProvenance,
                               "source_build_number");
        return false;
    }
    next.sourceBuildNumber = root["source_build_number"].get<std::int64_t>();
    if (next.sourceBuildNumber <= 0) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidProvenance,
                               "source_build_number");
        return false;
    }

    if (!root.contains("steam_build_id") || !root["steam_build_id"].is_string()) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidProvenance,
                               "steam_build_id");
        return false;
    }
    next.steamBuildId = root["steam_build_id"].get<std::string>();
    if (next.steamBuildId.empty()) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidProvenance,
                               "steam_build_id");
        return false;
    }

    if (!root.contains("model") || !root["model"].is_object()) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidModel, "model");
        return false;
    }
    const auto& model = root["model"];
    if (!model.contains("name") || !model["name"].is_string() ||
        model["name"].get<std::string>().empty() ||
        !model.contains("bone_count") || !model["bone_count"].is_number_unsigned()) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidModel, "model");
        return false;
    }
    next.modelName = model["name"].get<std::string>();
    next.declaredBoneCount = model["bone_count"].get<std::size_t>();
    if (next.declaredBoneCount == 0 ||
        next.declaredBoneCount > static_cast<std::size_t>(kInvalidBoneIndex)) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidModel, "model.bone_count");
        return false;
    }

    if (!root.contains("bones") || !root["bones"].is_array() ||
        root["bones"].size() != next.declaredBoneCount) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidBoneTable, "bones");
        return false;
    }
    next.bones.reserve(next.declaredBoneCount);
    for (std::size_t i = 0; i < root["bones"].size(); ++i) {
        const auto& item = root["bones"][i];
        if (!item.is_object() ||
            !item.contains("index") || !item["index"].is_number_unsigned() ||
            !item.contains("name") || !item["name"].is_string() ||
            !item.contains("parent_index") || !item["parent_index"].is_number_integer()) {
            setCaptureParseFailure(report, CaptureParseStatus::InvalidBoneTable,
                                   "bones", i);
            return false;
        }

        const auto rawIndex = item["index"].get<std::size_t>();
        if (rawIndex != i || rawIndex >= static_cast<std::size_t>(kInvalidBoneIndex)) {
            setCaptureParseFailure(report, CaptureParseStatus::InvalidBoneIndex,
                                   "bones.index", i);
            return false;
        }
        const auto name = item["name"].get<std::string>();
        if (name.empty()) {
            setCaptureParseFailure(report, CaptureParseStatus::InvalidBoneTable,
                                   "bones.name", i);
            return false;
        }
        const auto parent = item["parent_index"].get<std::int32_t>();
        if (parent < -1 ||
            (parent >= 0 && static_cast<std::size_t>(parent) >= next.declaredBoneCount)) {
            setCaptureParseFailure(report, CaptureParseStatus::InvalidBoneParent,
                                   "bones.parent_index", i);
            return false;
        }

        next.bones.push_back({
            static_cast<std::uint16_t>(rawIndex),
            name,
            parent
        });
    }

    std::vector<ModelBoneMetadata> boneViews;
    if (!buildModelBoneMetadataViews(next, boneViews)) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidBoneParent, "bones");
        return false;
    }

    if (!root.contains("hitbox_sets") || !root["hitbox_sets"].is_array()) {
        setCaptureParseFailure(report, CaptureParseStatus::InvalidHitboxSet, "hitbox_sets");
        return false;
    }
    next.hitboxSets.reserve(root["hitbox_sets"].size());
    for (std::size_t s = 0; s < root["hitbox_sets"].size(); ++s) {
        const auto& setJson = root["hitbox_sets"][s];
        if (!setJson.is_object() ||
            !setJson.contains("id") || !setJson["id"].is_number_unsigned() ||
            !setJson.contains("name") || !setJson["name"].is_string() ||
            !setJson.contains("hitboxes") || !setJson["hitboxes"].is_array()) {
            setCaptureParseFailure(report, CaptureParseStatus::InvalidHitboxSet,
                                   "hitbox_sets", s);
            return false;
        }

        const auto rawSetId = setJson["id"].get<std::size_t>();
        if (rawSetId > static_cast<std::size_t>((std::numeric_limits<std::uint16_t>::max)())) {
            setCaptureParseFailure(report, CaptureParseStatus::InvalidHitboxSet,
                                   "hitbox_sets.id", s);
            return false;
        }
        const auto setId = static_cast<std::uint16_t>(rawSetId);
        for (const auto& prior : next.hitboxSets) {
            if (prior.id == setId) {
                setCaptureParseFailure(report, CaptureParseStatus::DuplicateHitboxSet,
                                       "hitbox_sets.id", s);
                return false;
            }
        }

        CapturedHitboxSet set;
        set.id = setId;
        set.name = setJson["name"].get<std::string>();
        set.hitboxes.reserve(setJson["hitboxes"].size());

        for (std::size_t h = 0; h < setJson["hitboxes"].size(); ++h) {
            const auto& hitboxJson = setJson["hitboxes"][h];
            if (!hitboxJson.is_object() ||
                !hitboxJson.contains("id") || !hitboxJson["id"].is_number_unsigned() ||
                !hitboxJson.contains("bone_index") || !hitboxJson["bone_index"].is_number_unsigned() ||
                !hitboxJson.contains("shape") || !hitboxJson["shape"].is_string() ||
                !hitboxJson.contains("min") || !hitboxJson.contains("max") ||
                !hitboxJson.contains("radius") || !hitboxJson["radius"].is_number()) {
                setCaptureParseFailure(report, CaptureParseStatus::InvalidHitbox,
                                       "hitbox_sets.hitboxes", h);
                return false;
            }

            const auto rawHitboxId = hitboxJson["id"].get<std::size_t>();
            const auto rawBoneIndex = hitboxJson["bone_index"].get<std::size_t>();
            if (rawHitboxId > static_cast<std::size_t>((std::numeric_limits<std::uint16_t>::max)()) ||
                rawBoneIndex >= next.bones.size()) {
                setCaptureParseFailure(report, CaptureParseStatus::InvalidHitbox,
                                       "hitbox_sets.hitboxes", h);
                return false;
            }

            const auto hitboxId = static_cast<std::uint16_t>(rawHitboxId);
            for (const auto& prior : set.hitboxes) {
                if (prior.id == hitboxId) {
                    setCaptureParseFailure(report, CaptureParseStatus::DuplicateHitboxId,
                                           "hitbox_sets.hitboxes.id", h);
                    return false;
                }
            }

            HitboxShape shape;
            const auto shapeText = hitboxJson["shape"].get<std::string>();
            if (shapeText == "box") shape = HitboxShape::Box;
            else if (shapeText == "capsule") shape = HitboxShape::Capsule;
            else {
                setCaptureParseFailure(report, CaptureParseStatus::InvalidHitboxShape,
                                       "hitbox_sets.hitboxes.shape", h);
                return false;
            }

            SemanticVec3 min;
            SemanticVec3 max;
            if (!parseCaptureVec3(hitboxJson["min"], min) ||
                !parseCaptureVec3(hitboxJson["max"], max)) {
                setCaptureParseFailure(report, CaptureParseStatus::InvalidHitbox,
                                       "hitbox_sets.hitboxes.bounds", h);
                return false;
            }
            const float radius = hitboxJson["radius"].get<float>();
            if (!std::isfinite(radius)) {
                setCaptureParseFailure(report, CaptureParseStatus::InvalidHitbox,
                                       "hitbox_sets.hitboxes.radius", h);
                return false;
            }

            CapturedHitbox captured{
                hitboxId,
                hitboxJson.contains("name") && hitboxJson["name"].is_string()
                    ? hitboxJson["name"].get<std::string>()
                    : std::string{},
                static_cast<std::uint16_t>(rawBoneIndex),
                shape,
                min,
                max,
                radius
            };

            const ModelHitboxMetadata converted{
                captured.id,
                captured.boneIndex,
                captured.shape,
                captured.min,
                captured.max,
                captured.radius
            };
            if (!validateModelHitboxMetadata(converted, next.bones.size())) {
                setCaptureParseFailure(report, CaptureParseStatus::InvalidHitbox,
                                       "hitbox_sets.hitboxes", h);
                return false;
            }
            set.hitboxes.push_back(std::move(captured));
        }
        next.hitboxSets.push_back(std::move(set));
    }

    output = std::move(next);
    report = {};
    return true;
}

} // namespace flux::features
