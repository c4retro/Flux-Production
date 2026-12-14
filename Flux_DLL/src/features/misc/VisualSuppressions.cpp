#include "VisualSuppressions.h"

#include "src/game/GameContext.h"
#include "src/game/Offsets.h"
#include "src/game/WindowsGameContext.h"
#include "third_party/minhook/include/MinHook.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>

#include <windows.h>

namespace flux::features {
namespace {

using DrawSceneDataFn =
    void(__fastcall*)(void*, void*);

std::atomic_bool g_smokeSuppressed{false};
std::atomic<std::uint64_t> g_smokeDescVtable{0};
std::atomic<std::uint64_t> g_sceneDataSceneObjectOffset{0};
std::atomic<std::uint64_t> g_sceneObjectDescOffset{0};

std::mutex g_smokeHookMutex;
void* g_drawSceneDataTarget = nullptr;
DrawSceneDataFn g_originalDrawSceneData = nullptr;
bool g_smokeHookInstalled = false;

bool plausibleAlpha(float value) noexcept {
    return std::isfinite(value) && value >= -0.01f && value <= 1024.0f;
}

bool writableAddress(std::uint64_t address, std::size_t size) noexcept {
    if (!game::userAddress(address, size)) return false;

    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery(reinterpret_cast<const void*>(address), &region, sizeof(region)))
        return false;

