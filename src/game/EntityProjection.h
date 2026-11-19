#pragma once
// Portable, read-only entity-layout hypothesis and projection math.
// These constants are NOT verified CS2 offsets; do not promote from range tests.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <optional>

namespace flux::game::research {
constexpr std::uint32_t kEntityIndexMask = 0x7FFF;
constexpr std::uint32_t kChunkIndexShift = 9;
constexpr std::uint32_t kChunkSlotMask = 0x1FF;
constexpr std::uint64_t kChunkBaseOffset = 0x10;
constexpr std::uint64_t kEntryStrideCandidate = 0x78;
// v0.2.46 probe-only candidate, selected for additional read-only testing
// after 19/19 local-controller and 16/19 local-pawn matches on build 26772654.
// Deliberately separate from the ESP's unchanged 0x78 hypothesis.
constexpr std::uint64_t kReadOnlyProbeEntryStrideCandidate = 0x70;
constexpr unsigned kPlayerSlotCap = 64;

constexpr std::uint32_t handleToIndex(std::uint32_t handle) noexcept {
    return handle & kEntityIndexMask;
}
constexpr bool validHandleIndex(std::uint32_t idx) noexcept {
    return idx > 0 && idx <= kEntityIndexMask;
}
// Candidate-only address arithmetic. No branch assigns a discovered layout to
// feature code, and these helpers never access a target process.
constexpr std::uint64_t candidateChunkPointerOffset(std::uint32_t idx,
        std::uint64_t chunkBaseOffset) noexcept {
    return chunkBaseOffset + (static_cast<std::uint64_t>(idx) >> kChunkIndexShift) * 8U;
}
constexpr std::uint64_t candidateEntryPointerOffset(std::uint32_t idx,
        std::uint64_t stride) noexcept {
    return static_cast<std::uint64_t>(idx & kChunkSlotMask) * stride;
}
constexpr std::uint64_t chunkPointerOffset(std::uint32_t idx) noexcept {
    return candidateChunkPointerOffset(idx, kChunkBaseOffset);
}
constexpr std::uint64_t entryPointerOffset(std::uint32_t idx) noexcept {
    return candidateEntryPointerOffset(idx, kEntryStrideCandidate);
}
// Read-only probe and Bunny Hop candidate, cross-checked against live local pawn.
constexpr std::uint64_t probeEntryPointerOffset(std::uint32_t idx) noexcept {
    return candidateEntryPointerOffset(idx, kReadOnlyProbeEntryStrideCandidate);
}
// Experimental Box ESP v0.2.49: opt in to the observed 0x70 stride without
// changing the historical 0x78 helper or promoting either candidate to verified.
constexpr std::uint64_t espEntryPointerOffset(std::uint32_t idx) noexcept {
    return probeEntryPointerOffset(idx);
}
struct PixelPoint {
    double x = 0, y = 0, depthW = 0;
    bool onScreen = false;
};
// Row-major 4x4 hypothesis. A readable matrix is not proof of this convention.
inline std::optional<PixelPoint> projectWorld(const std::array<float,16>& m,
        const std::array<float,3>& p, int width, int height) noexcept {
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return std::nullopt;
    for (const float v : m) if (!std::isfinite(v)) return std::nullopt;
    for (const float v : p) if (!std::isfinite(v)) return std::nullopt;
    const auto dot=[&](int row)->double {
        const std::size_t i=static_cast<std::size_t>(row)*4U;
        return static_cast<double>(m[i])*p[0]+static_cast<double>(m[i+1])*p[1]+
            static_cast<double>(m[i+2])*p[2]+m[i+3];
    };
    const double w=dot(3);
    if (!std::isfinite(w) || w<=0.001) return std::nullopt;
    const double nx=dot(0)/w, ny=dot(1)/w;
    if (!std::isfinite(nx) || !std::isfinite(ny) || std::abs(nx)>100.0 || std::abs(ny)>100.0) return std::nullopt;
    const double x=(nx+1.0)*0.5*width, y=(1.0-ny)*0.5*height;
    return PixelPoint{x,y,w,nx>=-1.0&&nx<=1.0&&ny>=-1.0&&ny<=1.0};
}
} // namespace flux::game::research
