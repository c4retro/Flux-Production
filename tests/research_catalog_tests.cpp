#include "src/game/ResearchFieldCatalog.h"
#include "src/game/BoneResearchMath.h"
#include <array>
#include <cassert>
#include <set>
#include <string>
#include <tuple>
#include <iostream>
int main(){
    using namespace flux::game::research;
    static_assert(kResearchTargets.size()==99);
    static_assert(kBonePointerScanMaxOffset==0x180);
    static_assert(kBonePointerScanStep==8);
    static_assert(kBonePointerScanPeriodSamples==20);
    static_assert(kBoneTransformPreviewLimit<=24);
    std::set<std::tuple<std::string,std::string,std::string>> unique;
    std::set<std::string> features;
    bool hasBone=false,hasGround=false,hasESP=false;
    for(const auto& target:kResearchTargets){
        auto key=std::make_tuple(std::string(target.feature),std::string(target.module),std::string(target.name));
        assert(unique.insert(key).second);
        features.emplace(target.feature);
        if(target.name=="CModelState.bone_array"&&target.required)hasBone=true;
        if(target.name=="C_BaseEntity.m_fFlags")hasGround=true;
        if(target.name=="dwViewMatrix")hasESP=true;
        assert(target.schemaField==(target.name.find('.')!=std::string_view::npos));
    }
    assert(features.size()==13&&hasBone&&hasGround&&hasESP);
    std::array<std::array<float,3>,8> good{};
    for(std::size_t i=0;i<good.size();++i){
        good[i]={100.f+static_cast<float>(i),200.f+static_cast<float>(i),80.f+static_cast<float>(i)};
    }
    const auto yes=scoreBoneTranslations(good,{100.f,200.f,80.f});
    assert(yes.plausible&&yes.distinct==8&&yes.nearWorldOrigin==8);
    std::array<std::array<float,3>,8> zero{};
    assert(!scoreBoneTranslations(zero,{100.f,200.f,80.f}).plausible);
    std::array<std::array<float,3>,8> distant{};
    for(std::size_t i=0;i<distant.size();++i)
        distant[i]={10000.f+static_cast<float>(i),20000.f+static_cast<float>(i),30000.f};
    assert(!scoreBoneTranslations(distant,{100.f,200.f,80.f}).plausible);
    std::cout<<"PASS 99 targets / 13 groups / bounded unverified bone candidate math\n";
}
