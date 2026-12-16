#pragma once
#include <cstdint>

struct ID3D11Device;
struct ID3D11DeviceContext;
#if defined(_WIN32)
#define FLUX_CALL __cdecl
#else
#define FLUX_CALL
#endif

inline constexpr std::uint32_t FLUX_API_VERSION = 1;
using FluxHandle = void*;
enum class FluxResult : std::uint32_t {
    Ok, InvalidArgument, IncompatibleVersion, InvalidState, WrongThread,
    IoError, GraphicsError, InternalError
};
enum class FluxKey : std::uint32_t { Insert, Up, Down, Left, Right, Enter, End, Escape, Backspace, Space, A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, Digit0, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9, Delete };
struct FluxInitV1 {
    std::uint32_t struct_size;
    const wchar_t* settings_path;  // nullptr -> %LOCALAPPDATA%\Flux\settings.json
    const wchar_t* log_directory;  // nullptr -> %LOCALAPPDATA%\Flux\logs
};
struct FluxSettingsV1 {
    std::uint32_t aimbot, auto_aim;
    std::int32_t smoothing;
    std::uint32_t auto_fire, no_recoil, no_spread;
    std::int32_t fov;
    std::uint32_t esp, box, health, weapon, walk_bot;
};
struct FluxStateV1 {
    std::uint32_t struct_size;
    std::uint32_t visible, shutdown_requested, selected_row;
    std::uint32_t save_count, load_count;
    FluxSettingsV1 settings;
    char status[256];  // UTF-8; copy owned by the caller, not a DLL allocation.
    std::uint32_t bunny_hop; // Additive v0.2.47 extension; preserve older members and offsets.
    std::uint32_t skittles;  // Additive world-material visual toggle.
    std::uint32_t no_flash;  // Additive local flash-visual suppression toggle.
    std::uint32_t no_smoke;  // Additive smoke-visual suppression toggle.
    std::int32_t aim_players; // Additive aim target policy: 0=ENEMY, 1=ALL, 2=TEAM.
    std::int32_t aim_key;     // Additive aim activation key: 0=LMB, 1=MMB, 2=CTRL.
    std::uint32_t aim_enabled; // Additive live AimAssist master switch.
};
// All functions for a handle run on its creating thread, with no concurrent
// calls. No allocation crosses the boundary. Shutdown exactly once, then
// FreeLibrary; all API pointers become invalid after FreeLibrary.
struct FluxApiV1 {
    std::uint32_t struct_size;
    std::uint32_t api_version;
    FluxResult (FLUX_CALL* initialize)(const FluxInitV1*, FluxHandle*);
    FluxResult (FLUX_CALL* attach_graphics)(FluxHandle, ID3D11Device*, ID3D11DeviceContext*);
    FluxResult (FLUX_CALL* detach_graphics)(FluxHandle);
    FluxResult (FLUX_CALL* key_down)(FluxHandle, FluxKey);
    // Caller binds its own render target. No UAV/SO/predication on this owned
    // immediate context. The renderer restores the pipeline state it changes.
    FluxResult (FLUX_CALL* render)(FluxHandle, std::uint32_t width, std::uint32_t height);
    FluxResult (FLUX_CALL* get_state)(FluxHandle, FluxStateV1*);
    FluxResult (FLUX_CALL* shutdown)(FluxHandle);
    // Most recent error on the calling thread, including initialize failures.
    void (FLUX_CALL* last_error)(char*, std::uint32_t capacity);
};
using FluxGetApiFn = FluxResult (FLUX_CALL*)(std::uint32_t requested_version, FluxApiV1*);
