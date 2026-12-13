#include "VisualSuppressions.h"

#include "src/game/GameContext.h"
#include "src/game/Offsets.h"
#include "src/game/WindowsGameContext.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>

#include <windows.h>

namespace flux::features {
namespace {

using CreateInterfaceFn = void* (__cdecl*)(const char*, int*);
using ExecuteClientCmdFn =
    void(__fastcall*)(void*, std::uint32_t, const char*, bool, double, std::uint64_t);

constexpr std::size_t kExecuteClientCmdVtableIndex = 51;
constexpr ULONGLONG kSmokeResolveRetryMs = 5000;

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

bool vtableEntry(void* object, std::size_t index, void*& output) noexcept {
    output = nullptr;
    if (!object) return false;

    __try {
        auto** table = *reinterpret_cast<void***>(object);
        if (!table) return false;
        output = table[index];
        return output != nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        output = nullptr;
        return false;
    }
}

bool executeFixedCommand(
    void* object,
    void* function,
    const char* command) noexcept {

    if (!object || !function || !command) return false;

    __try {
        reinterpret_cast<ExecuteClientCmdFn>(function)(
            object,
            0U,
            command,
            true,
            (std::numeric_limits<double>::quiet_NaN)(),
            0ULL);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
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

        o_.flashScreenshotAlpha =
            get("C_CSPlayerPawnBase.m_flFlashScreenshotAlpha", field);
        o_.flashOverlayAlpha =
            get("C_CSPlayerPawnBase.m_flFlashOverlayAlpha", field);
        o_.flashMaxAlpha =
            get("C_CSPlayerPawnBase.m_flFlashMaxAlpha", field);
        o_.flashDuration =
            get("C_CSPlayerPawnBase.m_flFlashDuration", field);

        o_.smokeOverlayAlpha =
            get("C_CSPlayerPawnBase.m_flLastSmokeOverlayAlpha", field);
        o_.smokeAge =
            get("C_CSPlayerPawnBase.m_flLastSmokeAge", field);

        o_.engineClientCandidate =
            get("Engine.Source2EngineToClient001", module);

        profileLoaded_ = true;

        flashDefinitionsReady_ =
            o_.localPawn &&
            o_.health &&
            o_.lifeState &&
            o_.flashScreenshotAlpha &&
            o_.flashOverlayAlpha &&
            o_.flashMaxAlpha &&
            o_.flashDuration;

        smokeDefinitionsReady_ =
            o_.localPawn &&
            o_.health &&
            o_.lifeState &&
            o_.smokeOverlayAlpha &&
            o_.smokeAge &&
            o_.engineClientCandidate;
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
        const auto* engine =
            installed.version.module("engine2.dll");

        if (!client || !engine ||
            !game::userAddress(
                client->base,
                static_cast<std::size_t>(client->imageSize)) ||
            !game::userAddress(
                engine->base,
                static_cast<std::size_t>(engine->imageSize))) {

            log.write(
                "No Flash/No Smoke disabled: required module bases are invalid");
            return false;
        }

        clientBase_ = client->base;
        engineBase_ = engine->base;
        buildApproved_ = true;

        log.write(
            "No Flash/No Smoke build gate passed; "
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

    if (!flashDefinitionsReady_) {
        if (!flashUnavailableLogged_) {
            log.write(
                "No Flash unavailable: updated generated profile is missing "
                "required reflected flash fields");
            flashUnavailableLogged_ = true;
        }
        return;
    }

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

    const bool ok =
        writeFloatZero(pawn, o_.flashMaxAlpha) &&
        writeFloatZero(pawn, o_.flashOverlayAlpha) &&
        writeFloatZero(pawn, o_.flashScreenshotAlpha);

    if (!ok) {
        if (!flashFaultLogged_) {
            log.write(
                "No Flash write rejected: visual alpha fields failed "
                "read/write verification");
            flashFaultLogged_ = true;
        }
        return;
    }

    flashFaultLogged_ = false;

    if (!flashAppliedLogged_) {
        log.write(
            "No Flash active: local flash visual alpha suppressed; "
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

    if (!smokeDefinitionsReady_) {
        if (!smokeUnavailableLogged_) {
            log.write(
                "No Smoke unavailable: updated generated profile is missing "
                "required smoke/interface candidates");
            smokeUnavailableLogged_ = true;
        }
        return;
    }

    if (!writeFloatZero(pawn, o_.smokeOverlayAlpha)) {
        if (!smokeFaultLogged_) {
            log.write(
                "No Smoke overlay write rejected: reflected smoke alpha "
                "failed read/write verification");
            smokeFaultLogged_ = true;
        }
        return;
    }

    smokeFaultLogged_ = false;
}

bool VisualSuppressions::resolveSmokeCommand(
    flux::win::Logger& log) noexcept {

    if (engineClient_ && executeClientCmd_)
        return true;

    const auto now = GetTickCount64();
    if (now < nextSmokeResolveMs_)
        return false;

    nextSmokeResolveMs_ = now + kSmokeResolveRetryMs;

    if (!smokeDefinitionsReady_ ||
        !buildApproved_ ||
        !engineBase_) {
        return false;
    }

    HMODULE engine =
        GetModuleHandleW(L"engine2.dll");

    if (!engine)
        return false;

    auto createInterface =
        reinterpret_cast<CreateInterfaceFn>(
            GetProcAddress(
                engine,
                "CreateInterface"));

    if (!createInterface)
        return false;

    void* object = nullptr;

    __try {
        object =
            createInterface(
                "Source2EngineToClient001",
                nullptr);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        object = nullptr;
    }

    if (!object)
        return false;

    // The Dumper's interface candidate can represent either the object itself
    // (LEA factory) or a module slot that points to the object (MOV factory).
    // Require one of those shapes before using the runtime interface.
    std::uint64_t candidateAddress = 0;
    if (!game::checkedAdd(
            engineBase_,
            o_.engineClientCandidate,
            candidateAddress)) {
        return false;
    }

    const auto objectAddress =
        reinterpret_cast<std::uint64_t>(object);

    bool candidateMatches =
        candidateAddress == objectAddress;

    if (!candidateMatches) {
        std::uint64_t candidatePointer = 0;
        candidateMatches =
            readRaw(
                candidateAddress,
                candidatePointer) &&
            candidatePointer == objectAddress;
    }

    if (!candidateMatches) {
        if (!smokeFaultLogged_) {
            log.write(
                "No Smoke unavailable: runtime Source2EngineToClient001 "
                "does not match generated interface candidate");
            smokeFaultLogged_ = true;
        }
        return false;
    }

    const std::uint8_t* textBegin = nullptr;
    std::size_t textSize = 0;

    if (!textSection(
            engine,
            textBegin,
            textSize)) {
        return false;
    }

    void* command = nullptr;

    if (!vtableEntry(
            object,
            kExecuteClientCmdVtableIndex,
            command) ||
        !insideText(
            command,
            textBegin,
            textSize)) {

        if (!smokeFaultLogged_) {
            log.write(
                "No Smoke unavailable: current ExecuteClientCmd vtable "
                "candidate is invalid for this exact engine build");
            smokeFaultLogged_ = true;
        }
        return false;
    }

    engineClient_ = object;
    executeClientCmd_ = command;
    smokeFaultLogged_ = false;

    log.write(
        "No Smoke engine command path resolved for exact matched build");
    return true;
}

bool VisualSuppressions::setSmokeVolumeHidden(
    bool hidden,
    flux::win::Logger* log) noexcept {

    if (!engineClient_ || !executeClientCmd_)
        return false;

    // Fixed strings only. This class intentionally cannot execute arbitrary
    // console text.
    const char* command =
        hidden
            ? "sc_setclassflags SmokeVolumeObject 8"
            : "sc_setclassflags SmokeVolumeObject 0";

    if (!executeFixedCommand(
            engineClient_,
            executeClientCmd_,
            command)) {

        if (log) {
            log->write(
                hidden
                    ? "No Smoke command dispatch failed"
                    : "No Smoke restore command dispatch failed");
        }
        return false;
    }

    if (log) {
        log->write(
            hidden
                ? "No Smoke requested: SmokeVolumeObject hidden through fixed SceneSystem command"
                : "No Smoke disabled: SmokeVolumeObject class flags restored");
    }

    return true;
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
        if (smokeVolumeCommandQueued_) {
            (void)setSmokeVolumeHidden(false, &log);
            smokeVolumeCommandQueued_ = false;
        }

        smokeRequested_ = false;
        smokeAppliedLogged_ = false;
        smokeFaultLogged_ = false;
    }

    if (!noFlash && !noSmoke)
        return;

    if (!initialize(log))
        return;

    std::uint64_t pawn = 0;
    const bool havePawn =
        readLocalPawn(pawn);

    if (noFlash) {
        flashRequested_ = true;

        if (havePawn)
            applyNoFlash(pawn, log);
    }

    if (noSmoke) {
        smokeRequested_ = true;

        if (havePawn)
            applyNoSmokeOverlay(pawn, log);

        if (!smokeVolumeCommandQueued_ &&
            resolveSmokeCommand(log) &&
            setSmokeVolumeHidden(true, &log)) {

            smokeVolumeCommandQueued_ = true;

            if (!smokeAppliedLogged_) {
                log.write(
                    "No Smoke active: world smoke volume command queued and "
                    "local smoke overlay alpha suppressed");
                smokeAppliedLogged_ = true;
            }
        }
    }
}

void VisualSuppressions::reset() noexcept {
    restoreFlashMaxAlpha();

    if (smokeVolumeCommandQueued_) {
        (void)setSmokeVolumeHidden(false, nullptr);
        smokeVolumeCommandQueued_ = false;
    }

    flashRequested_ = false;
    smokeRequested_ = false;
    flashAppliedLogged_ = false;
    smokeAppliedLogged_ = false;
    flashFaultLogged_ = false;
    smokeFaultLogged_ = false;
}

} // namespace flux::features
