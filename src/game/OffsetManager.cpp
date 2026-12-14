#include "OffsetManager.h"
#include "OffsetPreflight.h"
#include <array>

namespace flux::game {
const char* statusName(OffsetStatus s) noexcept {
    switch(s){case OffsetStatus::Verified:return "available_verified";case OffsetStatus::AvailableUnverified:return "available_unverified";case OffsetStatus::Missing:return "missing";case OffsetStatus::Stale:return "stale";case OffsetStatus::InvalidAddress:return "invalid_address";case OffsetStatus::UnsupportedVersion:return "unsupported_version";}return "invalid_status";
}
const OffsetDefinition* OffsetManager::definition(std::string_view name) const {
    for(const auto& d:profile_.offsets) if(d.name==name) return &d;
    return nullptr;
}
OffsetResult OffsetManager::inspect(std::string_view name,const GameContext& context,std::uint64_t object) const {
    const auto* d=definition(name);if(!d||!d->value)return {OffsetStatus::Missing,0,"no researched definition/value"};
    std::string reason;const auto compatibility=compareVersions(profile_.expectedVersion,context.version,reason);
    if(compatibility==Compatibility::Stale)return {OffsetStatus::Stale,0,reason};
    if(compatibility==Compatibility::Unsupported)return {OffsetStatus::UnsupportedVersion,0,reason};
    if(compatibility==Compatibility::Unbound){
        // Unbound public research is never sufficient for a verified address.
        // But a candidate *outside* the live module image is provably unusable
        // for this installed image and should not appear as merely unverified.
        const auto structural=preflightOffset(*d,context.version);
        if(structural.status==PreflightStatus::RvaOutsideImage)
            return {OffsetStatus::InvalidAddress,0,structural.detail};
        return {OffsetStatus::AvailableUnverified,0,reason+"; "+structural.detail};
    }
    if(d->kind==OffsetKind::LayoutConstant)return {OffsetStatus::AvailableUnverified,0,"build-bound layout constant; not a process address"};
    const auto* module=context.version.module(d->module);
    if(!module||!userAddress(module->base,static_cast<std::size_t>(module->imageSize)))return {OffsetStatus::InvalidAddress,0,"module base/image bounds invalid"};
    const auto width=typeSize(d->type);std::uint64_t address=0;
    if(d->kind==OffsetKind::ModuleRva){
        if(*d->value>=module->imageSize || width>module->imageSize-*d->value || !checkedAdd(module->base,*d->value,address))return {OffsetStatus::InvalidAddress,0,"RVA outside module image"};
    }else{
        if(!object)return {OffsetStatus::AvailableUnverified,0,"field definition needs a verified structure instance"};
        if(!checkedAdd(object,*d->value,address))return {OffsetStatus::InvalidAddress,0,"field address overflow"};
    }
    if(!context.memory||!userAddress(address,width)||!context.memory->readable(address,width))return {OffsetStatus::InvalidAddress,0,"resolved bytes are unavailable, guarded or unreadable"};
    const auto proof=proofs_.find(name);
    if(proof==proofs_.end()||proof->second.identity!=context.version.identity()||proof->second.address!=address)return {OffsetStatus::AvailableUnverified,0,"no local semantic proof for this build and instance"};
    std::array<std::byte,64> bytes{};const auto view=std::span(bytes).first(width);
    if(!context.memory->read(address,view))return {OffsetStatus::InvalidAddress,0,"read failed after region validation"};
    try{if(!proof->second.verify(view))return {OffsetStatus::AvailableUnverified,0,"semantic verification no longer passes"};}
    catch(...){return {OffsetStatus::AvailableUnverified,0,"semantic verifier failed"};}
    return {OffsetStatus::Verified,address,proof->second.evidence};
}
bool OffsetManager::verify(std::string_view name,const GameContext& context,std::uint64_t object,SemanticVerifier verifier,std::string evidence,std::string& error){
    std::string reason;if(compareVersions(profile_.expectedVersion,context.version,reason)!=Compatibility::Exact){error=reason;return false;}
    const auto* d=definition(name);if(!d||!d->value||!verifier||evidence.empty()){error="definition, semantic verifier and local evidence required";return false;}
    if(d->kind==OffsetKind::LayoutConstant){error="layout constants are values, not verifiable process addresses";return false;}
    // Use the same resolver and region checks without treating an existing proof
    // as approval for a different object or replacement profile.
    const auto* module=context.version.module(d->module);std::uint64_t address=0;const auto width=typeSize(d->type);
    if(!module||!context.memory||!userAddress(module->base,static_cast<std::size_t>(module->imageSize))){error="module/memory unavailable or invalid";return false;}
    if(d->kind==OffsetKind::ModuleRva){if(*d->value>=module->imageSize||width>module->imageSize-*d->value||!checkedAdd(module->base,*d->value,address)){error="RVA outside image";return false;}}
    else if(!object||!checkedAdd(object,*d->value,address)){error="invalid structure base";return false;}
    std::array<std::byte,64> bytes{};const auto view=std::span(bytes).first(width);
    if(!userAddress(address,width)||!context.memory->readable(address,width)||!context.memory->read(address,view)){error="resolved data unreadable";return false;}
    try{if(!verifier(view)){error="semantic verification rejected data";return false;}}catch(...){error="semantic verifier threw";return false;}
    proofs_.insert_or_assign(std::string(name),Proof{context.version.identity(),std::move(evidence),address,std::move(verifier)});error.clear();return true;
}
std::optional<std::uint64_t> OffsetManager::validatedAddress(std::string_view name,const GameContext& context,std::uint64_t object) const{
    const auto result=inspect(name,context,object);if(result.status!=OffsetStatus::Verified)return std::nullopt;return result.address;
}
std::optional<std::uint64_t> OffsetManager::layoutConstant(std::string_view name,const GameContext& context,std::string& reason) const{
    const auto* d=definition(name);
    if(!d||d->kind!=OffsetKind::LayoutConstant||!d->value){reason="layout constant missing";return std::nullopt;}
    const auto compatibility=compareVersions(profile_.expectedVersion,context.version,reason);
    if(compatibility!=Compatibility::Exact)return std::nullopt;
    reason.clear();
    return d->value;
}
}
