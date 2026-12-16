#pragma once
#include "Shared/Windows/Support.h"
#include "src/game/Offsets.h"
#include "src/game/WindowsGameContext.h"
#include <Windows.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

namespace flux::features::aim {

// Private/offline No Spread controller.
//
// CS2 exposes weapon_accuracy_nospread through VEngineCvar007. We resolve the
// engine-owned ConVar, use ICvar's queued setter, and restore the value that was
// present before FLUX enabled the feature. No console/input synthesis is used.
class NoSpreadCvar {
public:
    explicit NoSpreadCvar(const std::filesystem::path& offsetPath) noexcept {
        try {
            std::string error;
            profileReady_ = flux::game::loadOffsets(offsetPath, profile_, error);
        } catch (...) {
            profileReady_ = false;
        }
    }

    ~NoSpreadCvar() {
        reset();
    }

    void tick(bool enabled, flux::win::Logger& log) noexcept {
        if (!enabled) {
            if (active_)
                restore(&log);
            return;
        }

        if (!initialized_ && !initialize(log))
            return;
        if (!supported_ || active_)
            return;

        if (originalValue_) {
            active_ = true;
            log.write("No Spread active: weapon_accuracy_nospread was already enabled");
            return;
        }

        if (queueValue(true)) {
            active_ = true;
            log.write("No Spread active: requested weapon_accuracy_nospread=1");
        } else if (!writeFailureLogged_) {
            writeFailureLogged_ = true;
            log.write("No Spread disabled: VEngineCvar007 queued bool write failed");
        }
    }

    void reset(flux::win::Logger* log = nullptr) noexcept {
        restore(log);
    }

private:
    static constexpr std::uint64_t kReplicatedFlag = std::uint64_t{1} << 13;
    static constexpr std::int16_t kBoolType = 0;
    static constexpr std::size_t kFindConVarSlot = 11;
    static constexpr std::size_t kGetConVarDataSlot = 41;
    static constexpr std::size_t kQueueThreadSetValueSlot = 45;

    struct ConVarDataPrefix {
        const char* name = nullptr;
        void* defaultValue = nullptr;
        void* minValue = nullptr;
        void* maxValue = nullptr;
        const char* helpText = nullptr;
        std::int16_t type = -1;
        std::int16_t version = 0;
        std::uint32_t timesChanged = 0;
        std::uint64_t flags = 0;
        std::uint32_t callbackIndex = 0;
        std::uint32_t filterIndex = 0;
        std::uint32_t completionIndex = 0;
        std::int32_t gameInfoFlags = 0;
        std::int32_t userInfoByteIndex = 0;
        void* enumInfo = nullptr;
        alignas(8) std::array<std::byte,64> values{};
    };
    static_assert(offsetof(ConVarDataPrefix, values) == 88);

    struct ConVarRefAbstractRaw {
        std::uint64_t ref = 0;
        void* data = nullptr;
    };
    static_assert(sizeof(ConVarRefAbstractRaw) == 16);

    using CreateInterfaceFn =
        void* (__cdecl*)(const char*, int*);
    using FindConVarFn =
        std::uint64_t (__fastcall*)(void*, const char*, bool);
    using GetConVarDataFn =
        void* (__fastcall*)(void*, std::uint64_t);
    using QueueThreadSetValueFn =
        void (__fastcall*)(void*, ConVarRefAbstractRaw*, std::int32_t, void*, void*);

    static bool readable(const void* address, std::size_t size) noexcept {
        if (!address || size == 0)
            return false;
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(address, &region, sizeof(region)) ||
            region.State != MEM_COMMIT ||
            (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            return false;
        const auto begin =
            reinterpret_cast<std::uintptr_t>(region.BaseAddress);
        const auto value =
            reinterpret_cast<std::uintptr_t>(address);
        if (value < begin || size > region.RegionSize ||
            value - begin > region.RegionSize - size)
            return false;
        return true;
    }

    static bool executable(const void* address) noexcept {
        if (!readable(address, 1))
            return false;
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(address, &region, sizeof(region)))
            return false;
        const DWORD p = region.Protect & 0xff;
        return p == PAGE_EXECUTE ||
            p == PAGE_EXECUTE_READ ||
            p == PAGE_EXECUTE_READWRITE ||
            p == PAGE_EXECUTE_WRITECOPY;
    }

    static void* guardedCreateInterface(
        CreateInterfaceFn factory) noexcept {
        void* result=nullptr;
        __try {
            result=factory("VEngineCvar007",nullptr);
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            result=nullptr;
        }
        return result;
    }

    static void** guardedVtable(void* object) noexcept {
        void** result=nullptr;
        __try {
            result=*reinterpret_cast<void***>(object);
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            result=nullptr;
        }
        return result;
    }

    static bool guardedResolveConVar(
        void* cvar,
        FindConVarFn find,
        GetConVarDataFn getData,
        std::uint64_t& rawRef,
        void*& rawData) noexcept {
        rawRef=0;
        rawData=nullptr;
        __try {
            rawRef=find(cvar,"weapon_accuracy_nospread",false);
            const auto accessIndex=
                static_cast<std::uint16_t>(rawRef & 0xffffU);
            if (accessIndex != 0xffffU)
                rawData=getData(cvar,rawRef);
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            rawRef=0;
            rawData=nullptr;
            return false;
        }
        return true;
    }

    static bool guardedReadBoolValue(
        const ConVarDataPrefix* data,
        bool& output) noexcept {
        __try {
            output=
                std::to_integer<unsigned char>(data->values[0]) != 0;
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            output=false;
            return false;
        }
    }

