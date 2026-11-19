#pragma once
#include "Shared/Types/Settings.h"
#include <optional>

namespace flux {
// An on-screen Save indicator is green only if current settings equal a
// successfully loaded or saved profile. Missing/rejected files start red.
class SaveState {
public:
    void markPersisted(const Settings& settings) { persisted_ = settings; }
    void clear() noexcept { persisted_.reset(); }
    [[nodiscard]] bool isSaved(const Settings& current) const noexcept {
        return persisted_.has_value() && *persisted_ == current;
    }
private:
    std::optional<Settings> persisted_;
};
}
