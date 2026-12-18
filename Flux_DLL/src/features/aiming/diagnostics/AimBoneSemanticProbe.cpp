#include "AimBoneSemanticProbe.h"
#include "src/game/EntityProjection.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace flux::features::aim {
namespace {
std::atomic<bool> gProbeEnabled{false};
std::atomic<std::uint64_t> gProbeToggleGeneration{0};

constexpr auto kSnapshotRefresh = std::chrono::milliseconds{400};
constexpr float kProbeTextScale = 0.62f;
constexpr float kProbePickRadiusPixels = 88.0f;
constexpr float kCentralBodyRadius = 28.0f;
constexpr Color kProbePanel{0,0,0,190};
constexpr Color kProbeText{255,255,255,255};
constexpr Color kProbeMarker{255,210,40,230};

void appendProbeText(
    std::vector<DrawCommand>& out,
    float x,
    float y,
    std::string text,
    float scale = kProbeTextScale) {
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0.0f || y < 0.0f)
        return;
    out.push_back({
        DrawCommand::Kind::Text,
        x,
        y,
        0,
        0,
        kProbeText,
        std::move(text),
        0,
        0,
        scale
    });
}

void appendProbeStatus(
    std::vector<DrawCommand>& out,
    std::uint32_t width,
    std::string text) {
    constexpr float x = 18.0f;
    constexpr float y = 72.0f;
    constexpr float h = 22.0f;
    const float maxWidth = (std::max)(120.0f, static_cast<float>(width) - 36.0f);
    if (text.size() > 112) text.resize(112);
    const float w = (std::min)(
        maxWidth,
        static_cast<float>(text.size()) * kGlyphWidth * 0.62f + 16.0f);
    out.push_back({
        DrawCommand::Kind::Rectangle,
        x,
        y,
        w,
        h,
        kProbePanel,
        {}
    });
    appendProbeText(out, x + 8.0f, y + 3.0f, std::move(text), 0.62f);
}

} // namespace

bool aimBoneSemanticProbeEnabled() noexcept {
    return gProbeEnabled.load(std::memory_order_acquire);
}

void setAimBoneSemanticProbeEnabled(bool enabled) noexcept {
    const bool previous = gProbeEnabled.exchange(enabled,std::memory_order_acq_rel);
    if (previous != enabled)
        gProbeToggleGeneration.fetch_add(1,std::memory_order_acq_rel);
}

AimBoneSemanticProbe::AimBoneSemanticProbe(
    const std::filesystem::path& offsetPath) noexcept {
    try {
        std::string error;
        if (!game::loadOffsets(offsetPath, profile_, error))
            return;
        if (!extractAimRuntimeOffsets(profile_, offsets_, error))
            return;

        const auto* matrix = aimOffset(
            profile_,
            "dwViewMatrix",
            game::OffsetKind::ModuleRva);
        if (!matrix || !matrix->value || *matrix->value == 0)
            return;

        viewMatrixOffset_ = *matrix->value;
        expectedVersion_ = profile_.expectedVersion;
        status_ = "AIM BONE PROBE / initializing";
        state_ = State::Idle;
    } catch (...) {
        status_ = "AIM BONE PROBE / initialization rejected";
        state_ = State::Rejected;
    }
}

void AimBoneSemanticProbe::resetForToggle() noexcept {
    lockedPawn_ = 0;
    lockedScene_ = 0;
    lockedModelName_.clear();
    points_.fill({});
    pointCount_ = 0;
    lastSnapshot_ = {};
    status_ = "AIM BONE PROBE / acquiring target near crosshair";
}

