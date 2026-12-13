#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace flux::features {
inline char skittlesAsciiLower(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
inline bool skittlesContainsInsensitive(std::string_view haystack,std::string_view needle) noexcept {
    if(needle.empty()||needle.size()>haystack.size())return false;
    for(std::size_t i=0;i+needle.size()<=haystack.size();++i){
        bool same=true;
        for(std::size_t j=0;j<needle.size();++j)
            if(skittlesAsciiLower(haystack[i+j])!=skittlesAsciiLower(needle[j])){same=false;break;}
        if(same)return true;
    }
    return false;
}
inline bool skittlesWorldMaterial(std::string_view name) noexcept {
    if(name.empty()||name.find('/')==std::string_view::npos)return false;
    static constexpr std::array<std::string_view,20> excluded{{
        "characters/","agents/","models/player","player/","weapons/","viewmodel",
        "arms/","hands/","gloves/","panorama/","vgui/","hud/","scope/","crosshair",
        "particle","effects/","smoke","skybox","sky/","dev/"
    }};
    for(auto token:excluded)if(skittlesContainsInsensitive(name,token))return false;
    return true;
}
inline std::array<float,3> skittlesTintFor(std::string_view name) noexcept {
    static constexpr std::array<std::array<float,3>,7> palette{{
        {{1.00f,0.72f,0.74f}},{{1.00f,0.82f,0.68f}},{{0.95f,0.93f,0.69f}},
        {{0.72f,0.91f,0.74f}},{{0.69f,0.84f,0.98f}},{{0.80f,0.74f,0.96f}},
        {{0.98f,0.72f,0.88f}}
    }};
    std::uint32_t hash=2166136261u;
    for(char c:name){hash^=static_cast<std::uint8_t>(skittlesAsciiLower(c));hash*=16777619u;}
    return palette[hash%palette.size()];
}
}
