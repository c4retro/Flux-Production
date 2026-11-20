#pragma once
// Pure, bounded geometry filters for *candidate* bone-array layouts.
// A plausible result NEVER verifies a bone name, pointer offset or coordinate space.
#include <array>
#include <cmath>
#include <cstddef>

namespace flux::game::research {
struct BoneHypothesisScore {
    std::size_t finite = 0;
    std::size_t distinct = 0;
    std::size_t nearWorldOrigin = 0;
    std::size_t nearLocalOrigin = 0;
    bool plausible = false;
};
inline BoneHypothesisScore scoreBoneTranslations(
        const std::array<std::array<float,3>,8>& points,
        const std::array<float,3>& pawnOrigin) noexcept {
    BoneHypothesisScore s;
    std::array<std::array<float,3>,8> unique{};
    for(const auto& point:points){
        bool finite=true;
        for(float v:point)if(!std::isfinite(v)||std::abs(v)>100000.f)finite=false;
        if(!finite)continue;
        ++s.finite;
        const auto dist2=[](const auto& a,const auto& b){
            const double x=static_cast<double>(a[0])-b[0];
            const double y=static_cast<double>(a[1])-b[1];
            const double z=static_cast<double>(a[2])-b[2];
            return x*x+y*y+z*z;
        };
        if(dist2(point,pawnOrigin)<512.0*512.0)++s.nearWorldOrigin;
        if(dist2(point,std::array<float,3>{0,0,0})<512.0*512.0)++s.nearLocalOrigin;
        bool repeated=false;
        for(std::size_t j=0;j<s.distinct;++j){
            if(dist2(point,unique[j])<0.25){repeated=true;break;}
        }
        if(!repeated && s.distinct<unique.size())unique[s.distinct++]=point;
    }
    s.plausible=s.finite>=6 && s.distinct>=3 &&
        (s.nearWorldOrigin>=6 || s.nearLocalOrigin>=6);
    return s;
}
} // namespace flux::game::research
