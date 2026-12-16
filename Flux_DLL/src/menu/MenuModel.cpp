#include "MenuModel.h"
#include <algorithm>
#include <array>

namespace flux {
const std::array<MenuRow, 34>& menuRows() {
    static constexpr std::array<MenuRow, 34> rows{{
        {"Aimbot", RowKind::Boolean, &Settings::aimEnabled, nullptr, 0, 0, 0, RowCapability::AimEnable},
        {"Bone", RowKind::Numeric, nullptr, &Settings::boneTarget,
         kMinBoneTarget, kMaxBoneTarget, 1, RowCapability::Aimbot},
        {"Aim Key", RowKind::Numeric, nullptr, &Settings::aimKey,
         kMinAimKey, kMaxAimKey, 1, RowCapability::AimKey},
        {"Auto Fire", RowKind::Boolean, &Settings::autoFire, nullptr, 0, 0, 1, RowCapability::Aimbot},
        {"Triggerbot", RowKind::Boolean, &Settings::triggerbot, nullptr, 0, 0, 1, RowCapability::Aimbot},
        {"No Spread", RowKind::Boolean, &Settings::noSpread, nullptr, 0, 0, 1, RowCapability::AimNoSpread},
        {"No Recoil", RowKind::Boolean, &Settings::noRecoil, nullptr, 0, 0, 1, RowCapability::AimNoRecoil},
        {"FOV", RowKind::Numeric, nullptr, &Settings::fov, kMinAimFov, kMaxAimFov, 1, RowCapability::AimFov},
        {"Team Select", RowKind::Numeric, nullptr, &Settings::aimPlayers,
         kMinAimPlayers, kMaxAimPlayers, 1, RowCapability::AimPlayers},
        {"Smoothing", RowKind::Numeric, nullptr, &Settings::smoothing,
         kMinSmoothing, kMaxSmoothing, 1, RowCapability::Aimbot},
        {"", RowKind::Separator},
        {"ESP", RowKind::Heading, nullptr, nullptr, 0, 0, 0, RowCapability::Box},
        {"Box", RowKind::Boolean, &Settings::box, nullptr, 0, 0, 1, RowCapability::Box},
        {"X-Ray", RowKind::Boolean, &Settings::xray, nullptr, 0, 0, 1, RowCapability::Glow},
        {"Glow", RowKind::Boolean, &Settings::glow, nullptr, 0, 0, 1, RowCapability::Glow},
        {"Health", RowKind::Boolean, &Settings::health, nullptr, 0, 0, 1, RowCapability::Health},
        {"Armor", RowKind::Boolean, &Settings::armor, nullptr, 0, 0, 1, RowCapability::Armor},
        {"Player Name", RowKind::Boolean, &Settings::playerName, nullptr,
         0, 0, 1, RowCapability::PlayerName},
        {"Weapon", RowKind::Boolean, &Settings::weapon, nullptr, 0, 0, 1, RowCapability::Weapon},
        // The seventh value is visual indentation, not a numeric adjustment step.
        {"Range", RowKind::Numeric, nullptr, &Settings::espRange, 0, 5000, 1, RowCapability::Glow},
        {"Players", RowKind::Numeric, nullptr, &Settings::espPlayers, 0, 2, 1, RowCapability::Box},
        {"", RowKind::Separator},
        {"Tools", RowKind::Heading, nullptr, nullptr, 0, 0, 0, RowCapability::Tools},
        {"Radar", RowKind::Boolean, &Settings::radar, nullptr, 0, 0, 1, RowCapability::Radar},
        {"Anti-Aim", RowKind::Boolean, &Settings::antiAim, nullptr, 0, 0, 1, RowCapability::AntiAim},
        {"Resolver", RowKind::Boolean, &Settings::resolver, nullptr, 0, 0, 1, RowCapability::Resolver},
        {"", RowKind::Separator},
        {"Misc", RowKind::Heading},
        {"Bunny Hop", RowKind::Boolean, &Settings::bunnyHop, nullptr, 0, 0, 1},
        {"Skittles", RowKind::Boolean, &Settings::skittles, nullptr, 0, 0, 1},
        {"No Flash", RowKind::Boolean, &Settings::noFlash, nullptr, 0, 0, 1},
        {"No Smoke", RowKind::Boolean, &Settings::noSmoke, nullptr, 0, 0, 1},
        {"Save", RowKind::Save, nullptr, nullptr, 0, 0, 1},
        {"Load", RowKind::Load, nullptr, nullptr, 0, 0, 1}
    }};
    return rows;
}

std::string formatValue(const MenuRow& row, const Settings& settings) {
    if (row.boolean) return settings.*(row.boolean) ? "1" : "0";
    if (!row.integer) return {};
    if (row.integer == &Settings::aimPlayers) {
        static constexpr std::array<std::string_view, 3> names{
            "ENEMY", "ALL", "TEAM"
        };
        const auto index = static_cast<std::size_t>(
            std::clamp(settings.aimPlayers, kMinAimPlayers, kMaxAimPlayers));
        return std::string(names[index]);
    }
    if (row.integer == &Settings::espPlayers) {
        static constexpr std::array<std::string_view, 3> names{
            "ALL", "ENEMY", "TEAM"
        };
        const auto index = static_cast<std::size_t>(
            std::clamp(settings.espPlayers, 0, 2));
        return std::string(names[index]);
    }
    if (row.integer == &Settings::accentColor) {
        static constexpr std::array<std::string_view, 7> names{
            "WHITE", "RED", "BLUE", "GREEN", "PURPLE", "GOLD", "CYAN"
        };
        const int index = settings.accentColor;
        if (index < kMinAccent || index > kMaxAccent) return "?";
        return std::string(names[static_cast<std::size_t>(index)]);
    }
    if (row.integer == &Settings::aimKey) {
        static constexpr std::array<std::string_view, 3> names{
            "LMB", "MMB", "CTRL"
        };
        const int index = settings.aimKey;
        if (index < kMinAimKey || index > kMaxAimKey) return "?";
        return std::string(names[static_cast<std::size_t>(index)]);
    }
    if (row.integer == &Settings::fireKey) {
        static constexpr std::array<std::string_view, 4> names{
            "NONE", "LMOUSE", "MIDMOUSE", "SHIFT"
        };
        const int index = settings.fireKey;
        if (index < kMinFireKey || index > kMaxFireKey) return "?";
        return std::string(names[static_cast<std::size_t>(index)]);
    }
    if (row.integer == &Settings::boneTarget) {
        static constexpr std::array<std::string_view, 4> names{
            "Head", "Body", "Dick", "Feet"
        };
        const int index = settings.boneTarget;
        if (index < kMinBoneTarget || index > kMaxBoneTarget) return "?";
        return std::string(names[static_cast<std::size_t>(index)]);
    }
    std::string value = std::to_string(settings.*(row.integer));
    if (row.integer == &Settings::smoothing && value.size() < 2) value.insert(value.begin(), '0');
    if (row.integer == &Settings::fov && value.size() < 2) {
        value.insert(value.begin(), 2 - value.size(), '0');
    }
    return value;
}

bool MenuModel::enabled(std::size_t rowIndex, const Settings& /*settings*/) const noexcept {
    const auto& rows = menuRows();
    if (rowIndex >= rows.size()) return false;
    const auto& row = rows[rowIndex];
    switch (row.capability) {
    case RowCapability::Always: return true;
    case RowCapability::Aimbot: return capabilities_.aimbot;
    case RowCapability::AimEnable: return capabilities_.aimEnable || capabilities_.aimbot;
    case RowCapability::AimKey: return capabilities_.aimKey || capabilities_.aimbot;
    case RowCapability::AimNoSpread: return capabilities_.aimNoSpread || capabilities_.aimbot;
    case RowCapability::AimNoRecoil: return capabilities_.aimNoRecoil || capabilities_.aimbot;
    case RowCapability::AimFov: return capabilities_.aimFov || capabilities_.aimbot;
    case RowCapability::AimPlayers: return capabilities_.aimPlayers || capabilities_.aimbot;
    case RowCapability::Box: return true;
    case RowCapability::Glow: return capabilities_.glow;
    case RowCapability::Health: return capabilities_.espHealth;
    case RowCapability::Armor: return capabilities_.espArmor;
    case RowCapability::PlayerName: return capabilities_.espName;
    case RowCapability::Weapon: return capabilities_.espWeapon;
    case RowCapability::Resolver: return capabilities_.resolver;
    case RowCapability::AntiAim: return capabilities_.antiAim;
    case RowCapability::Radar: return capabilities_.radar;
    case RowCapability::Tools:
        return capabilities_.resolver ||
               capabilities_.antiAim ||
               capabilities_.radar;
    }
    return false;
}

bool MenuModel::canSelect(std::size_t rowIndex, const Settings& settings) const noexcept {
    if (rowIndex >= menuRows().size()) return false;
    const auto& row=menuRows()[rowIndex];
    if (row.capability==RowCapability::AimPlayers && aimPlayersRuntimeLocked_)
        return false;
    if (row.integer==&Settings::espPlayers && espPlayersRuntimeLocked_)
        return false;
    return row.selectable() && enabled(rowIndex, settings);
}

MenuAction MenuModel::handle(Key key, Settings& settings) {
    if (shutdown_) return MenuAction::None;
    if (key == Key::End) {
        shutdown_ = true;
        return MenuAction::Shutdown;
    }
    if (key == Key::Insert) {
        visible_ = !visible_;
        return MenuAction::Visibility;
    }
    if (!visible_) return MenuAction::None;
    const auto& rows = menuRows();
    if (key == Key::Up || key == Key::Down) {
        do {
            selected_ = key == Key::Down
                ? (selected_ + 1) % rows.size()
                : (selected_ + rows.size() - 1) % rows.size();
        } while (!canSelect(selected_, settings));
        return MenuAction::Changed;
    }
    if (!canSelect(selected_, settings)) return MenuAction::None;
    const auto& row = rows[selected_];
    if (key == Key::Enter) {
        if (row.kind == RowKind::Save) return MenuAction::Save;
        if (row.kind == RowKind::Load) return MenuAction::Load;
        return MenuAction::None;
    }
    if (key != Key::Left && key != Key::Right) return MenuAction::None;
    if (row.boolean) {
        settings.*(row.boolean) = !(settings.*(row.boolean));
        // Auto Fire, Triggerbot, and non-NONE Fire Key are mutually exclusive.
        // Leave all three OFF as a valid state; changing a feature to OFF does
        // not automatically turn any other option ON.
        if (row.boolean == &Settings::autoFire && settings.autoFire) {
            settings.fireKey = kMinFireKey;
            settings.triggerbot = false;
        } else if (row.boolean == &Settings::triggerbot && settings.triggerbot) {
            settings.autoFire = false;
            settings.fireKey = kMinFireKey;
        }
        return MenuAction::Changed;
    }
    if (row.integer) {
        auto& value = settings.*(row.integer);
        if (row.integer == &Settings::aimPlayers && aimPlayersCasualRestricted_) {
            const int next = value == 2 ? 0 : 2;
            if (next == value) return MenuAction::None;
            value = next;
            return MenuAction::Changed;
        }
        const int bounded = std::clamp(value, row.minimum, row.maximum);
        // Choice lists wrap in either direction. Numeric scales (FOV,
        // Smoothing, Range) remain clamped to their documented limits.
        const bool circularChoice = row.integer == &Settings::accentColor
            || row.integer == &Settings::fireKey
            || row.integer == &Settings::aimKey
            || row.integer == &Settings::boneTarget
            || row.integer == &Settings::aimPlayers;
        // Players cycles in display order ALL -> TEAM -> ENEMY -> ALL while
        // keeping legacy persisted values (0=ALL, 1=ENEMY, 2=TEAM) stable.
        if (row.integer == &Settings::espPlayers) {
            static constexpr std::array<int, 3> right{{2, 0, 1}};
            static constexpr std::array<int, 3> left{{1, 2, 0}};
            const auto& direction = key == Key::Right ? right : left;
            const int nextPlayer =
                direction[static_cast<std::size_t>(bounded)];
            if (nextPlayer == value) return MenuAction::None;
            value = nextPlayer;
            return MenuAction::Changed;
        }
        const int next = circularChoice
            ? (key == Key::Right
                ? (bounded == row.maximum ? row.minimum : bounded + 1)
                : (bounded == row.minimum ? row.maximum : bounded - 1))
            : std::clamp(
                bounded + (key == Key::Right ? 1 : -1),
                row.minimum,
                row.maximum);
        if (next == value) return MenuAction::None;
        value = next;
        // Selecting any actual Fire Key also disables Triggerbot and Auto Fire.
        // Choosing NONE does not enable either option.
        if (row.integer == &Settings::fireKey && settings.fireKey != kMinFireKey) {
            settings.autoFire = false;
            settings.triggerbot = false;
        }
        return MenuAction::Changed;
    }
    return MenuAction::None;
}
}
