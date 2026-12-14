#include "OffsetPreflight.h"

namespace flux::game {
const char* preflightName(PreflightStatus s) noexcept {
    switch(s) {
    case PreflightStatus::MissingValue: return "missing_value";
    case PreflightStatus::ModuleNotObserved: return "module_not_observed";
    case PreflightStatus::ImageSizeUnknown: return "image_size_unknown";
    case PreflightStatus::RvaInImage: return "rva_in_image_unverified";
    case PreflightStatus::RvaOutsideImage: return "rva_outside_image";
    case PreflightStatus::FieldInstanceRequired: return "field_instance_required";
    case PreflightStatus::LayoutConstantAvailable: return "layout_constant_available";
    }
    return "unknown";
}
PreflightResult preflightOffset(const OffsetDefinition& definition,const GameVersion& version) {
    if(!definition.value) return {PreflightStatus::MissingValue,"No researched value; cannot test"};
    if(definition.kind==OffsetKind::FieldOffset) return {
        PreflightStatus::FieldInstanceRequired,
        "Field offset requires an independently validated object instance; range alone proves nothing"
    };
    if(definition.kind==OffsetKind::LayoutConstant) return {
        PreflightStatus::LayoutConstantAvailable,
        "Build-bound layout constant is available; value is not a process address"
    };
    const ModuleInfo* module=version.module(definition.module);
    if(!module) return {PreflightStatus::ModuleNotObserved,"Required game module not observed"};
    if(!module->imageSize) return {PreflightStatus::ImageSizeUnknown,"Observed module image size is unknown"};
    const std::uint64_t rva=*definition.value;
    const std::uint64_t width=typeSize(definition.type);
    if(width==0||rva>=module->imageSize||width>module->imageSize-rva) return {
        PreflightStatus::RvaOutsideImage,"Candidate RVA and declared data width exceed observed module image bounds"
    };
    return {PreflightStatus::RvaInImage,
        "Candidate fits inside observed module image; not proof of correct data or matching game build"};
}
}
