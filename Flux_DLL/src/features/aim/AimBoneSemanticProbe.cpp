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

constexpr auto kSnapshotRefresh = std::chrono::milliseconds{250};
constexpr float kProbeTextScale = 0.58f;
constexpr Color kProbePanel{0,0,0,190};
constexpr Color kProbeText{255,255,255,255};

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
    if (text.size() > 100) text.resize(100);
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
    gProbeEnabled.store(enabled,std::memory_order_release);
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
    std::string nextStatus;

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

    for (std::uint32_t slot = 1; slot <= kAimRuntimePlayerCap; ++slot) {
        const auto otherController = resolve(slot);
        if (!otherController || otherController == controller)
            continue;

        std::uint32_t handle = 0;
        if (!aimRead(memory,otherController,offsets_.pawnHandle,handle))
            continue;
        const auto pawn = resolve(handleToIndex(handle));
        if (!pawn || pawn == localPawn)
            continue;

        std::int32_t health = 0;
        std::uint8_t team = 0;
        if (!aimRead(memory,pawn,offsets_.health,health) ||
            health <= 0 || health > 100 ||
            !aimRead(memory,pawn,offsets_.team,team) ||
            (team != 2 && team != 3) ||
            team == localTeam)
            continue;

        std::uint64_t scene = 0;
        SemanticVec3 origin{};
        if (!aimRead(memory,pawn,offsets_.sceneNode,scene) ||
            !aimPointerOkay(memory,scene) ||
            !aimRead(memory,scene,offsets_.absOrigin,origin) ||
            !plausibleAimPosition(origin))
            continue;

        const std::array<float,3> point{
            origin.x,
            origin.y,
            origin.z + 40.0f
        };
        const auto screen = projectWorld(
            matrix,
            point,
            static_cast<int>(width),
            static_cast<int>(height));
        if (!screen || !screen->onScreen)
            continue;

        target = {pawn,scene,origin};
        break;
    }

    if (!target.pawn) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / put one living enemy on screen";
        return false;
    }

    std::uint64_t modelState = 0;
    std::uint64_t modelString = 0;
    std::uint64_t boneArrayAddress = 0;
    std::uint64_t boneArray = 0;
    if (!game::checkedAdd(target.scene,offsets_.modelState,modelState) ||
        !aimRead(memory,modelState,offsets_.modelName,modelString) ||
        !aimPointerOkay(memory,modelString) ||
        !game::checkedAdd(modelState,offsets_.boneArray,boneArrayAddress) ||
        !memory.read(
            boneArrayAddress,
            std::as_writable_bytes(std::span<std::uint64_t>(&boneArray,1))) ||
        !aimPointerOkay(memory,boneArray)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / model state unavailable";
        return false;
    }

    std::string modelName;
    if (!readBoundedAimModelName(memory,modelString,modelName)) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / model name rejected";
        return false;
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

        // Owner validation only needs the central body chain. Finger, weapon,
        // backpack and other attachment bones create most of the text/vertex
        // load while adding no value for Head/Neck/Chest/Pelvis/Leg mapping.
        const float dx = position.x - target.origin.x;
        const float dy = position.y - target.origin.y;
        const float dz = position.z - target.origin.z;
        const float radialSquared = dx*dx + dy*dy;
        if (!std::isfinite(radialSquared) ||
            radialSquared > 34.0f * 34.0f ||
            dz < -4.0f ||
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
    status_ = "AIM BONE PROBE / READ ONLY / " + modelName;
    return nextCount != 0;
}

std::vector<DrawCommand> AimBoneSemanticProbe::draw(
    std::uint32_t width,
    std::uint32_t height) noexcept {
    try {
        if (!width || !height)
            return {};

        if (state_ == State::Idle)
            initialize();

        std::vector<DrawCommand> draw;
        draw.reserve(96);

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

        appendProbeStatus(
            draw,
            width,
            status_.empty()
                ? "AIM BONE PROBE / waiting"
                : status_);

        // World-space points are cached, but projection is intentionally done
        // every frame using the current matrix. Camera motion therefore stays
        // visually attached to the model instead of dragging behind a cached
        // set of screen coordinates.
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

            const std::string label = std::to_string(point.index);
            const float x =
                static_cast<float>(screen->x) + 2.0f +
                static_cast<float>(point.index % 3U) * 3.0f;
            const float y =
                static_cast<float>(screen->y) - 4.0f -
                static_cast<float>(point.index % 2U) * 5.0f;
            appendProbeText(draw,x,y,label);
        }

        return draw;
    } catch (...) {
        pointCount_ = 0;
        status_ = "AIM BONE PROBE / runtime rejected";
        state_ = State::Rejected;
        return {};
    }
}

} // namespace flux::features::aim
