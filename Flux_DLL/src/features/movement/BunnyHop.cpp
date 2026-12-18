#include "BunnyHop.h"
#include "src/game/EntityProjection.h"
#include "src/game/GameContext.h"
#include "src/game/Offsets.h"
#include <array>
#include <chrono>
#include <thread>
#include <span>
#include <windows.h>

namespace flux {
namespace {
// FL_ONGROUND is a semantic flag bit, not a build-specific memory offset.
constexpr std::uint32_t kOnGroundMask = 1U;

template<class T> bool readAt(const game::WindowsReadOnlyMemory& mem,
                               std::uint64_t base, std::uint64_t delta, T& result) noexcept {
    std::uint64_t address = 0;
    return game::checkedAdd(base, delta, address) &&
        game::userAddress(address, sizeof(result)) &&
        mem.read(address, std::as_writable_bytes(std::span(&result, 1)));
}
bool validPtr(const game::WindowsReadOnlyMemory& mem, std::uint64_t ptr) noexcept {
    return game::userAddress(ptr, 8) && mem.readable(ptr, 8);
}
} // namespace

BunnyHop::BunnyHop(const std::filesystem::path& offsetPath) noexcept {
    try {
        game::OffsetProfile profile;
        std::string error;
        if (!game::loadOffsets(offsetPath, profile, error)) return;
        expectedVersion_ = profile.expectedVersion;
        auto get=[&](const char* name, game::OffsetKind kind)->std::uint64_t {
            for (const auto& offset : profile.offsets)
                if (offset.name==name && offset.kind==kind && offset.value) return *offset.value;
            return 0;
        };
        const auto module=game::OffsetKind::ModuleRva;
        const auto field=game::OffsetKind::FieldOffset;
        o_.localPawn=get("dwLocalPlayerPawn",module);
        o_.localController=get("dwLocalPlayerController",module);
        o_.entityList=get("dwEntityList",module);
        o_.pawnHandle=get("CCSPlayerController.m_hPlayerPawn",field);
        o_.health=get("C_BaseEntity.m_iHealth",field);
        o_.lifeState=get("C_BaseEntity.m_lifeState",field);
        o_.flags=get("C_BaseEntity.m_fFlags",field);
        profileReady_=o_.localPawn&&o_.localController&&o_.entityList&&o_.pawnHandle&&
                      o_.health&&o_.lifeState&&o_.flags;
    } catch (...) {
        profileReady_=false;
    }
}

BunnyHop::~BunnyHop() {
    wantSample_.store(false);
    sampler_.request_stop();
}

void BunnyHop::initialize(win::Logger& log) noexcept {
    if (checked_) return;
    checked_ = true;
    try {
        if (!profileReady_) {
            log.write("Bunny Hop disabled: generated offsets profile is missing required definitions");
            return;
        }
        const auto installed = game::inspectInstalledGame(GetCurrentProcessId());
        const auto* client = installed.version.module("client.dll");
        const auto* engine = installed.version.module("engine2.dll");
        std::string compatibilityReason;
        if (!client || !engine ||
            game::compareVersions(expectedVersion_, installed.version, compatibilityReason) != game::Compatibility::Exact ||
            !game::userAddress(client->base, static_cast<std::size_t>(client->imageSize))) {
            log.write("Bunny Hop disabled: generated profile does not match installed CS2: " + compatibilityReason);
            return;
        }
        memory_ = std::make_unique<game::WindowsReadOnlyMemory>(GetCurrentProcessId());
        moduleBase_ = client->base;
        permitted_ = true;
        log.write("Experimental Bunny Hop: hold Space; scan-code release/press on landing, no mouse-wheel bind or game-memory writes");
    } catch (const std::exception& e) {
        log.write(std::string("Bunny Hop disabled: fingerprint/read initialization failed: ") + e.what());
    } catch (...) {
        log.write("Bunny Hop disabled: initialization failed");
    }
}

bool BunnyHop::readGrounded(std::uint64_t& pawn, bool& grounded,
                                      const char*& failure) noexcept {
    pawn = 0;
    grounded = false;
    failure = "";
    if (!permitted_ || !memory_) { failure = "generated profile/build not approved"; return false; }
    const auto& mem = *memory_;
    std::uint64_t controller = 0, list = 0;
    if (!readAt(mem, moduleBase_, o_.localPawn, pawn) || !validPtr(mem, pawn)) {
        failure = "direct local pawn unavailable"; return false;
    }
    if (!readAt(mem, moduleBase_, o_.localController, controller) || !validPtr(mem, controller)) {
        failure = "local controller unavailable"; return false;
    }
    if (!readAt(mem, moduleBase_, o_.entityList, list) || !validPtr(mem, list)) {
        failure = "entity list unavailable"; return false;
    }
    std::uint32_t handle = 0;
    if (!readAt(mem, controller, o_.pawnHandle, handle)) {
        failure = "pawn handle unreadable"; return false;
    }
    const auto index = game::research::handleToIndex(handle);
    if (!game::research::validHandleIndex(index)) {
        failure = "pawn handle invalid"; return false;
    }
    std::uint64_t chunk = 0, indexedPawn = 0;
    if (!readAt(mem, list, game::research::chunkPointerOffset(index), chunk) || !validPtr(mem, chunk)) {
        failure = "entity chunk unavailable"; return false;
    }
    if (!readAt(mem, chunk, game::research::probeEntryPointerOffset(index), indexedPawn)) {
        failure = "indexed pawn unreadable"; return false;
    }
    if (indexedPawn != pawn) {
        failure = "indexed pawn != direct pawn"; return false;
    }
    std::int32_t hp = 0;
    std::uint8_t lifeState = 255;
    std::uint32_t flags = 0;
    if (!readAt(mem, pawn, o_.health, hp) || hp <= 0 || hp > 100 ||
        !readAt(mem, pawn, o_.lifeState, lifeState) || lifeState != 0) {
        failure = "player dead or transitioning"; return false;
    }
    if (!readAt(mem, pawn, o_.flags, flags)) {
        failure = "movement flags unreadable"; return false;
    }
    grounded = (flags & kOnGroundMask) != 0;
    return true;
}

void BunnyHop::sampleLoop(std::stop_token stop, win::Logger& log) noexcept {
    // Hash game modules once off the render thread; read ground state only on
    // the worker. The presentation callback consumes bounded cached samples.
    initialize(log);
    while (!stop.stop_requested()) {
        if (wantSample_.load() && permitted_.load()) {
            GroundSample next;
            const char* failure="";
            next.valid=readGrounded(next.pawn,next.grounded,failure);
            next.failure=next.valid?"":failure;
            next.whenMs=GetTickCount64();
            try {
                std::lock_guard lock(groundMutex_);
                latestGround_=std::move(next);
            } catch (...) {
                // Allocation failure cannot escape this worker.
            }
        }
        // Bounded 20ms cadence avoids continuously polling process memory.
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
}

void BunnyHop::tick(bool enabled, bool focused, bool menuVisible,
                            bool spaceHeld, std::uint64_t nowMs, win::Logger& log) noexcept {
    // Warm the ground sampler once the feature is enabled, even before the
    // physical Space press. Module hashing must not stall the first jump.
    if (enabled && focused && !menuVisible && !sampler_.joinable()) {
        try { sampler_=std::jthread([this,&log](std::stop_token stop){sampleLoop(stop,log);}); }
        catch (...) {log.write("Bunny Hop disabled: cannot start ground sampler");return;}
    }
    if (!enabled || !focused || menuVisible || !spaceHeld) {
        wantSample_.store(false);
        decision_.reset();
        awaitingHop_ = false;
        consecutiveMisses_ = 0;
        suspendedUntilSpaceRelease_ = false;
        return;
    }
    // A few delayed/missed observations must not permanently disable a feature
    // that previously worked. Pause until a fresh physical Space press instead.
    if (suspendedUntilSpaceRelease_) return;
    wantSample_.store(true);
    GroundSample ground;
    {
        std::lock_guard lock(groundMutex_);
        ground=latestGround_;
    }
    const std::uint64_t pawn=ground.pawn;
    const bool grounded=ground.grounded;
    const bool fresh=ground.whenMs&&nowMs>=ground.whenMs&&nowMs-ground.whenMs<=120U;
    const bool valid=ground.valid&&fresh&&permitted_.load();
    const char* failure=fresh?ground.failure:"ground sample pending/stale";
    if (!valid) {
        if (lastFailure_ != failure && diagnosticsLogged_ < 16) {
            log.write(std::string("Bunny Hop waiting: ") + failure);
            ++diagnosticsLogged_;
        }
        lastFailure_ = failure;
        awaitingHop_ = false;
    } else lastFailure_.clear();

    // Observe the game after an attempted input, rather than assuming that
    // SendInput success means CS2 honored its keyboard events.
    if (awaitingHop_ && valid && pendingPawn_ == pawn) {
        if (!grounded) {
            awaitingHop_ = false;
            consecutiveMisses_ = 0;
            ++successfulHops_;
            if (successfulHops_ <= 3 || successfulHops_ % 25U == 0U)
                log.write("Bunny Hop: airborne after Space pulse (observation #" +
                          std::to_string(successfulHops_) + ")");
        } else if (nowMs >= pendingSinceMs_ && nowMs - pendingSinceMs_ > 650U) {
            awaitingHop_ = false;
            ++consecutiveMisses_;
            log.write("Bunny Hop: no observed jump after Space pulse (" +
                      std::to_string(consecutiveMisses_) + " misses; check frame timing)");
            if (consecutiveMisses_ >= 3) {
                suspendedUntilSpaceRelease_ = true;
                decision_.reset();
                log.write("Bunny Hop paused after three unobserved responses; release and hold Space to retry");
                return;
            }
            // One laggy/missed observation must not strand the user holding
            // Space on the ground forever. Up to two bounded retries are safe;
            // after a third miss we require a fresh physical Space press.
            decision_.rearmAfterUnobservedHop(pawn);
        }
    } else if (awaitingHop_ && (!valid || pendingPawn_ != pawn)) {
        awaitingHop_ = false;
        consecutiveMisses_ = 0; // A pawn transition is not a failed jump.
    }
    if (!permitted_ || awaitingHop_) {
        if (!valid) decision_.reset();
        else decision_.step({enabled, focused, menuVisible, spaceHeld, valid,
                             grounded, pawn, nowMs});
        return;
    }

    if (!decision_.step({enabled, focused, menuVisible, spaceHeld,
                         valid, grounded, pawn, nowMs})) return;

    // Space is the user's jump key. Give CS2 a discrete release/press edge
    // rather than sending an unrelated mouse-wheel event. This is still
    // synthetic OS input, not a native CS2 user-command. CS2 may ignore it.
    const auto scan = static_cast<WORD>(MapVirtualKeyW(VK_SPACE, MAPVK_VK_TO_VSC));
    if (!scan) {
        permitted_ = false;
        log.write("Bunny Hop disabled: Windows cannot map VK_SPACE to a scan code");
        return;
    }
    std::array<INPUT, 2> events{};
    for (auto& event : events) {
        event.type = INPUT_KEYBOARD;
        event.ki.wVk = 0;
        event.ki.wScan = scan;
        event.ki.dwFlags = KEYEVENTF_SCANCODE;
    }
    events[0].ki.dwFlags |= KEYEVENTF_KEYUP;
    const UINT sent = SendInput(static_cast<UINT>(events.size()), events.data(), sizeof(INPUT));
    if (sent == events.size()) {
        ++pulses_;
        pendingPawn_ = pawn;
        pendingSinceMs_ = nowMs;
        awaitingHop_ = true;
        if (!loggedFirstPulse_ || pulses_ % 100U == 0U) {
            log.write("Bunny Hop: Space release/press sent (#" + std::to_string(pulses_) +
                      "); awaiting in-game jump observation");
            loggedFirstPulse_ = true;
        }
    } else {
        // No blind retry: a partially delivered keyboard pair must fail closed.
        permitted_ = false;
        log.write("Bunny Hop disabled: Windows rejected the Space input sequence");
    }
}
}
