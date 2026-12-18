#include "Flux_DLL/src/features/aiming/Aimbot.h"
#include "Flux_DLL/src/features/aiming/AimObservedBindings.h"
#include "Flux_DLL/src/features/aiming/AimRecoil.h"
#include "Flux_DLL/src/features/aiming/AimRuntimeAcquisition.h"
#include "Flux_DLL/src/features/aiming/diagnostics/AimShotTimeline.h"
#include "Shared/Windows/Support.h"
#include "Shared/Types/Settings.h"
#include "src/game/WindowsGameContext.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <limits>
#include <string>
#include <thread>

namespace flux::features::aim {

// First live aim-application checkpoint.
//
// Deliberately narrow:
// - private/offline exact-build use only;
// - production Aim Key is selected by settings (LMB/MMB/CTRL);
// - Head only;
// - Phoenix + SAS exact model identities only;
// - production acquisition FOV is normalized to 1..25;
// - expensive target/model/bone acquisition runs on a dedicated worker, never
//   in the render/input callback;
// - while the key is UP, a read-only warm target is kept inside the current
//   acquisition FOV and periodically refreshed; no view-angle write occurs;
// - once the Aim Key is held, FOV becomes acquisition-only and the selected
//   target persists until release or target/local state becomes invalid;
// - full 64-slot selection runs only for acquisition/reacquisition;
// - acquisition uses guarded in-process reads instead of cross-process
//   VirtualQueryEx/ReadProcessMemory calls against our own process;
// - locked tracking uses a minimal in-process validated read path;
// - owner-validated spotted-mask visibility is required for acquisition and
//   retained lock; local-controller bit uses the observed (slot - 1) mapping;
// - optional No Recoil compensates validated AimPunch in the final Head angle;
// - no smoothing, autofire, triggerbot, spread prediction or anti-cheat behavior.
class Aimbot::Impl {
public:
    explicit Impl(const std::filesystem::path& offsetPath) noexcept {
        try {
            std::string error;
            if (!flux::game::loadOffsets(offsetPath,profile_,error))
                return;
            if (!extractAimRuntimeOffsets(profile_,offsets_,error))
                return;
            if (!extractAimVisibilityOffsets(profile_,visibility_,error))
                return;
            // Recoil is additive. Missing recoil fields must not disable the
            // already-proven base aim path; No Recoil simply fails closed.
            std::string recoilError;
            recoilReady_=extractAimRecoilOffsets(
                profile_,recoilOffsets_,recoilError);
            std::string timelineError;
            timelineProfileReady_=extractAimShotTimelineOffsets(
                profile_,timelineOffsets_,timelineError);
            std::array<RuntimeModelBinding,2> observed{};
            if (!buildOwnerObservedAimBindings(profile_,observed,error))
                return;
            // The live aim path only consumes Head. Keep Neck/Pelvis owner
            // observations in the source evidence, but do not read unused bones
            // every worker sample.
            for (std::size_t i=0;i<observed.size();++i) {
                bindings_[i].modelName=observed[i].modelName;
                if (!bindings_[i].binding.bind(
                        SemanticBone::Head,
                        observed[i].binding.sourceIndex(SemanticBone::Head)))
                    return;
            }
            profileReady_=true;
        } catch (...) {
            profileReady_=false;
        }
    }

    ~Impl() {
        warmRequested_.store(false,std::memory_order_release);
        requested_.store(false,std::memory_order_release);
        worker_.request_stop();
        wake_.notify_all();
    }

    void setShotTimelineEnabled(bool enabled) noexcept {
        const bool previous=shotTimelineEnabled_.exchange(
            enabled,std::memory_order_acq_rel);
        if (previous!=enabled) {
            shotTimelineGeneration_.fetch_add(1,std::memory_order_acq_rel);
            wake_.notify_one();
        }
    }

    bool shotTimelineEnabled() const noexcept {
        return shotTimelineEnabled_.load(std::memory_order_acquire);
    }

    void tick(bool enabled,bool focused,bool menuVisible,bool activationHeld,
              bool noRecoil,int acquisitionFovDegrees,int aimPlayersMode,
              flux::win::Logger& log) noexcept {
        requestedFov_.store(
            flux::normalizeAimFov(acquisitionFovDegrees),
            std::memory_order_release);
        requestedAimPlayers_.store(
            flux::normalizeAimPlayers(aimPlayersMode),
            std::memory_order_release);
        requestedNoRecoil_.store(noRecoil,std::memory_order_release);

        const bool warm=enabled&&focused&&!menuVisible;
        const bool active=warm&&activationHeld;
        const bool wasActive=requested_.exchange(active,std::memory_order_acq_rel);
        warmRequested_.store(warm,std::memory_order_release);

        if (active && !wasActive &&
            shotTimelineEnabled_.load(std::memory_order_acquire)) {
            const auto edgeUs=timelineNowUs();
            shotTimelineEdgeUs_.store(edgeUs,std::memory_order_release);
            const auto headUs=lastHeadSampleUs_.load(std::memory_order_acquire);
            shotTimelineWarmHeadAgeUs_.store(
                headUs && edgeUs>=headUs ? edgeUs-headUs : 0,
                std::memory_order_release);
            shotTimelineEdgeSequence_.fetch_add(1,std::memory_order_acq_rel);
        }

        if (!warm || workerStartFailed_) {
            if (!warm)
                wake_.notify_one();
            return;
        }

        if (!worker_.joinable()) {
            try {
                worker_=std::jthread(
                    [this,&log](std::stop_token stop) noexcept {
                        workerLoop(stop,log);
                    });
            } catch (...) {
                workerStartFailed_=true;
                warmRequested_.store(false,std::memory_order_release);
                requested_.store(false,std::memory_order_release);
                log.write("Aim Lock v12 disabled: cannot start background acquisition worker");
                return;
            }
        }

        // Wake the warm worker immediately on a key edge. With a valid warm
        // lock this skips the expensive 64-slot scan and goes straight to the
        // validated fast-track reads + view-angle application.
        if (active!=wasActive)
            wake_.notify_one();
    }

private:
    static std::uint64_t timelineNowUs() noexcept {
        return static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
    }