    if (region.State != MEM_COMMIT ||
        (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
        return false;

    const DWORD protection = region.Protect & 0xff;
    const bool writable =
        protection == PAGE_READWRITE ||
        protection == PAGE_WRITECOPY ||
        protection == PAGE_EXECUTE_READWRITE ||
        protection == PAGE_EXECUTE_WRITECOPY;

    if (!writable) return false;

    const auto begin = reinterpret_cast<std::uint64_t>(region.BaseAddress);
    std::uint64_t end = 0;
    return game::checkedAdd(begin, region.RegionSize, end) &&
           address >= begin &&
           address <= end &&
           size <= end - address;
}

template<class T>
bool readRaw(std::uint64_t address, T& output) noexcept {
    output = {};
    if (!game::userAddress(address, sizeof(T))) return false;

    __try {
        std::memcpy(&output, reinterpret_cast<const void*>(address), sizeof(T));
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        output = {};
        return false;
    }
}

template<class T>
bool writeRaw(std::uint64_t address, const T& value) noexcept {
    if (!writableAddress(address, sizeof(T))) return false;

    __try {
        std::memcpy(reinterpret_cast<void*>(address), &value, sizeof(T));
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

template<class T>
bool readAt(std::uint64_t base, std::uint64_t offset, T& output) noexcept {
    std::uint64_t address = 0;
    return game::checkedAdd(base, offset, address) && readRaw(address, output);
}

bool writeFloatZero(std::uint64_t base, std::uint64_t offset) noexcept {
    std::uint64_t address = 0;
    if (!game::checkedAdd(base, offset, address)) return false;

    float current = 0.0f;
    if (!readRaw(address, current) || !plausibleAlpha(current)) return false;
    if (std::abs(current) <= 0.0001f) return true;

    const float zero = 0.0f;
    if (!writeRaw(address, zero)) return false;

    float verify = -1.0f;
    return readRaw(address, verify) && std::abs(verify) <= 0.0001f;
}

bool textSection(
    HMODULE module,
    const std::uint8_t*& begin,
    std::size_t& size) noexcept {

    begin = nullptr;
    size = 0;
    if (!module) return false;

    __try {
        const auto base = reinterpret_cast<const std::uint8_t*>(module);
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0)
            return false;

        const auto* nt =
            reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE)
            return false;

        const auto imageSize =
            static_cast<std::size_t>(nt->OptionalHeader.SizeOfImage);
        const auto* section = IMAGE_FIRST_SECTION(nt);

        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            char name[9]{};
            std::memcpy(name, section->Name, 8);
            if (std::strcmp(name, ".text") != 0)
                continue;

            const auto offset = static_cast<std::size_t>(section->VirtualAddress);
            const auto length = static_cast<std::size_t>(
                (std::max)(section->Misc.VirtualSize, section->SizeOfRawData));

            if (offset >= imageSize || length > imageSize - offset)
                return false;

            begin = base + offset;
            size = length;
            return true;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        begin = nullptr;
        size = 0;
    }

    return false;
}

bool insideText(
    const void* pointer,
    const std::uint8_t* begin,
    std::size_t size) noexcept {

    if (!pointer || !begin || !size) return false;

    const auto value = reinterpret_cast<std::uintptr_t>(pointer);
    const auto first = reinterpret_cast<std::uintptr_t>(begin);
    return value >= first && value - first < size;
}

bool smokeSceneData(void* sceneData) noexcept {
    if (!sceneData ||
        !g_smokeSuppressed.load(std::memory_order_acquire))
        return false;

    const auto sceneObjectOffset =
        g_sceneDataSceneObjectOffset.load(std::memory_order_acquire);
    const auto descOffset =
        g_sceneObjectDescOffset.load(std::memory_order_acquire);
    const auto smokeVtable =
        g_smokeDescVtable.load(std::memory_order_acquire);

    if (!sceneObjectOffset || !descOffset || !smokeVtable)
        return false;

    std::uint64_t sceneObjectAddress = 0;
    if (!game::checkedAdd(
            reinterpret_cast<std::uint64_t>(sceneData),
            sceneObjectOffset,
            sceneObjectAddress))
        return false;

    std::uint64_t sceneObject = 0;
    if (!readRaw(sceneObjectAddress, sceneObject) ||
        !game::userAddress(sceneObject, sizeof(void*)))
        return false;

    std::uint64_t descAddress = 0;
    if (!game::checkedAdd(
            sceneObject,
            descOffset,
            descAddress))
        return false;

    std::uint64_t desc = 0;
    if (!readRaw(descAddress, desc) ||
        !game::userAddress(desc, sizeof(void*)))
        return false;

    std::uint64_t vtable = 0;
    return readRaw(desc, vtable) &&
           vtable == smokeVtable;
}

void __fastcall drawSceneDataDetour(
    void* drawingData,
    void* sceneData) noexcept {

    if (smokeSceneData(sceneData))
        return;

    const auto original = g_originalDrawSceneData;
    if (original)
        original(drawingData, sceneData);
}

bool installSmokeSceneHook(
    void* target,
    std::uint64_t smokeVtable,
    std::uint64_t sceneDataSceneObjectOffset,
    std::uint64_t sceneObjectDescOffset,
    flux::win::Logger& log) noexcept {

    if (!target ||
        !smokeVtable ||
        !sceneDataSceneObjectOffset ||
        !sceneObjectDescOffset)
        return false;

    std::lock_guard lock(g_smokeHookMutex);

    if (g_smokeHookInstalled) {
        if (g_drawSceneDataTarget != target) {
            log.write(
                "No Smoke disabled: existing scene hook target differs from "
                "the exact generated profile target");
            return false;
        }

        g_smokeDescVtable.store(smokeVtable, std::memory_order_release);
        g_sceneDataSceneObjectOffset.store(
            sceneDataSceneObjectOffset,
            std::memory_order_release);
        g_sceneObjectDescOffset.store(
            sceneObjectDescOffset,
            std::memory_order_release);
        return true;
    }

    void* trampoline = nullptr;
    const auto created =
        MH_CreateHook(
            target,
            reinterpret_cast<LPVOID>(&drawSceneDataDetour),
            &trampoline);

    if (created != MH_OK) {
        log.write(
            "No Smoke scene hook creation failed; smoke rendering left unchanged");
        return false;
    }

    g_originalDrawSceneData =
        reinterpret_cast<DrawSceneDataFn>(trampoline);

    if (!g_originalDrawSceneData) {
        (void)MH_RemoveHook(target);
        log.write(
            "No Smoke scene hook returned no trampoline; smoke rendering left unchanged");
        return false;
    }

    g_smokeDescVtable.store(smokeVtable, std::memory_order_release);
    g_sceneDataSceneObjectOffset.store(
        sceneDataSceneObjectOffset,
        std::memory_order_release);
    g_sceneObjectDescOffset.store(
        sceneObjectDescOffset,
        std::memory_order_release);

    const auto enabled = MH_EnableHook(target);
    if (enabled != MH_OK && enabled != MH_ERROR_ENABLED) {
        (void)MH_RemoveHook(target);
        g_originalDrawSceneData = nullptr;
        g_smokeDescVtable.store(0, std::memory_order_release);
        g_sceneDataSceneObjectOffset.store(0, std::memory_order_release);
        g_sceneObjectDescOffset.store(0, std::memory_order_release);
        log.write(
            "No Smoke scene hook enable failed; smoke rendering left unchanged");
        return false;
    }

    g_drawSceneDataTarget = target;
    g_smokeHookInstalled = true;

    log.write(
        "No Smoke scene-object hook installed for exact matched scenesystem/client build");
    return true;
}

} // namespace

VisualSuppressions::VisualSuppressions(
    const std::filesystem::path& offsetPath) noexcept {

    try {
        game::OffsetProfile profile;
        std::string error;

        if (!game::loadOffsets(offsetPath, profile, error))
            return;

        expectedVersion_ = profile.expectedVersion;

        auto get = [&](const char* name, game::OffsetKind kind) -> std::uint64_t {
            for (const auto& offset : profile.offsets) {
                if (offset.name == name &&
                    offset.kind == kind &&
                    offset.value) {
                    return *offset.value;
                }
            }
            return 0;
        };

        const auto module = game::OffsetKind::ModuleRva;
        const auto field = game::OffsetKind::FieldOffset;

        o_.localPawn = get("dwLocalPlayerPawn", module);
        o_.health = get("C_BaseEntity.m_iHealth", field);
        o_.lifeState = get("C_BaseEntity.m_lifeState", field);

        o_.flashMaxAlpha =
            get("C_CSPlayerPawnBase.m_flFlashMaxAlpha", field);
        o_.smokeOverlayAlpha =
            get("C_CSPlayerPawnBase.m_flLastSmokeOverlayAlpha", field);

        o_.drawSceneData =
            get("Scene.DrawSceneData", module);
        o_.smokeSceneDescVtable =
            get("Scene.CSmokeVolumeSceneObjectDesc_vtable", module);
        o_.sceneDataSceneObject =
            get("Scene.CBaseSceneData.sceneObject", field);
        o_.sceneObjectDesc =
            get("Scene.CSceneObject.m_pDesc", field);

        profileLoaded_ = true;

        flashDefinitionsReady_ =
            o_.localPawn &&
            o_.health &&
            o_.lifeState &&
            o_.flashMaxAlpha;

        smokeDefinitionsReady_ =
            o_.localPawn &&
            o_.health &&
            o_.lifeState &&
            o_.smokeOverlayAlpha &&
            o_.drawSceneData &&
            o_.smokeSceneDescVtable &&
            o_.sceneDataSceneObject &&
            o_.sceneObjectDesc;
    }
    catch (...) {
        profileLoaded_ = false;
        flashDefinitionsReady_ = false;
        smokeDefinitionsReady_ = false;
    }
}

VisualSuppressions::~VisualSuppressions() {
    reset();
}

bool VisualSuppressions::initialize(flux::win::Logger& log) noexcept {
    if (initialized_)
        return buildApproved_;

    initialized_ = true;

    if (!profileLoaded_) {
        log.write(
            "No Flash/No Smoke unavailable: generated offsets profile could not be loaded");
        return false;
    }

    try {
        const auto installed =
            game::inspectInstalledGame(GetCurrentProcessId());

        std::string reason;
        if (game::compareVersions(
                expectedVersion_,
                installed.version,
                reason) != game::Compatibility::Exact) {

            log.write(
                "No Flash/No Smoke disabled: generated profile does not match "
                "installed CS2: " + reason);
            return false;
        }

        const auto* client =
            installed.version.module("client.dll");

        if (!client ||
            !game::userAddress(
                client->base,
                static_cast<std::size_t>(client->imageSize))) {

            log.write(
                "No Flash/No Smoke disabled: client.dll base is invalid");
            return false;
        }

        clientBase_ = client->base;
        buildApproved_ = true;

        const auto* expectedScene =
            expectedVersion_.module("scenesystem.dll");
        const auto* installedScene =
            installed.version.module("scenesystem.dll");

        if (expectedScene &&
            installedScene &&
            game::validSha256(expectedScene->sha256) &&
            game::validSha256(installedScene->sha256) &&
            expectedScene->sha256 == installedScene->sha256 &&
            (!expectedScene->peTimestamp ||
             expectedScene->peTimestamp == installedScene->peTimestamp) &&
            (!expectedScene->imageSize ||
             expectedScene->imageSize == installedScene->imageSize) &&
            game::userAddress(
                installedScene->base,
                static_cast<std::size_t>(installedScene->imageSize))) {

            sceneSystemBase_ = installedScene->base;
            sceneSystemApproved_ = true;
        }

        log.write(
            "No Flash/No Smoke core build gate passed; "
            "visual suppression remains opt-in");
        return true;
    }
    catch (const std::exception& e) {
        log.write(
            std::string(
                "No Flash/No Smoke disabled: build/fingerprint initialization failed: ") +
            e.what());
    }
    catch (...) {
        log.write(
            "No Flash/No Smoke disabled: build/fingerprint initialization failed");
    }

    return false;
}

bool VisualSuppressions::readLocalPawn(std::uint64_t& pawn) noexcept {
    pawn = 0;
    if (!buildApproved_ || !clientBase_ || !o_.localPawn)
        return false;

    if (!readAt(clientBase_, o_.localPawn, pawn) ||
        !game::userAddress(pawn, 8))
        return false;

    std::int32_t health = 0;
    std::uint8_t lifeState = 255;

    if (!readAt(pawn, o_.health, health) ||
        !readAt(pawn, o_.lifeState, lifeState))
        return false;

    return health > 0 && health <= 100 && lifeState == 0;
}

void VisualSuppressions::applyNoFlash(
    std::uint64_t pawn,
    flux::win::Logger& log) noexcept {

    if (flashPawn_ != pawn) {
        flashPawn_ = pawn;
        haveFlashMaxSnapshot_ = false;
    }

    if (!haveFlashMaxSnapshot_) {
        float maxAlpha = 0.0f;
        if (!readAt(pawn, o_.flashMaxAlpha, maxAlpha) ||
            !plausibleAlpha(maxAlpha)) {

            if (!flashFaultLogged_) {
                log.write(
                    "No Flash waiting: reflected flash alpha state is not plausible/readable");
                flashFaultLogged_ = true;
            }
            return;
        }

        savedFlashMaxAlpha_ = maxAlpha;
        haveFlashMaxSnapshot_ = true;
    }

    if (!writeFloatZero(pawn, o_.flashMaxAlpha)) {
        if (!flashFaultLogged_) {
            log.write(
                "No Flash write rejected: reflected max-alpha field failed "
                "read/write verification");
            flashFaultLogged_ = true;
        }
        return;
    }

    flashFaultLogged_ = false;

    if (!flashAppliedLogged_) {
        log.write(
            "No Flash active: local flash max-alpha suppressed; "
            "flash timing/state left engine-owned");
        flashAppliedLogged_ = true;
    }
}

void VisualSuppressions::restoreFlashMaxAlpha() noexcept {
    if (!haveFlashMaxSnapshot_ || !flashPawn_ ||
        !buildApproved_ || !o_.flashMaxAlpha) {
        flashPawn_ = 0;
        haveFlashMaxSnapshot_ = false;
        return;
    }

    std::uint64_t currentPawn = 0;
    if (readLocalPawn(currentPawn) &&
        currentPawn == flashPawn_ &&
        plausibleAlpha(savedFlashMaxAlpha_)) {

        std::uint64_t address = 0;
        if (game::checkedAdd(
                currentPawn,
                o_.flashMaxAlpha,
                address)) {
            (void)writeRaw(address, savedFlashMaxAlpha_);
        }
    }

    flashPawn_ = 0;
    haveFlashMaxSnapshot_ = false;
}

void VisualSuppressions::applyNoSmokeOverlay(
    std::uint64_t pawn,
    flux::win::Logger& log) noexcept {

    if (!writeFloatZero(pawn, o_.smokeOverlayAlpha)) {
        if (!smokeOverlayFaultLogged_) {
            log.write(
                "No Smoke overlay suppression failed: reflected local smoke alpha "
                "was not readable/writable");
            smokeOverlayFaultLogged_ = true;
        }
        return;
    }

    smokeOverlayFaultLogged_ = false;
}

bool VisualSuppressions::ensureSmokeSceneHook(
    flux::win::Logger& log) noexcept {

    if (!smokeDefinitionsReady_ ||
        !buildApproved_ ||
        !sceneSystemApproved_ ||
        !clientBase_ ||
        !sceneSystemBase_) {

        if (!smokeFaultLogged_) {
            log.write(
                "No Smoke disabled: scenesystem.dll exact fingerprint or "
                "generated scene dependencies are unavailable");
            smokeFaultLogged_ = true;
        }
        return false;
    }

    std::uint64_t drawAddress = 0;
    std::uint64_t smokeVtableAddress = 0;

    if (!game::checkedAdd(
            sceneSystemBase_,
            o_.drawSceneData,
            drawAddress) ||
        !game::checkedAdd(
            clientBase_,
            o_.smokeSceneDescVtable,
            smokeVtableAddress)) {
        return false;
    }

    auto sceneSystem =
        GetModuleHandleW(L"scenesystem.dll");
    auto client =
        GetModuleHandleW(L"client.dll");

    if (!sceneSystem || !client)
        return false;

    const std::uint8_t* sceneText = nullptr;
    std::size_t sceneTextSize = 0;
    const std::uint8_t* clientText = nullptr;
    std::size_t clientTextSize = 0;

    if (!textSection(
            sceneSystem,
            sceneText,
            sceneTextSize) ||
        !textSection(
            client,
            clientText,
            clientTextSize)) {
        return false;
    }

    void* drawTarget =
        reinterpret_cast<void*>(drawAddress);

    if (!insideText(
            drawTarget,
            sceneText,
            sceneTextSize)) {

        if (!smokeFaultLogged_) {
            log.write(
                "No Smoke disabled: generated DrawSceneData RVA is outside "
                "scenesystem.dll .text");
            smokeFaultLogged_ = true;
        }
        return false;
    }

    std::uint64_t firstSmokeMethod = 0;
    if (!readRaw(
            smokeVtableAddress,
            firstSmokeMethod) ||
        !insideText(
            reinterpret_cast<void*>(firstSmokeMethod),
            clientText,
            clientTextSize)) {

        if (!smokeFaultLogged_) {
            log.write(
                "No Smoke disabled: generated smoke descriptor vtable is invalid "
                "for the exact matched client.dll");
            smokeFaultLogged_ = true;
        }
        return false;
    }

    if (!installSmokeSceneHook(
            drawTarget,
            smokeVtableAddress,
            o_.sceneDataSceneObject,
            o_.sceneObjectDesc,
            log)) {

        smokeFaultLogged_ = true;
        return false;
    }

    smokeFaultLogged_ = false;
    return true;
}

void VisualSuppressions::setSmokeSuppressed(
    bool suppressed,
    flux::win::Logger* log) noexcept {

    g_smokeSuppressed.store(
        suppressed,
        std::memory_order_release);

    if (log) {
        log->write(
            suppressed
                ? "No Smoke active: smoke scene objects and local smoke overlay suppressed"
                : "No Smoke disabled: normal smoke scene rendering resumed");
    }
}

void VisualSuppressions::tick(
    bool noFlash,
    bool noSmoke,
    flux::win::Logger& log) noexcept {

    if (!noFlash && flashRequested_) {
        restoreFlashMaxAlpha();
        flashRequested_ = false;
        flashAppliedLogged_ = false;
        flashFaultLogged_ = false;
    }

    if (!noSmoke && smokeRequested_) {
        setSmokeSuppressed(false, &log);
        smokeRequested_ = false;
        smokeAppliedLogged_ = false;
        smokeFaultLogged_ = false;
        smokeOverlayFaultLogged_ = false;
    }

    bool useNoFlash = noFlash;
    bool useNoSmoke = noSmoke;

    if (useNoFlash && !flashDefinitionsReady_) {
        if (!flashUnavailableLogged_) {
            log.write(
                "No Flash unavailable: run the updated Cs2Dumper and copy its "
                "generated FLUX profile; m_flFlashMaxAlpha is missing");
            flashUnavailableLogged_ = true;
        }
        useNoFlash = false;
    }

    if (useNoSmoke && !smokeDefinitionsReady_) {
        if (!smokeUnavailableLogged_) {
            log.write(
                "No Smoke unavailable: run the updated Cs2Dumper and copy its "
                "76-entry FLUX profile with scene-object smoke dependencies");
            smokeUnavailableLogged_ = true;
        }
        useNoSmoke = false;
    }

    if (!useNoFlash && !useNoSmoke)
        return;

    if (!initialize(log))
        return;

    if (useNoFlash) {
        flashRequested_ = true;

        std::uint64_t pawn = 0;
        if (readLocalPawn(pawn))
            applyNoFlash(pawn, log);
    }

    if (useNoSmoke) {
        smokeRequested_ = true;

        std::uint64_t pawn = 0;
        if (readLocalPawn(pawn))
            applyNoSmokeOverlay(pawn, log);

        if (ensureSmokeSceneHook(log)) {
            setSmokeSuppressed(true, nullptr);

            if (!smokeAppliedLogged_) {
                log.write(
                    "No Smoke v3 active: CSmokeVolumeSceneObjectDesc draws are skipped");
                smokeAppliedLogged_ = true;
            }
        }
    }
}

void VisualSuppressions::reset() noexcept {
    restoreFlashMaxAlpha();

    // The MinHook trampoline remains installed for process lifetime, matching
    // FLUX's existing pinned-DLL/trampoline shutdown policy. OFF simply resumes
    // normal scene rendering through the original DrawSceneData function.
    g_smokeSuppressed.store(
        false,
        std::memory_order_release);

    flashRequested_ = false;
    smokeRequested_ = false;
    flashAppliedLogged_ = false;
    smokeAppliedLogged_ = false;
    flashFaultLogged_ = false;
    smokeFaultLogged_ = false;
    smokeOverlayFaultLogged_ = false;
}

} // namespace flux::features
