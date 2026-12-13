#include "Skittles.h"
#include "SkittlesPalette.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_set>

namespace flux::features {
namespace {

struct Material2 {
    virtual const char* GetName() = 0;
    virtual const char* GetShareName() = 0;
};

struct MaterialArray {
    std::uint64_t count = 0;
    Material2*** slots = nullptr;
    std::uint64_t unknown = 0;
};

using GetMaterialsFn =
    void(__fastcall*)(void*, std::uint64_t, MaterialArray*, std::uint8_t);
using FindParameterFn =
    float*(__fastcall*)(Material2*, const char*);
using UpdateMaterialFn =
    void(__fastcall*)(Material2*);
using CreateInterfaceFn =
    void* (__cdecl*)(const char*, int*);

constexpr std::uint64_t kMaterialMagic = 0x74616d76ULL;
constexpr std::uint64_t kMaxMaterials = 200000ULL;
constexpr ULONGLONG kSettleMs = 750;
constexpr ULONGLONG kCountPollMs = 500;
constexpr ULONGLONG kResolveRetryMs = 5000;

bool textSection(
    HMODULE module,
    const std::uint8_t*& begin,
    std::size_t& size) noexcept {

    begin = nullptr;
    size = 0;
    if (!module) return false;

    const auto base =
        reinterpret_cast<const std::uint8_t*>(module);
    const auto* dos =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(base);

    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0) {
        return false;
    }

    const auto* nt =
        reinterpret_cast<const IMAGE_NT_HEADERS*>(
            base + dos->e_lfanew);

    if (nt->Signature != IMAGE_NT_SIGNATURE)
        return false;

    const auto imageSize =
        static_cast<std::size_t>(
            nt->OptionalHeader.SizeOfImage);

    const auto* section = IMAGE_FIRST_SECTION(nt);

    for (unsigned i = 0;
         i < nt->FileHeader.NumberOfSections;
         ++i, ++section) {

        char name[9]{};
        std::memcpy(name, section->Name, 8);

        if (std::strcmp(name, ".text") != 0)
            continue;

        const auto offset =
            static_cast<std::size_t>(
                section->VirtualAddress);

        const auto length =
            static_cast<std::size_t>(
                (std::max)(
                    section->Misc.VirtualSize,
                    section->SizeOfRawData));

        if (offset >= imageSize ||
            length > imageSize - offset) {
            return false;
        }

        begin = base + offset;
        size = length;
        return true;
    }

