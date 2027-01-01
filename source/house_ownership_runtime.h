#pragma once
#include <tlhelp32.h>
#include "house_ownership.h"

namespace house {
inline bool readable(const void* address, size_t bytes) {
    if (!address || !bytes) return false;
    auto p = reinterpret_cast<std::uintptr_t>(address);
    if (p + bytes < p) return false;
    MEMORY_BASIC_INFORMATION info{};
    return VirtualQuery(address, &info, sizeof(info)) == sizeof(info) && info.State == MEM_COMMIT &&
        !(info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (info.Protect & 0xee) &&
        p + bytes <= reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
}
class OwnerBackend {
    unsigned char* image = nullptr;
    const std::uint32_t propertyKey, homeKey;
    using OwnerFn = void(*)(std::uint32_t, std::uint32_t);
    using ActiveFn = void(*)(std::uint32_t, bool);
    OwnerFn addOwner = nullptr, removeOwner = nullptr;
    ActiveFn setActive = nullptr;
public:
    explicit OwnerBackend(std::uint32_t property = Property, std::uint32_t home = Home)
        : propertyKey(property), homeKey(home) {}
    bool initialize() {
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
        if (snapshot == INVALID_HANDLE_VALUE) return false;
        MODULEENTRY32W entry{}; entry.dwSize = sizeof(entry);
        if (Module32FirstW(snapshot, &entry)) do {
            if (entry.modBaseSize < 0x98c1850 || !readable(entry.modBaseAddr, 0x1000)) continue;
            auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(entry.modBaseAddr);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x800) continue;
            auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(entry.modBaseAddr + dos->e_lfanew);
            if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != 1794606036 ||
                nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) continue;
            image = entry.modBaseAddr; break;
        } while (Module32NextW(snapshot, &entry));
        CloseHandle(snapshot);
        if (!image) return false;
        // Exact-build callback entry points, verified in the backed-up executable.
        // These callbacks update the property cache and publish ownership events;
        // they do not insert/delete inventory items or alter chapter flags.
        const unsigned char ownerPrefix[] = {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53};
        const unsigned char activePrefix[] = {0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x55,0x53};
        if (!readable(image + 0x2ad14b0, sizeof(ownerPrefix)) || !readable(image + 0x2ad2270, sizeof(ownerPrefix)) ||
            !readable(image + 0x2ad1bd0, sizeof(activePrefix)) ||
            std::memcmp(image + 0x2ad14b0, ownerPrefix, sizeof(ownerPrefix)) ||
            std::memcmp(image + 0x2ad2270, ownerPrefix, sizeof(ownerPrefix)) ||
            std::memcmp(image + 0x2ad1bd0, activePrefix, sizeof(activePrefix))) { image = nullptr; return false; }
        addOwner = reinterpret_cast<OwnerFn>(image + 0x2ad14b0);
        removeOwner = reinterpret_cast<OwnerFn>(image + 0x2ad2270);
        setActive = reinterpret_cast<ActiveFn>(image + 0x2ad1bd0);
        return true;
    }
    bool read(OwnerState& state) const {
        if (!image || !readable(image + 0x7bd5a40, 16)) return false;
        std::uint16_t count; std::uintptr_t table;
        std::memcpy(&table, image + 0x7bd5a40, sizeof(table));
        std::memcpy(&count, image + 0x7bd5a48, sizeof(count));
        if (!count || count > 4096 || !readable(reinterpret_cast<void*>(table), count * 64)) return false;
        for (unsigned i = 0; i < count; ++i) {
            auto row = reinterpret_cast<const unsigned char*>(table + i * 64);
            std::uint32_t key, home, capacity, size; std::uintptr_t owners;
            std::memcpy(&key, row, 4); if (key != propertyKey) continue;
            std::memcpy(&home, row + 0x28, 4); if (home != homeKey) return false;
            std::memcpy(&capacity, row + 8, 4); std::memcpy(&size, row + 12, 4);
            std::memcpy(&owners, row + 16, 8);
            if (size > capacity || capacity > 64 || size > 16 || (size && !readable(reinterpret_cast<void*>(owners), size * 4))) return false;
            state = {}; state.registry = table; state.record = reinterpret_cast<std::uintptr_t>(row);
            std::memcpy(&state.presenceFlag, row + 4, 4); std::memcpy(state.guid, row + 0x2c, 16);
            state.count = size; state.active = row[0x3c] != 0;
            if (size) std::memcpy(state.owners, reinterpret_cast<void*>(owners), size * 4);
            return true;
        }
        return false;
    }
    bool read_property(std::uint32_t property, OwnerState& state) const {
        if (!image || !readable(image + 0x7bd5a40, 16)) return false;
        std::uint16_t count; std::uintptr_t table;
        std::memcpy(&table, image + 0x7bd5a40, sizeof(table));
        std::memcpy(&count, image + 0x7bd5a48, sizeof(count));
        if (!count || count > 4096 || !readable(reinterpret_cast<void*>(table), count * 64)) return false;
        for (unsigned i = 0; i < count; ++i) {
            auto row = reinterpret_cast<const unsigned char*>(table + i * 64);
            std::uint32_t key, home, capacity, size; std::uintptr_t owners;
            std::memcpy(&key, row, 4); if (key != property) continue;
            std::memcpy(&home, row + 0x28, 4);
            std::memcpy(&capacity, row + 8, 4); std::memcpy(&size, row + 12, 4);
            std::memcpy(&owners, row + 16, 8);
            if (size > capacity || capacity > 64 || size > 16 || (size && !readable(reinterpret_cast<void*>(owners), size * 4))) return false;
            state = {}; state.registry = table; state.record = reinterpret_cast<std::uintptr_t>(row);
            std::memcpy(&state.presenceFlag, row + 4, 4); std::memcpy(state.guid, row + 0x2c, 16);
            state.count = size; state.active = row[0x3c] != 0;
            if (size) std::memcpy(state.owners, reinterpret_cast<void*>(owners), size * 4);
            return true;
        }
        return false;
    }
    void add_for(std::uint32_t owner, std::uint32_t property) const { addOwner(owner, property); }
    void remove_for(std::uint32_t owner, std::uint32_t property) const { removeOwner(owner, property); }
    void activate_for(std::uint32_t property, bool active) const { setActive(property, active); }
    void add(std::uint32_t owner) const { addOwner(owner, propertyKey); }
    void remove(std::uint32_t owner) const { removeOwner(owner, propertyKey); }
    void activate(bool active) const { setActive(propertyKey, active); }
};
}