    static bool exactName(const char* value, const char* expected) noexcept {
        if (!value || !expected)
            return false;
        __try {
            for (std::size_t i=0;i<96;++i) {
                const char a=value[i];
                const char b=expected[i];
                if (a!=b)
                    return false;
                if (a=='\0')
                    return true;
            }
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        return false;
    }

    bool initialize(flux::win::Logger& log) noexcept {
        initialized_ = true;
        if (!profileReady_) {
            log.write("No Spread disabled: strict offsets profile unavailable");
            return false;
        }

        try {
            const auto installed =
                flux::game::inspectInstalledGame(GetCurrentProcessId());
            std::string reason;
            if (flux::game::compareVersions(
                    profile_.expectedVersion,
                    installed.version,
                    reason) != flux::game::Compatibility::Exact) {
                log.write("No Spread disabled: generated profile mismatch: "+reason);
                return false;
            }

            HMODULE tier0 = GetModuleHandleW(L"tier0.dll");
            if (!tier0) {
                log.write("No Spread disabled: tier0.dll is unavailable");
                return false;
            }

            const auto factory = reinterpret_cast<CreateInterfaceFn>(
                GetProcAddress(tier0, "CreateInterface"));
            if (!factory || !executable(reinterpret_cast<const void*>(factory))) {
                log.write("No Spread disabled: tier0 CreateInterface is unavailable");
                return false;
            }

            void* cvar=guardedCreateInterface(factory);
            if (!cvar || !readable(cvar, sizeof(void*))) {
                log.write("No Spread disabled: VEngineCvar007 is unavailable");
                return false;
            }

            void** vtable=guardedVtable(cvar);
            if (!vtable ||
                !readable(vtable, (kQueueThreadSetValueSlot+1)*sizeof(void*))) {
                log.write("No Spread disabled: VEngineCvar007 vtable is unreadable");
                return false;
            }

            auto find = reinterpret_cast<FindConVarFn>(
                vtable[kFindConVarSlot]);
            auto getData = reinterpret_cast<GetConVarDataFn>(
                vtable[kGetConVarDataSlot]);
            auto queue = reinterpret_cast<QueueThreadSetValueFn>(
                vtable[kQueueThreadSetValueSlot]);
            if (!executable(reinterpret_cast<const void*>(find)) ||
                !executable(reinterpret_cast<const void*>(getData)) ||
                !executable(reinterpret_cast<const void*>(queue))) {
                log.write("No Spread disabled: VEngineCvar007 ABI slots are invalid");
                return false;
            }

            std::uint64_t rawRef=0;
            void* rawData=nullptr;
            if (!guardedResolveConVar(
                    cvar,find,getData,rawRef,rawData)) {
                log.write("No Spread disabled: VEngineCvar007 lookup raised an exception");
                return false;
            }

            const auto accessIndex=
                static_cast<std::uint16_t>(rawRef & 0xffffU);
            if (accessIndex == 0xffffU ||
                !rawData ||
                !readable(rawData,sizeof(ConVarDataPrefix))) {
                log.write("No Spread disabled: weapon_accuracy_nospread was not resolved");
                return false;
            }

            auto* data=
                reinterpret_cast<ConVarDataPrefix*>(rawData);
            if (!exactName(data->name,"weapon_accuracy_nospread") ||
                data->type != kBoolType ||
                (data->flags & kReplicatedFlag) == 0) {
                log.write("No Spread disabled: no-spread ConVar identity/type/flags rejected");
                return false;
            }

            bool original=false;
            if (!guardedReadBoolValue(data,original)) {
                log.write("No Spread disabled: no-spread ConVar value is unreadable");
                return false;
            }

            cvar_=cvar;
            rawRef_=rawRef;
            data_=rawData;
            queue_=queue;
            originalValue_=original;
            supported_=true;
            log.write(
                "No Spread ready: exact build + VEngineCvar007 "
                "weapon_accuracy_nospread bool gate passed");
            return true;
        } catch (const std::exception& e) {
            log.write(std::string("No Spread disabled: initialization failed: ")+e.what());
        } catch (...) {
            log.write("No Spread disabled: initialization failed");
        }
        return false;
    }

    bool queueValue(bool value) noexcept {
        if (!supported_ || !cvar_ || !data_ || !queue_)
            return false;

        ConVarRefAbstractRaw ref{rawRef_,data_};
        alignas(8) std::array<std::byte,64> storage{};
        storage[0]=value ? std::byte{1} : std::byte{0};

        bool ok=true;
        __try {
            // CSplitScreenSlot(-1), nullptr user-info. ICvar copies the value
            // into its queue, so stack storage does not escape this call.
            queue_(cvar_,&ref,-1,nullptr,storage.data());
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            ok=false;
        }
        return ok;
    }

    void restore(flux::win::Logger* log) noexcept {
        if (!active_)
            return;
        const bool needWrite = !originalValue_;
        if (needWrite && !queueValue(false)) {
            if (log)
                log->write("No Spread restore failed: no-spread ConVar write rejected");
            return;
        }
        active_=false;
        if (log)
            log->write(
                originalValue_
                    ? "No Spread disabled: engine value was already enabled before FLUX"
                    : "No Spread disabled: restored weapon_accuracy_nospread=0");
    }

    flux::game::OffsetProfile profile_;
    bool profileReady_=false;
    bool initialized_=false;
    bool supported_=false;
    bool active_=false;
    bool originalValue_=false;
    bool writeFailureLogged_=false;
    void* cvar_=nullptr;
    std::uint64_t rawRef_=0;
    void* data_=nullptr;
    QueueThreadSetValueFn queue_=nullptr;
};

} // namespace flux::features::aim