void AimBoneSemanticProbe::initialize() noexcept {
    if (state_ != State::Idle)
        return;
    try {
        const auto installed = game::inspectInstalledGame(GetCurrentProcessId());
        std::string reason;
        const auto* client = installed.version.module("client.dll");
        if (!client ||
            game::compareVersions(
                expectedVersion_,
                installed.version,
                reason) != game::Compatibility::Exact ||
            !game::userAddress(
                client->base,
                static_cast<std::size_t>(client->imageSize))) {
            status_ = "AIM BONE PROBE / exact build mismatch";
            state_ = State::Rejected;
            return;
        }

        moduleBase_ = client->base;
        memory_ = std::make_unique<game::WindowsReadOnlyMemory>(
            GetCurrentProcessId());
        status_ = "AIM BONE PROBE / ready";
        state_ = State::Ready;
    } catch (...) {
        memory_.reset();
        status_ = "AIM BONE PROBE / initialization failed";
        state_ = State::Rejected;
    }
}

bool AimBoneSemanticProbe::refreshWorldSnapshot(
    const std::array<float,16>& matrix,
    std::uint32_t width,
    std::uint32_t height) noexcept {
    using namespace game::research;
    if (!memory_)
        return false;

    const auto& memory = *memory_;
    std::array<ProbePoint,kProbeBoneCount> nextPoints{};
    std::size_t nextCount = 0;

    std::uint64_t controller = 0;
    std::uint64_t list = 0;
    if (!aimRead(memory,moduleBase_,offsets_.localController,controller) ||
        !aimPointerOkay(memory,controller) ||
        !aimRead(memory,moduleBase_,offsets_.entityList,list) ||
        !aimPointerOkay(memory,list)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / waiting for local game state";
        return false;
    }

    const auto resolve = [&](std::uint32_t index) noexcept -> std::uint64_t {
        if (!validHandleIndex(index))
            return 0;
        std::uint64_t chunk = 0;
        std::uint64_t entity = 0;
        if (!aimRead(memory,list,chunkPointerOffset(index),chunk) ||
            !aimPointerOkay(memory,chunk) ||
            !aimRead(memory,chunk,espEntryPointerOffset(index),entity) ||
            !aimPointerOkay(memory,entity))
            return 0;
        return entity;
    };

    std::uint32_t localHandle = 0;
    if (!aimRead(memory,controller,offsets_.pawnHandle,localHandle)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / local pawn handle unavailable";
        return false;
    }

    const auto localPawn = resolve(handleToIndex(localHandle));
    std::uint8_t localTeam = 0;
    if (!localPawn ||
        !aimRead(memory,localPawn,offsets_.team,localTeam) ||
        (localTeam != 2 && localTeam != 3)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / local team unavailable";
        return false;
    }

    struct Target {
        std::uint64_t pawn = 0;
        std::uint64_t scene = 0;
        SemanticVec3 origin{};
    } target;

    const auto validatePawn = [&](std::uint64_t pawn,Target& out) noexcept -> bool {
        if (!pawn || pawn == localPawn || !aimPointerOkay(memory,pawn))
            return false;

        std::int32_t health = 0;
        std::uint8_t team = 0;
        if (!aimRead(memory,pawn,offsets_.health,health) ||
            health <= 0 || health > 100 ||
            !aimRead(memory,pawn,offsets_.team,team) ||
            (team != 2 && team != 3) ||
            team == localTeam)
            return false;

        std::uint64_t scene = 0;
        SemanticVec3 origin{};
        if (!aimRead(memory,pawn,offsets_.sceneNode,scene) ||
            !aimPointerOkay(memory,scene) ||
            !aimRead(memory,scene,offsets_.absOrigin,origin) ||
            !plausibleAimPosition(origin))
            return false;

        out = {pawn,scene,origin};
        return true;
    };

    // Once the probe chooses a target, keep that exact pawn until F6 is toggled
    // or the pawn becomes invalid/dead. This prevents slot-order target hopping.
    if (lockedPawn_ && validatePawn(lockedPawn_,target)) {
        lockedScene_ = target.scene;
    } else {
        lockedPawn_ = 0;
        lockedScene_ = 0;
        lockedModelName_.clear();

        float bestScreenDistanceSquared =
            (std::numeric_limits<float>::max)();

        for (std::uint32_t slot = 1; slot <= kAimRuntimePlayerCap; ++slot) {
            const auto otherController = resolve(slot);
            if (!otherController || otherController == controller)
                continue;

            std::uint32_t handle = 0;
            if (!aimRead(memory,otherController,offsets_.pawnHandle,handle))
                continue;
            const auto pawn = resolve(handleToIndex(handle));

            Target candidate;
            if (!validatePawn(pawn,candidate))
                continue;

            const std::array<float,3> bodyCenter{
                candidate.origin.x,
                candidate.origin.y,
                candidate.origin.z + 40.0f
            };
            const auto screen = projectWorld(
                matrix,
                bodyCenter,
                static_cast<int>(width),
                static_cast<int>(height));
            if (!screen || !screen->onScreen)
                continue;

            const float dx =
                static_cast<float>(screen->x) -
                static_cast<float>(width) * 0.5f;
            const float dy =
                static_cast<float>(screen->y) -
                static_cast<float>(height) * 0.5f;
            const float distanceSquared = dx*dx + dy*dy;
            if (!std::isfinite(distanceSquared) ||
                distanceSquared >= bestScreenDistanceSquared)
                continue;

            bestScreenDistanceSquared = distanceSquared;
            target = candidate;
        }

        if (target.pawn) {
            lockedPawn_ = target.pawn;
            lockedScene_ = target.scene;
        }
    }

    if (!target.pawn) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / aim near one living enemy and toggle F6";
        return false;
    }

    std::uint64_t modelState = 0;
    std::uint64_t boneArrayAddress = 0;
    std::uint64_t boneArray = 0;
    if (!game::checkedAdd(target.scene,offsets_.modelState,modelState) ||
        !game::checkedAdd(modelState,offsets_.boneArray,boneArrayAddress) ||
        !memory.read(
            boneArrayAddress,
            std::as_writable_bytes(std::span<std::uint64_t>(&boneArray,1))) ||
        !aimPointerOkay(memory,boneArray)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / locked model state unavailable";
        return false;
    }

    // Model identity is immutable for the duration of this target lock. Read
    // and validate it once when the pawn is acquired instead of every 400 ms.
    if (lockedModelName_.empty()) {
        std::uint64_t modelString = 0;
        std::string modelName;
        if (!aimRead(memory,modelState,offsets_.modelName,modelString) ||
            !aimPointerOkay(memory,modelString) ||
            !readBoundedAimModelName(memory,modelString,modelName)) {
            pointCount_ = 0;
            status_ = "AIM BONE PROBE / model name rejected";
            return false;
        }
        lockedModelName_ = std::move(modelName);
    }

    if (offsets_.boneStride == 0 ||
        offsets_.boneStride > 256 ||
        offsets_.bonePositionOffset >
            offsets_.boneStride - sizeof(SemanticVec3) ||
        kProbeBoneCount >
            (std::numeric_limits<std::size_t>::max)() /
                static_cast<std::size_t>(offsets_.boneStride)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / invalid bone layout";
        return false;
    }

    const std::size_t bytesRequired =
        kProbeBoneCount * static_cast<std::size_t>(offsets_.boneStride);
    std::vector<std::byte> boneBuffer(bytesRequired);
    if (!memory.read(boneArray,boneBuffer)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / bone buffer unavailable";
        return false;
    }

    for (std::uint32_t index = 0; index < kProbeBoneCount; ++index) {
        const std::size_t offset =
            static_cast<std::size_t>(index) *
                static_cast<std::size_t>(offsets_.boneStride) +
            static_cast<std::size_t>(offsets_.bonePositionOffset);

        if (offset > boneBuffer.size() - sizeof(SemanticVec3))
            break;

        SemanticVec3 position{};
        std::memcpy(
            &position,
            boneBuffer.data() + offset,
            sizeof(position));

        if (!plausibleBoneNear(position,target.origin))
            continue;

        const float dx = position.x - target.origin.x;
        const float dy = position.y - target.origin.y;
        const float dz = position.z - target.origin.z;
        const float radialSquared = dx*dx + dy*dy;
        if (!std::isfinite(radialSquared) ||
            radialSquared > kCentralBodyRadius * kCentralBodyRadius ||
            dz < -8.0f ||
            dz > 92.0f)
            continue;

        if (nextCount >= nextPoints.size())
            break;

        nextPoints[nextCount++] = {
            static_cast<std::uint16_t>(index),
            position
        };
    }

    points_ = nextPoints;
    pointCount_ = nextCount;
    status_ = "AIM BONE PROBE / LOCKED / " + lockedModelName_;
    return nextCount != 0;
}

