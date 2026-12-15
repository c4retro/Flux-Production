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

inline float espGeometryScale(float boxHeight) noexcept {
    if(!std::isfinite(boxHeight))return 0.55f;
    return std::clamp(boxHeight/180.0f,0.55f,1.0f);
}

inline float espScaleProgress(float boxHeight) noexcept {
    return (espGeometryScale(boxHeight)-0.55f)/0.45f;
}

inline float espNameScale(float boxHeight) noexcept {
    return 0.66f+0.20f*espScaleProgress(boxHeight);
}

inline float espWeaponScale(float boxHeight) noexcept {
    return 0.58f+0.16f*espScaleProgress(boxHeight);
}

inline float espBarThickness(float boxHeight) noexcept {
    return 2.8f+2.2f*espScaleProgress(boxHeight);
}

inline float espBarGap(float boxHeight) noexcept {
    return 3.0f+2.0f*espScaleProgress(boxHeight);
}

inline float espLabelGap(float boxHeight) noexcept {
    return 3.0f+2.0f*espScaleProgress(boxHeight);
}

inline bool clipEspBoxToViewport(float& x,float& y,float& width,float& height,
                                 std::uint32_t screenWidth,std::uint32_t screenHeight) noexcept {
    if(!screenWidth||!screenHeight||
       !std::isfinite(x)||!std::isfinite(y)||!std::isfinite(width)||!std::isfinite(height)||
       width<=0.0f||height<=0.0f)return false;

    const float right=x+width;
    const float bottom=y+height;
    const float maxX=static_cast<float>(screenWidth);
    const float maxY=static_cast<float>(screenHeight);
    if(!std::isfinite(right)||!std::isfinite(bottom)||
       right<=0.0f||bottom<=0.0f||x>=maxX||y>=maxY)return false;

    const float clippedX=std::clamp(x,0.0f,maxX);
    const float clippedY=std::clamp(y,0.0f,maxY);
    const float clippedRight=std::clamp(right,0.0f,maxX);
    const float clippedBottom=std::clamp(bottom,0.0f,maxY);
    const float clippedWidth=clippedRight-clippedX;
    const float clippedHeight=clippedBottom-clippedY;
    if(clippedWidth<2.0f||clippedHeight<4.0f)return false;

    x=clippedX;y=clippedY;width=clippedWidth;height=clippedHeight;
    return true;
}

inline void appendBarShape(std::vector<DrawCommand>& out,float boxX,float top,float boxWidth,
                           float height,int value,bool left) {
    if(!std::isfinite(boxX)||!std::isfinite(top)||!std::isfinite(boxWidth)||
       !std::isfinite(height)||value<0||value>100||height<8.0f||top<0.0f)return;

    const float thickness=espBarThickness(height);
    const float gap=espBarGap(height);
    const float x=left?boxX-gap-thickness:boxX+boxWidth+gap;
    if(x<0.0f)return;

    const float fill=height*static_cast<float>(value)/100.0f;
    out.push_back({DrawCommand::Kind::Rectangle,x,top,thickness,height,{21,21,21,255},{}});
    if(fill>0.0f) {
        const Color color=left?healthBarColor(value):Color{36,156,255,255};
        out.push_back({DrawCommand::Kind::Rectangle,x,top+height-fill,thickness,fill,color,{}});
    }
}

inline void appendCenteredLabel(std::vector<DrawCommand>& out,float centerX,float y,
                                std::string_view text,std::uint32_t screenWidth,
                                std::uint32_t screenHeight,float scale=0.82f) {
    if(text.empty()||!std::isfinite(centerX)||!std::isfinite(y)||!std::isfinite(scale)||
       scale<=0.0f||y<0.0f)return;
    const float width=static_cast<float>(text.size())*kGlyphWidth*scale;
    const float x=centerX-width*0.5f;
    if(x<0.0f||x+width>static_cast<float>(screenWidth)||
       y+kGlyphHeight*scale>static_cast<float>(screenHeight))return;
    out.push_back({DrawCommand::Kind::Text,x,y,0,0,kWhite,std::string(text),0,0,scale});
}

enum class WeaponIconKind : std::uint8_t {
    Unknown,
    Pistol,
    LongGun,
    Sniper,
    Grenade,
    Knife,
    Equipment
};

inline WeaponIconKind weaponIconKind(std::uint16_t id) noexcept {
    switch(id) {
    case 1:case 2:case 3:case 4:case 30:case 32:case 36:case 61:case 63:case 64:
        return WeaponIconKind::Pistol;
    case 9:case 11:case 38:case 40:
        return WeaponIconKind::Sniper;
    case 43:case 44:case 45:case 46:case 47:case 48:
        return WeaponIconKind::Grenade;
    case 42:case 59:
        return WeaponIconKind::Knife;
    case 49:case 31:
        return WeaponIconKind::Equipment;
    case 7:case 8:case 10:case 13:case 14:case 16:case 17:case 19:case 23:case 24:
    case 25:case 26:case 27:case 28:case 29:case 33:case 34:case 35:case 39:case 60:
        return WeaponIconKind::LongGun;
    default:
        return WeaponIconKind::Unknown;
    }
}

