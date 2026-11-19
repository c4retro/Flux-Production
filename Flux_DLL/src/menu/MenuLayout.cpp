#include "MenuLayout.h"
#include <algorithm>
namespace flux {
MenuTheme themeFor(int accentColor) noexcept {
    switch(accentColor) {
    case 1:return {{238,71,78,255},{155,75,80,225}};
    case 2:return {{83,166,245,255},{65,120,180,225}};
    case 3:return {{61,222,152,255},{45,135,95,225}};
    case 4:return {{191,131,250,255},{115,80,160,225}};
    case 5:return {{255,202,92,255},{150,115,60,225}};
    case 6:return {{75,221,232,255},{40,140,150,225}};
    default:return {{250,250,250,255},{155,155,155,235}};
    }
}
std::vector<DrawCommand> buildMenuLayout(const MenuModel& menu,const Settings& settings,bool savedProfile) {
    std::vector<DrawCommand> list;
    if (!menu.visible()) return list;
    constexpr float x=40,y=34,w=376,header=68,rowH=24,separatorH=12,footer=26;
    const auto& rows=menuRows();
    const std::size_t separatorCount = static_cast<std::size_t>(std::count_if(
        rows.begin(), rows.end(), [](const MenuRow& row) {
            return row.kind == RowKind::Separator;
        }));
    const float h=header+static_cast<float>(rows.size()-separatorCount)*rowH
        +static_cast<float>(separatorCount)*separatorH+footer;
    const auto theme=themeFor(settings.accentColor);
    auto rect=[&](float a,float b,float c,float d,Color color){list.push_back({DrawCommand::Kind::Rectangle,a,b,c,d,color,{}});};
    auto txt=[&](float a,float b,std::string value,Color color=kWhite,float scale=1.0f){list.push_back({DrawCommand::Kind::Text,a,b,0,0,color,std::move(value),0,0,scale});};
    list.push_back({DrawCommand::Kind::RoundedFill,x,y,w,h,kBackground,{},16});
    list.push_back({DrawCommand::Kind::RoundedOutline,x,y,w,h,theme.border,{},16,3});
    txt(x+106,y+14,"FLUX",kWhite,1.45f);
    txt(x+191,y+21,std::string(kMenuVersion),kWhite,0.95f);
    rect(x+22,y+58,w-44,3,theme.border);
    float nextTop=y+header;
    for(size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i];
        const float top=nextTop;
        nextTop+=(row.kind==RowKind::Separator ? separatorH : rowH);
        const bool enabled=menu.enabled(i,settings);
        if(i==menu.selected() && menu.canSelect(i,settings)) {
            list.push_back({DrawCommand::Kind::RoundedFill,x+14,top-1,w-28,rowH,theme.selection,{},5});
            list.push_back({DrawCommand::Kind::RoundedOutline,x+14,top-1,w-28,rowH,theme.border,{},5,1});
        }
        if(row.kind==RowKind::Separator) continue;
        const Color color=enabled?kWhite:kDisabledText;
        // Keep all option labels on one baseline and reserve a clean value column.
        // Right alignment is based on the same fixed glyph advance as the renderer.
        const float textY=top+2.0f;
        txt(x+24+static_cast<float>(row.indent)*24,textY,std::string(row.label),color);
        auto value=formatValue(row,settings);
        if(!value.empty()) {
            const float valueRight=x+w-24;
            txt(valueRight-static_cast<float>(value.size())*kGlyphWidth,textY,value,color);
        }
        if(row.kind==RowKind::Save) {
            const Color dot=savedProfile?kSavedDot:kUnsavedDot;
            list.push_back({DrawCommand::Kind::RoundedFill,x+w-24,top+7,10,10,dot,{},5});
        }
    }
    return list;
}
}
