#pragma once
#include "Offsets.h"
#include "GameContext.h"
#include <functional>
#include <map>

namespace flux::game {
enum class OffsetStatus { Verified, AvailableUnverified, Missing, Stale, InvalidAddress, UnsupportedVersion };
const char* statusName(OffsetStatus) noexcept;
struct OffsetResult { OffsetStatus status; std::uint64_t address=0; std::string reason; };
using SemanticVerifier=std::function<bool(std::span<const std::byte>)>;
class OffsetManager {
public:
    explicit OffsetManager(OffsetProfile profile):profile_(std::move(profile)){}
    const OffsetProfile& profile() const noexcept{return profile_;}
    void replaceProfile(OffsetProfile profile){profile_=std::move(profile);proofs_.clear();}
    OffsetResult inspect(std::string_view name,const GameContext&,std::uint64_t object=0) const;
    // Only a successful local read + caller-supplied semantic test for an exact
    // build creates a proof. A public listing or JSON 'verified' claim cannot.
    bool verify(std::string_view name,const GameContext&,std::uint64_t object,
        SemanticVerifier verifier,std::string evidence,std::string& error);
    std::optional<std::uint64_t> validatedAddress(std::string_view name,const GameContext&,std::uint64_t object=0) const;
    std::optional<std::uint64_t> layoutConstant(std::string_view name,const GameContext&,std::string& reason) const;
private:
    const OffsetDefinition* definition(std::string_view name) const;
    struct Proof{std::string identity,evidence;std::uint64_t address;SemanticVerifier verify;};
    OffsetProfile profile_;std::map<std::string,Proof,std::less<>> proofs_;
};
}