std::vector<DrawCommand> AimBoneSemanticProbe::draw(
    std::uint32_t width,
    std::uint32_t height) noexcept {
    try {
        if (!width || !height)
            return {};

        const auto toggleGeneration =
            gProbeToggleGeneration.load(std::memory_order_acquire);
        if (observedToggleGeneration_ != toggleGeneration) {
            observedToggleGeneration_ = toggleGeneration;
            resetForToggle();
        }

        if (state_ == State::Idle)
            initialize();

        std::vector<DrawCommand> draw;
        draw.reserve(6);

        if (state_ != State::Ready || !memory_) {
            if (!status_.empty())
                appendProbeStatus(draw,width,status_);
            return draw;
        }

        std::array<float,16> matrix{};
        if (!aimRead(
                *memory_,
                moduleBase_,
                viewMatrixOffset_,
                matrix)) {
            appendProbeStatus(
                draw,
                width,
                "AIM BONE PROBE / view matrix unavailable");
            return draw;
        }

        const auto now = std::chrono::steady_clock::now();
        if (lastSnapshot_.time_since_epoch().count() == 0 ||
            now - lastSnapshot_ >= kSnapshotRefresh) {
            (void)refreshWorldSnapshot(matrix,width,height);
            lastSnapshot_ = now;
        }

        const float centerX = static_cast<float>(width) * 0.5f;
        const float centerY = static_cast<float>(height) * 0.5f;
        const float maxDistanceSquared =
            kProbePickRadiusPixels * kProbePickRadiusPixels;

        const ProbePoint* nearestPoint = nullptr;
        float nearestDistanceSquared =
            (std::numeric_limits<float>::max)();
        float nearestScreenX = 0.0f;
        float nearestScreenY = 0.0f;

        for (std::size_t i = 0; i < pointCount_; ++i) {
            const auto& point = points_[i];
            const std::array<float,3> world{
                point.world.x,
                point.world.y,
                point.world.z
            };

            const auto screen = game::research::projectWorld(
                matrix,
                world,
                static_cast<int>(width),
                static_cast<int>(height));
            if (!screen || !screen->onScreen)
                continue;

            const float x = static_cast<float>(screen->x);
            const float y = static_cast<float>(screen->y);
            const float dx = x - centerX;
            const float dy = y - centerY;
            const float distanceSquared = dx*dx + dy*dy;
            if (!std::isfinite(distanceSquared) ||
                distanceSquared >= nearestDistanceSquared)
                continue;

            nearestDistanceSquared = distanceSquared;
            nearestPoint = &point;
            nearestScreenX = x;
            nearestScreenY = y;
        }

        std::string displayedStatus = status_.empty()
            ? "AIM BONE PROBE / waiting"
            : status_;

        if (nearestPoint &&
            nearestDistanceSquared <= maxDistanceSquared) {
            displayedStatus +=
                " / IDX " + std::to_string(nearestPoint->index);

            draw.push_back({
                DrawCommand::Kind::Rectangle,
                nearestScreenX - 4.0f,
                nearestScreenY - 4.0f,
                8.0f,
                8.0f,
                kProbeMarker,
                {}
            });
            appendProbeText(
                draw,
                nearestScreenX + 7.0f,
                nearestScreenY - 9.0f,
                std::to_string(nearestPoint->index),
                0.78f);
        } else if (lockedPawn_) {
            displayedStatus += " / put crosshair on body";
        }

        appendProbeStatus(draw,width,std::move(displayedStatus));
        return draw;
    } catch (...) {
        lockedPawn_ = 0;
        lockedScene_ = 0;
        lockedModelName_.clear();
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / runtime rejected";
        state_ = State::Rejected;
        return {};
    }
}

} // namespace flux::features::aim
