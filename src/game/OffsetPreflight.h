#pragma once
#include "Offsets.h"
#include <string>

namespace flux::game {
// Structural checks use published offset metadata and the observed PE image
// bounds only. They NEVER establish that an address has the intended meaning.
enum class PreflightStatus {
    MissingValue, ModuleNotObserved, ImageSizeUnknown,
    RvaInImage, RvaOutsideImage, FieldInstanceRequired, LayoutConstantAvailable
};
const char* preflightName(PreflightStatus) noexcept;
struct PreflightResult {
    PreflightStatus status = PreflightStatus::MissingValue;
    std::string detail;
};
PreflightResult preflightOffset(const OffsetDefinition&, const GameVersion&);
}
