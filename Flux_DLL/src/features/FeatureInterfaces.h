#pragma once
#include "Shared/Types/Settings.h"
#include <span>
#include <string_view>

namespace flux::features {
struct Point { float x, y, z; };
struct Target { Point position; int health; std::string_view weapon; };
struct SimulationFrame { float seconds; std::span<const Target> targets; };
// Deliberately inert extension contracts. No process access, hooks or actors.
class AimController {
public:
    virtual ~AimController() = default;
    virtual void simulate(const Settings&, const SimulationFrame&) = 0;
};
class VisualizationController {
public:
    virtual ~VisualizationController() = default;
    virtual void prepare(const Settings&, std::span<const Target>) = 0;
};
class NavigationController {
public:
    virtual ~NavigationController() = default;
    virtual void simulate(const Settings&, float seconds) = 0;
};
}
