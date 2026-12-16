#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace flux {
// Production settings include the owner-tested visual/misc features plus
// explicitly gated candidates. Unimplemented feature fields remain
// menu/persistence placeholders until their runtime capability ships.
struct Settings {
    bool aimbot = false; // Legacy profile key; Aimbot is now a heading, not an interactive toggle.
    bool autoAim = false; // Retained to read pre-0.2.15 profiles.
    int fireKey = 0; // NONE, LMOUSE, MIDMOUSE, SHIFT. Inert while Aimbot is unavailable.
    int boneTarget = 0; // Head, Body, Dick, Feet. Inert while Aimbot is unavailable.
    int smoothing = 5;
    bool autoFire = false;
    bool noRecoil = false;
    bool noSpread = false;
    int fov = 5;
    int aimPlayers = 0; // 0=ENEMY, 1=ALL, 2=TEAM. ALL still excludes the local pawn.
    bool esp = false; // Legacy profile key; ESP is now a heading, not an interactive toggle.
    bool box = false;
    bool glow = false;
    bool xray = false;
    bool triggerbot = false;
    int espRange = 1000;
    // 0=ALL, 1=ENEMY, 2=TEAM. Keep these stored values stable for old profiles.
    // The opt-in experimental Box ESP respects this persisted selection.
    int espPlayers = 1;
    bool health = false;
    bool armor = false;
    bool playerName = false;
    bool weapon = false;
    bool walkBot = false; // Legacy config field, no longer shown on menu.
    bool bunnyHop = false; // Experimental: Space scan-code pulse on observed landing; no wheel binding.
    bool skittles = false; // Static muted world-material rainbow tint; players/UI excluded.
    bool noFlash = false;  // Suppress local flash visual alpha; gameplay timing/state remains engine-owned.
    bool noSmoke = false;  // Suppress smoke visuals in private/offline testing; restored when disabled.
    bool resolver = false;
    bool antiAim = false;
    bool radar = false;
    bool branding = true; // Deprecated legacy configuration field, ignored by renderer.
    int accentColor = 0; // 0=White (default), 1=Red, 2=Blue, 3=Green, 4=Purple, 5=Gold, 6=Cyan.
    bool operator==(const Settings&) const = default;
};
inline constexpr int kSchemaVersion = 1;
inline constexpr int kMinSmoothing = 1;
inline constexpr int kMaxSmoothing = 30;
inline constexpr int kMinFov = 1;
inline constexpr int kMaxFov = 360; // Legacy schema compatibility range.
inline constexpr int kMinAimFov = 1;
inline constexpr int kMaxAimFov = 25;
inline constexpr int normalizeAimFov(int value) noexcept {
    return value < kMinAimFov ? kMinAimFov :
        (value > kMaxAimFov ? kMaxAimFov : value);
}
inline constexpr int kAimPlayersEnemy = 0;
inline constexpr int kAimPlayersAll = 1;
inline constexpr int kAimPlayersTeam = 2;
inline constexpr int kMinAimPlayers = kAimPlayersEnemy;
inline constexpr int kMaxAimPlayers = kAimPlayersTeam;
inline constexpr int normalizeAimPlayers(int value) noexcept {
    return value < kMinAimPlayers ? kMinAimPlayers :
        (value > kMaxAimPlayers ? kMaxAimPlayers : value);
}
inline constexpr bool aimPlayerIncluded(
    int mode, std::uint8_t localTeam, std::uint8_t otherTeam) noexcept {
    if ((localTeam != 2 && localTeam != 3) ||
        (otherTeam != 2 && otherTeam != 3))
        return false;
    if (mode == kAimPlayersEnemy) return otherTeam != localTeam;
    if (mode == kAimPlayersAll) return true;
    if (mode == kAimPlayersTeam) return otherTeam == localTeam;
    return false;
}
inline constexpr int kEspPlayersAll = 0;
inline constexpr int kEspPlayersEnemy = 1;
inline constexpr int kEspPlayersTeam = 2;
inline constexpr int kMinEspPlayers = kEspPlayersAll;
inline constexpr int kMaxEspPlayers = kEspPlayersTeam;
inline constexpr int normalizeEspPlayers(int value) noexcept {
    return value < kMinEspPlayers ? kMinEspPlayers :
        (value > kMaxEspPlayers ? kMaxEspPlayers : value);
}
inline constexpr int kMinFireKey = 0;
inline constexpr int kMaxFireKey = 3;
inline constexpr int kMinBoneTarget = 0;
inline constexpr int kMaxBoneTarget = 3;
inline constexpr int kMinAccent = 0;
inline constexpr int kMaxAccent = 6;
inline constexpr std::size_t kMaxConfigBytes = 65536;

bool validate(const Settings& settings, std::string& error);
std::string serialize(const Settings& settings);
// Transactional: a rejected document never changes output. Missing setting
// fields use defaults. schema_version is mandatory. Unknown fields are errors.
bool deserialize(std::string_view json, Settings& output, std::string& error);
}
