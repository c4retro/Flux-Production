#pragma once
#include "Flux_DLL/src/features/aim/AimObservedBindings.h"
#include "Flux_DLL/src/features/aim/AimRuntimeAcquisition.h"
#include "Shared/Windows/Support.h"
#include "Shared/Types/Settings.h"
#include "src/game/WindowsGameContext.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

namespace flux::features::aim {

// First live aim-application checkpoint.
//
// Deliberately narrow:
// - private/offline exact-build use only;
// - temporary Aimkey is middle mouse while held;
// - Head only;
// - Phoenix + SAS exact model identities only;
// - production acquisition FOV is normalized to 1..10;
// - expensive target/model/bone acquisition runs on a dedicated worker, never
//   in the render/input callback;
// - no smoothing, autofire, triggerbot, recoil/spread changes, visibility
//   inference, target persistence or anti-cheat behavior.
class AimAssist {
public:
    explicit AimAssist(const std::filesystem::path& offsetPath) noexcept {
        try {
            std::string error;
            if (!flux::game::loadOffsets(offsetPath,profile_,error))
                return;
            if (!extractAimRuntimeOffsets(profile_,offsets_,error))
                return;
            if (!buildOwnerObservedAimBindings(profile_,bindings_,error))
                return;
            profileReady_=true;
        } catch (...) {
            profileReady_=false;
        }
    }

    ~AimAssist() {
        requested_.store(false,std::memory_order_release);
        worker_.request_stop();
    }

    void tick(bool focused,bool menuVisible,bool middleMouseHeld,
              int acquisitionFovDegrees,flux::win::Logger& log) noexcept {
        requestedFov_.store(
            flux::normalizeAimFov(acquisitionFovDegrees),
            std::memory_order_release);

        const bool active=focused&&!menuVisible&&middleMouseHeld;
        requested_.store(active,std::memory_order_release);
        if (!active || workerStartFailed_)
            return;

        if (!worker_.joinable()) {
            try {
                worker_=std::jthread(
                    [this,&log](std::stop_token stop) noexcept {
                        workerLoop(stop,log);
                    });
            } catch (...) {
                workerStartFailed_=true;
                requested_.store(false,std::memory_order_release);
                log.write("Aim FOV v2 disabled: cannot start background acquisition worker");
            }
        }
    }

private:
    void workerLoop(std::stop_token stop,flux::win::Logger& log) noexcept {
        using namespace std::chrono_literals;
        while (!stop.stop_requested()) {
            if (!requested_.load(std::memory_order_acquire)) {
                lastFailure_.clear();
                std::this_thread::sleep_for(10ms);
                continue;
            }

            if (!initialize(log)) {
                std::this_thread::sleep_for(100ms);
                continue;
            }

            const int fov=flux::normalizeAimFov(
                requestedFov_.load(std::memory_order_acquire));
            sampleAndApply(fov,log);
            // Heavy 64-slot/model/bone acquisition is deliberately bounded to
            // ~40 Hz maximum and never blocks Present/input.
            std::this_thread::sleep_for(25ms);
        }
    }

    void sampleAndApply(int acquisitionFovDegrees,flux::win::Logger& log) noexcept {
        try {
            flux::game::GameContext context{observedVersion_,memory_.get()};
            AimRuntimeFrame frame;
            std::string error;
            if (!acquireAimRuntimeFrame(
                    context,
                    profile_,
                    std::span<const RuntimeModelBinding>(
                        bindings_.data(),bindings_.size()),
                    frame,
                    error)) {
                noteFailure("acquire: "+error,log);
                return;
            }

            if (!requested_.load(std::memory_order_acquire))
                return;

            TargetSelection selected;
            const TargetSelectionPolicy policy{
                SemanticBone::Head,
                static_cast<float>(acquisitionFovDegrees),
                true,
                false // Visibility remains unknown in this checkpoint.
            };
            if (!selectFromAimRuntimeFrame(frame,policy,selected)) {
                noteFailure(
                    "no exact-model enemy head inside "+
                    std::to_string(acquisitionFovDegrees)+"-degree FOV",
                    log);
                return;
            }

            // A release that happened during acquisition must cancel the pending
            // write rather than applying one stale post-release snap.
            if (!requested_.load(std::memory_order_acquire))
                return;

            if (!writeAngles(selected.desired)) {
                noteFailure("view-angle write rejected by bounded writable-address checks",log);
                return;
            }

            lastFailure_.clear();
            if (!loggedFirstApplication_) {
                std::string model="unknown";
                for (std::size_t i=0;i<frame.targetCount;++i)
                    if (frame.targets[i].stableId==selected.stableId) {
                        model=frame.targets[i].modelName;
                        break;
                    }
                log.write(
                    "Aim FOV v2 active: background MMB Head aim; model="+model+
                    " source_index=7 FOV="+std::to_string(acquisitionFovDegrees));
                loggedFirstApplication_=true;
            }
        } catch (const std::exception& e) {
            noteFailure(std::string("runtime exception: ")+e.what(),log);
        } catch (...) {
            noteFailure("unknown runtime exception",log);
        }
    }