    static constexpr std::uint64_t kActiveVisibilityWriteGraceMs=120;
    static constexpr std::uint64_t kActiveVisibilityRetainMs=400;

    struct LockedTarget {
        std::uint64_t stableId=0;
        std::uint64_t localPawn=0;
        std::uint64_t localScene=0;
        std::uint64_t targetPawn=0;
        std::uint64_t targetScene=0;
        std::uint64_t headAddress=0;
        std::uint32_t localControllerSlot=0;
        std::uint8_t localTeam=0;
        std::uint8_t targetTeam=0;

        explicit operator bool() const noexcept {
            return stableId!=0 && localPawn!=0 && localScene!=0 &&
                targetPawn!=0 && targetScene!=0 && headAddress!=0 &&
                localControllerSlot>0 && localControllerSlot<=kAimRuntimePlayerCap;
        }
    };

    template<class T>
    static bool fastRead(std::uint64_t address,T& output) noexcept {
        if(!flux::game::userAddress(address,sizeof(T)))
            return false;
        __try {
            std::memcpy(&output,reinterpret_cast<const void*>(address),sizeof(T));
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        return true;
    }

    static bool fieldAddress(
        std::uint64_t base,std::uint64_t offset,
        std::size_t size,std::uint64_t& output) noexcept {
        return flux::game::checkedAdd(base,offset,output) &&
            flux::game::userAddress(output,size);
    }

    // Aimbot runs inside cs2.exe. The generic WindowsReadOnlyMemory backend is
    // deliberately conservative and uses VirtualQueryEx + ReadProcessMemory,
    // which is appropriate for external diagnostics but unnecessarily expensive
    // for the acquisition hot path here. Preserve the same bounded/readability
    // checks while using guarded in-process memcpy for actual reads.
    class GuardedInProcessMemory final : public flux::game::ReadOnlyMemory {
    public:
        bool readable(std::uint64_t address,std::size_t size) const noexcept override {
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
            if (protection!=PAGE_READONLY &&
                protection!=PAGE_READWRITE &&
                protection!=PAGE_WRITECOPY &&
                protection!=PAGE_EXECUTE_READ &&
                protection!=PAGE_EXECUTE_READWRITE &&
                protection!=PAGE_EXECUTE_WRITECOPY)
                return false;
            const auto begin=reinterpret_cast<std::uint64_t>(region.BaseAddress);
            std::uint64_t end=0;
            return flux::game::checkedAdd(begin,region.RegionSize,end) &&
                address>=begin && address<=end && size<=end-address;
        }

        bool read(std::uint64_t address,std::span<std::byte> bytes) const noexcept override {
            if (bytes.size()>128U*1024U*1024U ||
                !flux::game::userAddress(address,bytes.size()))
                return false;
            __try {
                std::memcpy(
                    bytes.data(),
                    reinterpret_cast<const void*>(address),
                    bytes.size());
            } __except(EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
            return true;
        }
    };

    void resetShotTimelineWorkerState() noexcept {
        timelinePreviousState_={};
        timelinePreviousValid_=false;
        timelineSeenEdgeSequence_=shotTimelineEdgeSequence_.load(std::memory_order_acquire);
        timelineFirstWriteSequence_=0;
        timelineLastTarget_=0;
        timelineEventsLogged_=0;
    }

    void shotTimelineLog(
        flux::win::Logger& log,
        const std::string& message) noexcept {
        if (timelineEventsLogged_>=256)
            return;
        log.write("AIMTL "+message);
        ++timelineEventsLogged_;
    }

    bool shotTimelineReady(flux::win::Logger& log) noexcept {
        if (!shotTimelineEnabled_.load(std::memory_order_acquire))
            return false;
        const auto generation=
            shotTimelineGeneration_.load(std::memory_order_acquire);
        if (generation!=timelineSeenGeneration_) {
            timelineSeenGeneration_=generation;
            resetShotTimelineWorkerState();
            shotTimelineLog(
                log,
                timelineProfileReady_
                    ? "READY profile=89 read_only=1"
                    : "UNAVAILABLE profile_missing_shot_diagnostics=1");
        }
        return timelineProfileReady_;
    }

    static std::string timelineAngles(Angles value) {
        return std::to_string(value.pitch)+","+std::to_string(value.yaw);
    }

    static std::string timelineShotState(const AimShotState& state) {
        if (!state.plausible())
            return "state=INVALID";
        return "shots="+std::to_string(state.shotsFired)+
            " clip="+std::to_string(state.clip)+
            " recoil_index="+std::to_string(state.recoilIndex)+
            " inaccuracy="+std::to_string(state.interpolatedInaccuracy)+
            " accuracy_penalty="+std::to_string(state.accuracyPenalty)+
            " camera_punch="+std::to_string(state.cameraPunchPitch)+","+
                std::to_string(state.cameraPunchYaw)+
            " predictable_punch="+std::to_string(state.predictablePunchPitch)+","+
                std::to_string(state.predictablePunchYaw)+
            " unpredictable_punch="+std::to_string(state.unpredictablePunchPitch)+","+
                std::to_string(state.unpredictablePunchYaw)+
            " punch_tick="+std::to_string(state.predictableBaseTick)+
            " punch_interp="+std::to_string(state.predictableBaseTickInterpAmount);
    }

    bool sampleAimShotState(AimShotState& output) noexcept {
        if (!timelineProfileReady_ || !locked_ || !memory_ ||
            !clientBase_)
            return false;

        const auto& memory=*memory_;
        std::uint64_t cameraServices=0;
        std::uint64_t weaponServices=0;
        std::uint32_t weaponHandle=0;
        std::uint64_t entityList=0;
        std::uint64_t chunk=0;
        std::uint64_t weapon=0;
        std::uint64_t aimPunchServices=0;
        SemanticVec3 cameraPunch{};
        SemanticVec3 predictablePunch{};
        SemanticVec3 unpredictablePunch{};

        if (!aimRead(
                memory,locked_.localPawn,
                timelineOffsets_.cameraServices,cameraServices) ||
            !aimPointerOkay(memory,cameraServices) ||
            !aimRead(
                memory,cameraServices,
                timelineOffsets_.cameraViewPunch,cameraPunch) ||
            !cameraPunch.finite() ||
            !aimRead(
                memory,locked_.localPawn,
                timelineOffsets_.weaponServices,weaponServices) ||
            !aimPointerOkay(memory,weaponServices) ||
            !aimRead(
                memory,weaponServices,
                timelineOffsets_.activeWeapon,weaponHandle))
            return false;

        const auto weaponIndex=
            flux::game::research::handleToIndex(weaponHandle);
        if (!flux::game::research::validHandleIndex(weaponIndex) ||
            !aimRead(memory,clientBase_,offsets_.entityList,entityList) ||
            !aimPointerOkay(memory,entityList) ||
            !aimRead(
                memory,entityList,
                flux::game::research::chunkPointerOffset(weaponIndex),
                chunk) ||
            !aimPointerOkay(memory,chunk) ||
            !aimRead(
                memory,chunk,
                flux::game::research::espEntryPointerOffset(weaponIndex),
                weapon) ||
            !aimPointerOkay(memory,weapon))
            return false;

        AimShotState next;
        next.weapon=weapon;
        if (!aimRead(
                memory,locked_.localPawn,
                timelineOffsets_.shotsFired,next.shotsFired) ||
            !aimRead(
                memory,locked_.localPawn,
                timelineOffsets_.interpolatedInaccuracy,
                next.interpolatedInaccuracy) ||
            !aimRead(memory,weapon,timelineOffsets_.clip1,next.clip) ||
            !aimRead(
                memory,weapon,timelineOffsets_.recoilIndex,
                next.recoilIndex) ||
            !aimRead(
                memory,weapon,timelineOffsets_.accuracyPenalty,
                next.accuracyPenalty) ||
            !aimRead(
                memory,locked_.localPawn,
                timelineOffsets_.aimPunchServices,
                aimPunchServices) ||
            !aimPointerOkay(memory,aimPunchServices) ||
            !aimRead(
                memory,aimPunchServices,
                timelineOffsets_.predictableBaseAngle,
                predictablePunch) ||
            !predictablePunch.finite() ||
            !aimRead(
                memory,aimPunchServices,
                timelineOffsets_.unpredictableBaseAngle,
                unpredictablePunch) ||
            !unpredictablePunch.finite() ||
            !aimRead(
                memory,aimPunchServices,
                timelineOffsets_.predictableBaseTick,
                next.predictableBaseTick) ||
            !aimRead(
                memory,aimPunchServices,
                timelineOffsets_.predictableBaseTickInterpAmount,
                next.predictableBaseTickInterpAmount))
            return false;

        next.cameraPunchPitch=cameraPunch.x;
        next.cameraPunchYaw=cameraPunch.y;
        next.predictablePunchPitch=predictablePunch.x;
        next.predictablePunchYaw=predictablePunch.y;
        next.unpredictablePunchPitch=unpredictablePunch.x;
        next.unpredictablePunchYaw=unpredictablePunch.y;
        next.valid=true;
        if (!next.plausible())
            return false;
        output=next;
        return true;
    }

    void observeShotTimeline(
        bool active,
        Angles current,
        Angles desired,
        Angles applied,
        bool hasApplied,
        bool visibilityConfirmed,
        bool visibilityWriteAllowed,
        bool writeNeeded,
        flux::win::Logger& log) noexcept {

        if (!shotTimelineReady(log) || !locked_)
            return;

        AimShotState state;
        const bool stateValid=sampleAimShotState(state);
        const auto nowUs=timelineNowUs();
        const auto edgeSequence=
            shotTimelineEdgeSequence_.load(std::memory_order_acquire);
        const auto edgeUs=
            shotTimelineEdgeUs_.load(std::memory_order_acquire);
        const auto warmHeadAgeUs=
            shotTimelineWarmHeadAgeUs_.load(std::memory_order_acquire);

        AimShotDelta delta;
        if (timelinePreviousValid_ && stateValid)
            delta=compareAimShotState(timelinePreviousState_,state);

        if (locked_.stableId!=timelineLastTarget_) {
            shotTimelineLog(
                log,
                "LOCK target="+std::to_string(locked_.stableId)+
                " active="+std::to_string(active?1:0)+
                " lock_age_us="+
                std::to_string(
                    lockAcquiredUs_ && nowUs>=lockAcquiredUs_
                        ? nowUs-lockAcquiredUs_ : 0));
            timelineLastTarget_=locked_.stableId;
        }

        if (active && edgeSequence!=0 &&
            edgeSequence!=timelineSeenEdgeSequence_) {
            timelineSeenEdgeSequence_=edgeSequence;
            timelineFirstWriteSequence_=0;
            const auto workerDelay=
                edgeUs && nowUs>=edgeUs ? nowUs-edgeUs : 0;
            shotTimelineLog(
                log,
                "EDGE seq="+std::to_string(edgeSequence)+
                " worker_delay_us="+std::to_string(workerDelay)+
                " warm_head_age_us="+std::to_string(warmHeadAgeUs)+
                " target="+std::to_string(locked_.stableId)+
                " current="+timelineAngles(current)+
                " desired="+timelineAngles(desired)+
                " visible="+std::to_string(visibilityConfirmed?1:0)+
                " write_allowed="+std::to_string(visibilityWriteAllowed?1:0)+
                " write_needed="+std::to_string(writeNeeded?1:0)+
                " prewrite_shot_evidence="+
                std::to_string(delta.shotEvidence()?1:0)+
                " "+(stateValid?timelineShotState(state):"state=INVALID"));
        }

        if (active && timelinePreviousValid_ && stateValid &&
            (delta.shotEvidence() ||
             delta.inaccuracyChanged ||
             delta.accuracyPenaltyChanged)) {
            const auto fromEdge=
                edgeUs && nowUs>=edgeUs ? nowUs-edgeUs : 0;
            shotTimelineLog(
                log,
                "STATE seq="+std::to_string(edgeSequence)+
                " dt_us="+std::to_string(fromEdge)+
                " shot="+std::to_string(delta.shotEvidence()?1:0)+
                " shots_changed="+
                std::to_string(delta.shotCounterChanged?1:0)+
                " clip_changed="+std::to_string(delta.clipChanged?1:0)+
                " recoil_changed="+
                std::to_string(delta.recoilIndexChanged?1:0)+
                " inaccuracy_changed="+
                std::to_string(delta.inaccuracyChanged?1:0)+
                " penalty_changed="+
                std::to_string(delta.accuracyPenaltyChanged?1:0)+
                " current="+timelineAngles(current)+
                " desired="+timelineAngles(desired)+
                (hasApplied
                    ? " applied="+timelineAngles(applied)
                    : std::string{})+
                " "+timelineShotState(state));
        }

        if (stateValid) {
            timelinePreviousState_=state;
            timelinePreviousValid_=true;
        }
    }

    void logShotTimelineWrite(
        Angles current,
        Angles desired,
        Angles applied,
        flux::win::Logger& log) noexcept {
        if (!shotTimelineEnabled_.load(std::memory_order_acquire) ||
            !timelineProfileReady_)
            return;
        const auto sequence=
            shotTimelineEdgeSequence_.load(std::memory_order_acquire);
        if (!sequence || timelineFirstWriteSequence_==sequence)
            return;
        const auto nowUs=timelineNowUs();
        const auto edgeUs=
            shotTimelineEdgeUs_.load(std::memory_order_acquire);
        timelineFirstWriteSequence_=sequence;
        shotTimelineLog(
            log,
            "FIRST_WRITE seq="+std::to_string(sequence)+
            " dt_us="+
            std::to_string(edgeUs && nowUs>=edgeUs ? nowUs-edgeUs : 0)+
            " target="+std::to_string(locked_.stableId)+
            " current="+timelineAngles(current)+
            " desired="+timelineAngles(desired)+
            " applied="+timelineAngles(applied));
    }

    void logShotTimelineDrop(
        const std::string& reason,
        flux::win::Logger& log) noexcept {
        if (!shotTimelineEnabled_.load(std::memory_order_acquire))
            return;
        shotTimelineLog(
            log,
            "DROP target="+std::to_string(locked_.stableId)+
            " reason="+reason);
    }

    void workerLoop(std::stop_token stop,flux::win::Logger& log) noexcept {
        using namespace std::chrono_literals;
        while (!stop.stop_requested()) {
            if (!warmRequested_.load(std::memory_order_acquire)) {
                locked_={};
                lastLockVisibleMs_=0;
                lastFailure_.clear();
                lastWarmRefreshMs_=0;
                timelinePreviousValid_=false;
                timelineLastTarget_=0;
                std::unique_lock lock(wakeMutex_);
                wake_.wait_for(lock,10ms);
                continue;
            }

            if (!initialize(log)) {
                std::unique_lock lock(wakeMutex_);
                wake_.wait_for(lock,100ms);
                continue;
            }

            const int fov=flux::normalizeAimFov(
                requestedFov_.load(std::memory_order_acquire));
            const int aimPlayers=flux::normalizeAimPlayers(
                requestedAimPlayers_.load(std::memory_order_acquire));
            sampleAndApply(fov,aimPlayers,log);

            const bool active=requested_.load(std::memory_order_acquire);
            const auto delay=
                active ? (locked_ ? 1ms : 4ms)
                       : (locked_ ? 3ms : 8ms);
            std::unique_lock lock(wakeMutex_);
            wake_.wait_for(lock,delay);
        }
    }

    bool buildLock(
        const AimRuntimeFrame& frame,
        const TargetSelection& selected) noexcept {

        for (std::size_t i=0;i<frame.targetCount;++i) {
            const auto& target=frame.targets[i];
            if (target.stableId!=selected.stableId)
                continue;
            if (!frame.localPawn || !frame.localScene ||
                frame.localControllerSlot==0 ||
                frame.localControllerSlot>kAimRuntimePlayerCap ||
                !target.pawn || !target.scene || !target.headAddress)
                return false;

            locked_={
                target.stableId,
                frame.localPawn,
                frame.localScene,
                target.pawn,
                target.scene,
                target.headAddress,
                frame.localControllerSlot,
                frame.localTeam,
                target.team
            };
            if (locked_) {
                lastLockVisibleMs_=GetTickCount64();
                lockAcquiredUs_=timelineNowUs();
            }
            return static_cast<bool>(locked_);
        }
        return false;
    }

    bool acquireLock(
        int acquisitionFovDegrees,
        int aimPlayersMode,
        Angles& desired,
        Angles& current,
        std::string& model,
        std::string& error) noexcept {

        flux::game::GameContext context{observedVersion_,memory_.get()};
        AimRuntimeFrame frame;
        const AimRuntimePrefilter prefilter{
            aimPlayersMode,
            kAimMaxAcquisitionDistance,
            kAimCoarseYawDegrees
        };
        if (!acquireAimRuntimeFrame(
                context,
                profile_,
                std::span<const RuntimeModelBinding>(
                    bindings_.data(),bindings_.size()),
                frame,
                error,
                0,
                prefilter))
            return false;

        if (!applyAimRuntimeVisibility(
                *memory_,
                visibility_,
                frame,
                error))
            return false;

        TargetSelection selected;
        const TargetSelectionPolicy policy{
            SemanticBone::Head,
            static_cast<float>(acquisitionFovDegrees),
            aimPlayersMode==0,
            true, // Owner-validated local-controller visibility is required.
            aimPlayersMode==2,
            CandidateRanking::DistanceFirst
        };
        if (!selectFromAimRuntimeFrame(frame,policy,selected)) {
            error=
                "no visible eligible exact-model head inside "+
                std::to_string(acquisitionFovDegrees)+"-degree acquisition FOV";
            return false;
        }

        if (!buildLock(frame,selected)) {
            error="selected target did not expose validated fast-track addresses";
            return false;
        }

        desired=selected.desired;
        current=frame.view;
        lastHeadSampleUs_.store(timelineNowUs(),std::memory_order_release);
        model="unknown";
        for (std::size_t i=0;i<frame.targetCount;++i)
            if (frame.targets[i].stableId==selected.stableId) {
                model=frame.targets[i].modelName;
                break;
            }
        error.clear();
        return true;
    }

    bool trackLocked(
        int aimPlayersMode,Angles& desired,Angles& currentOut,bool& writeNeeded,
        bool& visibilityWriteAllowed,bool& visibilityConfirmed,
        float& angularErrorDegrees,std::string& error) noexcept {
        visibilityWriteAllowed=true;
        visibilityConfirmed=false;
        if (!locked_) {
            error="no locked target";
            return false;
        }

        std::uint64_t address=0;
        std::int32_t localHealth=0,targetHealth=0;
        std::uint8_t localTeam=0,targetTeam=0;
        SemanticVec3 localOrigin{},viewOffset{},targetOrigin{},head{};
        std::array<float,3> rawAngles{};

        if (!fieldAddress(locked_.localPawn,offsets_.health,sizeof(localHealth),address) ||
            !fastRead(address,localHealth) ||
            localHealth<=0 || localHealth>100) {
            error="locked local pawn health invalid";
            return false;
        }
        if (!fieldAddress(locked_.localPawn,offsets_.team,sizeof(localTeam),address) ||
            !fastRead(address,localTeam) ||
            localTeam!=locked_.localTeam ||
            (localTeam!=2 && localTeam!=3)) {
            error="locked local pawn team invalid";
            return false;
        }
        if (!fieldAddress(locked_.targetPawn,offsets_.health,sizeof(targetHealth),address) ||
            !fastRead(address,targetHealth) ||
            targetHealth<=0 || targetHealth>100) {
            error="locked target health invalid";
            return false;
        }
        if (!fieldAddress(locked_.targetPawn,offsets_.team,sizeof(targetTeam),address) ||
            !fastRead(address,targetTeam) ||
            targetTeam!=locked_.targetTeam ||
            (aimPlayersMode==0 && targetTeam==localTeam) ||
            (aimPlayersMode==2 && targetTeam!=localTeam) ||
            (targetTeam!=2 && targetTeam!=3)) {
            error="locked target team invalid";
            return false;
        }
        bool visible=false;
        const bool visibilityRead=readAimLocalVisibility(
            *memory_,
            visibility_,
            locked_.localControllerSlot,
            locked_.targetPawn,
            visible);
        const auto visibilityNow=GetTickCount64();
        if (visibilityRead && visible) {
            visibilityConfirmed=true;
            lastLockVisibleMs_=visibilityNow;
        } else {
            const bool active=
                requested_.load(std::memory_order_acquire);
            const bool clockValid=
                lastLockVisibleMs_!=0 &&
                visibilityNow>=lastLockVisibleMs_;
            const auto missedFor=
                clockValid
                    ? visibilityNow-lastLockVisibleMs_
                    : kActiveVisibilityRetainMs+1;

            if (!active || missedFor>kActiveVisibilityRetainMs) {
                error="locked target visibility expired";
                return false;
            }

            // Short spotted-mask flicker must not destroy a hot active lock.
            // For the first 200ms keep correcting the already-proven visible
            // target. After that, retain the validated target addresses but
            // suppress writes for up to 1s. If visibility returns, tracking
            // resumes immediately without a 64-slot reacquisition.
            if (missedFor>kActiveVisibilityWriteGraceMs)
                visibilityWriteAllowed=false;
        }
        if (!fieldAddress(locked_.localScene,offsets_.absOrigin,sizeof(localOrigin),address) ||
            !fastRead(address,localOrigin) ||
            !plausibleAimPosition(localOrigin)) {
            error="locked local origin invalid";
            return false;
        }
        if (!fieldAddress(locked_.localPawn,offsets_.viewOffset,sizeof(viewOffset),address) ||
            !fastRead(address,viewOffset) ||
            !viewOffset.finite() ||
            std::abs(viewOffset.x)>256.0f ||
            std::abs(viewOffset.y)>256.0f ||
            std::abs(viewOffset.z)>256.0f) {
            error="locked local view offset invalid";
            return false;
        }
        if (!fieldAddress(locked_.targetScene,offsets_.absOrigin,sizeof(targetOrigin),address) ||
            !fastRead(address,targetOrigin) ||
            !plausibleAimPosition(targetOrigin)) {
            error="locked target origin invalid";
            return false;
        }
        if (!fastRead(locked_.headAddress,head) ||
            !plausibleBoneNear(head,targetOrigin)) {
            error="locked target head invalid";
            return false;
        }
        lastHeadSampleUs_.store(timelineNowUs(),std::memory_order_release);
        if (!fastRead(viewAnglesAddress_,rawAngles) ||
            !std::all_of(
                rawAngles.begin(),rawAngles.end(),
                [](float value){return std::isfinite(value);}) ||
            std::abs(rawAngles[0])>180.0f) {
            error="locked current view angles invalid";
            return false;
        }

        const Vec3 eye{
            localOrigin.x+viewOffset.x,
            localOrigin.y+viewOffset.y,
            localOrigin.z+viewOffset.z
        };
        float targetDistance=0.0f;
        if (!worldDistance(
                eye,
                Vec3{targetOrigin.x,targetOrigin.y,targetOrigin.z},
                targetDistance) ||
            targetDistance>kAimMaxAcquisitionDistance) {
            error="locked target exceeded maximum tracking distance";
            return false;
        }
        const Angles current{
            rawAngles[0],
            normalizeYaw(rawAngles[1])
        };
        currentOut=current;
        if (!eye.finite() || !current.finite() ||
            !computeAimAngles(
                eye,
                Vec3{head.x,head.y,head.z},
                desired)) {
            error="locked aim math invalid";
            return false;
        }

        float errorDegrees=0.0f;
        if (!angularDistance(current,desired,errorDegrees)) {
            error="locked angular delta invalid";
            return false;
        }
        angularErrorDegrees=errorDegrees;
        writeNeeded=errorDegrees>0.01f;

        // Active locks deliberately do not reapply FOV. Warm locks are handled
        // by sampleAndApply and are allowed to exist only while still inside
        // the current acquisition cone.
        error.clear();
        return true;
    }

    bool readCompensatedAim(
        Angles desired,Angles& output,bool& changed,
        flux::win::Logger& log) noexcept {

        output=desired;
        changed=false;
        if (!requestedNoRecoil_.load(std::memory_order_acquire))
            return true;

        if (!recoilReady_ || !locked_) {
            if (!recoilDependencyLogged_) {
                recoilDependencyLogged_=true;
                log.write(
                    "No Recoil waiting: AimPunch profile dependencies "
                    "or active target are unavailable");
            }
            return true;
        }

        std::uint64_t address=0;
        std::uint64_t aimPunchServices=0;
        SemanticVec3 cameraPunch{};
        SemanticVec3 unpredictablePunch{};
        SemanticVec3 predictablePunch{};

        const auto readServiceVec=[&](
            std::uint64_t owner,
            std::uint64_t pointerOffset,
            std::uint64_t valueOffset,
            SemanticVec3& output)->bool {
            if (!owner || !pointerOffset || !valueOffset)
                return false;
            std::uint64_t service=0;
            std::uint64_t field=0;
            if (!fieldAddress(owner,pointerOffset,sizeof(service),field) ||
                !fastRead(field,service) ||
                !flux::game::userAddress(service,sizeof(std::uint64_t)) ||
                !fieldAddress(service,valueOffset,sizeof(output),field) ||
                !fastRead(field,output) ||
                !output.finite())
                return false;
            return true;
        };

        bool cameraRead=false;
        if (recoilOffsets_.cameraServices &&
            recoilOffsets_.cameraViewPunch) {
            cameraRead=readServiceVec(
                locked_.localPawn,
                recoilOffsets_.cameraServices,
                recoilOffsets_.cameraViewPunch,
                cameraPunch);
        }

        bool unpredictableRead=false;
        bool predictableRead=false;
        if (recoilOffsets_.aimPunchServices) {
            std::uint64_t serviceField=0;
            if (fieldAddress(
                    locked_.localPawn,
                    recoilOffsets_.aimPunchServices,
                    sizeof(aimPunchServices),
                    serviceField) &&
                fastRead(serviceField,aimPunchServices) &&
                flux::game::userAddress(
                    aimPunchServices,sizeof(std::uint64_t))) {

                if (recoilOffsets_.unpredictableBaseAngle &&
                    fieldAddress(
                        aimPunchServices,
                        recoilOffsets_.unpredictableBaseAngle,
                        sizeof(unpredictablePunch),
                        address) &&
                    fastRead(address,unpredictablePunch) &&
                    unpredictablePunch.finite())
                    unpredictableRead=true;

                if (recoilOffsets_.predictableBaseAngle &&
                    fieldAddress(
                        aimPunchServices,
                        recoilOffsets_.predictableBaseAngle,
                        sizeof(predictablePunch),
                        address) &&
                    fastRead(address,predictablePunch) &&
                    predictablePunch.finite())
                    predictableRead=true;
            }
        }

        if (!cameraRead && !unpredictableRead && !predictableRead) {
            if (!recoilReadFailureLogged_) {
                recoilReadFailureLogged_=true;
                log.write(
                    "No Recoil waiting: camera/AimPunch live reads rejected");
            }
            return true;
        }

        float punchPitch=0.0f;
        float punchYaw=0.0f;
        AimRecoilSampleSource source=AimRecoilSampleSource::None;
        const float nan=(std::numeric_limits<float>::quiet_NaN)();
        if (!selectAimRecoilSample(
                cameraRead?cameraPunch.x:nan,
                cameraRead?cameraPunch.y:nan,
                unpredictableRead?unpredictablePunch.x:nan,
                unpredictableRead?unpredictablePunch.y:nan,
                predictableRead?predictablePunch.x:nan,
                predictableRead?predictablePunch.y:nan,
                punchPitch,punchYaw,source)) {
            if (!recoilReadFailureLogged_) {
                recoilReadFailureLogged_=true;
                log.write(
                    "No Recoil waiting: all live punch samples were implausible");
            }
            return true;
        }

        Angles compensated{};
        if (!compensateAimRecoil(
                desired,punchPitch,punchYaw,compensated)) {
            if (!recoilReadFailureLogged_) {
                recoilReadFailureLogged_=true;
                log.write(
                    "No Recoil waiting: selected punch sample outside bounded limits");
            }
            return true;
        }

        output=compensated;
        changed=
            std::abs(compensated.pitch-desired.pitch)>0.0001f ||
            std::abs(normalizeYaw(compensated.yaw-desired.yaw))>0.0001f;

        if (changed && !recoilActiveLogged_) {
            recoilActiveLogged_=true;
            const char* sourceName=
                source==AimRecoilSampleSource::UnpredictableBaseAngle
                    ? "unpredictable base angle" :
                source==AimRecoilSampleSource::PredictableBaseAngle
                    ? "predictable base angle" :
                    "zero punch";
            log.write(
                std::string("No Recoil active: ")+sourceName+
                " compensated at scale 2.35 with 4-degree safety cap");
        }
        return true;
    }

    void sampleAndApply(
        int acquisitionFovDegrees,int aimPlayersMode,
        flux::win::Logger& log) noexcept {
        try {
            Angles desired;
            Angles current;
            std::string model;
            std::string error;
            bool acquiredNow=false;
            bool writeNeeded=true;
            bool visibilityWriteAllowed=true;
            bool visibilityConfirmed=false;
            float angularErrorDegrees=0.0f;
            const bool active=requested_.load(std::memory_order_acquire);
            const auto now=GetTickCount64();

            if (locked_) {
                if (!trackLocked(
                        aimPlayersMode,desired,current,writeNeeded,
                        visibilityWriteAllowed,visibilityConfirmed,
                        angularErrorDegrees,error)) {
                    if (active)
                        logShotTimelineDrop(error,log);
                    locked_={};
                    lastLockVisibleMs_=0;
                } else if (active &&
                           !visibilityConfirmed &&
                           angularErrorDegrees>
                               static_cast<float>(acquisitionFovDegrees)) {
                    // If the spotted bit is absent and the user has moved
                    // outside the acquisition cone, this cached target is no
                    // longer a useful hot lock. Drop it now and reacquire in
                    // this same worker pass instead of waiting out retention.
                    logShotTimelineDrop("visibility_missing_outside_fov",log);
                    locked_={};
                    lastLockVisibleMs_=0;
                } else if (!active) {
                    // A warm target is only useful while it remains inside the
                    // current acquisition cone. Also refresh the best candidate
                    // periodically so prewarm does not cling to a merely-valid
                    // target while a better one moves under the crosshair.
                    const bool outsideFov=
                        angularErrorDegrees>
                        static_cast<float>(acquisitionFovDegrees);
                    const bool refreshDue=
                        lastWarmRefreshMs_==0 ||
                        now<lastWarmRefreshMs_ ||
                        now-lastWarmRefreshMs_>=16;
                    if (outsideFov || refreshDue) {
                        locked_={};
                        lastLockVisibleMs_=0;
                    }
                }
            }

            if (!locked_) {
                if (!acquireLock(
                        acquisitionFovDegrees,
                        aimPlayersMode,
                        desired,
                        current,
                        model,
                        error)) {
                    if (active) {
                        noteFailure("acquire/lock: "+error,log);
                        if (shotTimelineReady(log)) {
                            const auto sequence=
                                shotTimelineEdgeSequence_.load(std::memory_order_acquire);
                            if (sequence && sequence!=timelineSeenEdgeSequence_) {
                                timelineSeenEdgeSequence_=sequence;
                                const auto nowUs=timelineNowUs();
                                const auto edgeUs=
                                    shotTimelineEdgeUs_.load(std::memory_order_acquire);
                                shotTimelineLog(
                                    log,
                                    "EDGE_MISS seq="+std::to_string(sequence)+
                                    " worker_delay_us="+
                                    std::to_string(
                                        edgeUs && nowUs>=edgeUs
                                            ? nowUs-edgeUs : 0)+
                                    " reason="+error);
                            }
                        }
                    } else {
                        lastFailure_.clear();
                    }
                    return;
                }
                acquiredNow=true;
                visibilityConfirmed=true;
                visibilityWriteAllowed=true;
                if (!active)
                    lastWarmRefreshMs_=now;
            }

            // Warm mode is strictly read-only. The worker can acquire and track
            // a validated visible Head target, but no view-angle write occurs
            // until the selected Aim Key is actually held.
            if (!requested_.load(std::memory_order_acquire)) {
                observeShotTimeline(
                    false,current,desired,desired,false,
                    visibilityConfirmed,visibilityWriteAllowed,false,log);
                lastFailure_.clear();
                return;
            }

            Angles applied=desired;
            bool recoilChanged=false;
            if (visibilityWriteAllowed)
                readCompensatedAim(desired,applied,recoilChanged,log);
            if (recoilChanged)
                writeNeeded=true;
            if (!visibilityWriteAllowed)
                writeNeeded=false;

            observeShotTimeline(
                true,current,desired,applied,true,
                visibilityConfirmed,visibilityWriteAllowed,writeNeeded,log);

            if (writeNeeded && !writeAngles(applied)) {
                logShotTimelineDrop("view_angle_write_rejected",log);
                locked_={};
                lastLockVisibleMs_=0;
                noteFailure(
                    "view-angle write rejected by validated direct-address checks",
                    log);
                return;
            }
            if (writeNeeded)
                logShotTimelineWrite(current,desired,applied,log);

            lastFailure_.clear();
            if (acquiredNow && !loggedFirstApplication_) {
                log.write(
                    "Aim Lock v12 active: warm/fast visible persistent Head target; "
                    "model="+model+" source_index=7 FOV="+
                    std::to_string(acquisitionFovDegrees)+" PLAYERS="+
                    (aimPlayersMode==0?"ENEMY":aimPlayersMode==2?"TEAM":"ALL"));
                loggedFirstApplication_=true;
            }
        } catch (const std::exception& e) {
            locked_={};
            lastLockVisibleMs_=0;
            noteFailure(std::string("runtime exception: ")+e.what(),log);
        } catch (...) {
            locked_={};
            lastLockVisibleMs_=0;
            noteFailure("unknown runtime exception",log);
        }
    }

    bool initialize(flux::win::Logger& log) noexcept {
        if (initialized_)
            return permitted_;
        initialized_=true;

        if (!profileReady_) {
            log.write(
                "Aim Lock v12 disabled: exact owner-observed profile/bindings unavailable");
            return false;
        }

        try {
            const auto installed=flux::game::inspectInstalledGame(GetCurrentProcessId());
            std::string reason;
            if (flux::game::compareVersions(
                    profile_.expectedVersion,
                    installed.version,
                    reason)!=flux::game::Compatibility::Exact) {
                log.write("Aim Lock v12 disabled: generated profile mismatch: "+reason);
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
                    "Aim Lock v12 disabled: client.dll/view-angle bounds unavailable");
                return false;
            }

            memory_=std::make_unique<GuardedInProcessMemory>();
            observedVersion_=installed.version;
            clientBase_=client->base;
            clientSize_=client->imageSize;
            if (!flux::game::checkedAdd(
                    clientBase_,offsets_.viewAngles,viewAnglesAddress_) ||
                !writableAddress(
                    viewAnglesAddress_,
                    sizeof(std::array<float,3>))) {
                log.write(
                    "Aim Lock v12 disabled: view-angle address is not writable");
                return false;
            }
            permitted_=true;
            log.write(
                "Aim Lock v12 ready: exact build/model/visibility gate passed; "
                "warm target is read-only until Aim Key; active tracking=1ms; "
                "coarse yaw/distance pruning precedes model/bone reads");
            return true;
        } catch (const std::exception& e) {
            log.write(
                std::string("Aim Lock v12 disabled: initialization failed: ")+e.what());
        } catch (...) {
            log.write("Aim Lock v12 disabled: initialization failed");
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
        if (!permitted_ || !viewAnglesAddress_ || !desired.finite() ||
            desired.pitch<-89.0f || desired.pitch>89.0f)
            return false;

        std::array<float,3> current{};
        if (!fastRead(viewAnglesAddress_,current) ||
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
                reinterpret_cast<void*>(viewAnglesAddress_),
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
            log.write("Aim Lock v12 waiting: "+lastFailure_);
            ++diagnosticsLogged_;
        }
    }

    flux::game::OffsetProfile profile_;
    AimRuntimeOffsets offsets_{};
    AimVisibilityOffsets visibility_{};
    AimRecoilOffsets recoilOffsets_{};
    AimShotTimelineOffsets timelineOffsets_{};
    std::array<RuntimeModelBinding,2> bindings_{};
    flux::game::GameVersion observedVersion_;
    std::unique_ptr<flux::game::ReadOnlyMemory> memory_;
    std::uint64_t clientBase_=0;
    std::uint64_t clientSize_=0;
    std::uint64_t viewAnglesAddress_=0;
    std::atomic<bool> warmRequested_{false};
    std::atomic<bool> requested_{false};
    std::atomic<int> requestedFov_{5};
    std::atomic<int> requestedAimPlayers_{kMinAimPlayers};
    std::atomic<bool> requestedNoRecoil_{false};
    std::atomic<bool> shotTimelineEnabled_{false};
    std::atomic<std::uint64_t> shotTimelineGeneration_{0};
    std::atomic<std::uint64_t> shotTimelineEdgeSequence_{0};
    std::atomic<std::uint64_t> shotTimelineEdgeUs_{0};
    std::atomic<std::uint64_t> shotTimelineWarmHeadAgeUs_{0};
    std::atomic<std::uint64_t> lastHeadSampleUs_{0};
    LockedTarget locked_{};
    std::uint64_t lastLockVisibleMs_=0;
    std::uint64_t lastWarmRefreshMs_=0;
    std::uint64_t lockAcquiredUs_=0;
    std::uint64_t timelineSeenGeneration_=0;
    std::uint64_t timelineSeenEdgeSequence_=0;
    std::uint64_t timelineFirstWriteSequence_=0;
    std::uint64_t timelineLastTarget_=0;
    AimShotState timelinePreviousState_{};
    bool timelinePreviousValid_=false;
    unsigned timelineEventsLogged_=0;
    std::mutex wakeMutex_;
    std::condition_variable wake_;
    std::jthread worker_;
    bool workerStartFailed_=false;
    bool profileReady_=false;
    bool recoilReady_=false;
    bool timelineProfileReady_=false;
    bool initialized_=false;
    bool permitted_=false;
    bool loggedFirstApplication_=false;
    bool recoilDependencyLogged_=false;
    bool recoilReadFailureLogged_=false;
    bool recoilActiveLogged_=false;
    unsigned diagnosticsLogged_=0;
    std::string lastFailure_;
};

Aimbot::Aimbot(const std::filesystem::path& offsetPath) noexcept {
    try {
        impl_=std::make_unique<Impl>(offsetPath);
    } catch (...) {
        impl_.reset();
    }
}

Aimbot::~Aimbot() = default;

void Aimbot::setShotTimelineEnabled(bool enabled) noexcept {
    if (impl_)
        impl_->setShotTimelineEnabled(enabled);
}

bool Aimbot::shotTimelineEnabled() const noexcept {
    return impl_ && impl_->shotTimelineEnabled();
}

void Aimbot::tick(
    bool enabled,
    bool focused,
    bool menuVisible,
    bool activationHeld,
    bool noRecoil,
    int acquisitionFovDegrees,
    int aimPlayersMode,
    flux::win::Logger& log) noexcept {
    if (impl_) {
        impl_->tick(
            enabled,
            focused,
            menuVisible,
            activationHeld,
            noRecoil,
            acquisitionFovDegrees,
            aimPlayersMode,
            log);
    }
}

} // namespace flux::features::aim
