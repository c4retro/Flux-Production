#pragma once
#include "Shared/Windows/Support.h"

#include <cstdint>
#include <unordered_map>

namespace flux::features {
class Skittles {
public:
    Skittles() = default;
    ~Skittles();

    Skittles(const Skittles&) = delete;
    Skittles& operator=(const Skittles&) = delete;

    void tick(bool enabled, flux::win::Logger& log) noexcept;
    void reset() noexcept;

private:
    struct Snapshot {
        float* parameter = nullptr;
        float authored[4]{1.0f,1.0f,1.0f,1.0f};
        float applied[4]{1.0f,1.0f,1.0f,1.0f};
    };

    bool resolve(flux::win::Logger& log) noexcept;
    bool materialCount(std::uint64_t& count) noexcept;
    bool apply(flux::win::Logger& log) noexcept;
    bool restore(flux::win::Logger* log) noexcept;

    void* resourceSystem_ = nullptr;
    void* getMaterials_ = nullptr;
    void* findParameter_ = nullptr;
    void* updateMaterial_ = nullptr;

    std::unordered_map<void*, Snapshot> snapshots_;

    bool requested_ = false;
    bool resolved_ = false;
    bool resolveFailureLogged_ = false;
    std::uint64_t observedCount_ = 0;
    ULONGLONG stableSinceMs_ = 0;
    ULONGLONG nextCountCheckMs_ = 0;
    ULONGLONG lastApplyMs_ = 0;
    ULONGLONG nextResolveMs_ = 0;
};
}