inline float weaponIconWidth(std::uint16_t id,float scale) noexcept {
    switch(weaponIconKind(id)) {
    case WeaponIconKind::Pistol:return 12.0f*scale;
    case WeaponIconKind::LongGun:return 20.0f*scale;
    case WeaponIconKind::Sniper:return 22.0f*scale;
    case WeaponIconKind::Grenade:return 8.0f*scale;
    case WeaponIconKind::Knife:return 16.0f*scale;
    case WeaponIconKind::Equipment:return 12.0f*scale;
    default:return 0.0f;
    }
}

inline float weaponIconHeight(std::uint16_t id,float scale) noexcept {
    switch(weaponIconKind(id)) {
    case WeaponIconKind::Grenade:return 8.0f*scale;
    case WeaponIconKind::Equipment:return 7.0f*scale;
    case WeaponIconKind::Unknown:return 0.0f;
    default:return 7.0f*scale;
    }
}

inline void appendWeaponIcon(std::vector<DrawCommand>& out,float centerX,float y,
                             std::uint16_t id,float scale,std::uint32_t screenWidth,
                             std::uint32_t screenHeight) {
    const auto kind=weaponIconKind(id);
    if(kind==WeaponIconKind::Unknown||!std::isfinite(centerX)||!std::isfinite(y)||
       !std::isfinite(scale)||scale<=0.0f)return;

    const float width=weaponIconWidth(id,scale);
    const float height=weaponIconHeight(id,scale);
    const float x=centerX-width*0.5f;
    if(x<0.0f||x+width>static_cast<float>(screenWidth)||y<0.0f||
       y+height>static_cast<float>(screenHeight))return;

    const float t=(std::max)(1.0f,1.8f*scale);
    const Color c=kWhite;
    auto part=[&](float px,float py,float pw,float ph){
        if(pw>0.0f&&ph>0.0f)
            out.push_back({DrawCommand::Kind::Rectangle,px,py,pw,ph,c,{}});
    };

    switch(kind) {
    case WeaponIconKind::Pistol:
        part(x,y,width*0.78f,t);
        part(x+width*0.60f,y+t,width*0.20f,height-t);
        part(x+width*0.78f,y,width*0.22f,t*0.55f);
        break;
    case WeaponIconKind::LongGun:
        part(x+width*0.18f,y+height*0.28f,width*0.62f,t);
        part(x,y+height*0.20f,width*0.22f,t*1.35f);
        part(x+width*0.79f,y+height*0.34f,width*0.21f,t*0.55f);
        part(x+width*0.50f,y+height*0.28f,t,height*0.58f);
        break;
    case WeaponIconKind::Sniper:
        part(x+width*0.16f,y+height*0.30f,width*0.66f,t);
        part(x,y+height*0.24f,width*0.20f,t*1.25f);
        part(x+width*0.81f,y+height*0.36f,width*0.19f,t*0.50f);
        part(x+width*0.46f,y+height*0.05f,width*0.18f,t*0.75f);
        part(x+width*0.52f,y+height*0.30f,t,height*0.55f);
        break;
    case WeaponIconKind::Grenade:
        part(x+width*0.16f,y+height*0.22f,width*0.68f,height*0.68f);
        part(x+width*0.45f,y,width*0.30f,height*0.28f);
        break;
    case WeaponIconKind::Knife:
        part(x,y+height*0.40f,width*0.72f,t);
        part(x+width*0.70f,y+height*0.28f,width*0.08f,t*1.8f);
        part(x+width*0.78f,y+height*0.42f,width*0.22f,t*0.72f);
        break;
    case WeaponIconKind::Equipment:
        part(x,y,width,height);
        part(x+width*0.20f,y+height*0.22f,width*0.60f,t);
        part(x+width*0.20f,y+height*0.55f,width*0.60f,t);
        break;
    default:
        break;
    }
}

inline void appendWeaponPresentation(std::vector<DrawCommand>& out,float centerX,float boxBottom,
                                     float boxHeight,std::uint16_t id,std::string_view text,
                                     std::uint32_t screenWidth,std::uint32_t screenHeight) {
    const float textScale=espWeaponScale(boxHeight);
    const float iconScale=0.70f+0.20f*espScaleProgress(boxHeight);
    const float gap=espLabelGap(boxHeight);
    const float iconY=boxBottom+gap;
    const float iconH=weaponIconHeight(id,iconScale);
    appendWeaponIcon(out,centerX,iconY,id,iconScale,screenWidth,screenHeight);
    const float textY=iconY+(iconH>0.0f?iconH+2.0f:0.0f);
    appendCenteredLabel(out,centerX,textY,text,screenWidth,screenHeight,textScale);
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
