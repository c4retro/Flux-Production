#include "AimBoneSemanticProbe.h"
#include "src/game/EntityProjection.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string>
#include <utility>

namespace flux::features::aim {
namespace {

constexpr std::uint32_t kProbeBoneCount = 128;
constexpr auto kProbeRefresh = std::chrono::milliseconds{100};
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
        state_ = State::Idle;
    } catch (...) {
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
            state_ = State::Rejected;
            return;
        }

        moduleBase_ = client->base;
        memory_ = std::make_unique<game::WindowsReadOnlyMemory>(
            GetCurrentProcessId());
        state_ = State::Ready;
    } catch (...) {
        memory_.reset();
        state_ = State::Rejected;
    }
}

std::vector<DrawCommand> AimBoneSemanticProbe::draw(
    std::uint32_t width,
    std::uint32_t height) noexcept {
    try {
        if (!width || !height)
            return {};
        if (state_ == State::Idle)
            initialize();
        if (state_ != State::Ready || !memory_)
            return {};

        const auto now = std::chrono::steady_clock::now();
        if (!cache_.empty() && now - lastSample_ < kProbeRefresh)
            return cache_;

        cache_ = sample(width, height);
        lastSample_ = now;
        return cache_;
    } catch (...) {
        cache_.clear();
        state_ = State::Rejected;
        return {};
    }
}

std::vector<DrawCommand> AimBoneSemanticProbe::sample(
    std::uint32_t width,
    std::uint32_t height) {
    using namespace game::research;
    const auto& memory = *memory_;
    std::vector<DrawCommand> draw;
    draw.reserve(96);

    std::uint64_t controller = 0;
    std::uint64_t list = 0;
    std::array<float,16> matrix{};

    if (!aimRead(
            memory,
            moduleBase_,
            offsets_.localController,
            controller) ||
        !aimPointerOkay(memory, controller) ||
        !aimRead(
            memory,
            moduleBase_,
            offsets_.entityList,
            list) ||
        !aimPointerOkay(memory, list) ||
        !aimRead(
            memory,
            moduleBase_,
            viewMatrixOffset_,
            matrix)) {
        appendProbeStatus(draw, width, "AIM BONE PROBE / waiting for local game state");
        return draw;
    }

    const auto resolve = [&](std::uint32_t index) noexcept -> std::uint64_t {
        if (!validHandleIndex(index))
            return 0;
        std::uint64_t chunk = 0;
        std::uint64_t entity = 0;
        if (!aimRead(memory, list, chunkPointerOffset(index), chunk) ||
            !aimPointerOkay(memory, chunk) ||
            !aimRead(memory, chunk, espEntryPointerOffset(index), entity) ||
            !aimPointerOkay(memory, entity))
            return 0;
        return entity;
    };

    std::uint32_t localHandle = 0;
    if (!aimRead(memory, controller, offsets_.pawnHandle, localHandle)) {
        appendProbeStatus(draw, width, "AIM BONE PROBE / local pawn handle unavailable");
        return draw;
    }
    const auto localPawn = resolve(handleToIndex(localHandle));
    std::uint8_t localTeam = 0;
    if (!localPawn ||
        !aimRead(memory, localPawn, offsets_.team, localTeam) ||
        (localTeam != 2 && localTeam != 3)) {
        appendProbeStatus(draw, width, "AIM BONE PROBE / local team unavailable");
        return draw;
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
        if (!aimRead(memory, otherController, offsets_.pawnHandle, handle))
            continue;
        const auto pawn = resolve(handleToIndex(handle));
        if (!pawn || pawn == localPawn)
            continue;

        std::int32_t health = 0;
        std::uint8_t team = 0;
        if (!aimRead(memory, pawn, offsets_.health, health) ||
            health <= 0 || health > 100 ||
            !aimRead(memory, pawn, offsets_.team, team) ||
            (team != 2 && team != 3) ||
            team == localTeam)
            continue;

        std::uint64_t scene = 0;
        SemanticVec3 origin{};
        if (!aimRead(memory, pawn, offsets_.sceneNode, scene) ||
            !aimPointerOkay(memory, scene) ||
            !aimRead(memory, scene, offsets_.absOrigin, origin) ||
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

        target = {pawn, scene, origin};
        break;
    }

    if (!target.pawn) {
        appendProbeStatus(draw, width, "AIM BONE PROBE / put one living enemy on screen");
        return draw;
    }

    std::uint64_t modelState = 0;
    std::uint64_t modelString = 0;
    std::uint64_t boneArrayAddress = 0;
    std::uint64_t boneArray = 0;
    if (!game::checkedAdd(
            target.scene,
            offsets_.modelState,
            modelState) ||
        !aimRead(
            memory,
            modelState,
            offsets_.modelName,
            modelString) ||
        !aimPointerOkay(memory, modelString) ||
        !game::checkedAdd(
            modelState,
            offsets_.boneArray,
            boneArrayAddress) ||
        !memory.read(
            boneArrayAddress,
            std::as_writable_bytes(
                std::span<std::uint64_t>(&boneArray,1))) ||
        !aimPointerOkay(memory, boneArray)) {
        appendProbeStatus(draw, width, "AIM BONE PROBE / model state unavailable");
        return draw;
    }

    std::string modelName;
    if (!readBoundedAimModelName(memory, modelString, modelName)) {
        appendProbeStatus(draw, width, "AIM BONE PROBE / model name rejected");
        return draw;
    }

    appendProbeStatus(
        draw,
        width,
        "AIM BONE PROBE / READ ONLY / " + modelName);

    for (std::uint32_t index = 0; index < kProbeBoneCount; ++index) {
        std::uint64_t address = 0;
        const auto recordOffset =
            static_cast<std::uint64_t>(index) * offsets_.boneStride;
        if (!game::checkedAdd(boneArray, recordOffset, address) ||
            !game::checkedAdd(
                address,
                offsets_.bonePositionOffset,
                address))
            continue;

        SemanticVec3 position{};
        if (!memory.read(
                address,
                std::as_writable_bytes(
                    std::span<SemanticVec3>(&position,1))) ||
            !plausibleBoneNear(position, target.origin))
            continue;

        const std::array<float,3> world{
            position.x,
            position.y,
            position.z
        };
        const auto screen = projectWorld(
            matrix,
            world,
            static_cast<int>(width),
            static_cast<int>(height));
        if (!screen || !screen->onScreen)
            continue;

        const std::string label = std::to_string(index);
        const float x = static_cast<float>(screen->x) + 2.0f +
            static_cast<float>(index % 3U) * 3.0f;
        const float y = static_cast<float>(screen->y) - 4.0f -
            static_cast<float>(index % 2U) * 5.0f;
        appendProbeText(draw, x, y, label);
    }

    return draw;
}

} // namespace flux::features::aim
