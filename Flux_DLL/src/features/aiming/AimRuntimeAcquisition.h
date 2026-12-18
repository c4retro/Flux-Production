#pragma once
#include "Flux_DLL/src/features/aiming/AimTargeting.h"
#include "Flux_DLL/src/features/aiming/AimSemanticProofBinding.h"
#include "Flux_DLL/src/features/esp/EspControlledPawn.h"
#include "src/game/EntityProjection.h"
#include "src/game/GameContext.h"
#include "src/game/Offsets.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>

namespace flux::features::aim {

inline constexpr std::size_t kAimRuntimePlayerCap = 64;
inline constexpr float kAimMaxAcquisitionDistance = 4096.0f;
inline constexpr float kAimCoarseYawDegrees = 45.0f;

struct AimRuntimePrefilter {
    int aimPlayersMode = -1; // -1 disables team pruning; otherwise 0=ENEMY,1=ALL,2=TEAM.
    float maxDistance = 0.0f; // <=0 disables distance pruning.
    float maxYawDegrees = 180.0f;
};

inline bool coarseAimCandidateEligible(
    Vec3 eye,Angles view,Vec3 target,
    float maxDistance,float maxYawDegrees) noexcept {
    if (!eye.finite() || !view.finite() || !target.finite() ||
        !std::isfinite(maxDistance) || !std::isfinite(maxYawDegrees) ||
        maxYawDegrees < 0.0f || maxYawDegrees > 180.0f)
        return false;

    if (maxDistance > 0.0f) {
        float distance=0.0f;
        if (!worldDistance(eye,target,distance) || distance > maxDistance)
            return false;
    }

    Angles desired{},delta{};
    if (!computeAimAngles(eye,target,desired) ||
        !angularDelta(view,desired,delta))
        return false;
    return std::abs(delta.yaw) <= maxYawDegrees;
}

struct AimVisibilityOffsets {
    std::uint64_t controllerHandle=0;
    std::uint64_t spottedState=0;
    std::uint64_t spotted=0;
    std::uint64_t spottedByMask=0;

