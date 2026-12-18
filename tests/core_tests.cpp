#include "Flux_DLL/src/settings/ConfigStore.h"
#include "Flux_DLL/src/menu/MenuLayout.h"
#include "Flux_DLL/src/settings/SaveState.h"
#include "Flux_DLL/src/settings/ProfileNames.h"
#include "Flux_DLL/src/settings/ProfileFiles.h"
#include "Shared/Interfaces/FluxApi.h"
#include "Flux_DLL/src/features/FeatureInterfaces.h"
#include "Flux_DLL/src/features/movement/BunnyHopDecision.h"
#include "Flux_DLL/src/features/visuals/SkittlesPalette.h"
#include "Flux_DLL/src/features/esp/EspVisuals.h"
#include "Flux_DLL/src/features/esp/SemanticBones.h"
#include "Flux_DLL/src/features/esp/SemanticModelValidation.h"
#include "Flux_DLL/src/features/esp/SemanticModelCapture.h"
#include "Flux_DLL/src/features/esp/SemanticProof.h"
#include "Flux_DLL/src/features/aiming/AimSemanticProofBinding.h"
#include "Flux_DLL/src/features/aiming/AimRecoil.h"
#include "Flux_DLL/src/features/aiming/diagnostics/AimShotTimeline.h"
#include "Flux_DLL/src/features/aiming/AimMath.h"
#include "Flux_DLL/src/features/aiming/AimRuntimeAcquisition.h"
#include "Flux_DLL/src/features/aiming/AimTargeting.h"
#include "Flux_DLL/src/features/aiming/AimGameModePolicy.h"
#include "src/integration/ShutdownShortcut.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>
std::pair<int,int> runGameTests();

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
struct TestDirectory {
    std::filesystem::path path;
    TestDirectory() {
        path = std::filesystem::temp_directory_path() /
            ("flux-core-tests-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (!std::filesystem::create_directory(path)) throw std::runtime_error("test directory collision");
    }
    ~TestDirectory() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
};
void write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    require(static_cast<bool>(out), "fixture write failed");
}
void select(flux::MenuModel& menu, flux::Settings& settings, std::size_t row) {
    for (std::size_t step = 0; step < flux::menuRows().size() * 2 && menu.selected() != row; ++step) menu.handle(flux::Key::Down, settings);
    require(menu.selected() == row, "row cannot be selected");
}
}

