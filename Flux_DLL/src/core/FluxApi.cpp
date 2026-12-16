#include "Shared/Interfaces/FluxApi.h"
#include "Shared/Windows/Support.h"
#include "Flux_DLL/src/settings/ConfigStore.h"
#include "Flux_DLL/src/settings/SaveState.h"
#include "Flux_DLL/src/settings/ProfileNames.h"
#include "Flux_DLL/src/settings/ProfileFiles.h"
#include "Flux_DLL/src/menu/MenuModel.h"
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "Flux_DLL/src/renderer/Dx11Renderer.h"
#include "Flux_DLL/src/features/esp/Esp.h"
#include "Flux_DLL/src/features/aim/AimBoneSemanticProbe.h"
#include "Flux_DLL/src/features/aim/AimVisibilityProbe.h"
#include "Flux_DLL/src/features/aim/AimGameModeProbe.h"
#include "Flux_DLL/src/features/aim/AimTeamLosProbe.h"
#include "Flux_DLL/src/features/misc/Skittles.h"
#include "Flux_DLL/src/features/misc/VisualSuppressions.h"
#include <cstdio>
#include <memory>
#include <algorithm>
#include <filesystem>
#include <cctype>

namespace {
thread_local char lastError[512]{};
FluxResult error(FluxResult code, const char* message) noexcept {
    std::snprintf(lastError, sizeof(lastError), "%s", message ? message : "unknown error");
    return code;
}
struct Session {
    DWORD owner = GetCurrentThreadId();
    flux::Settings settings;
    // Production ESP visual layers are selectable; unrelated placeholders stay grey.
    flux::MenuModel menu{flux::MenuCapabilities::production()};
    flux::ConfigStore store;
    flux::SaveState saveState;
    flux::win::Logger log;
    std::string status = "FLUX ready; unfinished features unavailable in menu";
    std::uint32_t saves = 0, loads = 0;
    enum class Dialog { None, Save, Load } dialog = Dialog::None;
    std::string profileName;
    std::string persistedProfileName; // Track only a named profile, never the default settings file.
    std::vector<std::string> profileNames;
    size_t profileIndex = 0;
    std::filesystem::path savesDirectory;
    bool dialogFocusSave = true;
    void refreshProfiles() {
        profileNames.clear();
        std::error_code ec;
        if (std::filesystem::exists(savesDirectory, ec)) {
            for (const auto& entry : std::filesystem::directory_iterator(savesDirectory, ec)) {
                if (ec) break;
                if (!entry.is_regular_file(ec) || entry.path().extension() != L".json") continue;
                const auto name = entry.path().stem().string();
                if (flux::validProfileFilenameStem(name))
                    profileNames.push_back(name);
            }
        }
        std::sort(profileNames.begin(), profileNames.end());
        profileIndex = 0;
    }
    std::filesystem::path profilePath(const std::string& name) const {
        return savesDirectory / (name + ".json");
    }
    std::unique_ptr<flux::Dx11Renderer> renderer;
    flux::Esp esp;
    flux::features::aim::AimBoneSemanticProbe aimBoneProbe;
    flux::features::aim::AimVisibilityProbe aimVisibilityProbe;
    flux::features::aim::AimGameModeProbe aimGameModeProbe;
    flux::features::aim::AimTeamLosProbe aimTeamLosProbe;
    flux::features::Skittles skittles;
    flux::features::VisualSuppressions visualSuppressions;
    std::vector<flux::DrawCommand> layoutCache;
    flux::Settings layoutSettings;
    std::size_t layoutSelection = 0;
    bool layoutValid = false, layoutVisible = false, layoutSaved = false;
    flux::features::aim::AimGameModePolicy refreshAimModePolicy() noexcept {
        const auto policy=aimGameModeProbe.policy();
        const bool locked=flux::features::aim::aimPlayersSelectorLocked(policy);
        const bool casualRestricted=flux::features::aim::aimPlayersCasualRestricted(policy);
        if(menu.aimPlayersRuntimeLocked()!=locked ||
           menu.aimPlayersCasualRestricted()!=casualRestricted ||
           menu.espPlayersRuntimeLocked()!=locked) {
            menu.setAimPlayersRuntimeLocked(locked);
            menu.setAimPlayersCasualRestricted(casualRestricted);
            menu.setEspPlayersRuntimeLocked(locked);
            layoutValid=false;
        }
        return policy;
    }
    Session(const std::filesystem::path& path, const std::filesystem::path& logs)
        : store(path),
          esp(path.parent_path() / L"offsets.json"),
          aimBoneProbe(path.parent_path() / L"offsets.json"),
          aimVisibilityProbe(path.parent_path() / L"offsets.json"),
          aimGameModeProbe(path.parent_path() / L"offsets.json"),
          aimTeamLosProbe(path.parent_path() / L"offsets.json"),
          visualSuppressions(path.parent_path() / L"offsets.json") {
        savesDirectory = flux::profileSaveDirectory(path);
        log.open(logs, "flux");
        std::string why;
        switch (store.load(settings, why)) {
        case flux::LoadResult::Loaded:
            settings.fov = flux::normalizeAimFov(settings.fov);
            saveState.markPersisted(settings);
            status = "Configuration loaded";
            break;
        case flux::LoadResult::Missing:
            status = "Default settings (no saved profile)";
            break;
        case flux::LoadResult::Rejected:
            status = "Defaults; load rejected: " + why;
            break;
        }
        log.write(
            "Production menu capabilities: Aimbot FOV, Box, Health, Armor, Player Name, Weapon, "
            "Players filter, Bunny Hop, Skittles, No Flash, No Smoke, Save and Load; "
            "unrelated placeholders disabled");
        log.write("initialized API v1; " + status);
    }
};
template<class Fn> FluxResult withSession(FluxHandle handle, Fn&& fn) noexcept {
    if (!handle) return error(FluxResult::InvalidArgument, "null session handle");
    auto* session = static_cast<Session*>(handle);
    if (session->owner != GetCurrentThreadId()) {
        return error(
            FluxResult::WrongThread,
            "call must run on the initializing thread");
    }
    try { return fn(*session); }
    catch (const std::exception& e) {
        session->log.write(e.what());
        return error(FluxResult::InternalError, e.what());
    }
    catch (...) {
        return error(FluxResult::InternalError, "unknown DLL error");
    }
}
FluxResult FLUX_CALL initialize(const FluxInitV1* args, FluxHandle* output) noexcept {
    if (output) *output = nullptr;
    if (!args || !output || args->struct_size < sizeof(FluxInitV1)) {
        return error(
            FluxResult::InvalidArgument,
            "invalid initialization structure");
    }
    try {
        const auto base = flux::win::appDirectory();
        const auto path = args->settings_path
            ? std::filesystem::path(args->settings_path)
            : base / L"settings.json";
        const auto logs = args->log_directory
            ? std::filesystem::path(args->log_directory)
            : base / L"logs";
        if (!path.is_absolute() || !logs.is_absolute()) {
            return error(
                FluxResult::InvalidArgument,
                "configuration and log paths must be absolute");
        }
        auto session = std::make_unique<Session>(path, logs);
        *output = session.release();
        return FluxResult::Ok;
    } catch (const std::exception& e) {
        return error(FluxResult::IoError, e.what());
    }
    catch (...) {
        return error(FluxResult::InternalError, "initialization failed");
    }
}
FluxResult FLUX_CALL attachGraphics(
    FluxHandle handle,
    ID3D11Device* device,
    ID3D11DeviceContext* context) noexcept {
    return withSession(handle, [&](Session& s) {
        if (!device || !context) {
            return error(
                FluxResult::InvalidArgument,
                "null graphics device or context");
        }
        if (s.renderer) {
            return error(
                FluxResult::InvalidState,
                "detach previous graphics before attaching");
        }
        try {
            s.renderer = std::make_unique<flux::Dx11Renderer>(device, context);
        }
        catch (const std::exception& e) {
            s.log.write(e.what());
            return error(FluxResult::GraphicsError, e.what());
        }
        s.log.write("graphics attached");
        return FluxResult::Ok;
    });
}
FluxResult FLUX_CALL detachGraphics(FluxHandle handle) noexcept {
    return withSession(handle, [](Session& s) {
        s.visualSuppressions.reset();
        s.skittles.reset();
        s.renderer.reset();
        s.log.write("graphics detached");
        return FluxResult::Ok;
    });
}
FluxResult FLUX_CALL keyDown(FluxHandle handle, FluxKey key) noexcept {
    if (static_cast<std::uint32_t>(key) >
        static_cast<std::uint32_t>(FluxKey::Delete)) {
        return error(FluxResult::InvalidArgument, "invalid menu key");
    }
    return withSession(handle, [&](Session& s) {
        s.refreshAimModePolicy();
        const auto k = static_cast<flux::Key>(key);
        std::string why;
        if (s.dialog != Session::Dialog::None) {
            if (k == flux::Key::Escape || k == flux::Key::Insert) {
                s.dialog = Session::Dialog::None;
                s.layoutValid = false;
                return FluxResult::Ok;
            }
            if (s.dialog == Session::Dialog::Save) {
                if (k == flux::Key::Backspace && !s.profileName.empty()) s.profileName.pop_back();
                else if (k == flux::Key::Space && s.profileName.size() < 32) s.profileName += ' ';
                else if (k >= flux::Key::A && k <= flux::Key::Z && s.profileName.size() < 32)
                    flux::appendProfileLetter(
                        s.profileName,
                        static_cast<std::size_t>(
                            static_cast<int>(k) - static_cast<int>(flux::Key::A)));
                else if (k >= flux::Key::Digit0 &&
                         k <= flux::Key::Digit9 &&
                         s.profileName.size() < 32) {
                    s.profileName += static_cast<char>(
                        '0' + static_cast<int>(k) - static_cast<int>(flux::Key::Digit0));
                }
                else if (k == flux::Key::Left || k == flux::Key::Right) {
                    s.dialogFocusSave = !s.dialogFocusSave;
                }
                else if (k == flux::Key::Enter) {
                    if (!s.dialogFocusSave) {
                        s.dialog = Session::Dialog::None;
                    }
                    else if (!s.profileName.empty() &&
                             s.profileName.find_first_not_of(' ') != std::string::npos) {
                        s.profileName = flux::lowercaseProfileName(s.profileName);
                        flux::ConfigStore target(s.profilePath(s.profileName));
                        if (target.save(s.settings, why)) {
                            ++s.saves;
                            s.saveState.markPersisted(s.settings);
                            s.persistedProfileName = s.profileName;
                            s.status = "Saved profile: " + s.profileName;
                            s.dialog = Session::Dialog::None;
                        } else {
                            s.status = "Save failed: " + why;
                        }
                    }
                }
            } else if (s.dialog == Session::Dialog::Load) {
                if ((k==flux::Key::Up || k==flux::Key::Left) && !s.profileNames.empty())
                    s.profileIndex=(s.profileIndex+s.profileNames.size()-1)%s.profileNames.size();
                else if ((k==flux::Key::Down || k==flux::Key::Right) && !s.profileNames.empty())
                    s.profileIndex=(s.profileIndex+1)%s.profileNames.size();
                else if (k==flux::Key::Enter && !s.profileNames.empty()) {
                    flux::ConfigStore target(s.profilePath(s.profileNames[s.profileIndex]));
                    if (target.load(s.settings, why) == flux::LoadResult::Loaded) {
                        s.settings.fov = flux::normalizeAimFov(s.settings.fov);
                        ++s.loads;
                        s.saveState.markPersisted(s.settings);
                        s.persistedProfileName = s.profileNames[s.profileIndex];
                        s.status = "Loaded profile: " + s.profileNames[s.profileIndex];
                        s.dialog = Session::Dialog::None;
                    } else {
                        s.status = "Load failed: " + why;
                    }
                } else if (k==flux::Key::Delete && s.profileIndex<s.profileNames.size()) {
                    // Delete immediately, but only the highlighted profile's .json file.
                    // Never touch other files, and never change active settings.
                    const std::string selectedName = s.profileNames[s.profileIndex];
                    const std::size_t oldIndex = s.profileIndex;
                    if (flux::removeNamedProfile(s.savesDirectory, selectedName, why)) {
                        if (s.persistedProfileName == selectedName) {
                            s.persistedProfileName.clear();
                            s.saveState.clear(); // Deleted profile is no longer saved.
                        }
                        s.refreshProfiles();
                        if (!s.profileNames.empty())
                            s.profileIndex = (std::min)(oldIndex, s.profileNames.size()-1);
                        s.status="Deleted profile: "+selectedName;
                    } else s.status="Delete failed: "+why;
                    s.log.write(s.status);
                }
            }
            s.layoutValid=false;
            s.skittles.tick(s.settings.skittles, s.log);
            return FluxResult::Ok;
        }
        const auto action = s.menu.handle(k, s.settings);
        switch (action) {
        case flux::MenuAction::Save:
            flux::beginProfileNameEdit(s.profileName);
            s.dialogFocusSave = true;
            s.dialog = Session::Dialog::Save;
            s.layoutValid = false;
            s.status = "Save Profile dialog";
            break;
        case flux::MenuAction::Load:
            s.refreshProfiles();
            s.dialog = Session::Dialog::Load;
            s.layoutValid = false;
            s.status = "Load Profile dialog";
            break;
        case flux::MenuAction::Visibility:
            s.status = s.menu.visible() ? "Menu shown" : "Menu hidden";
            break;
        case flux::MenuAction::Shutdown:
            s.status = "Shutdown requested";
            break;
        case flux::MenuAction::Changed:
            s.status =
                "Menu: " + std::string(flux::menuRows()[s.menu.selected()].label);
            break;
        case flux::MenuAction::None:
            return FluxResult::Ok;
        }
        s.skittles.tick(s.settings.skittles, s.log);
        s.log.write(s.status);
        return FluxResult::Ok;
    });
}
FluxResult FLUX_CALL render(FluxHandle handle, std::uint32_t width, std::uint32_t height) noexcept {
    return withSession(handle, [&](Session& s) {
        if (!s.renderer) return error(FluxResult::InvalidState, "graphics are detached");
        if (!width || !height) {
            return error(
                FluxResult::InvalidArgument,
                "render dimensions must be nonzero");
        }
        try {
            const auto modePolicy=s.refreshAimModePolicy();
            s.skittles.tick(s.settings.skittles, s.log);
            s.visualSuppressions.tick(
                s.settings.noFlash,
                s.settings.noSmoke,
                s.log);
            const bool saved = s.saveState.isSaved(s.settings);
            if (!s.layoutValid ||
                s.layoutSettings != s.settings ||
                s.layoutSelection != s.menu.selected() ||
                s.layoutVisible != s.menu.visible() ||
                s.layoutSaved != saved) {
                s.layoutCache = flux::buildMenuLayout(s.menu, s.settings, saved);
                s.layoutSettings = s.settings;
                s.layoutSelection = s.menu.selected();
                s.layoutVisible = s.menu.visible();
                s.layoutSaved = saved;
                s.layoutValid = true;
            }
            auto commands = s.layoutCache;
            if (s.dialog != Session::Dialog::None && s.menu.visible()) {
                // Dock Save/Load beside the FLUX menu instead of the lower-right.
                // Main menu: x=40, width=376, y=34. Leave a 16 px gap.
                constexpr float dx=432,dy=34,dw=350;
                constexpr std::size_t maxVisibleProfiles=5;
                const std::size_t visibleProfiles =
                    (std::min)(maxVisibleProfiles, s.profileNames.size());
                const float dh = s.dialog == Session::Dialog::Load
                    ? 112.0f +
                        static_cast<float>(
                            (std::max)(std::size_t{1}, visibleProfiles)) * 29.0f
                    : 195.0f;
                // Theme control is retired; dialogs keep the fixed FLUX white/gray palette.
                const auto dialogTheme=flux::themeFor(0);
                const auto border=dialogTheme.border;
                auto shape = [&](
                    flux::DrawCommand::Kind kind,
                    float x,
                    float y,
                    float w,
                    float h,
                    flux::Color c,
                    float radius = 0,
                    float stroke = 0) {
                    commands.push_back({kind, x, y, w, h, c, {}, radius, stroke});
                };
                auto label = [&](
                    float x,
                    float y,
                    std::string value,
                    flux::Color c = flux::kWhite,
                    float scale = 1.0f) {
                    commands.push_back({
                        flux::DrawCommand::Kind::Text,
                        x,
                        y,
                        0,
                        0,
                        c,
                        std::move(value),
                        0,
                        0,
                        scale
                    });
                };
                shape(flux::DrawCommand::Kind::RoundedFill,dx,dy,dw,dh,flux::kBackground,12);
                // Intentionally no full-dialog outer outline. Internal field/selection
                // outlines remain so the controls stay readable.
                label(dx+18,dy+12,s.dialog==Session::Dialog::Save?"Save Profile":"Load Profile");
                shape(flux::DrawCommand::Kind::Rectangle,dx+18,dy+45,dw-36,2,border);
                if (s.dialog==Session::Dialog::Save) {
                    label(dx+22,dy+61,"Name:");
                    shape(flux::DrawCommand::Kind::RoundedOutline,dx+20,dy+86,dw-40,37,border,7,2);
                    label(dx+30,dy+94,s.profileName);
                    if (s.dialogFocusSave) {
                        shape(
                            flux::DrawCommand::Kind::RoundedFill,
                            dx + 220,
                            dy + 143,
                            110,
                            35,
                            dialogTheme.selection,
                            6);
                    } else {
                        shape(
                            flux::DrawCommand::Kind::RoundedFill,
                            dx + 25,
                            dy + 143,
                            110,
                            35,
                            dialogTheme.selection,
                            6);
                    }
                    label(dx + 43, dy + 151, "Cancel");
                    label(dx + 252, dy + 151, "Save");
                } else {
                    // A compact, scrollable list. The small footer describes
                    // Enter/Esc/Del; Delete is handled as an edge-only input.
                    const std::size_t first = s.profileIndex >= maxVisibleProfiles
                        ? s.profileIndex - maxVisibleProfiles + 1 : 0;
                    if (s.profileNames.empty()) {
                        label(dx+22,dy+65,"No saved profiles",flux::kDisabledText);
                    } else {
                        for (std::size_t i=0;i<visibleProfiles;++i) {
                            const std::size_t index=first+i;
                            const float rowY=dy+57+static_cast<float>(i)*29.0f;
                            if (index==s.profileIndex)
                                shape(flux::DrawCommand::Kind::RoundedFill,dx+18,rowY-3,dw-36,27,
                                      dialogTheme.selection,5);
                            label(dx+27,rowY,flux::lowercaseProfileName(s.profileNames[index]));
                        }
                    }
                    shape(flux::DrawCommand::Kind::Rectangle,dx+18,dy+dh-43,dw-36,1,flux::kDivider);
                    // Center a small, single-line hint within the existing dialog width.
                    const float hintWidth = static_cast<float>(flux::kLoadProfileHint.size())
                        * flux::kGlyphWidth * flux::kLoadProfileHintScale;
                    label(dx+(dw-hintWidth)*0.5f,dy+dh-34,
                          std::string(flux::kLoadProfileHint),flux::kDisabledText,flux::kLoadProfileHintScale);
                }
            }
            // One bounded acquisition pass feeds every enabled ESP visual layer.
            const flux::EspDisplayOptions espOptions{
                flux::features::aim::effectiveEspPlayers(modePolicy,s.settings.espPlayers),
                s.settings.box,
                s.settings.health,
                s.settings.armor,
                s.settings.playerName,
                s.settings.weapon
            };
            if (espOptions.any()) {
                auto overlay = s.esp.draw(width,height,espOptions);
                commands.insert(commands.end(),overlay.begin(),overlay.end());
            }
            // Diagnostic branch only: F6 toggles this read-only probe.
            // When disabled, no bone-probe sampling or labels are produced.
            if (flux::features::aim::aimBoneSemanticProbeEnabled()) {
                auto probe = s.aimBoneProbe.draw(width,height);
                commands.insert(commands.end(),probe.begin(),probe.end());
            }
            if (flux::features::aim::aimVisibilityProbeEnabled()) {
                auto probe = s.aimVisibilityProbe.draw(width,height);
                commands.insert(commands.end(),probe.begin(),probe.end());
            }
            if (flux::features::aim::aimGameModeProbeEnabled()) {
                auto probe = s.aimGameModeProbe.draw(width,height);
                commands.insert(commands.end(),probe.begin(),probe.end());
            }
            if (flux::features::aim::aimTeamLosProbeEnabled()) {
                auto probe = s.aimTeamLosProbe.draw(width,height);
                commands.insert(commands.end(),probe.begin(),probe.end());
            }
            s.renderer->draw(commands, width, height);
        }
        catch (const std::exception& e) {
            s.log.write(e.what());
            return error(FluxResult::GraphicsError, e.what());
        }
        return FluxResult::Ok;
    });
}
FluxResult FLUX_CALL getState(FluxHandle handle, FluxStateV1* output) noexcept {
    if (!output || output->struct_size < sizeof(FluxStateV1)) {
        return error(FluxResult::InvalidArgument, "invalid state structure");
    }
    return withSession(handle, [&](Session& s) {
        const auto modePolicy=s.refreshAimModePolicy();
        FluxStateV1 state{};
        state.struct_size = sizeof(state);
        state.visible = s.menu.visible() ? 1U : 0U;
        state.shutdown_requested = s.menu.shutdownRequested() ? 1U : 0U;
        state.selected_row = static_cast<std::uint32_t>(s.menu.selected());
        state.save_count = s.saves;
        state.load_count = s.loads;
        const auto& a = s.settings;
        state.settings = {a.aimbot ? 1U:0U, a.autoAim ? 1U:0U, a.smoothing, a.autoFire ? 1U:0U,
            a.noRecoil ? 1U:0U, a.noSpread ? 1U:0U, a.fov, a.esp ? 1U:0U, a.box ? 1U:0U,
            a.health ? 1U:0U, a.weapon ? 1U:0U, a.walkBot ? 1U:0U};
        state.bunny_hop = a.bunnyHop ? 1U : 0U;
        state.skittles = a.skittles ? 1U : 0U;
        state.no_flash = a.noFlash ? 1U : 0U;
        state.no_smoke = a.noSmoke ? 1U : 0U;
        state.aim_players =
            flux::features::aim::effectiveAimPlayers(modePolicy,a.aimPlayers);
        std::snprintf(state.status, sizeof(state.status), "%s", s.status.c_str());
        *output = state;
        return FluxResult::Ok;
    });
}
FluxResult FLUX_CALL shutdown(FluxHandle handle) noexcept {
    return withSession(handle, [handle](Session& s) {
        s.visualSuppressions.reset();
        s.skittles.reset();
        s.renderer.reset();
        s.log.write("shutdown complete; all DLL graphics released");
        delete static_cast<Session*>(handle);
        return FluxResult::Ok;
    });
}
void FLUX_CALL getLastError(char* output, std::uint32_t capacity) noexcept {
    if (output && capacity) std::snprintf(output, capacity, "%s", lastError);
}
}

void FluxReleaseQuiescentSession(FluxHandle handle) noexcept {
    if (!handle) return;
    auto* session = static_cast<Session*>(handle);
    session->log.write("quiescent integration session released after callback shutdown");
    delete session;
}

extern "C" __declspec(dllexport) FluxResult FLUX_CALL FluxGetApi(
    std::uint32_t version,
    FluxApiV1* output) noexcept {
    if (!output || output->struct_size < sizeof(FluxApiV1)) {
        return error(FluxResult::InvalidArgument, "invalid API structure");
    }
    if (version != FLUX_API_VERSION) {
        return error(FluxResult::IncompatibleVersion, "unsupported API version");
    }
    *output = {
        sizeof(FluxApiV1),
        FLUX_API_VERSION,
        initialize,
        attachGraphics,
        detachGraphics,
        keyDown,
        render,
        getState,
        shutdown,
        getLastError
    };
    return FluxResult::Ok;
}