    bool complete() const noexcept {
        return controllerHandle && spottedState && spotted && spottedByMask;
    }
};

inline bool spottedMaskBit(
    const std::array<std::uint32_t,2>& mask,
    std::uint32_t bitIndex) noexcept {
    if (bitIndex >= 64) return false;
    const auto word = bitIndex / 32;
    const auto bit = bitIndex % 32;
    return (mask[word] & (std::uint32_t{1} << bit)) != 0;
}

struct AimRuntimeOffsets {
    std::uint64_t localPawn=0,localController=0,entityList=0,viewAngles=0;
    std::uint64_t health=0,team=0,pawnHandle=0,controllingBot=0,controllerAlive=0;
    std::uint64_t originalController=0,sceneNode=0,absOrigin=0,viewOffset=0;
    std::uint64_t modelState=0,modelName=0,boneArray=0,boneStride=0,bonePositionOffset=0;
    bool complete() const noexcept {
        return localPawn&&localController&&entityList&&viewAngles&&health&&team&&
            pawnHandle&&controllingBot&&controllerAlive&&originalController&&sceneNode&&
            absOrigin&&viewOffset&&modelState&&modelName&&boneArray&&boneStride;
    }
};

struct AimObservedTarget {
    std::uint64_t stableId=0;
    std::uint64_t pawn=0;
    std::uint64_t scene=0;
    std::uint64_t headAddress=0;
    std::uint8_t team=0;
    bool enemy=false;
    bool visible=false;
    std::string modelName;
    SemanticSkeleton skeleton{};
};

struct AimRuntimeFrame {
    Vec3 eye{};
    Angles view{};
    std::uint64_t localPawn=0;
    std::uint64_t localScene=0;
    std::uint32_t localControllerSlot=0;
    std::uint8_t localTeam=0;
    std::array<AimObservedTarget,kAimRuntimePlayerCap> targets{};
    std::size_t targetCount=0;
};

inline const flux::game::OffsetDefinition* aimOffset(
    const flux::game::OffsetProfile& profile,std::string_view name,
    flux::game::OffsetKind kind) noexcept {
    for(const auto& entry:profile.offsets)
        if(entry.name==name&&entry.kind==kind&&entry.value)return &entry;
    return nullptr;
}

inline bool extractAimVisibilityOffsets(
    const flux::game::OffsetProfile& profile,
    AimVisibilityOffsets& output,
    std::string& error) noexcept {
    AimVisibilityOffsets next;
    const auto value=[&](std::string_view name)->std::uint64_t {
        const auto* entry=aimOffset(profile,name,flux::game::OffsetKind::FieldOffset);
        return entry && entry->value ? *entry->value : 0;
    };
    next.controllerHandle=value("C_BasePlayerPawn.m_hController");
    next.spottedState=value("C_CSPlayerPawn.m_entitySpottedState");
    next.spotted=value("EntitySpottedState_t.m_bSpotted");
    next.spottedByMask=value("EntitySpottedState_t.m_bSpottedByMask");
    if (!next.complete()) {
        error="aim-visibility profile dependencies are incomplete";
        return false;
    }
    if (next.spotted > 0x100 || next.spottedByMask > 0x100) {
        error="aim-visibility spotted-state layout is outside bounded limits";
        return false;
    }
    output=next;
    error.clear();
    return true;
}

inline bool extractAimRuntimeOffsets(const flux::game::OffsetProfile& profile,
    AimRuntimeOffsets& output,std::string& error) noexcept {
    AimRuntimeOffsets next;
    const auto value=[&](std::string_view name,flux::game::OffsetKind kind)->std::uint64_t {
        const auto* entry=aimOffset(profile,name,kind);
        return entry&&*entry->value?*entry->value:0;
    };
    const auto module=flux::game::OffsetKind::ModuleRva;
    const auto field=flux::game::OffsetKind::FieldOffset;
    const auto constant=flux::game::OffsetKind::LayoutConstant;
    next.localPawn=value("dwLocalPlayerPawn",module);
    next.localController=value("dwLocalPlayerController",module);
    next.entityList=value("dwEntityList",module);
    next.viewAngles=value("dwViewAngles",module);
    next.health=value("C_BaseEntity.m_iHealth",field);
    next.team=value("C_BaseEntity.m_iTeamNum",field);
    next.pawnHandle=value("CCSPlayerController.m_hPlayerPawn",field);
    next.controllingBot=value("CCSPlayerController.m_bControllingBot",field);
    next.controllerAlive=value("CCSPlayerController.m_bPawnIsAlive",field);
    next.originalController=value("CCSPlayerController.m_hOriginalControllerOfCurrentPawn",field);
    next.sceneNode=value("C_BaseEntity.m_pGameSceneNode",field);
    next.absOrigin=value("CGameSceneNode.m_vecAbsOrigin",field);
    next.viewOffset=value("C_BaseModelEntity.m_vecViewOffset",field);
    next.modelState=value("CSkeletonInstance.m_modelState",field);
    next.modelName=value("CModelState.m_ModelName",field);
    next.boneArray=value("CModelState.bone_array",field);
    next.boneStride=value("CModelState.bone_joint_stride",constant);
    const auto* position=aimOffset(profile,"CModelState.bone_joint_position_offset",constant);
    if(position)next.bonePositionOffset=*position->value;
    if(!next.complete()||!position){
        error="aim-runtime profile dependencies are incomplete";
        return false;
    }
    if(next.boneStride<sizeof(SemanticVec3)||next.boneStride>256||
       next.bonePositionOffset>next.boneStride-sizeof(SemanticVec3)){
        error="aim-runtime bone record layout is outside bounded limits";
        return false;
    }
    output=next;error.clear();return true;
}

template<class T>
inline bool aimRead(const flux::game::ReadOnlyMemory& memory,std::uint64_t base,
    std::uint64_t offset,T& output) noexcept {
    std::uint64_t address=0;
    return flux::game::checkedAdd(base,offset,address)&&
        memory.read(address,std::as_writable_bytes(std::span<T>(&output,1)));
}

inline bool aimPointerOkay(const flux::game::ReadOnlyMemory& memory,
    std::uint64_t address) noexcept {
    return flux::game::userAddress(address,sizeof(std::uint64_t))&&
        memory.readable(address,sizeof(std::uint64_t));
}

inline bool readAimLocalVisibility(
    const flux::game::ReadOnlyMemory& memory,
    const AimVisibilityOffsets& offsets,
    std::uint32_t localControllerSlot,
    std::uint64_t targetPawn,
    bool& visible) noexcept {
    if (!offsets.complete() ||
        localControllerSlot==0 ||
        localControllerSlot>kAimRuntimePlayerCap ||
        !flux::game::userAddress(targetPawn,sizeof(std::uint64_t)))
        return false;

    std::uint64_t stateAddress=0;
    if (!flux::game::checkedAdd(targetPawn,offsets.spottedState,stateAddress))
        return false;

    std::array<std::uint32_t,2> mask{};
    if (!aimRead(memory,stateAddress,offsets.spottedByMask,mask))
        return false;

    // Owner-validated on the exact 2026-12-16 build:
    // the local controller occupies spotted-mask bit (controller slot - 1).
    visible=spottedMaskBit(mask,localControllerSlot-1);
    return true;
}

inline bool applyAimRuntimeVisibility(
    const flux::game::ReadOnlyMemory& memory,
    const AimVisibilityOffsets& offsets,
    AimRuntimeFrame& frame,
    std::string& error) noexcept {
    if (frame.localControllerSlot==0 ||
        frame.localControllerSlot>kAimRuntimePlayerCap) {
        error="local controller slot unavailable for visibility";
        return false;
    }

    for (std::size_t i=0;i<frame.targetCount;++i) {
        bool visible=false;
        if (!readAimLocalVisibility(
                memory,
                offsets,
                frame.localControllerSlot,
                frame.targets[i].pawn,
                visible)) {
            frame.targets[i].visible=false;
            continue;
        }
        frame.targets[i].visible=visible;
    }

    error.clear();
    return true;
}

inline bool plausibleAimPosition(const SemanticVec3& value) noexcept {
    return value.finite()&&std::abs(value.x)<100000.0f&&
        std::abs(value.y)<100000.0f&&std::abs(value.z)<100000.0f;
}

inline bool plausibleBoneNear(const SemanticVec3& bone,
    const SemanticVec3& origin) noexcept {
    if(!plausibleAimPosition(bone)||!plausibleAimPosition(origin))return false;
    const float dx=bone.x-origin.x,dy=bone.y-origin.y,dz=bone.z-origin.z;
    const float d2=dx*dx+dy*dy+dz*dz;
    return std::isfinite(d2)&&d2<=512.0f*512.0f;
}

inline bool readBoundedAimModelName(
    const flux::game::ReadOnlyMemory& memory,
    std::uint64_t stringAddress,
    std::string& output) noexcept {
    constexpr std::size_t kMaxModelName = 384;
    if (!flux::game::userAddress(stringAddress, kMaxModelName)) return false;

    // One bounded snapshot avoids one VirtualQueryEx + ReadProcessMemory pair
    // per character when WindowsReadOnlyMemory backs the diagnostic path.
    std::array<std::byte,kMaxModelName> raw{};
    if (!memory.read(stringAddress,raw)) return false;

    std::string next;
    next.reserve(128);
    for (const auto byte : raw) {
        const unsigned char ch = static_cast<unsigned char>(byte);
        if (ch == 0) {
            if (next.empty() || next.find(".vmdl") == std::string::npos) return false;
            output = std::move(next);
            return true;
        }
        if (ch < 0x20 || ch > 0x7e) return false;
        next.push_back(static_cast<char>(ch));
    }
    return false;
}

inline bool readBoundSemanticSkeleton(const flux::game::ReadOnlyMemory& memory,
    std::uint64_t boneArray,std::uint64_t stride,std::uint64_t positionOffset,
    const SemanticBoneBinding& binding,SemanticVec3 referenceOrigin,
    SemanticSkeleton& output) noexcept {
    if(!aimPointerOkay(memory,boneArray)||!validateSemanticBinding(binding)||
       stride<sizeof(SemanticVec3)||stride>256||
       positionOffset>stride-sizeof(SemanticVec3)||!plausibleAimPosition(referenceOrigin))
        return false;
    SemanticSkeleton next;bool any=false;
    for(std::size_t i=0;i<binding.sourceIndices.size();++i){
        const auto source=binding.sourceIndices[i];
        if(source==kInvalidBoneIndex)continue;
        if(source>(std::numeric_limits<std::uint64_t>::max)()/stride)return false;
        std::uint64_t address=0;
        if(!flux::game::checkedAdd(boneArray,static_cast<std::uint64_t>(source)*stride,address)||
           !flux::game::checkedAdd(address,positionOffset,address))return false;
        SemanticVec3 position{};
        if(!memory.read(address,std::as_writable_bytes(std::span<SemanticVec3>(&position,1)))||
           !plausibleBoneNear(position,referenceOrigin)||
           !next.set(static_cast<SemanticBone>(i),source,position))return false;
        any=true;
    }
    if(!any||!validateSemanticSkeleton(next))return false;
    output=next;return true;
}

inline bool acquireAimRuntimeFrame(const flux::game::GameContext& context,
    const flux::game::OffsetProfile& profile,
    std::span<const RuntimeModelBinding> modelBindings,
    AimRuntimeFrame& output,std::string& error,
    std::uint32_t onlySlot=0,
    AimRuntimePrefilter prefilter={}) noexcept {
    if(!context.memory||modelBindings.empty()){
        error="aim-runtime memory or model-specific semantic bindings unavailable";return false;
    }
    if(onlySlot>kAimRuntimePlayerCap){
        error="aim-runtime requested slot is outside bounded player range";return false;
    }
    std::string compatibility;
    if(flux::game::compareVersions(profile.expectedVersion,context.version,compatibility)!=
       flux::game::Compatibility::Exact){
        error="aim-runtime profile mismatch: "+compatibility;return false;
    }
    const auto* client=context.version.module("client.dll");
    if(!client||!flux::game::userAddress(client->base,static_cast<std::size_t>(client->imageSize))){
        error="client.dll module bounds unavailable";return false;
    }
    AimRuntimeOffsets o;if(!extractAimRuntimeOffsets(profile,o,error))return false;
    const auto& memory=*context.memory;
    std::uint64_t directPawn=0,controller=0,list=0;
    const bool directReady=aimRead(memory,client->base,o.localPawn,directPawn)&&
        aimPointerOkay(memory,directPawn);
    if(!aimRead(memory,client->base,o.localController,controller)||!aimPointerOkay(memory,controller)||
       !aimRead(memory,client->base,o.entityList,list)||!aimPointerOkay(memory,list)){
        error="local controller or entity list unavailable";return false;
    }
    const auto resolve=[&](std::uint32_t index) noexcept->std::uint64_t {
        using namespace flux::game::research;
        if(!validHandleIndex(index))return 0;
        std::uint64_t chunk=0,entity=0;
        if(!aimRead(memory,list,chunkPointerOffset(index),chunk)||!aimPointerOkay(memory,chunk)||
           !aimRead(memory,chunk,espEntryPointerOffset(index),entity)||!aimPointerOkay(memory,entity))
            return 0;
        return entity;
    };
    std::uint8_t controllingBot=0,controllerAlive=0;
    if(!aimRead(memory,controller,o.controllingBot,controllingBot)||
       !aimRead(memory,controller,o.controllerAlive,controllerAlive)||
       controllingBot>1||controllerAlive>1){
        error="controlled-pawn state unavailable";return false;
    }
    std::uint32_t localHandle=0;
    if(!aimRead(memory,controller,o.pawnHandle,localHandle)){
        error="local pawn handle unavailable";return false;
    }
    const auto controllerPawn=resolve(flux::game::research::handleToIndex(localHandle));
    if(!controllerPawn){error="local pawn handle did not resolve";return false;}
    bool originalBotLinked=false;std::uint64_t originalBotPawn=0;
    if(controllingBot==1){
        std::uint32_t originalHandle=0;
        if(aimRead(memory,controller,o.originalController,originalHandle)){
            const auto originalController=resolve(flux::game::research::handleToIndex(originalHandle));
            if(originalController&&originalController!=controller){
                std::uint32_t botHandle=0;
                if(aimRead(memory,originalController,o.pawnHandle,botHandle)){
                    originalBotPawn=resolve(flux::game::research::handleToIndex(botHandle));
                    originalBotLinked=originalBotPawn!=0;
                }
            }
        }
    }
    const auto active=flux::features::chooseControlledPawn(
        directReady?directPawn:0,controllerPawn,originalBotPawn,
        controllingBot,controllerAlive,originalBotLinked);
    if(!active.pawn){error="controlled pawn could not be proven";return false;}
    const auto pawn=active.pawn;
    std::int32_t localHealth=0;std::uint8_t localTeam=0,controllerTeam=0;
    if(!aimRead(memory,pawn,o.health,localHealth)||localHealth<=0||localHealth>100||
       !aimRead(memory,pawn,o.team,localTeam)||(localTeam!=2&&localTeam!=3)||
       !aimRead(memory,controller,o.team,controllerTeam)||controllerTeam!=localTeam){
        error="local pawn health/team validation failed";return false;
    }
    std::uint64_t localScene=0;SemanticVec3 localOrigin{},viewOffset{};
    if(!aimRead(memory,pawn,o.sceneNode,localScene)||!aimPointerOkay(memory,localScene)||
       !aimRead(memory,localScene,o.absOrigin,localOrigin)||
       !aimRead(memory,pawn,o.viewOffset,viewOffset)||!plausibleAimPosition(localOrigin)||
       !viewOffset.finite()||std::abs(viewOffset.x)>256.0f||
       std::abs(viewOffset.y)>256.0f||std::abs(viewOffset.z)>256.0f){
        error="local eye-position inputs failed validation";return false;
    }
    std::array<float,3> rawAngles{};
    if(!aimRead(memory,client->base,o.viewAngles,rawAngles)||
       !std::all_of(rawAngles.begin(),rawAngles.end(),[](float v){return std::isfinite(v);})||
       std::abs(rawAngles[0])>180.0f){
        error="current view angles unavailable";return false;
    }
    AimRuntimeFrame next;
    next.eye={localOrigin.x+viewOffset.x,localOrigin.y+viewOffset.y,localOrigin.z+viewOffset.z};
    next.view={rawAngles[0],normalizeYaw(rawAngles[1])};
    next.localPawn=pawn;
    next.localScene=localScene;
    next.localTeam=localTeam;
    if(!next.eye.finite()||!next.view.finite()){error="local aim state is non-finite";return false;}
    const std::uint32_t firstSlot=onlySlot?onlySlot:1;
    const std::uint32_t lastSlot=onlySlot?onlySlot:static_cast<std::uint32_t>(kAimRuntimePlayerCap);
    for(std::uint32_t slot=firstSlot;slot<=lastSlot;++slot){
        const auto otherController=resolve(slot);
        if(!otherController)continue;
        if(otherController==controller){
            next.localControllerSlot=slot;
            continue;
        }
        std::uint32_t handle=0;if(!aimRead(memory,otherController,o.pawnHandle,handle))continue;
        const auto otherPawn=resolve(flux::game::research::handleToIndex(handle));
        if(!otherPawn||otherPawn==pawn)continue;
        std::int32_t health=0;std::uint8_t team=0;
        if(!aimRead(memory,otherPawn,o.health,health)||health<=0||health>100||
           !aimRead(memory,otherPawn,o.team,team)||(team!=2&&team!=3))continue;
        std::uint64_t scene=0;SemanticVec3 origin{};
        if(!aimRead(memory,otherPawn,o.sceneNode,scene)||!aimPointerOkay(memory,scene)||
           !aimRead(memory,scene,o.absOrigin,origin)||!plausibleAimPosition(origin))continue;

        // Cheap spatial/team pruning happens before model-name and bone reads.
        // The final Head/FOV/visibility selection remains authoritative.
        if((prefilter.aimPlayersMode==0 && team==localTeam) ||
           (prefilter.aimPlayersMode==2 && team!=localTeam))
            continue;
        if(!coarseAimCandidateEligible(
                next.eye,next.view,
                Vec3{origin.x,origin.y,origin.z},
                prefilter.maxDistance,prefilter.maxYawDegrees))
            continue;

        std::uint64_t modelState=0,modelString=0,boneArrayAddress=0,boneArray=0;
        if(!flux::game::checkedAdd(scene,o.modelState,modelState)||
           !aimRead(memory,modelState,o.modelName,modelString)||
           !aimPointerOkay(memory,modelString))continue;
        std::string modelName;
        if(!readBoundedAimModelName(memory,modelString,modelName))continue;
        const auto* binding=findRuntimeModelBinding(modelBindings,modelName);
        if(!binding)continue;
        if(!flux::game::checkedAdd(modelState,o.boneArray,boneArrayAddress)||
           !memory.read(boneArrayAddress,std::as_writable_bytes(std::span<std::uint64_t>(&boneArray,1)))||
           !aimPointerOkay(memory,boneArray))continue;
        SemanticSkeleton skeleton;
        if(!readBoundSemanticSkeleton(memory,boneArray,o.boneStride,o.bonePositionOffset,
            *binding,origin,skeleton))continue;

        std::uint64_t headAddress=0;
        const auto headSource=binding->sourceIndex(SemanticBone::Head);
        if(headSource!=kInvalidBoneIndex) {
            if(headSource>(std::numeric_limits<std::uint64_t>::max)()/o.boneStride)continue;
            if(!flux::game::checkedAdd(
                    boneArray,
                    static_cast<std::uint64_t>(headSource)*o.boneStride,
                    headAddress)||
               !flux::game::checkedAdd(
                    headAddress,
                    o.bonePositionOffset,
                    headAddress)||
               !flux::game::userAddress(headAddress,sizeof(SemanticVec3)))
                continue;
        }

        if(next.targetCount>=next.targets.size())break;
        auto& target=next.targets[next.targetCount++];
        target.stableId=slot;
        target.pawn=otherPawn;
        target.scene=scene;
        target.headAddress=headAddress;
        target.team=team;
        target.enemy=team!=localTeam;
        target.visible=false;
        target.modelName=std::move(modelName);
        target.skeleton=skeleton;
    }
    output=next;error.clear();return true;
}

inline bool selectFromAimRuntimeFrame(const AimRuntimeFrame& frame,
    const TargetSelectionPolicy& policy,TargetSelection& output) noexcept {
    std::array<TargetCandidate,kAimRuntimePlayerCap> candidates{};
    for(std::size_t i=0;i<frame.targetCount;++i){
        const auto& source=frame.targets[i];
        candidates[i]={source.stableId,&source.skeleton,true,source.enemy,source.visible};
    }
    return selectBestTarget(frame.eye,frame.view,
        std::span<const TargetCandidate>(candidates.data(),frame.targetCount),policy,output);
}

} // namespace flux::features::aim