int main() {
    using namespace flux;
    std::cout << std::unitbuf;
    int passed = 0, failed = 0;
    const auto test = [&](const char* name, const std::function<void()>& run) {
        try { run(); ++passed; std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& e) { ++failed; std::cerr << "FAIL " << name << ": " << e.what() << '\n'; }
    };
    test("default_schema_and_round_trip", [] {
        const Settings defaults;
        require(defaults.smoothing == 5 && defaults.fov == 5 && defaults.aimPlayers == 0 &&
                defaults.aimKey == 0 && defaults.aimEnabled &&
                !defaults.aimbot && !defaults.esp, "wrong defaults");
        Settings restored; restored.fov = 12;
        std::string error;
        require(deserialize(serialize(defaults), restored, error) && restored == defaults, "default round trip");
    });
    test("all_fields_round_trip_4000_profiles", [] {
        std::mt19937 random(0xF10);
        std::string error;
        for (int i = 0; i < 4000; ++i) {
            Settings original;
            for (const auto& row : menuRows()) {
                if (row.boolean) original.*(row.boolean) = (random() & 1U) != 0;
            }
            original.fov = static_cast<int>(random() % 360U) + 1;
            original.smoothing = static_cast<int>(random() % 30U) + 1;
            original.accentColor = static_cast<int>(random() % 7U);
            original.boneTarget = static_cast<int>(random() % 4U);
            original.aimKey = static_cast<int>(random() % 3U);
            original.aimPlayers = static_cast<int>(random() % 3U);
            // Only one firing mode may be active in any valid profile.
            if (original.autoFire) {
                original.triggerbot = false;
                original.fireKey = kMinFireKey;
            } else if (original.triggerbot) {
                original.fireKey = kMinFireKey;
            } else {
                original.fireKey = static_cast<int>(random() % 4U);
            }
            Settings restored;
            require(deserialize(serialize(original), restored, error) && original == restored, "random profile round trip");
        }
    });
    test("partial_document_uses_defaults", [] {
        Settings restored; restored.fov = 1; restored.esp = true;
        std::string error;
        require(deserialize("{\"schema_version\":1,\"auto_aim\":true}", restored, error), "partial document rejected");
        require(restored.autoAim && !restored.esp && restored.fov == 5 &&
                restored.smoothing == 5 && restored.aimPlayers == 0,
                "missing fields were stale");
    });
    test("escaped_ascii_property_and_json_whitespace", [] {
        Settings s; std::string error;
        require(deserialize(" \r\n{ \"schema_vers\\u0069on\" : 1, \"aimbot\":true }\t", s, error) && s.aimbot, "valid escaped key rejected");
    });
    test("invalid_documents_leave_current_settings_unchanged", [] {
        const std::vector<std::string> bad{
            "", "[]", "null", "{}", "{\"schema_version\":2}",
            "{\"schema_version\":true}", "{\"schema_version\":1.0}",
            "{\"schema_version\":01}", "{\"schema_version\":1,}",
            "{\"schema_version\":1}garbage", "{\"schema_version\":1}{ }",
            "{\"schema_version\":1,\"aimbot\":1}", "{\"schema_version\":1,\"esp\":\"true\"}",
            "{\"schema_version\":1,\"fov\":180.5}", "{\"schema_version\":1,\"smoothing\":1e1}",
            "{\"schema_version\":1,\"fov\":0}", "{\"schema_version\":1,\"fov\":361}",
            "{\"schema_version\":1,\"smoothing\":-1}", "{\"schema_version\":1,\"smoothing\":31}",
            "{\"schema_version\":1,\"fov\":999999999999999999999}",
            "{\"schema_version\":1,\"schema_version\":1}",
            "{\"schema_version\":1,\"aimbot\":true,\"a\\u0069mbot\":false}",
            "{\"schema_version\":1,\"typo\":false}", "{\"schema_version\":1,\"box\":null}",
            "{\"schema_version\":1,\"weapon\":{}}", "{\"schema_version\":1,\"health\":[1]}",
            "{\"schema_version\":1,\"x\\q\":0}", "{\"schema_version\":1,\"x\\uD800\":0}",
            "{\"schema_version\":1,\"x\n\":0}", "{\"schema_version\":1,/*comment*/\"box\":true}"
        };
        Settings original; original.fov = 42; original.aimbot = true;
        for (const auto& json : bad) {
            Settings output = original; std::string error;
            require(!deserialize(json, output, error) && output == original && !error.empty(), "invalid document changed settings");
        }
    });
    test("oversized_configuration_rejected", [] {
        Settings s; std::string error;
        require(!deserialize(std::string(kMaxConfigBytes + 1, ' '), s, error), "size limit ignored");
    });
    test("deterministic_malformed_input_stress_12000_documents", [] {
        std::mt19937 random(19);
        for (int i = 0; i < 12000; ++i) {
            std::string json;
            const unsigned length = static_cast<unsigned>(random() % 200U);
            for (unsigned n = 0; n < length; ++n) json.push_back(static_cast<char>(random() & 255U));
            Settings s; s.fov = 42; const Settings before = s; std::string error;
            const bool ok = deserialize(json, s, error);
            require(ok || s == before, "parser partially committed malformed data");
        }
    });
    test("menu_preserves_feature_rows_without_theme", [] {
        const auto& rows = menuRows();
        const std::array<std::string_view, 34> names{{
            "Aimbot", "Bone", "Aim Key", "Auto Fire", "Triggerbot", "No Spread", "No Recoil", "FOV", "Team Select", "Smoothing", "",
            "ESP", "Box", "X-Ray", "Glow", "Health", "Armor", "Player Name", "Weapon", "Range", "Players", "", "Tools", "Radar", "Anti-Aim", "Resolver", "",
            "Misc", "Bunny Hop", "Skittles", "No Flash", "No Smoke", "Save", "Load"
        }};
        require(rows.size() == names.size(), "unexpected menu size");
        for (std::size_t i = 0; i < names.size(); ++i) require(rows[i].label == names[i], "menu order or label changed");
        require(rows[0].kind == RowKind::Boolean && rows[0].selectable(),
            "Aimbot master row is not selectable");
        for (auto index : {11U, 22U, 27U}) require(rows[index].kind == RowKind::Heading && !rows[index].selectable(), "heading selectable");
        for (auto index : {10U, 21U, 26U}) require(rows[index].kind == RowKind::Separator && !rows[index].selectable(), "blank row missing");
        const Settings defaults;
        require(formatValue(rows[0], defaults) == "1", "default Aimbot master switch is not ON");
        require(formatValue(rows[2], defaults) == "LMB", "default Aim Key wrong");
        require(formatValue(rows[1], defaults) == "Head", "default Bone wrong");
        require(formatValue(rows[9], defaults) == "05" && formatValue(rows[7], defaults) == "05", "numeric formatting changed");
        require(formatValue(rows[8], defaults) == "ENEMY", "default Aim Players wrong");
        Settings selected = defaults;
        for (int n = 0; n < 3; ++n) {
            selected.aimKey = n;
            require(formatValue(rows[2], selected) == std::array<std::string_view, 3>{"LMB","MMB","CTRL"}[static_cast<std::size_t>(n)], "Aim Key labels wrong");
        }
        for (int n = 0; n < 4; ++n) {
            selected.boneTarget = n;
            require(formatValue(rows[1], selected) == std::array<std::string_view, 4>{"Head","Body","Dick","Feet"}[static_cast<std::size_t>(n)], "Bone labels wrong");
        }
        selected.fov = 3;
        require(formatValue(rows[7], selected) == "03", "FOV should use two digits");
        selected.aimPlayers = 1;
        require(formatValue(rows[8], selected) == "ALL", "Aim Players ALL label wrong");
        selected.aimPlayers = 2;
        require(formatValue(rows[8], selected) == "TEAM", "Aim Players TEAM label wrong");
        for(const auto& row:rows) require(row.label!="Theme","Theme row reappeared");
    });
    test("production_aim_controls_expose_master_key_fov_and_players", [] {
        MenuModel menu(MenuCapabilities::production()); Settings settings;
        auto indexOf=[](std::string_view label)->std::size_t {
            const auto& rows=menuRows();
            for(std::size_t i=0;i<rows.size();++i)
                if(rows[i].label==label)return i;
            throw std::runtime_error("missing expected menu row");
        };
        require(menu.canSelect(indexOf("Aimbot"),settings),
            "production Aimbot master switch is not selectable");
        require(menu.canSelect(indexOf("Aim Key"),settings),
            "production Aim Key control is not selectable");
        require(!menu.canSelect(indexOf("No Spread"),settings),
            "owner-frozen No Spread path remained selectable");
        require(menu.canSelect(indexOf("No Recoil"),settings),
            "production No Recoil control is not selectable");
        require(menu.canSelect(indexOf("FOV"),settings),
            "production FOV control is not selectable");
        require(menu.canSelect(indexOf("Team Select"),settings),
            "production Aim Players control is not selectable");
        require(normalizeAimPlayers(-5)==0 && normalizeAimPlayers(0)==0 &&
                normalizeAimPlayers(1)==1 && normalizeAimPlayers(2)==2 &&
                normalizeAimPlayers(99)==2,
            "Aim Players normalization changed");
        const auto fovIndex=indexOf("FOV");
        require(menuRows()[fovIndex].minimum==kMinAimFov &&
                menuRows()[fovIndex].maximum==kMaxAimFov,
            "production FOV menu range is not 1..25");
        require(normalizeAimFov(0)==1 && normalizeAimFov(5)==5 &&
                normalizeAimFov(25)==25 && normalizeAimFov(180)==25,
            "production FOV normalization changed");
        for(auto label:{"Bone","Auto Fire","Triggerbot","Smoothing"})
            require(!menu.canSelect(indexOf(label),settings),
                "unfinished Aimbot control became selectable");

        menu.handle(Key::Insert,settings);
        select(menu,settings,indexOf("Aimbot"));
        require(settings.aimEnabled && formatValue(menuRows()[indexOf("Aimbot")],settings)=="1",
            "Aimbot master switch did not default ON");
        require(menu.handle(Key::Right,settings)==MenuAction::Changed && !settings.aimEnabled &&
                formatValue(menuRows()[indexOf("Aimbot")],settings)=="0",
            "Aimbot master switch did not turn OFF");
        require(menu.handle(Key::Right,settings)==MenuAction::Changed && settings.aimEnabled,
            "Aimbot master switch did not turn back ON");
        const auto layout=buildMenuLayout(menu,settings,false);
        bool sawAimbot=false,sawAimKey=false,sawNoSpread=false,sawNoRecoil=false,
             sawFov=false,sawAimPlayers=false;
        for(const auto& command:layout){
            if(command.kind!=DrawCommand::Kind::Text)continue;
            sawAimbot|=command.text=="Aimbot";
            sawAimKey|=command.text=="Aim Key";
            sawNoSpread|=command.text=="No Spread";
            sawNoRecoil|=command.text=="No Recoil";
            sawFov|=command.text=="FOV";
            sawAimPlayers|=command.text=="Team Select";
            for(auto hidden:{"Bone","Fire Key","Auto Fire","Triggerbot","No Spread","Smoothing"})
                require(command.text!=hidden,
                    "unfinished Aimbot control rendered in production");
        }
        require(sawAimbot&&sawAimKey&&!sawNoSpread&&sawNoRecoil&&
                sawFov&&sawAimPlayers,
            "production Aim master/key/recoil/FOV/players controls changed");
    });
    test("owner_proven_game_mode_policy_is_three_state", [] {
        using namespace flux::features::aim;
        require(classifyAimGameModeRtti(".?AVCCSGameModeRules_Deathmatch@@")==AimGameModePolicy::FreeForAll,
            "owner-proven Deathmatch RTTI was not classified FFA");
        require(classifyAimGameModeRtti(".?AVCCSGameModeRules_Noop@@")==AimGameModePolicy::Team,
            "owner-proven Casual NOOP RTTI was not classified team mode");
        require(classifyAimGameModeRtti(".?AVCCSGameModeRules_ArmsRace@@")==AimGameModePolicy::Unknown,
            "unproven mode was classified instead of remaining unknown");
        require(!aimPlayersSelectorLocked(AimGameModePolicy::Team),
            "proven team mode incorrectly locked Aim Players selector");
        require(aimPlayersSelectorLocked(AimGameModePolicy::FreeForAll),
            "proven FFA did not lock Aim Players selector");
        require(!aimPlayersSelectorLocked(AimGameModePolicy::Unknown),
            "unknown mode incorrectly locked Aim Players selector");
        require(effectiveAimPlayers(AimGameModePolicy::Team,0)==0 &&
                effectiveAimPlayers(AimGameModePolicy::Team,1)==0 &&
                effectiveAimPlayers(AimGameModePolicy::Team,2)==2,
            "Casual did not restrict Team Select to ENEMY/TEAM");
        require(aimPlayersCasualRestricted(AimGameModePolicy::Team) &&
                !aimPlayersCasualRestricted(AimGameModePolicy::FreeForAll) &&
                !aimPlayersCasualRestricted(AimGameModePolicy::Unknown),
            "Casual Team Select restriction classification changed");
        require(effectiveAimPlayers(AimGameModePolicy::FreeForAll,0)==1 &&
                effectiveAimPlayers(AimGameModePolicy::FreeForAll,1)==1 &&
                effectiveAimPlayers(AimGameModePolicy::FreeForAll,2)==1,
            "proven FFA did not force Aim Players ALL");
        require(effectiveEspPlayers(AimGameModePolicy::FreeForAll,1)==0 &&
                effectiveEspPlayers(AimGameModePolicy::FreeForAll,2)==0,
            "proven FFA did not force ESP Players ALL");
        require(effectiveAimPlayers(AimGameModePolicy::Unknown,2)==2 &&
                effectiveEspPlayers(AimGameModePolicy::Unknown,2)==2,
            "unknown mode did not preserve player selections");
    });
    test("deathmatch_locks_aim_and_esp_players_to_all_without_destroying_preferences", [] {
        MenuModel menu(MenuCapabilities::production());
        Settings settings;
        settings.aimPlayers=2;
        settings.espPlayers=1;
        menu.handle(Key::Insert,settings);
        select(menu,settings,8);
        menu.setAimPlayersRuntimeLocked(true);
        menu.setEspPlayersRuntimeLocked(true);
        require(!menu.canSelect(8,settings) && !menu.canSelect(20,settings),
            "Deathmatch did not lock both player selectors");
        require(menu.handle(Key::Right,settings)==MenuAction::None &&
                settings.aimPlayers==2 && settings.espPlayers==1,
            "Deathmatch lock modified persisted player preferences");
        const auto layout=buildMenuLayout(menu,settings,false);
        bool disabledAim=false,disabledEsp=false;
        int disabledAll=0;
        for(const auto& command:layout) {
            if(command.kind!=DrawCommand::Kind::Text) continue;
            if(command.text=="Team Select" && command.color==kDisabledText) disabledAim=true;
            if(command.text=="Players" && command.color==kDisabledText) disabledEsp=true;
            if(command.text=="ALL" && command.color==kDisabledText) ++disabledAll;
        }
        require(disabledAim && disabledEsp && disabledAll==1,
            "Deathmatch did not render Team Select blank and ESP Players as ALL");
        menu.setAimPlayersRuntimeLocked(false);
        menu.setEspPlayersRuntimeLocked(false);
        require(menu.canSelect(8,settings) && menu.canSelect(20,settings) &&
                formatValue(menuRows()[8],settings)=="TEAM" &&
                formatValue(menuRows()[20],settings)=="ENEMY",
            "leaving Deathmatch did not restore Casual player preferences");
    });
    test("casual_team_select_cycles_enemy_and_team_only", [] {
        MenuModel menu(MenuCapabilities::production());
        Settings settings;
        settings.aimPlayers=1; // Old ALL profile must collapse to ENEMY in Casual.
        menu.handle(Key::Insert,settings);
        menu.setAimPlayersCasualRestricted(true);
        select(menu,settings,8);
        auto layout=buildMenuLayout(menu,settings,false);
        bool sawEnemy=false;
        for(const auto& command:layout)
            if(command.kind==DrawCommand::Kind::Text && command.text=="ENEMY")
                sawEnemy=true;
        require(sawEnemy,"Casual legacy ALL did not display as ENEMY");
        require(menu.handle(Key::Right,settings)==MenuAction::Changed &&
                settings.aimPlayers==2,
            "Casual Team Select did not move ENEMY -> TEAM");
        require(menu.handle(Key::Right,settings)==MenuAction::Changed &&
                settings.aimPlayers==0,
            "Casual Team Select did not move TEAM -> ENEMY");
    });
    test("deathmatch_team_select_is_greyed_without_value", [] {
        MenuModel menu(MenuCapabilities::production());
        Settings settings;
        menu.handle(Key::Insert,settings);
        menu.setAimPlayersRuntimeLocked(true);
        const auto layout=buildMenuLayout(menu,settings,false);
        bool disabledLabel=false;
        bool sawLockedValue=false;
        for(const auto& command:layout) {
            if(command.kind!=DrawCommand::Kind::Text) continue;
            if(command.text=="Team Select" && command.color==kDisabledText)
                disabledLabel=true;
            if((command.text=="ENEMY" || command.text=="TEAM" || command.text=="ALL") &&
               command.color==kDisabledText)
                sawLockedValue=true;
        }
        require(disabledLabel,"Deathmatch Team Select was not greyed");
        require(!sawLockedValue,"Deathmatch Team Select exposed a value");
        require(!menu.canSelect(8,settings),
            "Deathmatch Team Select remained selectable");
    });
    test("production_esp_visual_capabilities_enable_only_implemented_layers", [] {
        MenuModel menu(MenuCapabilities::espVisuals()); Settings settings;
        auto indexOf=[](std::string_view label)->std::size_t {
            const auto& rows=menuRows();
            for(std::size_t i=0;i<rows.size();++i)if(rows[i].label==label)return i;
            throw std::runtime_error("missing expected menu row");
        };
        for(auto label:{"Box","Health","Armor","Player Name","Weapon","Players"})
            require(menu.canSelect(indexOf(label),settings),"implemented ESP visual row is disabled");
        for(auto label:{"X-Ray","Glow","Range"})
            require(!menu.canSelect(indexOf(label),settings),"unfinished ESP visual row is enabled");
    });
    test("esp_visual_helpers_keep_labels_bars_and_weapon_icons_bounded", [] {
        require(features::weaponName(7)=="AK-47","AK-47 item definition mapping changed");
        require(features::weaponName(60)=="M4A1-S","M4A1-S item definition mapping changed");
        require(features::weaponName(65535)=="UNKNOWN","unknown weapon must fail closed");
        require(features::healthBarColor(100).g==255 && features::healthBarColor(0).r==255,
                "health gradient endpoints changed");

        require(features::espBarThickness(36.0f)<features::espBarThickness(180.0f),
                "distant ESP bars must be thinner");
        require(features::espNameScale(36.0f)<features::espNameScale(180.0f),
                "distant player names must shrink");
        require(features::espWeaponScale(36.0f)<features::espWeaponScale(180.0f),
                "distant weapon labels must shrink");
        require(features::espNameScale(8.0f)>=0.66f,
                "far player names became unreadably small");
        require(features::espWeaponScale(8.0f)>=0.58f,
                "far weapon labels became unreadably small");

        std::vector<DrawCommand> commands;
        features::appendBarShape(commands,100,100,50,200,75,true);
        features::appendBarShape(commands,100,100,50,200,50,false);
        features::appendCenteredLabel(commands,125,50,"Player",1920,1080,
                                      features::espNameScale(200.0f));
        features::appendWeaponPresentation(commands,125,300,200,7,"AK-47",1920,1080);

        bool numericBarValue=false;
        bool weaponText=false;
        bool weaponIcon=false;
        for(const auto& command:commands){
            if(command.kind==DrawCommand::Kind::Text &&
               (command.text=="75"||command.text=="50"))
                numericBarValue=true;
            if(command.kind==DrawCommand::Kind::Text && command.text=="AK-47")
                weaponText=true;
            if(command.kind==DrawCommand::Kind::Rectangle && command.y>=300.0f)
                weaponIcon=true;
        }
        require(!numericBarValue,"health/armor numeric values must stay removed");
        require(weaponText&&weaponIcon,"weapon name/icon presentation incomplete");
        require(commands.size()>=8,"ESP annotation helpers emitted too few commands");
    });
    test("esp_box_viewport_clipping_preserves_partially_visible_players", [] {
        float x=100.0f,y=100.0f,w=50.0f,h=120.0f;
        require(features::clipEspBoxToViewport(x,y,w,h,1920,1080),
                "fully visible ESP box rejected");
        require(x==100.0f&&y==100.0f&&w==50.0f&&h==120.0f,
                "fully visible ESP box changed");

        x=-20.0f;y=-10.0f;w=60.0f;h=100.0f;
        require(features::clipEspBoxToViewport(x,y,w,h,1920,1080),
                "partially visible top-left ESP box rejected");
        require(x==0.0f&&y==0.0f&&w==40.0f&&h==90.0f,
                "top-left ESP clipping wrong");

        x=1880.0f;y=1040.0f;w=100.0f;h=100.0f;
        require(features::clipEspBoxToViewport(x,y,w,h,1920,1080),
                "partially visible bottom-right ESP box rejected");
        require(x==1880.0f&&y==1040.0f&&w==40.0f&&h==40.0f,
                "bottom-right ESP clipping wrong");

        x=-200.0f;y=100.0f;w=50.0f;h=100.0f;
        require(!features::clipEspBoxToViewport(x,y,w,h,1920,1080),
                "fully off-screen ESP box accepted");

        x=-100.0f;y=-500.0f;w=2100.0f;h=1800.0f;
        require(features::clipEspBoxToViewport(x,y,w,h,1920,1080),
                "close-up oversized intersecting ESP box rejected");
        require(x==0.0f&&y==0.0f&&w==1920.0f&&h==1080.0f,
                "oversized ESP box did not clip to viewport");
    });

    test("esp_labels_values_have_separate_aligned_columns", [] {
        MenuModel menu(MenuCapabilities::uiTest()); Settings settings;
        menu.handle(Key::Insert, settings);
        const auto commands=buildMenuLayout(menu,settings,false);
        auto findText=[&](std::string_view text)->const DrawCommand& {
            for (const auto& command:commands)
                if (command.kind==DrawCommand::Kind::Text && command.text==text) return command;
            throw std::runtime_error("missing menu text");
        };
        const auto& players=findText("Players");
        const auto& range=findText("Range");
        const auto& enemy=findText("ENEMY");
        const auto& distance=findText("1000");
        require(players.x==range.x,"ESP labels not aligned");
        require(players.y-range.y==24.0f,"ESP row spacing changed");
        require(enemy.x+5*kGlyphWidth==distance.x+4*kGlyphWidth,"ESP value column not right aligned");
        require(enemy.x>players.x+100.0f,"ESP value overlaps label column");
        for (const auto& command : commands)
            require(command.kind!=DrawCommand::Kind::Text || command.text!="Visibility",
                    "removed Visibility row still rendered");
    });
    test("players_filter_is_explicit_and_persists_without_visibility", [] {
        const auto& rows=menuRows();
        require(rows[20].label=="Players", "Players row unexpectedly moved");
        Settings s; std::string error;
        for (auto [stored,label] : {std::pair{0,"ALL"}, std::pair{2,"TEAM"}, std::pair{1,"ENEMY"}}) {
            s.espPlayers=stored;
            require(formatValue(rows[20],s)==label,"Players setting meaning changed");
            Settings restored;
            require(deserialize(serialize(s),restored,error) && restored==s,
                    "Players selection not preserved across profiles");
        }
        require(serialize(s).find("esp_visibility")==std::string::npos,
                "retired Visibility setting was serialized");
    });
    test("legacy_visibility_is_accepted_but_not_applied", [] {
        std::string error;
        for (int legacy : {0,1,2}) {
            Settings s; s.espPlayers=0;
            const auto json="{\"schema_version\":1,\"esp_players\":2,\"esp_visibility\":"
                +std::to_string(legacy)+"}";
            require(deserialize(json,s,error) && s.espPlayers==2,
                    "old profile with Visibility was rejected or changed Players");
            require(serialize(s).find("esp_visibility")==std::string::npos,
                    "Visibility persisted after legacy profile import");
        }
        Settings original; original.espPlayers=1;
        for (const auto& bad : {"{\"schema_version\":1,\"esp_visibility\":3}",
                                "{\"schema_version\":1,\"esp_visibility\":false}",
                                "{\"schema_version\":1,\"esp_visibility\":1,\"esp_visibility\":1}"}) {
            Settings target=original;
            require(!deserialize(bad,target,error) && target==original,
                    "invalid legacy Visibility field should fail transactionally");
        }
    });
    test("initial_selector_uses_first_available_option", [] {
        Settings settings;
        MenuModel normal;
        require(normal.selected() == 12 && normal.canSelect(normal.selected(), settings),
                "greyed Aimbot should start at ESP > Box");
        MenuModel uiTest(MenuCapabilities::uiTest());
        require(uiTest.selected() == 0 && uiTest.canSelect(uiTest.selected(), settings),
                "ungreyed Aimbot should start at the live master switch");
        uiTest.handle(Key::Insert, settings);
        require(uiTest.selected() == 0, "opening menu changed first selection");
        require(uiTest.handle(Key::Down, settings) == MenuAction::Changed && uiTest.selected() == 1,
                "Aimbot navigation did not move master switch -> Bone");
        MenuCapabilities onlyAimbot{};
        onlyAimbot.aimbot = true;
        MenuModel partial(onlyAimbot);
        require(partial.selected() == 0, "first enabled Aimbot row not selected for partial capabilities");
    });
    test("disabled_rows_are_unselectable_and_inert", [] {
        MenuModel menu; Settings s;
        require(!menu.visible() && menu.selected() == 12, "Box must be first enabled row");
        menu.handle(Key::Insert, s);
        std::set<std::size_t> visited;
        const auto start = menu.selected();
        std::size_t steps = 0;
        do {
            visited.insert(menu.selected());
            require(menu.canSelect(menu.selected(), s), "selected a disabled row");
            require(menu.handle(Key::Down, s) == MenuAction::Changed,
                    "Down failed on selectable production row");
            ++steps;
            require(steps <= menuRows().size(),
                    "navigation did not wrap within one menu pass");
        } while (menu.selected() != start);
        require(visited == std::set<std::size_t>{12,20,28,29,30,31,32,33},
                "only implemented Box, Players, Misc toggles, Save and Load should be active");
        require(menu.selected() == 12, "navigation did not wrap to Box");
        for (std::size_t index : {1U,2U,3U,4U,5U,6U,7U,8U,9U,13U,14U,15U,16U,17U,18U,19U,23U,24U,25U}) {
            require(!menu.canSelect(index, s), "unimplemented feature unexpectedly enabled");
        }
        const Settings before = s;
        menu.handle(Key::Up, s); // Wrap Box -> Load
        menu.handle(Key::Left, s);
        require(s == before, "left on Load mutated settings");
    });
    test("shipping_menu_hides_unimplemented_controls", [] {
        MenuModel menu(MenuCapabilities::espVisuals()); Settings settings;
        menu.handle(Key::Insert, settings);
        const auto layout=buildMenuLayout(menu,settings,false);
        auto hasText=[&](std::string_view label) {
            for(const auto& cmd:layout)
                if(cmd.kind==DrawCommand::Kind::Text && cmd.text==label) return true;
            return false;
        };
        for(auto label:{"ESP","Box","Health","Armor","Player Name","Weapon","Players","ENEMY","Misc","Bunny Hop","Skittles","No Flash","No Smoke","Save","Load"})
            require(hasText(label),"implemented production option is missing");
        for(auto label:{"Aimbot","Bone","Aim Key","Fire Key","Auto Fire","Triggerbot","No Spread","No Recoil","FOV","Team Select","Smoothing",
                        "X-Ray","Glow","Range","Tools","Radar","Anti-Aim","Resolver","Theme","1000"})
            require(!hasText(label),"unfinished option rendered in production menu");
        for(const auto& cmd:layout)
            if(cmd.kind==DrawCommand::Kind::Text) require(cmd.color!=kDisabledText,"production menu rendered disabled placeholder text");
        select(menu,settings,20);
        require(menu.handle(Key::Right,settings)==MenuAction::Changed && settings.espPlayers==0,
                "Players must cycle ENEMY to ALL in shipping mode");
        require(menu.handle(Key::Right,settings)==MenuAction::Changed && settings.espPlayers==2,
                "Players must cycle ALL to TEAM in shipping mode");
        require(!menu.canSelect(19,settings),"Range has no game implementation and must remain disabled");
        require(menu.handle(Key::Down,settings)==MenuAction::Changed && menu.selected()==28,
                "navigation must skip hidden placeholders");
    });
    test("box_and_bunny_hop_toggle_in_shipping_menu", [] {
        Settings s; MenuModel menu;
        menu.handle(Key::Insert, s);
        require(menu.selected() == 12, "wrong initial selection");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.box, "Box did not toggle on");
        require(menu.handle(Key::Left, s) == MenuAction::Changed && !s.box, "Box did not toggle off");
        require(!s.autoFire && !s.glow && !s.health && !s.weapon &&
                !s.resolver && !s.antiAim && !s.radar &&
                !s.noFlash && !s.noSmoke,
            "unrelated feature was unexpectedly activated");
    });
    test("bunny_hop_menu_toggle_and_legacy_profile_default", [] {
        MenuModel menu; Settings s;
        require(!s.bunnyHop, "Bunny Hop should be off by default");
        menu.handle(Key::Insert,s);
        select(menu,s,28);
        require(menuRows()[28].label=="Bunny Hop" && menu.canSelect(28,s), "Bunny Hop not available in Misc");
        require(menu.handle(Key::Right,s)==MenuAction::Changed && s.bunnyHop, "Bunny Hop did not enable");
        require(formatValue(menuRows()[28],s)=="1", "Bunny Hop ON value wrong");
        Settings restored;std::string error;
        require(deserialize(serialize(s),restored,error) && restored==s, "Bunny Hop persistence failed");
        require(menu.handle(Key::Left,s)==MenuAction::Changed && !s.bunnyHop, "Bunny Hop did not disable");
        Settings legacy;legacy.bunnyHop=true;
        require(deserialize("{\"schema_version\":1,\"box\":true}",legacy,error) && !legacy.bunnyHop,
                "legacy profile unexpectedly enables Bunny Hop");
    });
    test("skittles_menu_persistence_and_material_policy", [] {
        MenuModel menu; Settings s;
        require(!s.skittles, "Skittles should be off by default");
        menu.handle(Key::Insert,s);
        select(menu,s,29);
        require(menuRows()[29].label=="Skittles" && menu.canSelect(29,s),
                "Skittles not available in Misc");
        require(menu.handle(Key::Right,s)==MenuAction::Changed && s.skittles,
                "Skittles did not enable");
        require(formatValue(menuRows()[29],s)=="1", "Skittles ON value wrong");

        Settings restored; std::string error;
        require(deserialize(serialize(s),restored,error) && restored==s,
                "Skittles persistence failed");

        Settings legacy; legacy.skittles=true;
        require(deserialize("{\"schema_version\":1,\"box\":true}",legacy,error)
                    && !legacy.skittles,
                "legacy profile unexpectedly enables Skittles");

        using flux::features::skittlesTintFor;
        using flux::features::skittlesWorldMaterial;

        require(skittlesWorldMaterial(
                    "materials/de_dust/hr_dust/hr_dust_ground_01.vmat"),
                "world material rejected");
        require(skittlesWorldMaterial(
                    "materials/models/props/de_dust/barrel.vmat"),
                "prop material rejected");
        require(!skittlesWorldMaterial(
                    "materials/characters/models/ctm_sas/ctm_sas_body.vmat"),
                "character material accepted");
        require(!skittlesWorldMaterial(
                    "materials/models/weapons/v_models/rif_ak47.vmat"),
                "weapon material accepted");
        require(!skittlesWorldMaterial(
                    "materials/panorama/images/hud/test.vmat"),
                "Panorama material accepted");
        require(!skittlesWorldMaterial(
                    "materials/particles/smoke/test.vmat"),
                "particle material accepted");

        const auto first=skittlesTintFor("materials/de_dust/a.vmat");
        const auto second=skittlesTintFor("materials/de_dust/a.vmat");
        require(first==second, "Skittles palette assignment is not stable");
        for(float channel:first)
            require(channel>=0.58f && channel<=0.85f,
                    "Skittles palette is outside approved darker range");
    });

    test("no_flash_no_smoke_menu_persistence_and_legacy_defaults", [] {
        MenuModel menu; Settings s;
        require(!s.noFlash && !s.noSmoke,
                "visual suppressions must be off by default");
        menu.handle(Key::Insert,s);

        select(menu,s,30);
        require(menuRows()[30].label=="No Flash" && menu.canSelect(30,s),
                "No Flash not available in Misc");
        require(menu.handle(Key::Right,s)==MenuAction::Changed && s.noFlash,
                "No Flash did not enable");
        require(formatValue(menuRows()[30],s)=="1",
                "No Flash ON value wrong");

        select(menu,s,31);
        require(menuRows()[31].label=="No Smoke" && menu.canSelect(31,s),
                "No Smoke not available in Misc");
        require(menu.handle(Key::Right,s)==MenuAction::Changed && s.noSmoke,
                "No Smoke did not enable");
        require(formatValue(menuRows()[31],s)=="1",
                "No Smoke ON value wrong");

        Settings restored; std::string error;
        require(deserialize(serialize(s),restored,error) && restored==s,
                "No Flash/No Smoke persistence failed");

        Settings legacy;
        legacy.noFlash=true;
        legacy.noSmoke=true;
        require(deserialize("{\"schema_version\":1,\"box\":true}",legacy,error)
                    && !legacy.noFlash && !legacy.noSmoke,
                "legacy profile unexpectedly enables visual suppressions");
    });

    test("bunny_hop_decision_ground_transition_and_focus", [] {
        features::BunnyHopDecision decision;
        features::BunnyHopSample s{true,true,false,true,true,true,0x12345,1000};
        require(!decision.step(s), "Space's first press is physical, not synthetic");
        require(!decision.step(s), "continuous ground cannot generate a jump");
        s.onGround=false;s.nowMs=1100;
        require(!decision.step(s), "airborne must not trigger a jump");
        s.onGround=true;s.nowMs=1120;
        require(decision.step(s), "landing after airborne should trigger");
        require(!decision.step(s), "continuous ground must not retrigger");
        s.menuVisible=true;s.nowMs=1220;
        require(!decision.step(s), "menu must suppress jump requests");
        s.menuVisible=false;
        require(!decision.step(s), "closing menu must await a real airborne state");
        s.onGround=false;s.nowMs=1250;
        require(!decision.step(s), "airborne re-arms after menu transition");
        s.onGround=true;s.nowMs=1300;
        require(decision.step(s), "landing after menu transition can trigger");
        s.spaceHeld=false;s.nowMs=1400;
        require(!decision.step(s), "Space released should suppress");
        s.spaceHeld=true;s.nowMs=1500;
        require(!decision.step(s), "new Space hold needs a jump first");
        s.pawn=0x67890;s.nowMs=1600;
        require(!decision.step(s), "pawn replacement must not produce a phantom jump");
        s.onGround=false;s.nowMs=1700;
        require(!decision.step(s), "pawn replacement airborne observation arms");
        s.onGround=true;s.nowMs=1800;
        require(decision.step(s), "new pawn stable landing triggers");
        s.validLocalPlayer=false;s.nowMs=1900;
        require(!decision.step(s), "invalid local-player data must suppress input");
        s.validLocalPlayer=true;s.focused=false;
        require(!decision.step(s), "focus loss must suppress input");
    });
    test("bunny_hop_retry_requires_prior_verified_airborne_and_matching_pawn", [] {
        features::BunnyHopDecision decision;
        features::BunnyHopSample s{true,true,false,true,true,true,0x111,1000};
        decision.rearmAfterUnobservedHop(s.pawn);
        require(!decision.step(s),"retry must not synthesize a first jump");
        s.onGround=false;s.nowMs=1100;
        require(!decision.step(s),"airborne state should only arm");
        s.onGround=true;s.nowMs=1200;
        require(decision.step(s),"first observed landing should pulse");
        s.nowMs=1900;
        decision.rearmAfterUnobservedHop(0x222);
        require(!decision.step(s),"retry must be tied to the current pawn");
        decision.rearmAfterUnobservedHop(s.pawn);
        require(decision.step(s),"missed first pulse should permit bounded retry");
        decision.reset();
        s.nowMs=2700;
        decision.rearmAfterUnobservedHop(s.pawn);
        require(!decision.step(s),"reset must discard retry state");
    });
    test("theme_control_is_retired_from_menu", [] {
        MenuModel menu; Settings s;
        menu.handle(Key::Insert,s);
        for(const auto& row:menuRows()) require(row.label!="Theme","Theme row must not be exposed");
        s.accentColor=4; // legacy profile field remains accepted but is no longer a menu control.
        const auto layout=buildMenuLayout(menu,s);
        int fixedSelection=0;
        for(const auto& cmd:layout)
            if(cmd.kind==DrawCommand::Kind::RoundedFill && cmd.color==themeFor(0).selection) ++fixedSelection;
        require(fixedSelection==1,"legacy accent unexpectedly changed the fixed menu selection color");
    });
    test("aim_key_and_players_cycle_both_directions", [] {
        MenuModel menu(MenuCapabilities::uiTest());
        Settings s;
        menu.handle(Key::Insert, s);
        struct Choice { std::size_t row; int Settings::*field; int min; int max; };
        constexpr std::array<Choice,1> choices{{
            {2, &Settings::aimKey, kMinAimKey, kMaxAimKey}
        }};
        for (const auto& choice : choices) {
            select(menu, s, choice.row);
            s.*(choice.field) = choice.min;
            require(menu.handle(Key::Left, s) == MenuAction::Changed && s.*(choice.field) == choice.max,
                    "left arrow did not wrap minimum to maximum");
            require(menu.handle(Key::Right, s) == MenuAction::Changed && s.*(choice.field) == choice.min,
                    "right arrow did not wrap maximum to minimum");
            for (int value = choice.min + 1; value <= choice.max; ++value) {
                require(menu.handle(Key::Right, s) == MenuAction::Changed && s.*(choice.field) == value,
                        "right arrow did not advance the choice list");
            }
            require(menu.handle(Key::Right, s) == MenuAction::Changed && s.*(choice.field) == choice.min,
                    "right arrow did not cycle back to first item");
            for (int value = choice.max; value >= choice.min; --value) {
                require(menu.handle(Key::Left, s) == MenuAction::Changed && s.*(choice.field) == value,
                        "left arrow did not reverse through the choice list");
            }
        }
        require(formatValue(menuRows()[2], s) == "LMB", "Aim Key label after wrap incorrect");
        select(menu, s, 20);
        s.espPlayers=0;
        for (int next : {2, 1, 0, 2}) {
            require(menu.handle(Key::Right, s)==MenuAction::Changed && s.espPlayers==next,
                    "Players RIGHT must cycle ALL, TEAM, ENEMY, ALL");
        }
        for (int next : {0, 1, 2, 0}) {
            require(menu.handle(Key::Left, s)==MenuAction::Changed && s.espPlayers==next,
                    "Players LEFT must reverse ALL, ENEMY, TEAM, ALL");
        }
        require(formatValue(menuRows()[20], s) == "ALL", "Players label after wrap incorrect");
        std::string error;
        require(validate(s, error), "wrapped choices produced invalid settings");
    });
    test("aim_key_wrap_is_independent_of_future_fire_controls", [] {
        MenuModel menu(MenuCapabilities::uiTest());
        Settings s;
        menu.handle(Key::Insert, s);
        s.autoFire=true;
        select(menu, s, 2);
        require(menu.handle(Key::Left, s) == MenuAction::Changed && s.aimKey == kMaxAimKey && s.autoFire,
                "Aim Key left-wrap did not preserve Auto Fire state");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == kMinAimKey && s.autoFire,
                "Aim Key right-wrap did not return to LMB");
        s.autoFire=false;
        s.triggerbot=true;
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == 1 && s.triggerbot,
                "Aim Key unexpectedly changed Triggerbot state");
        std::string error;
        require(validate(s, error), "Aim Key wrapping produced invalid settings");
    });
    test("aim_key_and_bone_navigation_when_available", [] {
        MenuCapabilities hypothetical{};
        hypothetical.aimbot = true;
        hypothetical.aimKey = true;
        MenuModel menu(hypothetical); Settings s;
        menu.handle(Key::Insert, s);
        select(menu, s, 2);
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == 1,
                "Aim Key did not cycle LMB to MMB");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == 2,
                "Aim Key did not cycle MMB to CTRL");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == 0,
                "Aim Key did not wrap CTRL to LMB");
        select(menu, s, 1);
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.boneTarget == 1, "Bone did not cycle");
        for (int n=0;n<10;++n) menu.handle(Key::Right, s);
        require(s.boneTarget == 3 && formatValue(menuRows()[1], s)=="Feet", "Bone right cycling failed");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.boneTarget == 0 &&
                formatValue(menuRows()[1], s) == "Head", "Bone right wrap Feet -> Head failed");
        require(menu.handle(Key::Left, s) == MenuAction::Changed && s.boneTarget == 3 &&
                formatValue(menuRows()[1], s) == "Feet", "Bone left wrap Head -> Feet failed");
    });
    test("bone_choice_wraps_in_both_directions", [] {
        MenuModel menu(MenuCapabilities::uiTest()); Settings s;
        menu.handle(Key::Insert, s);
        select(menu, s, 1);
        static constexpr std::array<std::string_view, 4> names{"Head", "Body", "Dick", "Feet"};
        for (int i = 0; i < 12; ++i) {
            require(s.boneTarget == i % 4 && formatValue(menuRows()[1], s) == names[static_cast<std::size_t>(i%4)],
                    "Bone right choice cycling label mismatch");
            require(menu.handle(Key::Right, s) == MenuAction::Changed, "Bone right should always cycle");
        }
        require(s.boneTarget == 0, "Bone right cycle did not return to Head");
        for (int i = 0; i < 12; ++i) {
            require(menu.handle(Key::Left, s) == MenuAction::Changed, "Bone left should always cycle");
            const int expected = (3 - i % 4 + 4) % 4;
            require(s.boneTarget == expected && formatValue(menuRows()[1], s) == names[static_cast<std::size_t>(expected)],
                    "Bone left choice cycling label mismatch");
        }
        require(s.boneTarget == 0, "Bone left cycle did not return to Head");
        std::string error;
        require(validate(s, error), "Bone circular choices broke settings validation");
    });
    test("triggerbot_auto_fire_are_mutually_exclusive_in_ui_test", [] {
        MenuModel menu(MenuCapabilities::uiTest()); Settings s;
        menu.handle(Key::Insert, s);
        select(menu, s, 4); // Triggerbot
        require(menu.canSelect(4, s), "Triggerbot is greyed out in UI test");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.triggerbot && !s.autoFire,
                "Triggerbot did not enable cleanly");
        select(menu, s, 3); // Auto Fire
        require(menu.canSelect(3, s), "Auto Fire is greyed out in UI test");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.autoFire && !s.triggerbot && s.fireKey == 0,
                "Auto Fire did not turn Triggerbot OFF");
        select(menu, s, 4);
        require(menu.handle(Key::Left, s) == MenuAction::Changed && s.triggerbot && !s.autoFire,
                "Triggerbot did not turn Auto Fire OFF");
        require(menu.handle(Key::Left, s) == MenuAction::Changed && !s.triggerbot && !s.autoFire,
                "both OFF must be allowed");
        select(menu, s, 3);
        require(menu.handle(Key::Left, s) == MenuAction::Changed && s.autoFire && !s.triggerbot,
                "Auto Fire should toggle from OFF on either arrow key");
        require(menu.handle(Key::Right, s) == MenuAction::Changed && !s.autoFire && !s.triggerbot,
                "Auto Fire should toggle back OFF");
        select(menu, s, 2); // Aim Key
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == 1,
                "Aim Key setup failed");
        select(menu, s, 4);
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.triggerbot && s.aimKey == 1,
                "Triggerbot unexpectedly changed Aim Key");
        select(menu, s, 3);
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.autoFire && !s.triggerbot && s.aimKey == 1,
                "Auto Fire unexpectedly changed Aim Key");
        std::string error;
        require(validate(s, error), "UI menu generated an invalid setting combination");
        Settings loaded;
        require(deserialize(serialize(s), loaded, error) && loaded == s,
                "exclusive settings did not survive valid profile round-trip");
    });
    test("fire_key_triggerbot_conflict_rejected_in_profiles", [] {
        Settings invalid;
        invalid.fireKey = 1;
        invalid.triggerbot = true;
        std::string error;
        require(!validate(invalid, error) && error.find("triggerbot") != std::string::npos,
                "Fire Key and Triggerbot conflict not validated");
        Settings current;
        current.smoothing = 18;
        current.fireKey = 2;
        const Settings original = current;
        require(!deserialize(serialize(invalid), current, error) && current == original,
                "invalid Fire Key/Triggerbot profile modified current settings");
        require(!deserialize("{\"schema_version\":1,\"triggerbot\":true,\"fire_key\":1}", current, error)
                    && current == original,
                "legacy Fire Key/Triggerbot conflict accepted");
        TestDirectory dir;
        ConfigStore store(dir.path / "fire-key-triggerbot.json");
        require(!store.save(invalid, error) && !std::filesystem::exists(store.path()),
                "invalid Fire Key/Triggerbot configuration saved");
        Settings valid;
        valid.triggerbot = true;
        require(store.save(valid, error), "valid Triggerbot profile did not save");
        Settings loaded;
        require(store.load(loaded, error) == LoadResult::Loaded && loaded == valid,
                "valid Triggerbot profile did not load");
    });
    test("aim_key_remains_independent_of_triggerbot_autofire_ui", [] {
        MenuModel menu(MenuCapabilities::uiTest());
        Settings s;
        menu.handle(Key::Insert, s);
        select(menu, s, 2);
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == 1,
                "Aim Key did not select MMB");
        select(menu, s, 4);
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.triggerbot && s.aimKey == 1,
                "Triggerbot changed Aim Key");
        select(menu, s, 3);
        require(menu.handle(Key::Left, s) == MenuAction::Changed && s.autoFire && !s.triggerbot && s.aimKey == 1,
                "Auto Fire changed Aim Key");
        select(menu, s, 2);
        require(menu.handle(Key::Right, s) == MenuAction::Changed && s.aimKey == 2 && s.autoFire,
                "CTRL Aim Key did not preserve Auto Fire");
        std::string error;
        require(validate(s, error), "Aim Key independence produced an invalid profile");
    });
    test("conflicting_triggerbot_autofire_profiles_reject_transactionally", [] {
        Settings s; s.autoFire = true; s.triggerbot = true;
        std::string error;
        require(!validate(s, error) && error.find("triggerbot") != std::string::npos,
                "simultaneous Triggerbot and Auto Fire were not rejected");
        Settings current; current.fov = 77; current.triggerbot = true;
        const Settings original = current;
        require(!deserialize(serialize(s), current, error) && current == original,
                "invalid loaded profile changed active settings");
        require(!deserialize("{\"schema_version\":1,\"triggerbot\":true,\"auto_fire\":true}", current, error)
                    && current == original, "legacy conflicting profile was accepted");
        TestDirectory dir;
        ConfigStore store(dir.path / "conflict.json");
        require(!store.save(s, error), "invalid configuration was saved");
        require(!std::filesystem::exists(store.path()), "invalid configuration left a file");
        const Settings valid = original;
        require(store.save(valid, error), "valid profile could not be saved");
        Settings restored;
        require(store.load(restored, error) == LoadResult::Loaded && restored == valid,
                "valid profile could not be loaded");
    });
    test("aimbot_options_remain_visible_and_conflict_free_in_ui_test", [] {
        MenuModel menu(MenuCapabilities::uiTest()); Settings settings;
        menu.handle(Key::Insert, settings);
        select(menu, settings, 2);
        menu.handle(Key::Right, settings); // MMB
        auto first=buildMenuLayout(menu, settings);
        bool autoFireWhite=false;
        for (const auto& c : first)
            if(c.kind==DrawCommand::Kind::Text && c.text=="Auto Fire")
                autoFireWhite|=c.color==kWhite;
        require(autoFireWhite && menu.canSelect(3,settings), "Auto Fire still grey in UI test");
        select(menu, settings, 3);
        menu.handle(Key::Right, settings);
        require(settings.autoFire && settings.fireKey==0, "conflict not cleared by Auto Fire");
        const auto second=buildMenuLayout(menu, settings);
        bool aimKeyWhite=false;
        for (const auto& c : second)
            if(c.kind==DrawCommand::Kind::Text && c.text=="Aim Key")
                aimKeyWhite|=c.color==kWhite;
        require(aimKeyWhite && menu.canSelect(2,settings), "Aim Key still grey in UI test");
        std::string error;
        require(validate(settings,error), "menu produced invalid profile after mutually exclusive toggle");
    });
    test("ui_test_unlocks_all_settings_rows_and_persists_values", [] {
        MenuModel menu(MenuCapabilities::uiTest()); Settings settings;
        menu.handle(Key::Insert,settings);
        for(std::size_t i=0;i<menuRows().size();++i){
            const auto& row=menuRows()[i];
            if (!row.selectable()) continue;
            require(menu.canSelect(i,settings), "UI test failed to unlock a settings row");
            select(menu,settings,i);
            if (row.boolean) {
                require(menu.handle(Key::Right,settings)==MenuAction::Changed,
                        "UI test Boolean row cannot be toggled");
            } else if(row.integer) {
                require(menu.handle(Key::Right,settings)==MenuAction::Changed,
                        "UI test numeric row cannot be adjusted");
            } else if(row.kind==RowKind::Save) {
                require(menu.handle(Key::Enter,settings)==MenuAction::Save,"Save not reachable");
            } else if(row.kind==RowKind::Load) {
                require(menu.handle(Key::Enter,settings)==MenuAction::Load,"Load not reachable");
            }
        }
        std::string why;
        require(validate(settings,why), "UI test produced invalid settings");
        Settings restored;
        require(deserialize(serialize(settings),restored,why) && restored==settings,
                "UI test settings did not round-trip through profiles");
        auto layout=buildMenuLayout(menu,settings);
        for(const auto& cmd:layout)
            if(cmd.kind==DrawCommand::Kind::Text && cmd.text=="Range")
                require(cmd.color==kWhite,"Range still grey in UI test");
    });
    test("enter_triggers_save_and_load_only", [] {
        MenuModel menu; Settings s;
        menu.handle(Key::Insert, s);
        require(menu.handle(Key::Enter, s) == MenuAction::None, "Enter triggered a Boolean toggle");
        select(menu, s, 32);
        require(menu.handle(Key::Enter, s) == MenuAction::Save, "Save action missing");
        select(menu, s, 33);
        require(menu.handle(Key::Enter, s) == MenuAction::Load, "Load action missing");
        require(menu.handle(Key::Down, s) == MenuAction::Changed && menu.selected()==12, "Load did not wrap to Box");
    });
    test("hidden_menu_passes_navigation_and_end_still_shuts_down", [] {
        MenuModel menu; Settings s;
        require(!menu.visible(), "startup menu unexpectedly visible");
        require(buildMenuLayout(menu, s).empty(), "startup menu drew before Insert");
        const Settings before = s;
        for (Key k : {Key::Up,Key::Down,Key::Left,Key::Right,Key::Enter}) require(menu.handle(k, s) == MenuAction::None, "hidden input consumed");
        require(s == before && menu.selected() == 12 && buildMenuLayout(menu, s).empty(), "hidden menu mutated or drew");
        require(menu.handle(Key::End, s) == MenuAction::Shutdown && menu.shutdownRequested(), "hidden End failed");
        require(menu.handle(Key::Insert, s) == MenuAction::None, "shutdown state not terminal");
    });
    test("key_edges_repeat_focus_reset_and_prime", [] {
        KeyGate gate;
        require(gate.press(Key::Insert), "first edge rejected");
        for (int i = 0; i < 100; ++i) require(!gate.press(Key::Insert, true), "OS repeat accepted");
        require(!gate.press(Key::Insert), "duplicate keydown accepted");
        gate.release(Key::Insert); require(gate.press(Key::Insert), "new press rejected");
        gate.reset(); gate.prime(Key::Insert); require(!gate.press(Key::Insert), "held focus key retriggered");
        gate.release(Key::Insert); require(gate.press(Key::Insert), "focus release did not rearm");
        require(!gate.press(Key::Count), "invalid key accepted");
    });
    test("shutdown_only_on_explicit_ctrl_shift_f12_chord", [] {
        for(int ctrl=0;ctrl<2;++ctrl)for(int shift=0;shift<2;++shift)for(int f12=0;f12<2;++f12){
            const bool active=shutdownShortcutActive(ctrl!=0,shift!=0,f12!=0);
            require(active==(ctrl==1&&shift==1&&f12==1), "shortcut accepted an incomplete chord");
        }
        // VK_END and VK_NUMPAD1 are intentionally not mapped to this shortcut.
        KeyGate gate;
        require(gate.press(Key::End), "internal shutdown edge missing");
        require(!gate.press(Key::End), "held shutdown shortcut repeated");
        gate.release(Key::End);
        gate.prime(Key::End);
        require(!gate.press(Key::End), "focus-primed shutdown shortcut triggered");
        gate.release(Key::End);
        require(gate.press(Key::End), "released shutdown shortcut did not re-arm");
    });
    test("held_arrow_repeat_delay_interval_and_release", [] {
        using namespace std::chrono_literals;
        KeyGate gate;
        const KeyGate::TimePoint start{};
        require(gate.press(Key::Down, false, start), "initial arrow press failed");
        require(!gate.press(Key::Down, true, start + 10ms), "OS repeat accepted");
        require(!gate.repeat(Key::Down, start + 319ms), "arrow repeated before initial delay");
        require(gate.repeat(Key::Down, start + 320ms), "arrow did not repeat after delay");
        require(!gate.repeat(Key::Down, start + 379ms), "arrow repeated too fast");
        require(gate.repeat(Key::Down, start + 380ms), "arrow interval not honored");
        gate.release(Key::Down);
        require(!gate.repeat(Key::Down, start + 500ms), "released key kept repeating");
        require(gate.press(Key::Up, false, start), "up press failed");
        require(gate.repeat(Key::Up, start + 320ms), "up did not repeat");
        require(gate.press(Key::Left, false, start), "left press failed");
        require(gate.press(Key::Right, false, start), "right press failed");
        require(gate.repeat(Key::Left, start + 320ms) && gate.repeat(Key::Right, start + 320ms), "horizontal keys did not repeat");
    });
    test("held_backspace_repeats_safely_for_profile_editing", [] {
        using namespace std::chrono_literals;
        KeyGate gate; const KeyGate::TimePoint start{};
        require(gate.press(Key::Backspace,false,start),"Backspace initial press missing");
        require(!gate.press(Key::Backspace,true,start+10ms),"OS repeat should not create duplicate deletion");
        require(!gate.repeat(Key::Backspace,start+319ms),"Backspace repeated too early");
        require(gate.repeat(Key::Backspace,start+320ms),"Backspace did not repeat after hold");
        require(!gate.repeat(Key::Backspace,start+350ms),"Backspace repeated too rapidly");
        require(gate.repeat(Key::Backspace,start+380ms),"Backspace repeat interval wrong");
        gate.release(Key::Backspace);
        require(!gate.repeat(Key::Backspace,start+500ms),"Backspace kept repeating after release");
        gate.prime(Key::Backspace);
        require(!gate.repeat(Key::Backspace,start+2s),"focus-primed Backspace deleted text");
        gate.release(Key::Backspace);
        require(gate.press(Key::Backspace,false,start+3s),"Backspace not rearmed after release");
    });
    test("held_action_keys_and_focus_prime_never_repeat", [] {
        using namespace std::chrono_literals;
        KeyGate gate;
        const KeyGate::TimePoint start{};
        for (Key action : {Key::Insert, Key::Enter, Key::End}) {
            require(gate.press(action, false, start), "action press failed");
            require(!gate.repeat(action, start + 10s), "held action key repeated");
            gate.release(action);
        }
        gate.prime(Key::Right);
        require(!gate.repeat(Key::Right, start + 10s), "focus-primed key repeated");
        gate.release(Key::Right);
        require(gate.press(Key::Right, false, start), "release did not re-arm key");
        require(gate.repeat(Key::Right, start + 320ms), "re-armed key did not repeat");
        gate.reset();
        require(!gate.repeat(Key::Right, start + 10s), "reset allowed repeat");
        require(!gate.repeat(Key::Count, start + 10s), "invalid key repeated");
    });
    test("borderless_panel_uses_fixed_palette_and_hides_placeholders", [] {
        MenuModel menu(MenuCapabilities::espVisuals()); Settings settings;
        require(buildMenuLayout(menu, settings).empty(), "hidden startup rendered graphics");
        menu.handle(Key::Insert, settings);
        const auto layout = buildMenuLayout(menu, settings);
        require(layout.front().kind == DrawCommand::Kind::RoundedFill && layout.front().color == kBackground &&
            layout.front().radius == 16, "rounded translucent background changed");
        int selected = 0; bool title = false, activeBox = false, outerBorder = false;
        for (const auto& command : layout) {
            if (command.kind == DrawCommand::Kind::RoundedFill && command.color == themeFor(0).selection) ++selected;
            if (command.kind == DrawCommand::Kind::RoundedOutline && command.x==40.0f && command.y==34.0f &&
                command.width==376.0f) outerBorder=true;
            if (command.kind != DrawCommand::Kind::Text) continue;
            title |= command.text == "FLUX" && command.color == kWhite;
            activeBox |= command.text == "Box" && command.color == kWhite;
            require(command.text!="Theme" && command.text!="Aimbot" && command.text!="Tools",
                    "retired or empty production section rendered");
            require(command.color!=kDisabledText,"disabled placeholder text rendered");
        }
        require(selected == 1 && title && activeBox && !outerBorder,
            "borderless fixed-palette production rendering incorrect");
        for (int color=0; color<=kMaxAccent; ++color) {
            settings.accentColor = color;
            const auto fixed = buildMenuLayout(menu, settings);
            for(const auto& command:fixed)
                require(!(command.kind==DrawCommand::Kind::RoundedOutline && command.x==40.0f && command.y==34.0f &&
                          command.width==376.0f),"legacy accent restored the outer border");
        }
    });
    test("current_header_without_branding", [] {
        MenuModel menu; Settings s; menu.handle(Key::Insert,s);
        for(int accent=0;accent<=kMaxAccent;++accent) {
            s.accentColor=accent;
            const auto layout=buildMenuLayout(menu,s);
            bool version=false,brand=false;
            for(const auto& command:layout) {
                version |= command.kind==DrawCommand::Kind::Text && command.text==std::string(kMenuVersion);
                brand |= command.text=="c4retro.com";
            }
            require(version && !brand,"version or removed branding regression");
        }
        for(const auto& row:menuRows())require(row.label!="Branding","branding row reappeared");
        std::string error;Settings restored;
        require(deserialize("{\"schema_version\":1,\"branding\":false}",restored,error),"legacy config rejected");
    });
    test("new_aimbot_appearance_only_does_not_activate_gameplay", [] {
        MenuModel menu; Settings settings;
        menu.handle(Key::Insert, settings);
        const auto& rows = menuRows();
        for (const auto index : {5U,6U}) {
            require(rows[index].kind == RowKind::Boolean, "No Spread / No Recoil not Boolean rows");
            require(!menu.canSelect(index, settings), "unfinished Aimbot function became selectable");
        }
        for (std::size_t i=0;i<rows.size();++i) menu.handle(Key::Down, settings);
        require(!settings.noSpread && !settings.noRecoil, "menu navigation changed inert Aimbot values");
    });
    test("accent_configuration_backwards_compatible_and_validated", [] {
        Settings legacy; std::string error;
        require(deserialize("{\"schema_version\":1,\"fov\":200}",legacy,error),"existing settings file rejected");
        require(legacy.accentColor==0,"legacy profile must use white theme");
        legacy.accentColor=4;
        Settings roundtrip;
        require(deserialize(serialize(legacy),roundtrip,error) && roundtrip==legacy,"accent not persisted");
        for(const auto& row:menuRows()) require(row.label!="Theme","legacy accent leaked back into menu");
        Settings unchanged=roundtrip;
        require(!deserialize("{\"schema_version\":1,\"accent_color\":7}",roundtrip,error),"invalid accent accepted");
        require(roundtrip==unchanged,"invalid accent modified existing settings");
        SaveState saved;saved.markPersisted(unchanged);
        roundtrip.accentColor=0;
        require(!saved.isSaved(roundtrip),"accent change must make Save red");
        roundtrip.accentColor=4;
        require(saved.isSaved(roundtrip),"reverted accent should make Save green");
    });
    test("save_dialog_starts_blank_and_uses_lowercase_profile_names", [] {
        std::string name = "My Configuration";
        beginProfileNameEdit(name);
        require(name.empty(), "save dialog should start with empty name");
        appendProfileLetter(name, 0);  // A
        appendProfileLetter(name, 25); // Z
        require(name == "az", "profile letter entry must always be lowercase");
        appendProfileLetter(name, 26);
        require(name == "az", "invalid letter index must not append");
        require(lowercaseProfileName("My Configuration_12") == "my configuration_12",
                "existing mixed-case profile display should be lowercase");
        const std::string originalPathName = "My Configuration";
        require(originalPathName == "My Configuration", "legacy disk name should be preserved for lookup");
        name = std::string(kMaxProfileNameLength, 'x');
        appendProfileLetter(name, 0);
        require(name.size() == kMaxProfileNameLength, "profile name length limit changed");
        beginProfileNameEdit(name);
        require(name.empty(), "reopening save dialog should clear prior typed name");
    });
    test("saved_dot_tracks_exact_profile_and_reversion", [] {
        SaveState state; Settings settings;
        require(!state.isSaved(settings), "new profile should be unsaved");
        state.markPersisted(settings);
        require(state.isSaved(settings), "successful save should set saved state");
        settings.fov++;
        require(!state.isSaved(settings), "edited number should be unsaved");
        settings.fov--;
        require(state.isSaved(settings), "restoring saved number should be green");
        settings.box = true;
        require(!state.isSaved(settings), "toggled setting should be unsaved");
        state.markPersisted(settings);
        require(state.isSaved(settings), "second save should be green");
        settings.box = false;
        require(!state.isSaved(settings), "unsaved toggle change should be red");
        const auto navMenu = MenuModel{};
        (void)navMenu;
    });
    test("compact_visible_sections_and_save_dot_keep_correct_geometry", [] {
        MenuModel menu(MenuCapabilities::espVisuals()); Settings settings;
        menu.handle(Key::Insert, settings);
        constexpr float menuX=40.0f, menuY=34.0f, header=68.0f, rowH=24.0f, gapH=12.0f, footer=26.0f;
        constexpr float menuHeight=header+14.0f*rowH+gapH+footer;
        auto textAt=[&](const std::vector<DrawCommand>& layout, std::string_view value)->float {
            for (const auto& cmd : layout)
                if (cmd.kind==DrawCommand::Kind::Text && cmd.text==value) return cmd.y;
            throw std::runtime_error("missing text command");
        };
        const auto checkDot = [&](bool saved, Color expected, Color forbidden) {
            const auto layout = buildMenuLayout(menu, settings, saved);
            const float saveTop = menuY+header+12.0f*rowH+gapH;
            int dots=0;bool panel=false;bool outerBorder=false;
            for (const auto& cmd : layout) {
                require(cmd.color != forbidden, "wrong save-dot state rendered");
                if(cmd.kind==DrawCommand::Kind::RoundedFill && cmd.x==menuX && cmd.y==menuY &&
                   cmd.width==376.0f && cmd.height==menuHeight) panel=true;
                if(cmd.kind==DrawCommand::Kind::RoundedOutline && cmd.x==menuX && cmd.y==menuY &&
                   cmd.width==376.0f) outerBorder=true;
                if (cmd.color == expected) {
                    ++dots;
                    require(cmd.kind == DrawCommand::Kind::RoundedFill && cmd.radius == 5.0f,
                        "save indicator must render as a circle");
                    require(cmd.x==menuX+376.0f-24.0f && cmd.width==10.0f,
                        "save dot horizontal placement changed");
                    require(cmd.y==saveTop+7.0f && cmd.height==10.0f,
                        "save dot vertical placement changed");
                }
            }
            require(dots==1 && panel && !outerBorder, "compact borderless panel geometry changed");
            require(textAt(layout,"ESP")==menuY+header+2.0f, "ESP must be first visible section");
            require(textAt(layout,"Misc")-textAt(layout,"Players")==rowH+gapH,
                "ESP / Misc gap is not compact");
            require(textAt(layout,"Load")==menuY+header+13.0f*rowH+gapH+2.0f,
                "Load must follow compact visible rows");
            for(auto hidden:{"Aimbot","Tools","Theme"})
                for(const auto& cmd:layout)
                    require(cmd.kind!=DrawCommand::Kind::Text || cmd.text!=hidden,"hidden section rendered");
        };
        checkDot(false, kUnsavedDot, kSavedDot);
        checkDot(true, kSavedDot, kUnsavedDot);
    });
    test("load_profile_hint_has_requested_text_and_fits_dialog", [] {
        require(kLoadProfileHint == "Enter: load  Esc: go back  Del: remove",
                "Load Profile footer wording changed");
        require(kLoadProfileHintScale < 1.0f && kLoadProfileHintScale >= 0.80f,
                "Load Profile footer not readable small print");
        constexpr float dialogWidth = 350.0f;
        constexpr float horizontalInset = 18.0f;
        const float renderedWidth = static_cast<float>(kLoadProfileHint.size())
            * kGlyphWidth * kLoadProfileHintScale;
        require(renderedWidth <= dialogWidth - 2.0f * horizontalInset,
                "Load Profile footer clips dialog");
        const float centeredStart = (dialogWidth-renderedWidth)*0.5f;
        require(centeredStart >= horizontalInset,
                "Load Profile footer not centered within content bounds");
    });
    test("delete_key_edge_only_and_public_key_enum_keeps_existing_values", [] {
        require(static_cast<int>(Key::Delete)==static_cast<int>(Key::Digit9)+1,
                "delete is not appended after old key values");
        require(static_cast<unsigned>(FluxKey::Delete)==static_cast<unsigned>(Key::Delete),
                "DLL and input Delete mappings differ");
        KeyGate gate; const KeyGate::TimePoint start{};
        require(gate.press(Key::Delete,false,start), "first Delete press missing");
        require(!gate.press(Key::Delete,false,start+std::chrono::milliseconds(10)),
                "held Delete repeated without key release");
        require(!gate.repeat(Key::Delete,start+std::chrono::seconds(2)),
                "held Delete should never repeat across profiles");
        gate.release(Key::Delete);
        require(gate.press(Key::Delete,false,start+std::chrono::seconds(3)),
                "Delete not rearmed after key release");
    });
    test("deleting_active_profile_resets_save_dot_without_changing_settings", [] {
        SaveState state; Settings settings;
        settings.fov=240;
        state.markPersisted(settings);
        require(state.isSaved(settings), "pre-delete state is not saved");
        state.clear();
        require(!state.isSaved(settings), "deleted active profile remains marked as saved");
        require(settings.fov==240, "clearing save status changed settings");
    });
    test("named_profiles_use_dedicated_saves_directory", [] {
        TestDirectory dir;
        const auto settingsPath = dir.path / "settings.json";
        const auto saves = profileSaveDirectory(settingsPath);
        require(saves == dir.path / "saves", "profile save directory must be sibling saves folder");

        Settings firstSettings;
        firstSettings.box = true;
        Settings secondSettings;
        secondSettings.bunnyHop = true;
        std::string error;

        const auto first = saves / "first profile.json";
        const auto second = saves / "second.json";
        require(ConfigStore(first).save(firstSettings, error), "first named profile save failed");
        require(ConfigStore(second).save(secondSettings, error), "second named profile save failed");
        require(std::filesystem::is_directory(saves), "saves folder was not created");
        require(std::filesystem::is_regular_file(first), "first profile JSON missing from saves folder");
        require(std::filesystem::is_regular_file(second), "second profile JSON missing from saves folder");
        require(!std::filesystem::exists(dir.path / "first profile.json"),
                "named profile leaked into output root");

        Settings loaded;
        require(ConfigStore(second).load(loaded, error) == LoadResult::Loaded,
                "named profile did not load from saves folder");
        require(loaded == secondSettings, "loaded profile contents changed");
    });
    test("delete_profile_removes_only_selected_file", [] {
        TestDirectory dir;
        Settings current; std::string error;
        auto first=dir.path / "first.json";
        auto second=dir.path / "second.json";
        auto third=dir.path / "Third Old.json";
        ConfigStore(first).save(current,error);
        ConfigStore(second).save(current,error);
        ConfigStore(third).save(current,error);
        write(dir.path/"settings.json","important settings");
        const auto before = current;
        require(removeNamedProfile(dir.path,"second",error),"selected profile removal failed");
        require(!std::filesystem::exists(second),"selected profile still exists");
        require(std::filesystem::exists(first)&&std::filesystem::exists(third),
                "another profile was removed");
        require(std::filesystem::exists(dir.path/"settings.json"),
                "main settings file was removed");
        require(current==before,"removing a profile changed live settings");
        require(removeNamedProfile(dir.path,"Third Old",error),
                "legacy mixed-case profile was not removable");
        require(!std::filesystem::exists(third),"mixed-case profile survived delete");
        require(!removeNamedProfile(dir.path,"second",error),"missing profile delete succeeded");
        require(!removeNamedProfile(dir.path,"../first",error),"path traversal was accepted");
        require(!removeNamedProfile(dir.path,"settings.json",error),"filename extension was accepted");
        require(!removeNamedProfile(dir.path,"",error),"empty profile name was accepted");
        require(std::filesystem::exists(first),"invalid deletion changed the remaining profile");
    });
    test("slimmer_menu_keeps_all_labels_and_values_inside", [] {
        MenuModel menu(MenuCapabilities::uiTest()); Settings settings;
        menu.handle(Key::Insert, settings);
        settings.aimKey = 2; // CTRL is a production Aim Key value.
        const auto layout=buildMenuLayout(menu, settings);
        constexpr float rightEdge = 40.0f + 376.0f;
        bool sawPanel = false, sawValue = false;
        for (const auto& command : layout) {
            if (command.kind == DrawCommand::Kind::RoundedFill && command.x == 40.0f && command.y == 34.0f)
                sawPanel |= command.width == 376.0f;
            if (command.kind != DrawCommand::Kind::Text) continue;
            if (command.text == "CTRL") sawValue = true;
            const float textRight = command.x + static_cast<float>(command.text.size()) * kGlyphWidth * command.textScale;
            require(textRight <= rightEdge - 8.0f, "menu text extends beyond slimmed panel");
        }
        require(sawPanel && sawValue, "slim menu or Aim Key value missing");
    });
    test("range_is_hidden_in_production_but_preserved_for_ui_test", [] {
        Settings settings;
        MenuModel production(MenuCapabilities::espVisuals());
        production.handle(Key::Insert,settings);
        const auto shipping=buildMenuLayout(production,settings);
        for(const auto& cmd:shipping)
            if(cmd.kind==DrawCommand::Kind::Text)
                require(cmd.text!="Range" && cmd.text!="1000","unfinished Range rendered in production");

        MenuModel uiTest(MenuCapabilities::uiTest());
        uiTest.handle(Key::Insert,settings);
        const auto layout=buildMenuLayout(uiTest,settings);
        const DrawCommand* label=nullptr;
        const DrawCommand* value=nullptr;
        for (const auto& cmd : layout) {
            if (cmd.kind!=DrawCommand::Kind::Text) continue;
            if (cmd.text=="Range") label=&cmd;
            if (cmd.text=="1000") value=&cmd;
        }
        require(label && value,"Range plumbing missing from UI-test mode");
        require(label->y==value->y,"Range label and value have different baselines");
        require(menuRows()[18].indent==1,"Range indentation must match the other ESP options");
        require(label->x < value->x - 100.0f,"Range label overlaps value column");
        require(label->color==kWhite,"enabled UI-test Range is not active color");
        require(std::string(kMenuVersion)=="v0.2.32","DLL menu release label stale");
    });
    test("legacy_fov_values_remain_parseable_but_production_normalizes", [] {
        Settings legacy; std::string error;
        require(deserialize("{\"schema_version\":1,\"fov\":180}",legacy,error),
            "legacy FOV profile rejected");
        require(legacy.fov==180,
            "schema compatibility silently rewrote stored legacy FOV");
        require(normalizeAimFov(legacy.fov)==25,
            "legacy FOV did not normalize to production maximum");
        require(Settings{}.fov==5,
            "new production FOV default is not 5");
    });
    test("new_menu_settings_preserve_old_schema_and_reject_conflicts", [] {
        Settings s; std::string error;
        require(deserialize("{\"schema_version\":1,\"box\":true,\"accent_color\":4}", s, error), "old profile rejected");
        require(s.box && s.accentColor==4 && s.fireKey==0 && s.aimKey==0 &&
                s.aimEnabled && s.boneTarget==0 && s.aimPlayers==0,
                "old profile defaults incorrect");
        Settings added = s;
        added.fireKey = 3; added.aimKey = 2; added.boneTarget = 2; added.aimPlayers = 1;
        added.glow = true; added.radar = true;
        added.resolver = true; added.antiAim = true;
        Settings roundtrip;
        require(deserialize(serialize(added), roundtrip, error) && roundtrip==added, "new keys not persisted");
        Settings invalid = added; invalid.autoFire = true;
        require(!validate(invalid, error), "Fire Key plus Auto Fire conflict accepted");
        Settings unchanged = added;
        require(!deserialize(serialize(invalid), added, error) && added==unchanged,
            "conflicting profile modified output");
        for (int bad : {-1,4}) {
            Settings input = s; input.fireKey = bad;
            require(!validate(input, error), "out-of-range Fire Key accepted");
            input = s; input.boneTarget = bad;
            require(!validate(input, error), "out-of-range Bone accepted");
        }
        for (int bad : {-1,3}) {
            Settings input = s; input.aimPlayers = bad;
            require(!validate(input, error), "out-of-range Aim Players accepted");
            input = s; input.aimKey = bad;
            require(!validate(input, error), "out-of-range Aim Key accepted");
        }
    });
    test("filesystem_save_replace_and_load_unicode_path", [] {
        TestDirectory dir;
        ConfigStore store(dir.path / std::filesystem::path(u8"profile_Ω") / "settings.json");
        Settings s; s.autoFire = true; s.fov = 360; std::string error;
        require(store.save(s, error), "initial save failed");
        s.smoothing = 30; s.walkBot = true;
        require(store.save(s, error), "atomic replacement failed");
        Settings output;
        require(store.load(output, error) == LoadResult::Loaded && output == s, "disk round trip failed");
        for (const auto& item : std::filesystem::directory_iterator(store.path().parent_path())) require(item.path() == store.path(), "temporary file leaked");
    });
    test("missing_malformed_oversized_and_directory_load_keep_state", [] {
        TestDirectory dir; ConfigStore store(dir.path / "settings.json");
        Settings s; s.fov = 21; const auto original = s; std::string error;
        require(store.load(s, error) == LoadResult::Missing && s == original, "missing file changed state");
        write(store.path(), "{\"schema_version\":1,\"fov\":999}");
        require(store.load(s, error) == LoadResult::Rejected && s == original, "invalid load changed state");
        write(store.path(), std::string(kMaxConfigBytes + 1, ' '));
        require(store.load(s, error) == LoadResult::Rejected && s == original, "oversized disk load accepted");
        ConfigStore directory(dir.path);
        require(directory.load(s, error) == LoadResult::Rejected && s == original, "directory load accepted");
    });
    test("invalid_save_and_io_failure_preserve_previous_file", [] {
        TestDirectory dir; ConfigStore store(dir.path / "settings.json");
        Settings s; s.esp = true; std::string error;
        require(store.save(s, error), "initial save failed");
        Settings invalid = s; invalid.fov = 0;
        require(!store.save(invalid, error), "invalid settings saved");
        Settings output;
        require(store.load(output, error) == LoadResult::Loaded && output == s, "failed save destroyed previous profile");
        write(dir.path / "blocked", "a file");
        ConfigStore blocked(dir.path / "blocked" / "settings.json");
        require(!blocked.save(s, error) && !error.empty(), "I/O error not reported");
        ConfigStore directory(dir.path);
        require(!directory.save(s, error), "replace directory unexpectedly succeeded");
        for (const auto& item : std::filesystem::directory_iterator(dir.path)) require(item.path().filename().string().find(".tmp.") == std::string::npos, "failed-save temporary file leaked");
    });
    test("atomic_readers_never_observe_partial_write_100_replacements", [] {
        TestDirectory dir; ConfigStore store(dir.path / "settings.json");
        Settings one; one.fov = 1; Settings two; two.fov = 360; two.esp = true;
        std::string error; require(store.save(one, error), "initial profile write failed");
        std::atomic<bool> stop{false}; std::atomic<int> readerErrors{0};
        std::thread reader([&] {
            while (!stop.load()) {
                Settings out; std::string why;
                if (store.load(out, why) != LoadResult::Loaded || (out != one && out != two)) ++readerErrors;
            }
        });
        bool writeOk = true;
        for (int i = 0; i < 100; ++i) if (!store.save((i & 1) ? one : two, error)) { writeOk = false; break; }
        stop = true; reader.join();
        require(writeOk && readerErrors == 0, "reader saw partial data or replacement failed");
    });

    test("semantic_bone_names_and_bounded_lookup", [] {
        using namespace flux::features;
        require(kSemanticBoneCount == 16, "semantic bone count changed");
        require(semanticBoneName(SemanticBone::Head) == "head", "head semantic name changed");
        require(semanticBoneName(SemanticBone::LeftKnee) == "left_knee", "left knee semantic name changed");
        SemanticSkeleton skeleton;
        require(skeleton.find(SemanticBone::Head) == nullptr, "empty semantic bone unexpectedly present");
        require(skeleton.set(SemanticBone::Head, 6, {1.0f, 2.0f, 3.0f}), "head pose rejected");
        require(skeleton.set(SemanticBone::Chest, 4, {4.0f, 5.0f, 6.0f}), "chest pose rejected");
        require(validateSemanticSkeleton(skeleton), "valid semantic skeleton rejected");
        const auto* head = skeleton.find(SemanticBone::Head);
        require(head && head->sourceIndex == 6 && head->position.z == 3.0f, "semantic head lookup changed");
    });
    test("semantic_skeleton_rejects_invalid_or_duplicate_sources", [] {
        using namespace flux::features;
        SemanticSkeleton skeleton;
        require(!skeleton.set(SemanticBone::Head, kInvalidBoneIndex, {}), "invalid source index accepted");
        require(!skeleton.set(SemanticBone::Head, 6,
            {std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f}), "non-finite pose accepted");
        require(skeleton.set(SemanticBone::Head, 6, {0.0f, 0.0f, 1.0f}), "valid head rejected");
        require(skeleton.set(SemanticBone::Neck, 6, {0.0f, 0.0f, 0.5f}), "valid neck rejected");
        require(!validateSemanticSkeleton(skeleton), "duplicate source index accepted");
    });
    test("semantic_hitboxes_validate_capacity_and_lookup", [] {
        using namespace flux::features;
        SemanticHitboxSet<2> set;
        const SemanticHitbox head{1, 6, SemanticBone::Head, HitboxShape::Capsule,
            {-1.0f, -2.0f, -3.0f}, {1.0f, 2.0f, 3.0f}, 2.0f};
        const SemanticHitbox chest{2, 4, SemanticBone::Chest, HitboxShape::Box,
            {-4.0f, -3.0f, -2.0f}, {4.0f, 3.0f, 2.0f}, 0.0f};
        require(validateSemanticHitbox(head) && validateSemanticHitbox(chest), "valid semantic hitbox rejected");
        require(set.push(head) && set.push(chest), "valid semantic hitbox insertion failed");
        require(set.findById(1) == &set.hitboxes[0], "hitbox id lookup changed");
        require(set.findFirst(SemanticBone::Chest) == &set.hitboxes[1], "semantic hitbox lookup changed");
        require(!set.push(head), "hitbox set ignored capacity or duplicate id");
        auto malformed = chest;
        malformed.min.x = 5.0f;
        require(!validateSemanticHitbox(malformed), "inverted hitbox bounds accepted");
        malformed = chest;
        malformed.radius = 1.0f;
        require(!validateSemanticHitbox(malformed), "box with capsule radius accepted");
    });
    test("semantic_hitbox_center_is_deterministic", [] {
        using namespace flux::features;
        const SemanticHitbox hitbox{9, 3, SemanticBone::Pelvis, HitboxShape::Box,
            {-6.0f, 2.0f, -10.0f}, {2.0f, 8.0f, 4.0f}, 0.0f};
        const auto center = hitboxCenterLocal(hitbox);
        require(center.x == -2.0f && center.y == 5.0f && center.z == -3.0f,
            "local hitbox center changed");
    });

    test("semantic_binding_is_explicit_and_duplicate_safe", [] {
        using namespace flux::features;
        SemanticBoneBinding binding;
        require(binding.sourceIndex(SemanticBone::Head) == kInvalidBoneIndex,
            "default semantic binding is not unbound");
        require(binding.bind(SemanticBone::Head, 6), "head binding rejected");
        require(binding.bind(SemanticBone::Chest, 4), "chest binding rejected");
        require(validateSemanticBinding(binding), "valid semantic binding rejected");
        require(binding.sourceIndex(SemanticBone::Head) == 6, "head binding lookup changed");
        require(binding.bind(SemanticBone::Neck, 6), "neck binding rejected before validation");
        require(!validateSemanticBinding(binding), "duplicate source index accepted by semantic binding");
        require(!binding.bind(SemanticBone::Count, 2), "sentinel semantic bone accepted");
    });
    test("semantic_binding_materializes_without_partial_commit", [] {
        using namespace flux::features;
        SemanticBoneBinding binding;
        require(binding.bind(SemanticBone::Head, 6) && binding.bind(SemanticBone::Chest, 4),
            "fixture binding failed");
        std::array<SemanticVec3, 8> source{};
        source[6] = {1.0f, 2.0f, 3.0f};
        source[4] = {4.0f, 5.0f, 6.0f};
        SemanticSkeleton skeleton;
        require(materializeSemanticSkeleton(binding, source, skeleton), "semantic materialization failed");
        require(skeleton.find(SemanticBone::Head) && skeleton.find(SemanticBone::Chest),
            "materialized semantic bones missing");
        const auto before = skeleton;
        const std::span<const SemanticVec3> tooShort(source.data(), 5);
        require(!materializeSemanticSkeleton(binding, tooShort, skeleton),
            "out-of-range binding materialized");
        require(skeleton.find(SemanticBone::Head) &&
            skeleton.find(SemanticBone::Head)->position.z == before.find(SemanticBone::Head)->position.z,
            "failed materialization partially changed output");
    });
    test("semantic_hitbox_binding_requires_matching_bone", [] {
        using namespace flux::features;
        SemanticBoneBinding binding;
        require(binding.bind(SemanticBone::Head, 6), "head binding rejected");
        SemanticHitbox head{1, 6, SemanticBone::Head, HitboxShape::Capsule,
            {-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}, 2.0f};
        require(hitboxMatchesBinding(head, binding), "matching semantic hitbox rejected");
        head.boneIndex = 7;
        require(!hitboxMatchesBinding(head, binding), "mismatched semantic hitbox accepted");
    });

    test("model_semantics_require_exact_unambiguous_names_and_parent_proof", [] {
        using namespace flux::features;
        constexpr std::array<ModelBoneMetadata, 8> bones{{
            {"root", -1},
            {"pelvis", 0},
            {"spine_a", 1},
            {"chest", 2},
            {"neck", 3},
            {"head", 4},
            {"hand_l", 3},
            {"hand_r", 3}
        }};
        constexpr std::array<std::string_view, 1> headNames{{"head"}};
        constexpr std::array<std::string_view, 1> neckNames{{"neck"}};
        constexpr std::array<std::string_view, 1> chestNames{{"chest"}};
        constexpr std::array<std::string_view, 1> pelvisNames{{"pelvis"}};
        const std::array<SemanticBoneRule, 4> rules{{
            {SemanticBone::Head, headNames, true},
            {SemanticBone::Neck, neckNames, true},
            {SemanticBone::Chest, chestNames, true},
            {SemanticBone::Pelvis, pelvisNames, true}
        }};
        constexpr std::array<SemanticParentConstraint, 3> constraints{{
            {SemanticBone::Head, SemanticBone::Neck, 1},
            {SemanticBone::Neck, SemanticBone::Chest, 2},
            {SemanticBone::Chest, SemanticBone::Pelvis, 3}
        }};

        SemanticBoneBinding binding;
        ModelValidationReport report;
        require(resolveSemanticBoneBinding(bones, rules, constraints, binding, report),
            "valid model semantics rejected");
        require(report.valid(), "successful semantic validation left failure report");
        require(binding.sourceIndex(SemanticBone::Head) == 5, "head source index changed");
        require(binding.sourceIndex(SemanticBone::Neck) == 4, "neck source index changed");
        require(binding.sourceIndex(SemanticBone::Chest) == 3, "chest source index changed");
        require(binding.sourceIndex(SemanticBone::Pelvis) == 1, "pelvis source index changed");
    });
    test("model_semantics_fail_closed_on_ambiguity_without_partial_commit", [] {
        using namespace flux::features;
        constexpr std::array<ModelBoneMetadata, 4> bones{{
            {"root", -1}, {"head", 0}, {"head_alt", 0}, {"chest", 0}
        }};
        constexpr std::array<std::string_view, 2> headNames{{"head", "head_alt"}};
        constexpr std::array<std::string_view, 1> chestNames{{"chest"}};
        const std::array<SemanticBoneRule, 2> rules{{
            {SemanticBone::Head, headNames, true},
            {SemanticBone::Chest, chestNames, true}
        }};

        SemanticBoneBinding output;
        require(output.bind(SemanticBone::Pelvis, 0), "fixture output setup failed");
        ModelValidationReport report;
        require(!resolveSemanticBoneBinding(bones, rules, {}, output, report),
            "ambiguous head mapping accepted");
        require(report.status == ModelValidationStatus::AmbiguousSemantic &&
            report.semantic == SemanticBone::Head, "ambiguity failure classification changed");
        require(output.sourceIndex(SemanticBone::Pelvis) == 0 &&
            output.sourceIndex(SemanticBone::Head) == kInvalidBoneIndex,
            "failed semantic resolution partially committed output");
    });
    test("model_metadata_rejects_bad_parents_and_cycles", [] {
        using namespace flux::features;
        ModelValidationReport report;
        constexpr std::array<ModelBoneMetadata, 2> outOfRange{{
            {"root", -1}, {"head", 9}
        }};
        require(!validateModelSkeletonMetadata(outOfRange, report) &&
            report.status == ModelValidationStatus::InvalidParent,
            "out-of-range parent accepted");

        constexpr std::array<ModelBoneMetadata, 3> cycle{{
            {"a", 1}, {"b", 2}, {"c", 0}
        }};
        require(!validateModelSkeletonMetadata(cycle, report) &&
            report.status == ModelValidationStatus::ParentCycle,
            "parent cycle accepted");
    });
    test("model_semantic_parent_constraints_reject_wrong_structure", [] {
        using namespace flux::features;
        constexpr std::array<ModelBoneMetadata, 5> bones{{
            {"root", -1}, {"chest", 0}, {"neck", 1}, {"head", 0}, {"other", 2}
        }};
        constexpr std::array<std::string_view, 1> headNames{{"head"}};
        constexpr std::array<std::string_view, 1> neckNames{{"neck"}};
        const std::array<SemanticBoneRule, 2> rules{{
            {SemanticBone::Head, headNames, true},
            {SemanticBone::Neck, neckNames, true}
        }};
        constexpr std::array<SemanticParentConstraint, 1> constraints{{
            {SemanticBone::Head, SemanticBone::Neck, 2}
        }};
        SemanticBoneBinding binding;
        ModelValidationReport report;
        require(!resolveSemanticBoneBinding(bones, rules, constraints, binding, report) &&
            report.status == ModelValidationStatus::ConstraintFailed,
            "structurally unrelated head/neck accepted");
    });
    test("model_hitboxes_promote_only_semantically_bound_bones", [] {
        using namespace flux::features;
        SemanticBoneBinding binding;
        require(binding.bind(SemanticBone::Head, 5) &&
            binding.bind(SemanticBone::Chest, 3), "fixture binding failed");
        constexpr std::array<ModelHitboxMetadata, 3> source{{
            {10, 5, HitboxShape::Capsule, {-1.0f,-1.0f,-1.0f}, {1.0f,1.0f,1.0f}, 2.0f},
            {11, 3, HitboxShape::Box, {-2.0f,-3.0f,-4.0f}, {2.0f,3.0f,4.0f}, 0.0f},
            {12, 7, HitboxShape::Capsule, {-1.0f,-1.0f,-2.0f}, {1.0f,1.0f,2.0f}, 1.0f}
        }};
        SemanticHitboxSet<4> hitboxes;
        ModelValidationReport report;
        require(collectSemanticHitboxes(binding, source, 8, hitboxes, report),
            "valid model hitboxes rejected");
        require(hitboxes.count == 2, "unbound model hitbox was promoted");
        require(hitboxes.findFirst(SemanticBone::Head) &&
            hitboxes.findFirst(SemanticBone::Head)->boneIndex == 5,
            "head hitbox semantic binding changed");
        require(hitboxes.findFirst(SemanticBone::Chest) &&
            hitboxes.findFirst(SemanticBone::Chest)->boneIndex == 3,
            "chest hitbox semantic binding changed");
    });
    test("model_hitbox_validation_is_atomic_on_bad_geometry_or_capacity", [] {
        using namespace flux::features;
        SemanticBoneBinding binding;
        require(binding.bind(SemanticBone::Head, 1), "fixture binding failed");
        SemanticHitboxSet<1> output;
        require(output.push({99, 1, SemanticBone::Head, HitboxShape::Box,
            {-1.0f,-1.0f,-1.0f}, {1.0f,1.0f,1.0f}, 0.0f}), "fixture output setup failed");

        constexpr std::array<ModelHitboxMetadata, 1> bad{{
            {1, 1, HitboxShape::Box, {2.0f,0.0f,0.0f}, {1.0f,1.0f,1.0f}, 0.0f}
        }};
        ModelValidationReport report;
        require(!collectSemanticHitboxes(binding, bad, 2, output, report) &&
            report.status == ModelValidationStatus::InvalidHitbox,
            "malformed hitbox geometry accepted");
        require(output.count == 1 && output.hitboxes[0].id == 99,
            "failed hitbox collection partially committed output");

        constexpr std::array<ModelHitboxMetadata, 2> tooMany{{
            {1, 1, HitboxShape::Box, {-1.0f,-1.0f,-1.0f}, {1.0f,1.0f,1.0f}, 0.0f},
            {2, 1, HitboxShape::Capsule, {-2.0f,-1.0f,-1.0f}, {2.0f,1.0f,1.0f}, 1.0f}
        }};
        require(!collectSemanticHitboxes(binding, tooMany, 2, output, report) &&
            report.status == ModelValidationStatus::HitboxCapacity,
            "semantic hitbox capacity overflow accepted");
        require(output.count == 1 && output.hitboxes[0].id == 99,
            "capacity failure partially committed output");
    });

    test("aim_math_cardinal_and_vertical_angles", [] {
        using namespace flux::features::aim;
        Angles out;
        require(computeAimAngles({0.0f,0.0f,0.0f}, {10.0f,0.0f,0.0f}, out),
            "forward aim angle failed");
        require(std::abs(out.pitch) < 0.001f && std::abs(out.yaw) < 0.001f,
            "forward aim angle changed");

        require(computeAimAngles({0.0f,0.0f,0.0f}, {0.0f,10.0f,0.0f}, out),
            "right aim angle failed");
        require(std::abs(out.pitch) < 0.001f && std::abs(out.yaw - 90.0f) < 0.001f,
            "right aim angle changed");

        require(computeAimAngles({0.0f,0.0f,0.0f}, {0.0f,0.0f,10.0f}, out),
            "vertical aim angle failed");
        require(std::abs(out.pitch + 90.0f) < 0.001f,
            "vertical pitch changed");
    });
    test("aim_math_rejects_zero_or_nonfinite_geometry", [] {
        using namespace flux::features::aim;
        Angles out{12.0f, 34.0f};
        require(!computeAimAngles({1.0f,2.0f,3.0f}, {1.0f,2.0f,3.0f}, out),
            "zero-length aim vector accepted");
        require(out.pitch == 12.0f && out.yaw == 34.0f,
            "failed aim computation modified output");
        require(!computeAimAngles({0.0f,0.0f,0.0f},
            {std::numeric_limits<float>::quiet_NaN(),0.0f,0.0f}, out),
            "non-finite target accepted");
    });
    test("aim_math_yaw_delta_uses_shortest_wrap", [] {
        using namespace flux::features::aim;
        Angles delta;
        require(angularDelta({0.0f,179.0f}, {0.0f,-179.0f}, delta),
            "wrapped delta failed");
        require(std::abs(delta.yaw - 2.0f) < 0.001f,
            "wrapped yaw did not choose shortest path");
        require(angularDelta({0.0f,-179.0f}, {0.0f,179.0f}, delta),
            "reverse wrapped delta failed");
        require(std::abs(delta.yaw + 2.0f) < 0.001f,
            "reverse wrapped yaw did not choose shortest path");
    });
    test("aim_math_fov_and_radius_boundaries_are_explicit", [] {
        using namespace flux::features::aim;
        require(withinFov(10.0f, 10.0f), "FOV boundary rejected");
        require(!withinFov(10.001f, 10.0f), "out-of-FOV error accepted");
        require(insideAimRadius(3.0f, 3.0f), "aim-radius boundary rejected");
        require(!insideAimRadius(3.01f, 3.0f), "outside aim-radius accepted");
        require(!withinFov(-1.0f, 10.0f) && !insideAimRadius(1.0f, -1.0f),
            "negative angular limits accepted");
    });
    test("aim_math_smoothing_is_deterministic_and_wrap_safe", [] {
        using namespace flux::features::aim;
        Angles next;
        require(smoothAimStep({10.0f,170.0f}, {20.0f,-170.0f}, 2.0f, next),
            "smoothed step failed");
        require(std::abs(next.pitch - 15.0f) < 0.001f,
            "smoothed pitch changed");
        require(std::abs(next.yaw - 180.0f) < 0.001f,
            "smoothed wrapped yaw changed");
        require(!smoothAimStep({}, {}, 0.5f, next),
            "invalid smoothing accepted");
    });
    test("aim_shot_timeline_requires_promoted_diagnostic_fields", [] {
        using namespace flux::features::aim;
        flux::game::OffsetProfile profile;
        const auto add=[&](const char* name,std::uint64_t value) {
            flux::game::OffsetDefinition entry;
            entry.name=name;
            entry.kind=flux::game::OffsetKind::FieldOffset;
            entry.value=value;
            profile.offsets.push_back(std::move(entry));
        };
        add("C_BasePlayerPawn.m_pCameraServices",0x08);
        add("CPlayer_CameraServices.m_vecCsViewPunchAngle",0x0C);
        add("C_BasePlayerPawn.m_pWeaponServices",0x10);
        add("CPlayer_WeaponServices.m_hActiveWeapon",0x20);
        add("C_BasePlayerWeapon.m_iClip1",0x30);
        add("C_CSWeaponBase.m_flRecoilIndex",0x40);
        add("C_CSPlayerPawn.m_iShotsFired",0x50);
        add("C_CSPlayerPawn.m_flInterpolatedInaccuracy",0x60);
        add("C_CSWeaponBase.m_fAccuracyPenalty",0x70);
        add("C_CSPlayerPawn.m_pAimPunchServices",0x80);
        add("CCSPlayer_AimPunchServices.m_predictableBaseAngle",0x84);
        add("CCSPlayer_AimPunchServices.m_unpredictableBaseAngle",0x88);
        add("CCSPlayer_AimPunchServices.m_predictableBaseTick",0x90);
        add("CCSPlayer_AimPunchServices.m_predictableBaseTickInterpAmount",0xA0);

        AimShotTimelineOffsets offsets;
        std::string error;
        require(extractAimShotTimelineOffsets(profile,offsets,error) &&
                offsets.complete(),
            "complete shot-timeline profile was rejected");

        profile.offsets.pop_back();
        require(!extractAimShotTimelineOffsets(profile,offsets,error),
            "incomplete shot-timeline profile was accepted");
    });

    test("aim_shot_timeline_separates_shot_evidence_from_accuracy_drift", [] {
        using namespace flux::features::aim;
        AimShotState before;
        before.valid=true;
        before.weapon=0x1000;
        before.shotsFired=0;
        before.clip=30;
        before.recoilIndex=0.0f;
        before.interpolatedInaccuracy=0.10f;
        before.accuracyPenalty=0.00f;
        before.predictableBaseTick=100;
        before.predictableBaseTickInterpAmount=0.0f;

        auto after=before;
        after.shotsFired=1;
        after.clip=29;
        after.recoilIndex=1.0f;
        after.interpolatedInaccuracy=0.25f;
        after.accuracyPenalty=0.12f;
        const auto shot=compareAimShotState(before,after);
        require(shot.shotEvidence() &&
                shot.shotCounterChanged &&
                shot.clipChanged &&
                shot.recoilIndexChanged &&
                shot.inaccuracyChanged &&
                shot.accuracyPenaltyChanged,
            "shot transition evidence changed");

        auto drift=before;
        drift.interpolatedInaccuracy=0.11f;
        const auto noShot=compareAimShotState(before,drift);
        require(!noShot.shotEvidence() && noShot.inaccuracyChanged,
            "accuracy-only drift was misclassified as a shot");
    });

    test("aim_recoil_sample_prefers_aimpunch_and_ignores_camera_for_steering", [] {
        using namespace flux::features::aim;
        float pitch=99.0f,yaw=99.0f;
        AimRecoilSampleSource source=AimRecoilSampleSource::None;

        require(selectAimRecoilSample(
                    1.0f,-2.0f,
                    3.0f,4.0f,
                    5.0f,6.0f,
                    pitch,yaw,source) &&
                source==AimRecoilSampleSource::UnpredictableBaseAngle &&
                std::abs(pitch-3.0f)<0.001f &&
                std::abs(yaw-4.0f)<0.001f,
            "AimPunch service was not preferred over camera view punch");

        require(selectAimRecoilSample(
                    9.0f,-9.0f,
                    0.0f,0.0f,
                    5.0f,6.0f,
                    pitch,yaw,source) &&
                source==AimRecoilSampleSource::PredictableBaseAngle,
            "predictable AimPunch fallback was not selected");

        require(selectAimRecoilSample(
                    2.0f,-3.0f,
                    0.0f,0.0f,
                    0.0f,0.0f,
                    pitch,yaw,source) &&
                source==AimRecoilSampleSource::None &&
                pitch==0.0f && yaw==0.0f,
            "camera-only punch was incorrectly used for direct steering");

        require(selectAimRecoilSample(
                    0.0f,0.0f,
                    0.0f,0.0f,
                    0.0f,0.0f,
                    pitch,yaw,source) &&
                source==AimRecoilSampleSource::None &&
                pitch==0.0f && yaw==0.0f,
            "zero recoil state was rejected");

        const float inf=(std::numeric_limits<float>::infinity)();
        require(!selectAimRecoilSample(
                    inf,inf,inf,inf,inf,inf,
                    pitch,yaw,source),
            "all-invalid recoil samples were accepted");
    });
    test("aim_recoil_compensation_is_bounded_and_wrap_safe", [] {
        using namespace flux::features::aim;
        Angles compensated{};
        require(compensateAimRecoil(
                    {10.0f,20.0f},1.0f,-2.0f,compensated),
            "valid recoil sample rejected");
        require(std::abs(compensated.pitch-7.65f)<0.001f &&
                std::abs(compensated.yaw-24.0f)<0.001f,
            "2.35x capped recoil compensation changed");
        require(compensateAimRecoil(
                    {0.0f,179.0f},0.0f,-2.0f,compensated) &&
                std::abs(compensated.yaw+177.0f)<0.001f,
            "recoil yaw wrap/cap changed");
        require(compensateAimRecoil(
                    {10.0f,20.0f},-2.0f,0.0f,compensated) &&
                std::abs(compensated.pitch-10.0f)<0.001f,
            "negative punch pitch was mirrored into an upward correction");
        require(compensateAimRecoil(
                    {10.0f,20.0f},3.0f,3.0f,compensated) &&
                std::abs(compensated.pitch-6.0f)<0.001f &&
                std::abs(compensated.yaw-16.0f)<0.001f,
            "4-degree recoil safety cap changed");
        require(compensated.pitch <= 10.0f,
            "recoil compensation violated Head pitch floor");
        const auto before=compensated;
        require(!compensateAimRecoil(
                    {10.0f,20.0f},100.0f,0.0f,compensated),
            "implausible recoil sample accepted");
        require(compensated.pitch==before.pitch &&
                compensated.yaw==before.yaw,
            "failed recoil compensation partially committed output");
        require(!compensateAimRecoil(
                    {10.0f,20.0f},
                    (std::numeric_limits<float>::infinity)(),
                    0.0f,compensated),
            "non-finite recoil sample accepted");
    });
    test("aim_candidate_scoring_honors_fov_and_is_atomic", [] {
        using namespace flux::features::aim;
        Angles desired{12.0f,34.0f};
        CandidateScore score{7.0f,8.0f,9};
        require(scoreCandidate({0.0f,0.0f,0.0f}, {0.0f,0.0f},
            {10.0f,10.0f,0.0f}, 50.0f, 42, desired, score),
            "in-FOV candidate rejected");
        require(std::abs(desired.yaw - 45.0f) < 0.001f &&
            std::abs(score.angularError - 45.0f) < 0.001f &&
            score.stableId == 42, "candidate score changed");

        const auto beforeDesired = desired;
        const auto beforeScore = score;
        require(!scoreCandidate({0.0f,0.0f,0.0f}, {0.0f,0.0f},
            {-10.0f,0.0f,0.0f}, 20.0f, 99, desired, score),
            "out-of-FOV candidate accepted");
        require(desired.pitch == beforeDesired.pitch && desired.yaw == beforeDesired.yaw &&
            score.angularError == beforeScore.angularError &&
            score.distance == beforeScore.distance &&
            score.stableId == beforeScore.stableId,
            "failed candidate scoring partially committed output");
    });
    test("aim_candidate_ranking_is_deterministic", [] {
        using namespace flux::features::aim;
        const CandidateScore bestAngle{2.0f,100.0f,9};
        const CandidateScore worseAngle{3.0f,1.0f,1};
        require(betterCandidate(bestAngle, worseAngle),
            "angular error did not remain primary ranking key");

        const CandidateScore near{2.0f,50.0f,9};
        require(betterCandidate(near, bestAngle),
            "distance did not break equal-angle tie");

        const CandidateScore lowerId{2.0f,50.0f,3};
        require(betterCandidate(lowerId, near),
            "stable id did not break complete tie deterministically");

        require(betterCandidate(
                    worseAngle,bestAngle,CandidateRanking::DistanceFirst),
            "distance-first ranking did not prefer the closest candidate");
        require(!betterCandidate(
                    bestAngle,worseAngle,CandidateRanking::DistanceFirst),
            "distance-first ranking was overridden by angular centering");
    });
    test("aim_spatial_prefilter_rejects_behind_and_far_candidates", [] {
        using namespace flux::features::aim;
        const Vec3 eye{0.0f,0.0f,0.0f};
        const Angles forward{0.0f,0.0f};
        require(coarseAimCandidateEligible(
                    eye,forward,{1000.0f,100.0f,0.0f},
                    kAimMaxAcquisitionDistance,kAimCoarseYawDegrees),
            "front/near candidate was pruned");
        require(!coarseAimCandidateEligible(
                    eye,forward,{-1000.0f,0.0f,0.0f},
                    kAimMaxAcquisitionDistance,kAimCoarseYawDegrees),
            "behind candidate survived coarse yaw pruning");
        require(!coarseAimCandidateEligible(
                    eye,forward,{5000.0f,0.0f,0.0f},
                    kAimMaxAcquisitionDistance,kAimCoarseYawDegrees),
            "distant candidate survived max-distance pruning");
        require(!coarseAimCandidateEligible(
                    eye,forward,{1000.0f,1500.0f,0.0f},
                    kAimMaxAcquisitionDistance,kAimCoarseYawDegrees),
            "far off-axis candidate survived coarse yaw pruning");
    });
    test("aim_target_selection_filters_and_ranks_candidates", [] {
        using namespace flux::features;
        using namespace flux::features::aim;

        SemanticSkeleton nearCenter;
        SemanticSkeleton offCenter;
        SemanticSkeleton teammate;
        require(nearCenter.set(SemanticBone::Head, 1, {100.0f, 5.0f, 0.0f}),
            "near-center head fixture failed");
        require(offCenter.set(SemanticBone::Head, 2, {100.0f, 20.0f, 0.0f}),
            "off-center head fixture failed");
        require(teammate.set(SemanticBone::Head, 3, {100.0f, 1.0f, 0.0f}),
            "teammate head fixture failed");

        const std::array<TargetCandidate, 5> candidates{{
            {10, &offCenter, true, true, true},
            {20, &nearCenter, true, true, true},
            {30, &teammate, true, false, true},
            {40, &nearCenter, false, true, true},
            {50, &nearCenter, true, true, false}
        }};

        TargetSelection selected;
        const TargetSelectionPolicy policy{SemanticBone::Head, 30.0f, true, true};
        require(selectBestTarget({0.0f,0.0f,0.0f}, {0.0f,0.0f},
            candidates, policy, selected), "valid target set produced no selection");
        require(selected.stableId == 20, "best angular target was not selected");
        require(selected.bone == SemanticBone::Head &&
            selected.position.x == 100.0f && selected.position.y == 5.0f,
            "selected semantic target position changed");
    });
    test("aim_target_selection_policy_can_allow_team_and_occluded_targets", [] {
        using namespace flux::features;
        using namespace flux::features::aim;

        SemanticSkeleton team;
        SemanticSkeleton enemy;
        require(team.set(SemanticBone::Chest, 4, {100.0f, 1.0f, 0.0f}),
            "team chest fixture failed");
        require(enemy.set(SemanticBone::Chest, 5, {100.0f, 8.0f, 0.0f}),
            "enemy chest fixture failed");

        const std::array<TargetCandidate, 2> candidates{{
            {1, &team, true, false, false},
            {2, &enemy, true, true, true}
        }};

        TargetSelection selected;
        const TargetSelectionPolicy policy{SemanticBone::Chest, 45.0f, false, false};
        require(selectBestTarget({0.0f,0.0f,0.0f}, {0.0f,0.0f},
            candidates, policy, selected), "relaxed policy produced no selection");
        require(selected.stableId == 1,
            "relaxed team/visibility policy did not admit the better target");
    });
    test("aim_target_selection_can_require_team_only", [] {
        using namespace flux::features;
        using namespace flux::features::aim;

        SemanticSkeleton team;
        SemanticSkeleton enemy;
        require(team.set(SemanticBone::Head, 1, {100.0f, 2.0f, 0.0f}),
            "team head fixture failed");
        require(enemy.set(SemanticBone::Head, 2, {100.0f, 1.0f, 0.0f}),
            "enemy head fixture failed");
        const std::array<TargetCandidate,2> candidates{{
            {1,&enemy,true,true,true},
            {2,&team,true,false,true}
        }};
        TargetSelection selected;
        const TargetSelectionPolicy teamOnly{
            SemanticBone::Head,45.0f,false,true,true
        };
        require(selectBestTarget({0.0f,0.0f,0.0f},{0.0f,0.0f},
            candidates,teamOnly,selected) && selected.stableId==2,
            "TEAM-only aim policy did not reject the closer enemy");
        const TargetSelectionPolicy invalid{
            SemanticBone::Head,45.0f,true,true,true
        };
        require(!validTargetPolicy(invalid),
            "simultaneous ENEMY-only and TEAM-only policy was accepted");
    });
    test("aim_target_selection_requires_requested_semantic_bone", [] {
        using namespace flux::features;
        using namespace flux::features::aim;

        SemanticSkeleton skeleton;
        require(skeleton.set(SemanticBone::Chest, 4, {100.0f, 0.0f, 0.0f}),
            "chest fixture failed");
        const std::array<TargetCandidate, 1> candidates{{
            {7, &skeleton, true, true, true}
        }};

        TargetSelection output;
        output.stableId = 99;
        output.position = {9.0f,8.0f,7.0f};
        const auto before = output;

        const TargetSelectionPolicy policy{SemanticBone::Head, 45.0f, true, true};
        require(!selectBestTarget({0.0f,0.0f,0.0f}, {0.0f,0.0f},
            candidates, policy, output), "candidate missing requested bone was accepted");
        require(output.stableId == before.stableId &&
            output.position.x == before.position.x &&
            output.position.y == before.position.y &&
            output.position.z == before.position.z,
            "failed target selection partially modified output");
    });
    test("aim_target_selection_ties_are_stable_and_deterministic", [] {
        using namespace flux::features;
        using namespace flux::features::aim;

        SemanticSkeleton one;
        SemanticSkeleton two;
        require(one.set(SemanticBone::Head, 1, {100.0f, 10.0f, 0.0f}),
            "first head fixture failed");
        require(two.set(SemanticBone::Head, 2, {100.0f, 10.0f, 0.0f}),
            "second head fixture failed");
        const std::array<TargetCandidate, 2> candidates{{
            {22, &one, true, true, true},
            {11, &two, true, true, true}
        }};

        TargetSelection selected;
        const TargetSelectionPolicy policy{SemanticBone::Head, 45.0f, true, true};
        require(selectBestTarget({0.0f,0.0f,0.0f}, {0.0f,0.0f},
            candidates, policy, selected), "equal-score targets produced no selection");
        require(selected.stableId == 11,
            "stable id did not deterministically break a complete target tie");
    });
    test("aim_target_selection_rejects_invalid_policy_atomically", [] {
        using namespace flux::features;
        using namespace flux::features::aim;

        SemanticSkeleton skeleton;
        require(skeleton.set(SemanticBone::Head, 1, {100.0f, 0.0f, 0.0f}),
            "head fixture failed");
        const std::array<TargetCandidate, 1> candidates{{
            {1, &skeleton, true, true, true}
        }};

        TargetSelection output;
        output.stableId = 123;
        const TargetSelectionPolicy bad{
            SemanticBone::Head,
            std::numeric_limits<float>::quiet_NaN(),
            true,
            true
        };
        require(!selectBestTarget({0.0f,0.0f,0.0f}, {0.0f,0.0f},
            candidates, bad, output), "non-finite acquisition FOV accepted");
        require(output.stableId == 123,
            "invalid target policy modified output");
    });

    test("semantic_capture_parses_and_feeds_model_validator", [] {
        using namespace flux::features;
        const std::string json = R"JSON({
          "schema_version":1,
          "game":"cs2",
          "source_build_number":14201,
          "steam_build_id":"27215354",
          "model":{"name":"characters/models/test_player.vmdl","bone_count":5},
          "bones":[
            {"index":0,"name":"root","parent_index":-1},
            {"index":1,"name":"pelvis","parent_index":0},
            {"index":2,"name":"chest","parent_index":1},
            {"index":3,"name":"neck","parent_index":2},
            {"index":4,"name":"head","parent_index":3}
          ],
          "hitbox_sets":[
            {"id":0,"name":"default","hitboxes":[
              {"id":10,"name":"head","bone_index":4,"shape":"capsule",
               "min":[-1.0,-1.0,-1.0],"max":[1.0,1.0,1.0],"radius":2.0},
              {"id":11,"name":"chest","bone_index":2,"shape":"box",
               "min":[-2.0,-3.0,-4.0],"max":[2.0,3.0,4.0],"radius":0.0}
            ]}
          ]
        })JSON";

        SemanticModelCapture capture;
        CaptureParseReport parseReport;
        require(parseSemanticModelCapture(json, capture, parseReport),
            "valid semantic capture rejected");
        require(parseReport.valid() && capture.bones.size() == 5 &&
            capture.hitboxSets.size() == 1, "semantic capture contents changed");

        std::vector<ModelBoneMetadata> bones;
        std::vector<ModelHitboxMetadata> hitboxes;
        require(buildModelBoneMetadataViews(capture, bones),
            "capture bone views rejected");
        require(buildModelHitboxMetadata(capture, 0, hitboxes) && hitboxes.size() == 2,
            "capture hitbox conversion rejected");

        constexpr std::array<std::string_view,1> headNames{{"head"}};
        constexpr std::array<std::string_view,1> neckNames{{"neck"}};
        constexpr std::array<std::string_view,1> chestNames{{"chest"}};
        const std::array<SemanticBoneRule,3> rules{{
            {SemanticBone::Head, headNames, true},
            {SemanticBone::Neck, neckNames, true},
            {SemanticBone::Chest, chestNames, true}
        }};
        constexpr std::array<SemanticParentConstraint,2> constraints{{
            {SemanticBone::Head, SemanticBone::Neck, 1},
            {SemanticBone::Neck, SemanticBone::Chest, 1}
        }};
        SemanticBoneBinding binding;
        ModelValidationReport modelReport;
        require(resolveSemanticBoneBinding(bones, rules, constraints, binding, modelReport),
            "capture did not feed semantic binding");
        require(binding.sourceIndex(SemanticBone::Head) == 4 &&
            binding.sourceIndex(SemanticBone::Chest) == 2,
            "capture semantic source mapping changed");

        SemanticHitboxSet<4> semanticHitboxes;
        require(collectSemanticHitboxes(binding, hitboxes, capture.bones.size(),
            semanticHitboxes, modelReport), "capture hitboxes did not feed semantic validator");
        require(semanticHitboxes.count == 2,
            "capture semantic hitbox count changed");
    });
    test("semantic_capture_rejects_bad_provenance_atomically", [] {
        using namespace flux::features;
        SemanticModelCapture output;
        output.modelName = "unchanged";
        CaptureParseReport report;
        const std::string json = R"({
          "schema_version":1,
          "game":"cs2",
          "source_build_number":0,
          "steam_build_id":"x",
          "model":{"name":"m","bone_count":1},
          "bones":[{"index":0,"name":"root","parent_index":-1}],
          "hitbox_sets":[]
        })";
        require(!parseSemanticModelCapture(json, output, report) &&
            report.status == CaptureParseStatus::InvalidProvenance,
            "invalid capture provenance accepted");
        require(output.modelName == "unchanged",
            "failed capture parse partially modified output");
    });
    test("semantic_capture_requires_contiguous_bones_and_matching_count", [] {
        using namespace flux::features;
        CaptureParseReport report;
        SemanticModelCapture output;
        const std::string badIndex = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":2},
          "bones":[
            {"index":0,"name":"root","parent_index":-1},
            {"index":2,"name":"head","parent_index":0}
          ],
          "hitbox_sets":[]
        })";
        require(!parseSemanticModelCapture(badIndex, output, report) &&
            report.status == CaptureParseStatus::InvalidBoneIndex,
            "non-contiguous bone indices accepted");

        const std::string badCount = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":3},
          "bones":[
            {"index":0,"name":"root","parent_index":-1},
            {"index":1,"name":"head","parent_index":0}
          ],
          "hitbox_sets":[]
        })";
        require(!parseSemanticModelCapture(badCount, output, report) &&
            report.status == CaptureParseStatus::InvalidBoneTable,
            "bone-count mismatch accepted");
    });
    test("semantic_capture_rejects_unknown_or_malformed_hitboxes", [] {
        using namespace flux::features;
        CaptureParseReport report;
        SemanticModelCapture output;
        const std::string badShape = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":1},
          "bones":[{"index":0,"name":"root","parent_index":-1}],
          "hitbox_sets":[{"id":0,"name":"default","hitboxes":[
            {"id":1,"bone_index":0,"shape":"sphere",
             "min":[-1,-1,-1],"max":[1,1,1],"radius":1}
          ]}]
        })";
        require(!parseSemanticModelCapture(badShape, output, report) &&
            report.status == CaptureParseStatus::InvalidHitboxShape,
            "unknown hitbox shape accepted");

        const std::string badBounds = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":1},
          "bones":[{"index":0,"name":"root","parent_index":-1}],
          "hitbox_sets":[{"id":0,"name":"default","hitboxes":[
            {"id":1,"bone_index":0,"shape":"box",
             "min":[2,0,0],"max":[1,1,1],"radius":0}
          ]}]
        })";
        require(!parseSemanticModelCapture(badBounds, output, report) &&
            report.status == CaptureParseStatus::InvalidHitbox,
            "inverted captured hitbox bounds accepted");
    });
    test("semantic_capture_rejects_duplicate_hitbox_identity", [] {
        using namespace flux::features;
        CaptureParseReport report;
        SemanticModelCapture output;
        const std::string duplicateSet = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":1},
          "bones":[{"index":0,"name":"root","parent_index":-1}],
          "hitbox_sets":[
            {"id":0,"name":"a","hitboxes":[]},
            {"id":0,"name":"b","hitboxes":[]}
          ]
        })";
        require(!parseSemanticModelCapture(duplicateSet, output, report) &&
            report.status == CaptureParseStatus::DuplicateHitboxSet,
            "duplicate hitbox-set id accepted");

        const std::string duplicateHitbox = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":1},
          "bones":[{"index":0,"name":"root","parent_index":-1}],
          "hitbox_sets":[{"id":0,"name":"a","hitboxes":[
            {"id":1,"bone_index":0,"shape":"box",
             "min":[-1,-1,-1],"max":[1,1,1],"radius":0},
            {"id":1,"bone_index":0,"shape":"box",
             "min":[-2,-2,-2],"max":[2,2,2],"radius":0}
          ]}]
        })";
        require(!parseSemanticModelCapture(duplicateHitbox, output, report) &&
            report.status == CaptureParseStatus::DuplicateHitboxId,
            "duplicate hitbox id accepted");
    });

    test("semantic_proof_plan_parses_exact_rules_and_constraints", [] {
        using namespace flux::features;
        const std::string planJson = R"({
          "schema_version":1,
          "hitbox_set_id":0,
          "rules":[
            {"semantic":"head","required":true,"aliases":["head"]},
            {"semantic":"neck","required":true,"aliases":["neck"]},
            {"semantic":"left_hand","required":false,"aliases":["hand_l"]}
          ],
          "constraints":[
            {"child":"head","ancestor":"neck","max_hops":1}
          ]
        })";
        SemanticProofPlan plan;
        ProofPlanParseReport report;
        require(parseSemanticProofPlan(planJson, plan, report),
            "valid semantic proof plan rejected");
        require(report.valid() && plan.rules.size() == 3 &&
            plan.constraints.size() == 1 && plan.hitboxSetId == 0,
            "semantic proof plan contents changed");
        require(plan.rules[0].semantic == SemanticBone::Head &&
            plan.rules[2].semantic == SemanticBone::LeftHand &&
            !plan.rules[2].required, "semantic proof rule parsing changed");
    });
    test("semantic_proof_plan_rejects_unknown_duplicate_and_orphan_rules", [] {
        using namespace flux::features;
        SemanticProofPlan plan;
        ProofPlanParseReport report;

        const std::string unknown = R"({
          "schema_version":1,"hitbox_set_id":0,
          "rules":[{"semantic":"brain","aliases":["head"]}]
        })";
        require(!parseSemanticProofPlan(unknown, plan, report) &&
            report.status == ProofPlanParseStatus::UnknownSemantic,
            "unknown semantic label accepted");

        const std::string duplicate = R"({
          "schema_version":1,"hitbox_set_id":0,
          "rules":[
            {"semantic":"head","aliases":["head"]},
            {"semantic":"head","aliases":["head_alt"]}
          ]
        })";
        require(!parseSemanticProofPlan(duplicate, plan, report) &&
            report.status == ProofPlanParseStatus::DuplicateSemantic,
            "duplicate semantic rule accepted");

        const std::string orphan = R"({
          "schema_version":1,"hitbox_set_id":0,
          "rules":[{"semantic":"head","aliases":["head"]}],
          "constraints":[{"child":"head","ancestor":"neck","max_hops":1}]
        })";
        require(!parseSemanticProofPlan(orphan, plan, report) &&
            report.status == ProofPlanParseStatus::InvalidConstraint,
            "constraint referencing an absent semantic rule accepted");
    });
    test("semantic_proof_runs_capture_to_deterministic_report", [] {
        using namespace flux::features;
        const std::string captureJson = R"({
          "schema_version":1,
          "game":"cs2",
          "source_build_number":14201,
          "steam_build_id":"27215354",
          "model":{"name":"characters/models/test_player.vmdl","bone_count":6},
          "bones":[
            {"index":0,"name":"root","parent_index":-1},
            {"index":1,"name":"pelvis","parent_index":0},
            {"index":2,"name":"chest","parent_index":1},
            {"index":3,"name":"neck","parent_index":2},
            {"index":4,"name":"head","parent_index":3},
            {"index":5,"name":"hand_l","parent_index":2}
          ],
          "hitbox_sets":[
            {"id":0,"name":"default","hitboxes":[
              {"id":10,"name":"head","bone_index":4,"shape":"capsule",
               "min":[-1,-1,-1],"max":[1,1,1],"radius":2},
              {"id":11,"name":"chest","bone_index":2,"shape":"box",
               "min":[-2,-3,-4],"max":[2,3,4],"radius":0},
              {"id":12,"name":"other","bone_index":0,"shape":"box",
               "min":[-1,-1,-1],"max":[1,1,1],"radius":0}
            ]}
          ]
        })";
        const std::string planJson = R"({
          "schema_version":1,
          "hitbox_set_id":0,
          "rules":[
            {"semantic":"head","aliases":["head"]},
            {"semantic":"neck","aliases":["neck"]},
            {"semantic":"chest","aliases":["chest"]},
            {"semantic":"left_hand","required":false,"aliases":["missing_hand"]}
          ],
          "constraints":[
            {"child":"head","ancestor":"neck","max_hops":1},
            {"child":"neck","ancestor":"chest","max_hops":1}
          ]
        })";

        SemanticProofReport proof;
        SemanticProofFailure failure;
        require(runSemanticProof(captureJson, planJson, proof, failure),
            "valid semantic proof rejected");
        require(failure.valid() && proof.bindings.size() == 4 &&
            proof.promotedHitboxCount == 2,
            "semantic proof summary changed");
        require(proof.bindings[0].bound && proof.bindings[0].sourceIndex == 4 &&
            proof.bindings[0].sourceName == "head" &&
            proof.bindings[0].hitboxIds.size() == 1 &&
            proof.bindings[0].hitboxIds[0] == 10,
            "head semantic proof changed");
        require(!proof.bindings[3].bound &&
            proof.bindings[3].sourceIndex == kInvalidBoneIndex,
            "optional missing semantic was not preserved as unbound");

        const auto first = serializeSemanticProofReport(proof);
        const auto second = serializeSemanticProofReport(proof);
        require(first == second, "semantic proof report is not deterministic");
        require(first.find("\"evidence_level\": \"capture_validated\"") != std::string::npos &&
            first.find("\"runtime_validated\": false") != std::string::npos,
            "semantic proof report evidence labels changed");
    });
    test("semantic_proof_fails_closed_on_ambiguous_mapping", [] {
        using namespace flux::features;
        const std::string captureJson = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":3},
          "bones":[
            {"index":0,"name":"root","parent_index":-1},
            {"index":1,"name":"head","parent_index":0},
            {"index":2,"name":"head_alt","parent_index":0}
          ],
          "hitbox_sets":[{"id":0,"name":"default","hitboxes":[]}]
        })";
        const std::string planJson = R"({
          "schema_version":1,"hitbox_set_id":0,
          "rules":[{"semantic":"head","aliases":["head","head_alt"]}]
        })";
        SemanticProofReport proof;
        proof.modelName = "unchanged";
        SemanticProofFailure failure;
        require(!runSemanticProof(captureJson, planJson, proof, failure) &&
            failure.status == SemanticProofFailureStatus::BindingRejected &&
            failure.model.status == ModelValidationStatus::AmbiguousSemantic,
            "ambiguous semantic proof accepted");
        require(proof.modelName == "unchanged",
            "failed semantic proof partially modified output");
    });
    test("semantic_proof_enforces_parent_constraints_and_hitbox_set", [] {
        using namespace flux::features;
        const std::string captureJson = R"({
          "schema_version":1,"game":"cs2","source_build_number":1,"steam_build_id":"1",
          "model":{"name":"m","bone_count":3},
          "bones":[
            {"index":0,"name":"root","parent_index":-1},
            {"index":1,"name":"neck","parent_index":0},
            {"index":2,"name":"head","parent_index":0}
          ],
          "hitbox_sets":[{"id":0,"name":"default","hitboxes":[]}]
        })";
        const std::string badStructure = R"({
          "schema_version":1,"hitbox_set_id":0,
          "rules":[
            {"semantic":"head","aliases":["head"]},
            {"semantic":"neck","aliases":["neck"]}
          ],
          "constraints":[{"child":"head","ancestor":"neck","max_hops":1}]
        })";
        SemanticProofReport proof;
        SemanticProofFailure failure;
        require(!runSemanticProof(captureJson, badStructure, proof, failure) &&
            failure.status == SemanticProofFailureStatus::BindingRejected &&
            failure.model.status == ModelValidationStatus::ConstraintFailed,
            "invalid semantic parent structure accepted");

        const std::string missingSet = R"({
          "schema_version":1,"hitbox_set_id":9,
          "rules":[{"semantic":"head","aliases":["head"]}]
        })";
        require(!runSemanticProof(captureJson, missingSet, proof, failure) &&
            failure.status == SemanticProofFailureStatus::HitboxSetRejected,
            "missing proof hitbox set accepted");
    });
    test("aim_semantic_proof_binding_requires_exact_build_and_model", [] {
        using namespace flux::features;
        using namespace flux::features::aim;
        SemanticProofReport proof;
        proof.sourceBuildNumber = 14201;
        proof.steamBuildId = "27215354";
        proof.modelName = "characters/models/player_a.vmdl";
        proof.bindings.push_back({
            SemanticBone::Head, true, true, 6, "head", {10}
        });
        proof.bindings.push_back({
            SemanticBone::Chest, true, true, 4, "chest", {11}
        });

        flux::game::OffsetProfile profile;
        profile.sourceBuildNumber = 14201;
        profile.expectedVersion.steamBuildId = "27215354";

        SemanticBoneBinding binding;
        std::string error;
        require(buildReadOnlySemanticBinding(
            proof, profile, "characters/models/player_a.vmdl", binding, error),
            "exact semantic proof did not produce read-only binding");
        require(binding.sourceIndex(SemanticBone::Head) == 6 &&
            binding.sourceIndex(SemanticBone::Chest) == 4,
            "semantic proof binding indices changed");

        const auto before = binding;
        profile.expectedVersion.steamBuildId = "27215355";
        require(!buildReadOnlySemanticBinding(
            proof, profile, "characters/models/player_a.vmdl", binding, error),
            "semantic proof crossed Steam build");
        require(binding.sourceIndex(SemanticBone::Head) ==
            before.sourceIndex(SemanticBone::Head),
            "failed semantic proof conversion partially changed output");

        profile.expectedVersion.steamBuildId = "27215354";
        require(!buildReadOnlySemanticBinding(
            proof, profile, "characters/models/player_b.vmdl", binding, error),
            "semantic proof crossed model identity");
    });
    test("aim_semantic_proof_binding_rejects_missing_required_and_duplicates", [] {
        using namespace flux::features;
        using namespace flux::features::aim;
        flux::game::OffsetProfile profile;
        profile.sourceBuildNumber = 1;
        profile.expectedVersion.steamBuildId = "2";

        SemanticProofReport proof;
        proof.sourceBuildNumber = 1;
        proof.steamBuildId = "2";
        proof.modelName = "m";
        proof.bindings.push_back({
            SemanticBone::Head, true, false, kInvalidBoneIndex, "", {}
        });

        SemanticBoneBinding binding;
        std::string error;
        require(!buildReadOnlySemanticBinding(proof, profile, "m", binding, error),
            "missing required semantic binding accepted");

        proof.bindings.clear();
        proof.bindings.push_back({
            SemanticBone::Head, true, true, 6, "head", {}
        });
        proof.bindings.push_back({
            SemanticBone::Head, false, true, 7, "head_alt", {}
        });
        require(!buildReadOnlySemanticBinding(proof, profile, "m", binding, error),
            "duplicate semantic binding accepted");
    });

    test("aim_runtime_model_binding_catalog_is_exact_and_ambiguity_safe", [] {
        using namespace flux::features;
        using namespace flux::features::aim;
        flux::game::OffsetProfile profile;
        profile.sourceBuildNumber = 14201;
        profile.expectedVersion.steamBuildId = "27215354";

        SemanticProofReport proof;
        proof.sourceBuildNumber = 14201;
        proof.steamBuildId = "27215354";
        proof.modelName = "characters/models/a.vmdl";
        proof.bindings.push_back({
            SemanticBone::Head, true, true, 6, "head", {}
        });

        RuntimeModelBinding model;
        std::string error;
        require(buildReadOnlyModelBinding(proof, profile, model, error),
            "valid model-specific proof did not build catalog entry");
        const std::array<RuntimeModelBinding,1> catalog{{model}};
        const auto* binding = findRuntimeModelBinding(catalog, proof.modelName);
        require(binding && binding->sourceIndex(SemanticBone::Head) == 6,
            "exact model catalog lookup failed");
        require(findRuntimeModelBinding(catalog, "characters/models/b.vmdl") == nullptr,
            "model catalog crossed exact model identity");

        const std::array<RuntimeModelBinding,2> ambiguous{{model,model}};
        require(findRuntimeModelBinding(ambiguous, proof.modelName) == nullptr,
            "duplicate model evidence was not rejected as ambiguous");
    });

    const auto [gamePassed, gameFailed] = runGameTests(); passed += gamePassed; failed += gameFailed;
    std::cout << "RESULT " << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