    return false;
}

bool insideText(
    const void* pointer,
    const std::uint8_t* begin,
    std::size_t size) noexcept {

    const auto value =
        reinterpret_cast<std::uintptr_t>(pointer);
    const auto first =
        reinterpret_cast<std::uintptr_t>(begin);

    return begin &&
           value >= first &&
           value - first < size;
}

const std::uint8_t* uniquePattern(
    const std::uint8_t* begin,
    std::size_t size,
    const std::uint8_t* pattern,
    const char* mask,
    std::size_t length) noexcept {

    if (!begin || !pattern || !mask ||
        !length || length > size) {
        return nullptr;
    }

    const std::uint8_t* found = nullptr;

    for (std::size_t i = 0;
         i <= size - length;
         ++i) {

        bool equal = true;

        for (std::size_t j = 0;
             j < length;
             ++j) {
            if (mask[j] == 'x' &&
                begin[i + j] != pattern[j]) {
                equal = false;
                break;
            }
        }

        if (!equal) continue;

        // Ambiguous signatures are rejected, never "first match wins."
        if (found) return nullptr;
        found = begin + i;
    }

    return found;
}

void* relativeCall(
    const std::uint8_t* instruction) noexcept {

    if (!instruction ||
        instruction[0] != 0xE8) {
        return nullptr;
    }

    std::int32_t displacement = 0;

    std::memcpy(
        &displacement,
        instruction + 1,
        sizeof(displacement));

    return const_cast<std::uint8_t*>(
        instruction + 5 + displacement);
}

bool readVtableEntryRaw(
    void* object,
    std::size_t index,
    void*& output) noexcept {

    output = nullptr;
    if (!object) return false;

    __try {
        auto** table =
            *reinterpret_cast<void***>(object);

        if (!table) return false;

        output = table[index];
        return output != nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        output = nullptr;
        return false;
    }
}

bool getMaterialsRaw(
    void* object,
    void* function,
    MaterialArray& output) noexcept {

    output = {};

    if (!object || !function)
        return false;

    __try {
        reinterpret_cast<GetMaterialsFn>(function)(
            object,
            kMaterialMagic,
            &output,
            7);

        return output.count <= kMaxMaterials &&
               (!output.count || output.slots);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        output = {};
        return false;
    }
}

bool materialAtRaw(
    Material2*** slots,
    std::uint64_t index,
    Material2*& output) noexcept {

    output = nullptr;
    if (!slots) return false;

    __try {
        Material2** slot = slots[index];

        if (!slot ||
            reinterpret_cast<std::uintptr_t>(slot) ==
                ~std::uintptr_t{0}) {
            return true;
        }

        Material2* material = *slot;

        if (reinterpret_cast<std::uintptr_t>(material) ==
            ~std::uintptr_t{0}) {
            material = nullptr;
        }

        output = material;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        output = nullptr;
        return false;
    }
}

bool materialNameRaw(
    Material2* material,
    char* output,
    std::size_t capacity) noexcept {

    if (!material || !output || capacity < 2)
        return false;

    output[0] = '\0';

    __try {
        const char* name = material->GetName();

        if (!name) return true;

        std::size_t i = 0;

        for (; i + 1 < capacity && name[i]; ++i)
            output[i] = name[i];

        output[i] = '\0';
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        output[0] = '\0';
        return false;
    }
}

bool findParameterRaw(
    void* function,
    Material2* material,
    float*& output) noexcept {

    output = nullptr;

    if (!function || !material)
        return false;

    __try {
        output =
            reinterpret_cast<FindParameterFn>(function)(
                material,
                "g_vColorTint");

        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        output = nullptr;
        return false;
    }
}

bool updateMaterialRaw(
    void* function,
    Material2* material) noexcept {

    if (!function || !material)
        return false;

    __try {
        reinterpret_cast<UpdateMaterialFn>(function)(
            material);

        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool readFloat4Raw(
    const float* source,
    float output[4]) noexcept {

    if (!source || !output)
        return false;

    __try {
        for (int i = 0; i < 4; ++i)
            output[i] = source[i];

        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool writeFloat4Raw(
    float* destination,
    const float value[4]) noexcept {

    if (!destination || !value)
        return false;

    __try {
        for (int i = 0; i < 4; ++i)
            destination[i] = value[i];

        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool sameFloat4(
    const float a[4],
    const float b[4]) noexcept {

    return std::memcmp(
        a,
        b,
        sizeof(float) * 4) == 0;
}

} // namespace

Skittles::~Skittles() {
    reset();
}

bool Skittles::resolve(
    flux::win::Logger& log) noexcept {

    if (resolved_) return true;

    const auto now = GetTickCount64();

    if (now < nextResolveMs_)
        return false;

    nextResolveMs_ = now + kResolveRetryMs;

    HMODULE resources =
        GetModuleHandleW(L"resourcesystem.dll");

    HMODULE materials =
        GetModuleHandleW(L"materialsystem2.dll");

    if (!resources || !materials)
        return false;

    auto createInterface =
        reinterpret_cast<CreateInterfaceFn>(
            GetProcAddress(
                resources,
                "CreateInterface"));

    if (!createInterface)
        return false;

    resourceSystem_ =
        createInterface(
            "ResourceSystem013",
            nullptr);

    if (!resourceSystem_)
        return false;

    const std::uint8_t* resourceText = nullptr;
    std::size_t resourceTextSize = 0;

    if (!textSection(
            resources,
            resourceText,
            resourceTextSize)) {
        resourceSystem_ = nullptr;
        return false;
    }

    if (!readVtableEntryRaw(
            resourceSystem_,
            32,
            getMaterials_) ||
        !insideText(
            getMaterials_,
            resourceText,
            resourceTextSize)) {
        resourceSystem_ = nullptr;
        getMaterials_ = nullptr;
        return false;
    }

    const std::uint8_t* materialText = nullptr;
    std::size_t materialTextSize = 0;

    if (!textSection(
            materials,
            materialText,
            materialTextSize)) {
        resourceSystem_ = nullptr;
        getMaterials_ = nullptr;
        return false;
    }

    static constexpr std::uint8_t
        findPattern[] = {
            0xE8,0,0,0,0,
            0x4C,0x8B,0xE8,
            0x4C,0x8B,0xFD,
            0x48,0x85,0xC0
        };

    static constexpr char
        findMask[] =
            "x????xxxxxxxxx";

    static constexpr std::uint8_t
        updatePattern[] = {
            0xF6,0x41,0,0x04,0,0,
            0xE8,0,0,0,0,
            0x80,0x63,0,0xFB
        };

    static constexpr char
        updateMask[] =
            "xx?x??x????xx?x";

    const auto* findMatch =
        uniquePattern(
            materialText,
            materialTextSize,
            findPattern,
            findMask,
            sizeof(findPattern));

    const auto* updateMatch =
        uniquePattern(
            materialText,
            materialTextSize,
            updatePattern,
            updateMask,
            sizeof(updatePattern));

    findParameter_ =
        findMatch
            ? relativeCall(findMatch)
            : nullptr;

    updateMaterial_ =
        updateMatch
            ? relativeCall(updateMatch + 6)
            : nullptr;

    if (!insideText(
            findParameter_,
            materialText,
            materialTextSize) ||
        !insideText(
            updateMaterial_,
            materialText,
            materialTextSize)) {

        resourceSystem_ = nullptr;
        getMaterials_ = nullptr;
        findParameter_ = nullptr;
        updateMaterial_ = nullptr;

        if (!resolveFailureLogged_) {
            log.write(
                "Skittles unavailable: material signatures "
                "missing, ambiguous, or outside .text");
            resolveFailureLogged_ = true;
        }

        return false;
    }

    resolved_ = true;
    resolveFailureLogged_ = false;

    log.write(
        "Skittles material path resolved; "
        "world tint remains opt-in");

    return true;
}

bool Skittles::materialCount(
    std::uint64_t& count) noexcept {

    count = 0;

    MaterialArray materials{};

    if (!getMaterialsRaw(
            resourceSystem_,
            getMaterials_,
            materials)) {
        return false;
    }

    count = materials.count;
    return true;
}

bool Skittles::apply(
    flux::win::Logger& log) noexcept {

    MaterialArray materials{};

    if (!getMaterialsRaw(
            resourceSystem_,
            getMaterials_,
            materials)) {
        return false;
    }

    std::unordered_set<void*> live;

    live.reserve(
        static_cast<std::size_t>(
            materials.count));

    unsigned applied = 0;
    unsigned skipped = 0;
    unsigned faults = 0;

    for (std::uint64_t i = 0;
         i < materials.count;
         ++i) {

        Material2* material = nullptr;

        if (!materialAtRaw(
                materials.slots,
                i,
                material)) {
            ++faults;
            continue;
        }

        if (!material) continue;

        live.insert(material);

        char name[512]{};

        if (!materialNameRaw(
                material,
                name,
                sizeof(name))) {
            ++faults;
            continue;
        }

        if (!name[0] ||
            !skittlesWorldMaterial(name)) {
            ++skipped;
            continue;
        }

        float* parameter = nullptr;

        if (!findParameterRaw(
                findParameter_,
                material,
                parameter)) {
            ++faults;
            continue;
        }

        if (!parameter) {
            ++skipped;
            continue;
        }

        float current[4]{};

        if (!readFloat4Raw(
                parameter,
                current)) {
            ++faults;
            continue;
        }

        auto [it, inserted] =
            snapshots_.try_emplace(
                material);

        Snapshot& snapshot = it->second;

        if (inserted ||
            snapshot.parameter != parameter) {
            snapshot.parameter = parameter;

            std::memcpy(
                snapshot.authored,
                current,
                sizeof(snapshot.authored));
        }
        else if (!sameFloat4(
                     current,
                     snapshot.applied) &&
                 !sameFloat4(
                     current,
                     snapshot.authored)) {
            // An engine-owned refresh wins over our old snapshot.
            std::memcpy(
                snapshot.authored,
                current,
                sizeof(snapshot.authored));
        }

        const auto tint =
            skittlesTintFor(name);

        const float value[4]{
            snapshot.authored[0] * tint[0],
            snapshot.authored[1] * tint[1],
            snapshot.authored[2] * tint[2],
            snapshot.authored[3]
        };

        std::memcpy(
            snapshot.applied,
            value,
            sizeof(snapshot.applied));

        if (sameFloat4(
                current,
                value)) {
            continue;
        }

        if (!writeFloat4Raw(
                parameter,
                value) ||
            !updateMaterialRaw(
                updateMaterial_,
                material)) {

            ++faults;

            writeFloat4Raw(
                parameter,
                snapshot.authored);

            updateMaterialRaw(
                updateMaterial_,
                material);

            continue;
        }

        ++applied;
    }

    for (auto it = snapshots_.begin();
         it != snapshots_.end();) {

        if (!live.contains(it->first))
            it = snapshots_.erase(it);
        else
            ++it;
    }

    if (applied || faults) {
        log.write(
            "Skittles materials=" +
            std::to_string(materials.count) +
            " applied=" +
            std::to_string(applied) +
            " skipped=" +
            std::to_string(skipped) +
            " faults=" +
            std::to_string(faults));
    }

    return faults == 0;
}

bool Skittles::restore(
    flux::win::Logger* log) noexcept {

    if (snapshots_.empty())
        return true;

    MaterialArray materials{};

    if (!getMaterialsRaw(
            resourceSystem_,
            getMaterials_,
            materials)) {
        // Never dereference stale material pointers when enumeration
        // itself is unavailable.
        snapshots_.clear();
        return false;
    }

    unsigned restored = 0;
    unsigned faults = 0;

    for (std::uint64_t i = 0;
         i < materials.count;
         ++i) {

        Material2* material = nullptr;

        if (!materialAtRaw(
                materials.slots,
                i,
                material)) {
            ++faults;
            continue;
        }

        if (!material) continue;

        auto it =
            snapshots_.find(material);

        if (it == snapshots_.end())
            continue;

        float* parameter = nullptr;

        if (!findParameterRaw(
                findParameter_,
                material,
                parameter)) {
            ++faults;
            continue;
        }

        if (!parameter ||
            parameter != it->second.parameter) {
            continue;
        }

        float current[4]{};

        if (!readFloat4Raw(
                parameter,
                current)) {
            ++faults;
            continue;
        }

        // Restore only a value still owned by Skittles.
        if (!sameFloat4(
                current,
                it->second.applied)) {
            continue;
        }

        if (!writeFloat4Raw(
                parameter,
                it->second.authored) ||
            !updateMaterialRaw(
                updateMaterial_,
                material)) {
            ++faults;
            continue;
        }

        ++restored;
    }

    snapshots_.clear();

    if (log && (restored || faults)) {
        log->write(
            "Skittles restore restored=" +
            std::to_string(restored) +
            " faults=" +
            std::to_string(faults));
    }

    return faults == 0;
}

void Skittles::tick(
    bool enabled,
    flux::win::Logger& log) noexcept {

    const auto now = GetTickCount64();

    if (!enabled) {
        if (requested_) {
            restore(&log);

            requested_ = false;
            observedCount_ = 0;
            stableSinceMs_ = 0;
            nextCountCheckMs_ = 0;
            lastApplyMs_ = 0;
        }

        return;
    }

    requested_ = true;

    if (!resolve(log))
        return;

    if (now < nextCountCheckMs_)
        return;

    nextCountCheckMs_ =
        now + kCountPollMs;

    std::uint64_t count = 0;

    if (!materialCount(count))
        return;

    if (count != observedCount_) {
        observedCount_ = count;
        stableSinceMs_ = now;
        // Material-table changes (map/load transitions) are the only
        // reason to perform another full Skittles pass.
        lastApplyMs_ = 0;
        return;
    }

    if (!stableSinceMs_) {
        stableSinceMs_ = now;
        return;
    }

    if (now - stableSinceMs_ < kSettleMs)
        return;

    // Once a stable material table has been tinted successfully, leave it
    // alone. The previous two-second full-table rescan was unnecessary for
    // a static effect and could steal presentation-thread time.
    if (lastApplyMs_)
        return;

    if (apply(log)) {
        lastApplyMs_ = now;
    }
    else {
        // A fault is retryable, but keep retries slow so a bad material does
        // not turn the feature into a periodic frame-time spike.
        stableSinceMs_ = now;
        nextCountCheckMs_ = now + kResolveRetryMs;
    }
}

void Skittles::reset() noexcept {
    if (resolved_ && !snapshots_.empty())
        restore(nullptr);

    requested_ = false;
    observedCount_ = 0;
    stableSinceMs_ = 0;
    nextCountCheckMs_ = 0;
    lastApplyMs_ = 0;
}
}
