#pragma once
#include "Shared/Types/Settings.h"
#include "Flux_DLL/src/input/KeyGate.h"
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace flux {
enum class RowKind { Boolean, Numeric, Heading, Separator, Save, Load };
enum class RowCapability { Always, Aimbot, AimEnable, AimKey, AimNoSpread, AimNoRecoil, AimFov, AimPlayers, Box, Glow, Health, Armor, PlayerName, Weapon, Resolver, AntiAim, Radar, Tools };
struct MenuRow {
    std::string_view label;
    RowKind kind;
    bool Settings::* boolean = nullptr;
    int Settings::* integer = nullptr;
    int minimum = 0;
    int maximum = 0;
    int indent = 0;
    RowCapability capability = RowCapability::Always;
    bool selectable() const noexcept { return kind != RowKind::Heading && kind != RowKind::Separator; }
};
// Capability flags separate interactive menu controls from gameplay behavior.
// UI-test mode unlocks the options for selection/persistence testing only;
// it does not implement or activate missing gameplay features.
struct MenuCapabilities {
    bool aimbot = false;
    bool aimEnable = false;
    bool aimKey = false;
    bool aimNoSpread = false;
    bool aimNoRecoil = false;
    bool aimFov = false;
    bool aimPlayers = false;
    bool glow = false;
    bool espHealth = false;
    bool espArmor = false;
    bool espName = false;
    bool espWeapon = false;
    bool resolver = false;
    bool antiAim = false;
    bool radar = false;
    static constexpr MenuCapabilities uiTest() noexcept {
        MenuCapabilities c{};
        c.aimbot=true;c.aimEnable=true;c.aimKey=true;
        c.aimNoSpread=true;c.aimNoRecoil=true;
        c.aimFov=true;c.aimPlayers=true;c.glow=true;
        c.espHealth=true;c.espArmor=true;c.espName=true;c.espWeapon=true;
        c.resolver=true;c.antiAim=true;c.radar=true;
        return c;
    }
    static constexpr MenuCapabilities espVisuals() noexcept {
        MenuCapabilities c{};
        c.espHealth=true;c.espArmor=true;c.espName=true;c.espWeapon=true;
        return c;
    }
    static constexpr MenuCapabilities production() noexcept {
        auto c=espVisuals();
        c.aimEnable=true;
        c.aimKey=true;
        // No Spread v1 froze the owner runtime. Keep the persisted row visible
        // but non-interactive in production until the engine CVar path is proven.
        c.aimNoSpread=false;
        c.aimNoRecoil=true;
        c.aimFov=true;
        c.aimPlayers=true;
        return c;
    }
};
const std::array<MenuRow, 34>& menuRows();
std::string formatValue(const MenuRow& row, const Settings& settings);
enum class MenuAction { None, Changed, Save, Load, Shutdown, Visibility };
class MenuModel {
public:
    explicit MenuModel(MenuCapabilities capabilities = {}) : capabilities_(capabilities) {
        // Start on the first available interactive row. Production now starts
        // on the live Aimbot master switch; UI-test mode does the same.
        const Settings defaults{};
        for (std::size_t i = 0; i < menuRows().size(); ++i) {
            if (canSelect(i, defaults)) {
                selected_ = i;
                break;
            }
        }
    }
    MenuAction handle(Key key, Settings& settings);
    bool visible() const noexcept { return visible_; }
    bool shutdownRequested() const noexcept { return shutdown_; }
    std::size_t selected() const noexcept { return selected_; }
    bool enabled(std::size_t rowIndex, const Settings& settings) const noexcept;
    bool canSelect(std::size_t rowIndex, const Settings& settings) const noexcept;
    void setAimPlayersRuntimeLocked(bool locked) noexcept { aimPlayersRuntimeLocked_ = locked; }
    bool aimPlayersRuntimeLocked() const noexcept { return aimPlayersRuntimeLocked_; }
    void setAimPlayersCasualRestricted(bool restricted) noexcept { aimPlayersCasualRestricted_ = restricted; }
    bool aimPlayersCasualRestricted() const noexcept { return aimPlayersCasualRestricted_; }
    void setEspPlayersRuntimeLocked(bool locked) noexcept { espPlayersRuntimeLocked_ = locked; }
    bool espPlayersRuntimeLocked() const noexcept { return espPlayersRuntimeLocked_; }
private:
    // Safe fallback; the constructor chooses the first enabled selectable row.
    std::size_t selected_ = 11;
    // Menu starts hidden in CS2; Insert reveals it.
    bool visible_ = false;
    bool shutdown_ = false;
    bool aimPlayersRuntimeLocked_ = false;
    bool aimPlayersCasualRestricted_ = false;
    bool espPlayersRuntimeLocked_ = false;
    MenuCapabilities capabilities_;
};
}
