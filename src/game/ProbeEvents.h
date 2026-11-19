#pragma once
// Pure, portable event classification. Never grants OffsetManager verification.
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <utility>

namespace flux::game {
struct ProbeFrame {
    bool pawnAvailable = false;
    std::optional<std::int32_t> health, maxHealth;
    std::optional<unsigned> team, lifeState;
    std::optional<float> speed;
    bool controllerAvailable = false;
};

class ProbeEvents {
public:
    std::vector<std::string> observe(const ProbeFrame& next) {
        std::vector<std::string> events;
        auto emit=[&](std::string message){events.push_back(std::move(message));};
        if (!seen_ || prior_.pawnAvailable!=next.pawnAvailable)
            emit(next.pawnAvailable ? "[EVENT] Local pawn available" : "[EVENT] Local pawn unavailable / transition");
        if (next.pawnAvailable) {
            if (next.team && (!seen_ || !prior_.team || prior_.team!=next.team)) {
                const auto label=[](unsigned t)->std::string {return t==2?"T":t==3?"CT":"transitional/other";};
                if (seen_ && prior_.team)
                    emit("[EVENT] Team: "+label(*prior_.team)+" ("+std::to_string(*prior_.team)+") -> "+label(*next.team)+" ("+std::to_string(*next.team)+")");
                else emit("[STATE] Team: "+label(*next.team)+" ("+std::to_string(*next.team)+")");
            }
            if (next.health) {
                if (!seen_ || !prior_.health) emit("[STATE] Health: "+std::to_string(*next.health));
                else if (*next.health==0 && *prior_.health>0) emit("[EVENT] Player died (HP "+std::to_string(*prior_.health)+" -> 0)");
                else if (*next.health>0 && *prior_.health==0) emit("[EVENT] Player respawned / HP restored to "+std::to_string(*next.health));
                else if (*next.health<*prior_.health && *next.health>0) emit("[EVENT] Damage: "+std::to_string(*prior_.health)+" -> "+std::to_string(*next.health));
                else if (*next.health>*prior_.health) emit("[EVENT] Health increased: "+std::to_string(*prior_.health)+" -> "+std::to_string(*next.health));
            }
            if (next.lifeState && (!seen_ || !prior_.lifeState || next.lifeState!=prior_.lifeState))
                emit("[STATE] LifeState raw="+std::to_string(*next.lifeState)+" (candidate, not verified)");
            if (next.maxHealth && (!seen_ || !prior_.maxHealth || next.maxHealth!=prior_.maxHealth))
                emit("[STATE] MaxHealth="+std::to_string(*next.maxHealth)+" (candidate)");
            if (!seen_ || next.controllerAvailable!=prior_.controllerAvailable)
                emit(next.controllerAvailable?"[STATE] Local controller pointer readable":"[STATE] Local controller pointer unavailable");
            // Debounced movement threshold: avoids reporting tiny physics jitter.
            if (next.speed && std::isfinite(*next.speed)) {
                if (!moving_.has_value()) moving_=(*next.speed>20.0f);
                else if (*moving_ && *next.speed<5.0f) { moving_=false;emit("[EVENT] Movement: stopped"); }
                else if (!*moving_ && *next.speed>20.0f) { moving_=true;emit("[EVENT] Movement: started"); }
            }
        } else moving_.reset();
        prior_=next;seen_=true;
        return events;
    }
private:
    bool seen_=false;
    ProbeFrame prior_{};
    std::optional<bool> moving_;
};
} // namespace flux::game
