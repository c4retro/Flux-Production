#include "AimGameModeProbe.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <span>
#include <string>
#include <utility>

namespace flux::features::aim {
namespace {
std::atomic<bool> gGameModeProbeEnabled{false};
std::atomic<std::uint64_t> gGameModeProbeToggleGeneration{0};
constexpr auto kRefresh = std::chrono::milliseconds{250};
constexpr Color kPanel{0,0,0,205};
constexpr Color kText{255,255,255,255};

struct RttiCompleteObjectLocator64 {
    std::uint32_t signature=0;
    std::uint32_t objectOffset=0;
    std::uint32_t constructorDisplacement=0;
    std::uint32_t typeDescriptorRva=0;
    std::uint32_t classDescriptorRva=0;
    std::uint32_t selfRva=0;
};

void appendStatus(std::vector<DrawCommand>& out,std::uint32_t width,std::string text) {
    constexpr float x=18.0f,y=126.0f,h=22.0f,scale=0.62f;
    if(text.size()>170) text.resize(170);
    const float maxWidth=(std::max)(120.0f,static_cast<float>(width)-36.0f);
    const float w=(std::min)(maxWidth,static_cast<float>(text.size())*kGlyphWidth*scale+16.0f);
    out.push_back({DrawCommand::Kind::Rectangle,x,y,w,h,kPanel,{}});
    out.push_back({DrawCommand::Kind::Text,x+8.0f,y+3.0f,0,0,kText,std::move(text),0,0,scale});
}

std::string hexRva(std::uint64_t value) {
    char buffer[32]{};
    std::snprintf(buffer,sizeof(buffer),"0x%llX",
        static_cast<unsigned long long>(value));
    return buffer;
}

std::string classifyRttiLabel(const std::string& name) {
    if(name.find("CCSGameModeRules_Deathmatch")!=std::string::npos)
        return "DEATHMATCH";
    if(name.find("CCSGameModeRules_ArmsRace")!=std::string::npos)
        return "ARMSRACE";
    if(name.find("CCSGameModeRules_Noop")!=std::string::npos)
        return "NOOP";
    if(name.find("CCSGameModeRules")!=std::string::npos)
        return "BASE";
    return "UNKNOWN";
}
} // namespace

bool aimGameModeProbeEnabled() noexcept {
    return gGameModeProbeEnabled.load(std::memory_order_acquire);
}

void setAimGameModeProbeEnabled(bool enabled) noexcept {
    const bool previous=gGameModeProbeEnabled.exchange(enabled,std::memory_order_acq_rel);
    if(previous!=enabled)
        gGameModeProbeToggleGeneration.fetch_add(1,std::memory_order_acq_rel);
}

AimGameModeProbe::AimGameModeProbe(const std::filesystem::path& offsetPath) noexcept {
    try {
        std::string error;
        if(!game::loadOffsets(offsetPath,profile_,error)) {
            status_="MODE PROBE / offsets profile unavailable";
            state_=State::Rejected;
            return;
        }
        const auto* rules=aimOffset(profile_,"dwGameRules",game::OffsetKind::ModuleRva);
        const auto* mode=aimOffset(
            profile_,"C_CSGameRules.m_pGameModeRules",game::OffsetKind::FieldOffset);
        if(!rules || !rules->value || !*rules->value ||
           !mode || !mode->value || !*mode->value) {
            status_="MODE PROBE / requires generated 84-entry mode profile";
            state_=State::Rejected;
            return;
        }
        gameRulesOffset_=*rules->value;
        modeRulesOffset_=*mode->value;
        expectedVersion_=profile_.expectedVersion;
        status_="MODE PROBE / initializing";
        state_=State::Idle;
    } catch (...) {
        status_="MODE PROBE / initialization rejected";
        state_=State::Rejected;
    }
}

void AimGameModeProbe::resetForToggle() noexcept {
    lastRefresh_={};
    status_="MODE PROBE / reading game-mode rules";
}

void AimGameModeProbe::initialize() noexcept {
    if(state_!=State::Idle) return;
    try {
        const auto installed=game::inspectInstalledGame(GetCurrentProcessId());
        std::string reason;
        const auto* client=installed.version.module("client.dll");
        if(!client ||
           game::compareVersions(expectedVersion_,installed.version,reason)!=game::Compatibility::Exact ||
           !game::userAddress(client->base,static_cast<std::size_t>(client->imageSize))) {
            status_="MODE PROBE / exact build mismatch";
            policy_=AimGameModePolicy::Unknown;
            state_=State::Rejected;
            return;
        }
        clientBase_=client->base;
        clientSize_=client->imageSize;
        memory_=std::make_unique<game::WindowsReadOnlyMemory>(GetCurrentProcessId());
        status_="MODE PROBE / ready";
        state_=State::Ready;
    } catch (...) {
        memory_.reset();
        policy_=AimGameModePolicy::Unknown;
        status_="MODE PROBE / initialization failed";
        state_=State::Rejected;
    }
}

bool AimGameModeProbe::inClientImage(
    std::uint64_t address,std::size_t size) const noexcept {
    if(!clientBase_ || !clientSize_ || !game::userAddress(address,size))
        return false;
    std::uint64_t end=0;
    return game::checkedAdd(clientBase_,clientSize_,end) &&
        address>=clientBase_ && address<=end && size<=end-address;
}

bool AimGameModeProbe::rttiNameFromVtable(
    std::uint64_t vtable,std::string& name) const noexcept {
    if(!memory_ || !inClientImage(vtable,sizeof(std::uint64_t)) ||
       vtable<clientBase_+sizeof(std::uint64_t))
        return false;

    std::uint64_t locatorAddress=0;
    if(!memory_->read(
            vtable-sizeof(std::uint64_t),
            std::as_writable_bytes(std::span<std::uint64_t>(&locatorAddress,1))) ||
       !inClientImage(locatorAddress,sizeof(RttiCompleteObjectLocator64)))
        return false;

    RttiCompleteObjectLocator64 locator{};
    if(!memory_->read(
            locatorAddress,
            std::as_writable_bytes(std::span<RttiCompleteObjectLocator64>(&locator,1))) ||
       locator.signature!=1)
        return false;

    std::uint64_t typeDescriptor=0;
    if(!game::checkedAdd(clientBase_,locator.typeDescriptorRva,typeDescriptor) ||
       !inClientImage(typeDescriptor,16+128))
        return false;

    std::array<std::byte,128> raw{};
    if(!memory_->read(typeDescriptor+16,raw))
        return false;

    std::string next;
    next.reserve(96);
    for(const auto byte:raw) {
        const auto ch=static_cast<unsigned char>(byte);
        if(ch==0) {
            if(next.empty()) return false;
            name=std::move(next);
            return true;
        }
        if(ch<0x20 || ch>0x7e) return false;
        next.push_back(static_cast<char>(ch));
    }
    return false;
}

bool AimGameModeProbe::refresh() noexcept {
    if(!memory_) return false;

    std::uint64_t gameRules=0;
    if(!aimRead(*memory_,clientBase_,gameRulesOffset_,gameRules) ||
       !aimPointerOkay(*memory_,gameRules)) {
        policy_=AimGameModePolicy::Unknown;
        status_="MODE PROBE / waiting for game rules";
        return false;
    }

    std::uint64_t modeRules=0;
    if(!aimRead(*memory_,gameRules,modeRulesOffset_,modeRules) ||
       !aimPointerOkay(*memory_,modeRules)) {
        policy_=AimGameModePolicy::Unknown;
        status_="MODE PROBE / mode-rules object unavailable";
        return false;
    }

    std::uint64_t vtable=0;
    if(!memory_->read(
            modeRules,
            std::as_writable_bytes(std::span<std::uint64_t>(&vtable,1))) ||
       !inClientImage(vtable,sizeof(std::uint64_t))) {
        policy_=AimGameModePolicy::Unknown;
        status_="MODE PROBE / mode-rules vtable rejected";
        return false;
    }

    std::string rtti;
    const bool haveRtti=rttiNameFromVtable(vtable,rtti);
    policy_=haveRtti ? classifyAimGameModeRtti(rtti) : AimGameModePolicy::Unknown;
    const auto vtableRva=vtable-clientBase_;
    status_="MODE PROBE / CLASS="+(haveRtti?classifyRttiLabel(rtti):std::string("UNKNOWN"))+
        " VTABLE_RVA="+hexRva(vtableRva)+
        " RTTI="+(haveRtti?rtti:std::string("unavailable"));
    return true;
}

void AimGameModeProbe::poll() noexcept {
    try {
        if(state_==State::Idle) initialize();
        const auto now=std::chrono::steady_clock::now();
        if(state_==State::Ready &&
           (lastRefresh_.time_since_epoch().count()==0 || now-lastRefresh_>=kRefresh)) {
            lastRefresh_=now;
            refresh();
        }
    } catch (...) {
        policy_=AimGameModePolicy::Unknown;
        status_="MODE PROBE / runtime exception";
    }
}

AimGameModePolicy AimGameModeProbe::policy() noexcept {
    poll();
    return policy_;
}

std::vector<DrawCommand> AimGameModeProbe::draw(
    std::uint32_t width,
    std::uint32_t height) noexcept {
    try {
        if(!width || !height) return {};
        const auto generation=gGameModeProbeToggleGeneration.load(std::memory_order_acquire);
        if(observedToggleGeneration_!=generation) {
            observedToggleGeneration_=generation;
            resetForToggle();
        }
        if(!aimGameModeProbeEnabled()) return {};
        poll();
        std::vector<DrawCommand> out;
        appendStatus(out,width,status_);
        return out;
    } catch (...) {
        status_="MODE PROBE / runtime exception";
        std::vector<DrawCommand> out;
        appendStatus(out,width,status_);
        return out;
    }
}

} // namespace flux::features::aim
