#pragma once
#include "Flux_DLL/src/menu/MenuLayout.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace flux::features {

inline Color healthBarColor(int hp) noexcept {
    const int n=std::clamp(hp,0,100);
    const int r=n<=50?255:(100-n)*255/50;
    const int g=n>=50?255:n*255/50;
    return {static_cast<std::uint8_t>(r),static_cast<std::uint8_t>(g),0,255};
}

inline void appendBarShape(std::vector<DrawCommand>& out,float boxX,float top,float boxWidth,
                           float height,int value,bool left) {
    if(!std::isfinite(boxX)||!std::isfinite(top)||!std::isfinite(boxWidth)||
       !std::isfinite(height)||value<0||value>100||height<8.0f||top<0.0f)return;
    const float x=left?boxX-13.0f:boxX+boxWidth+7.0f;
    if(x<0.0f)return;
    const float fill=height*static_cast<float>(value)/100.0f;
    out.push_back({DrawCommand::Kind::Rectangle,x,top,6.0f,height,{21,21,21,255},{}});
    if(fill>0.0f) {
        const Color color=left?healthBarColor(value):Color{36,156,255,255};
        out.push_back({DrawCommand::Kind::Rectangle,x,top+height-fill,6.0f,fill,color,{}});
    }
}

inline void appendBarValue(std::vector<DrawCommand>& out,float boxX,float top,float boxWidth,
                           int value,bool left,std::uint32_t screenWidth) {
    if(value<0||value>100||top<21.0f)return;
    const float x=left?boxX-10.0f:boxX+boxWidth+10.0f;
    const auto text=std::to_string(value);
    constexpr float scale=0.70f;
    const float tx=x-static_cast<float>(text.size())*kGlyphWidth*scale/2.0f;
    const float right=tx+static_cast<float>(text.size())*kGlyphWidth*scale;
    if(tx<0.0f||right>static_cast<float>(screenWidth))return;
    out.push_back({DrawCommand::Kind::Text,tx,top-21.0f,0,0,kWhite,text,0,0,scale});
}

inline void appendCenteredLabel(std::vector<DrawCommand>& out,float centerX,float y,
                                std::string_view text,std::uint32_t screenWidth,
                                std::uint32_t screenHeight,float scale=0.82f) {
    if(text.empty()||!std::isfinite(centerX)||!std::isfinite(y)||y<0.0f)return;
    const float width=static_cast<float>(text.size())*kGlyphWidth*scale;
    const float x=centerX-width*0.5f;
    if(x<0.0f||x+width>static_cast<float>(screenWidth)||
       y+kGlyphHeight*scale>static_cast<float>(screenHeight))return;
    out.push_back({DrawCommand::Kind::Text,x,y,0,0,kWhite,std::string(text),0,0,scale});
}

inline std::string_view weaponName(std::uint16_t id) noexcept {
    switch(id) {
    case 1:return "DEAGLE";
    case 2:return "DUALIES";
    case 3:return "FIVE-SEVEN";
    case 4:return "GLOCK-18";
    case 7:return "AK-47";
    case 8:return "AUG";
    case 9:return "AWP";
    case 10:return "FAMAS";
    case 11:return "G3SG1";
    case 13:return "GALIL AR";
    case 14:return "M249";
    case 16:return "M4A4";
    case 17:return "MAC-10";
    case 19:return "P90";
    case 23:return "MP5-SD";
    case 24:return "UMP-45";
    case 25:return "XM1014";
    case 26:return "PP-BIZON";
    case 27:return "MAG-7";
    case 28:return "NEGEV";
    case 29:return "SAWED-OFF";
    case 30:return "TEC-9";
    case 31:return "ZEUS";
    case 32:return "P2000";
    case 33:return "MP7";
    case 34:return "MP9";
    case 35:return "NOVA";
    case 36:return "P250";
    case 38:return "SCAR-20";
    case 39:return "SG 553";
    case 40:return "SSG 08";
    case 42:case 59:return "KNIFE";
    case 43:return "FLASHBANG";
    case 44:return "HE GRENADE";
    case 45:return "SMOKE";
    case 46:return "MOLOTOV";
    case 47:return "DECOY";
    case 48:return "INCENDIARY";
    case 49:return "C4";
    case 60:return "M4A1-S";
    case 61:return "USP-S";
    case 63:return "CZ75-AUTO";
    case 64:return "R8 REVOLVER";
    default:return "UNKNOWN";
    }
}

} // namespace flux::features
