#pragma once

#include <filesystem>
#include <memory>

namespace flux::win {
class Logger;
}

namespace flux::features::aim {

// Public entry point for the production aimbot category. The implementation is
// kept in Aimbot.cpp so runtime logic does not live in a monolithic header.
class Aimbot {
public:
    explicit Aimbot(const std::filesystem::path& offsetPath) noexcept;
    ~Aimbot();

    Aimbot(const Aimbot&) = delete;
    Aimbot& operator=(const Aimbot&) = delete;
    Aimbot(Aimbot&&) = delete;
    Aimbot& operator=(Aimbot&&) = delete;

    void setShotTimelineEnabled(bool enabled) noexcept;
    bool shotTimelineEnabled() const noexcept;

    void tick(
        bool enabled,
        bool focused,
        bool menuVisible,
        bool activationHeld,
        bool noRecoil,
        int acquisitionFovDegrees,
        int aimPlayersMode,
        flux::win::Logger& log) noexcept;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace flux::features::aim
