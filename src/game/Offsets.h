#pragma once
#include "GameVersion.h"
#include "SignatureScanner.h"
#include <filesystem>
#include <optional>

namespace flux::game {
enum class OffsetKind { ModuleRva, FieldOffset, LayoutConstant };
enum class DataType { Pointer64, Function, Int32, UInt32, UInt8, UInt16, Float32, Vec2, Vec3, Matrix4x4, Handle32, Opaque };
std::size_t typeSize(DataType type) noexcept;
struct OffsetDefinition {
    std::string name, module, structure;
    OffsetKind kind = OffsetKind::ModuleRva;
    DataType type = DataType::Opaque;
    std::optional<std::uint64_t> value;
    std::string sourceUrl, sourceRevision, discoveryMethod, retrievedDate;
    std::string compatibilityNote, claimedStatus, verifiedDate, verificationEvidence;
};
struct OffsetProfile {
    std::string profileId;
    std::optional<std::uint64_t> sourceBuildNumber; // Upstream engine build, never a Steam build ID.
    GameVersion expectedVersion;
    std::vector<OffsetDefinition> offsets;
    std::vector<Signature> signatures;
};
// Separate schema and path from the preserved settings.json.
bool parseOffsets(std::string_view json, OffsetProfile& output, std::string& error);
bool loadOffsets(const std::filesystem::path& path, OffsetProfile& output, std::string& error);
}