    bool initialize(flux::win::Logger& log) noexcept {
        if (initialized_)
            return permitted_;
        initialized_=true;

        if (!profileReady_) {
            log.write(
                "Aim FOV v2 disabled: exact owner-observed profile/bindings unavailable");
            return false;
        }

        try {
            const auto installed=flux::game::inspectInstalledGame(GetCurrentProcessId());
            std::string reason;
            if (flux::game::compareVersions(
                    profile_.expectedVersion,
                    installed.version,
                    reason)!=flux::game::Compatibility::Exact) {
                log.write("Aim FOV v2 disabled: generated profile mismatch: "+reason);
                return false;
            }

            const auto* client=installed.version.module("client.dll");
            if (!client ||
                !flux::game::userAddress(
                    client->base,
                    static_cast<std::size_t>(client->imageSize)) ||
                offsets_.viewAngles>=client->imageSize ||
                sizeof(std::array<float,3>)>
                    client->imageSize-offsets_.viewAngles) {
                log.write(
                    "Aim FOV v2 disabled: client.dll/view-angle bounds unavailable");
                return false;
            }

            memory_=std::make_unique<flux::game::WindowsReadOnlyMemory>(
                GetCurrentProcessId());
            observedVersion_=installed.version;
            clientBase_=client->base;
            clientSize_=client->imageSize;
            permitted_=true;
            log.write(
                "Aim FOV v2 ready: exact build/model gate passed; "
                "background acquisition worker active, FOV normalized to 1..10");
            return true;
        } catch (const std::exception& e) {
            log.write(
                std::string("Aim FOV v2 disabled: initialization failed: ")+e.what());
        } catch (...) {
            log.write("Aim FOV v2 disabled: initialization failed");
        }
        return false;
    }

    static bool writableAddress(std::uint64_t address,std::size_t size) noexcept {
        if (!flux::game::userAddress(address,size))
            return false;
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(
                reinterpret_cast<const void*>(address),
                &region,
                sizeof(region)))
            return false;
        if (region.State!=MEM_COMMIT ||
            (region.Protect&(PAGE_GUARD|PAGE_NOACCESS)))
            return false;
        const DWORD protection=region.Protect&0xff;
        if (protection!=PAGE_READWRITE &&
            protection!=PAGE_WRITECOPY &&
            protection!=PAGE_EXECUTE_READWRITE &&
            protection!=PAGE_EXECUTE_WRITECOPY)
            return false;
        const auto begin=reinterpret_cast<std::uint64_t>(region.BaseAddress);
        std::uint64_t end=0;
        return flux::game::checkedAdd(begin,region.RegionSize,end) &&
            address>=begin && address<=end && size<=end-address;
    }

    bool writeAngles(Angles desired) noexcept {
        if (!permitted_ || !memory_ || !desired.finite() ||
            desired.pitch<-89.0f || desired.pitch>89.0f)
            return false;

        std::uint64_t address=0;
        if (!flux::game::checkedAdd(clientBase_,offsets_.viewAngles,address) ||
            address<clientBase_ ||
            address-clientBase_>clientSize_-sizeof(std::array<float,3>) ||
            !writableAddress(address,sizeof(std::array<float,3>)))
            return false;

        std::array<float,3> current{};
        if (!memory_->read(
                address,
                std::as_writable_bytes(std::span(current))) ||
            !std::all_of(
                current.begin(),current.end(),
                [](float value){return std::isfinite(value);}))
            return false;

        std::array<float,3> next{
            desired.pitch,
            normalizeYaw(desired.yaw),
            current[2]
        };
        if (!std::all_of(
                next.begin(),next.end(),
                [](float value){return std::isfinite(value);}))
            return false;

        __try {
            std::memcpy(
                reinterpret_cast<void*>(address),
                next.data(),
                sizeof(next));
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        return true;
    }

    void noteFailure(std::string failure,flux::win::Logger& log) noexcept {
        if (failure==lastFailure_)
            return;
        lastFailure_=std::move(failure);
        if (diagnosticsLogged_<16) {
            log.write("Aim FOV v2 waiting: "+lastFailure_);
            ++diagnosticsLogged_;
        }
    }

    flux::game::OffsetProfile profile_;
    AimRuntimeOffsets offsets_{};
    std::array<RuntimeModelBinding,2> bindings_{};
    flux::game::GameVersion observedVersion_;
    std::unique_ptr<flux::game::WindowsReadOnlyMemory> memory_;
    std::uint64_t clientBase_=0;
    std::uint64_t clientSize_=0;
    std::atomic<bool> requested_{false};
    std::atomic<int> requestedFov_{5};
    std::jthread worker_;
    bool workerStartFailed_=false;
    bool profileReady_=false;
    bool initialized_=false;
    bool permitted_=false;
    bool loggedFirstApplication_=false;
    unsigned diagnosticsLogged_=0;
    std::string lastFailure_;
};

} // namespace flux::features::aim
