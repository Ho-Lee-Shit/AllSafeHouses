#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "main.h"

// Targeted access restoration for the other story safehouses. The property
// records alone make the homes show on the map and expose their interiors, but
// the game keeps their entrance doors locked, leaves Starlet boarded up, and
// keeps the Y Hotel lift off floor 701. Only these named doors and states are
// touched. The door IDs were read from the game's own door registry while the
// matching homes were restored by their reference safehouse mods.
namespace house { namespace site_repairs {

constexpr std::uint64_t kGetDoorFromHash = 0xB8F41C8FCC445A9Full;
constexpr std::uint64_t kIsLockedDoor = 0x3ADEA79DDF95AD81ull;
constexpr std::uint64_t kRequestSetDoorFlags = 0x395269F19E3F424Eull;
constexpr std::uint64_t kSetDoorLockState = 0x1DE879FD25AF2169ull;
constexpr std::uint64_t kSetDoorAccessType = 0x0D3F1ADC72DBF7CBull;
constexpr std::uint64_t kSetDoorOpenRatio = 0xD86113579EC79365ull;
constexpr std::uint64_t kRequestIplHash = 0x85651925A68983A5ull;
constexpr std::uint64_t kRemoveIplHash = 0x4BFEB469A5C1A308ull;
constexpr std::uint64_t kIsIplActiveHash = 0xEF42C48328864646ull;
constexpr std::uint32_t kUnlockedAccessType = 0xB2B8414Bu;
constexpr std::uint64_t kLiftCondition = 0xfa15228a58917e2eull;
constexpr std::uint32_t kChapterCondition = 0x6438779eu;

enum class Site : unsigned char { Bayside, YHotel, Starlet };

struct Door {
    std::uint64_t id;
    const char* name;
    Site site;
    bool lookup;
    unsigned step;
    bool reported;
    ULONGLONG next;
};

inline Door doors[] = {
    {0xB8C1F5FF1560638Cull, "Bayside door B8C1", Site::Bayside, false},
    {0xC9AA803793A5E682ull, "Bayside door C9AA", Site::Bayside, false},
    {0x6812AB5A722AB8ADull, "Bayside door 6812", Site::Bayside, false},
    {0x2D99B0B940E953BAull, "Bayside door 2D99", Site::Bayside, false},
    {0x61A00594BE24B6DFull, "Bayside door 61A0", Site::Bayside, false},
    {0x9B13A3FDAF67B640ull, "Y Hotel door 9B13", Site::YHotel, false},
    {0xB92847D992AFCF69ull, "Y Hotel door B928", Site::YHotel, false},
    {0x21F041FA5AD5546Bull, "Y Hotel door 21F0", Site::YHotel, false},
    {0x2be905339d8116cbull, "Starlet room 06", Site::Starlet, true},
    {0xfadb7809f6355ad1ull, "Starlet reception entrance", Site::Starlet, true},
    {0xe75208c4ab4555dfull, "Starlet reception adjacent door", Site::Starlet, true},
};

// mm3_64 of the motel's IPL names. Only the Starlet area lo_int1_01 is used.
constexpr std::uint64_t kBoardedIpls[] = {
    0xec41315156663867ull, // lo_int1_01_boarded_windows
    0x7672e8be3892894cull, // lo_int1_01_boarded_windows_lod
    0x799d887c23e41dd6ull, // lo_int1_01_boarded_windows_slod
    0xe75f06e18b4e2116ull, // lo_int1_01_lo_int1_01_boarded_windows
    0x2b7870d1cf1fe97bull, // lo_int1_01_lo_int1_01_boarded_windows_lod
    0x0860f5c8e82552c7ull, // lo_int1_01_lo_int1_01_boarded_windows_slod
    0x3432801c55b2661eull, // lo_int1_01_const_closed
    0xd59ad619afbb54dcull, // lo_int1_01_const_closed_lod
    0x673dea4da02d6c68ull, // lo_int1_01_const_closed_slod
    0x50a240abe610a602ull, // lo_int1_01_lo_int1_01_const_closed
    0x6d2a8291c83441c7ull, // lo_int1_01_lo_int1_01_const_closed_lod
    0x9c3254def2c7479full, // lo_int1_01_lo_int1_01_const_closed_slod
};
constexpr std::uint64_t kRestoredIpls[] = {
    0xb611d0a64caeb28cull, // lo_int1_01_intact_windows
    0xa05bc69041d270bbull, // lo_int1_01_intact_windows_lod
    0xff5ca3a87954be5bull, // lo_int1_01_intact_windows_slod
    0x7a33ec35f8f30e95ull, // lo_int1_01_const_open
    0x46f9fa94ca7cc37dull, // lo_int1_01_const_open_lod
    0xe21f8a191d49e8fcull, // lo_int1_01_const_open_slod
};
constexpr unsigned kBoardedCount = sizeof(kBoardedIpls) / sizeof(kBoardedIpls[0]);
constexpr unsigned kRestoredCount = sizeof(kRestoredIpls) / sizeof(kRestoredIpls[0]);
constexpr unsigned kBoardedWindowCount = 6;

struct Runtime {
    bool liftScanStarted = false;
    std::uintptr_t liftCursor = 0;
    unsigned liftPatched = 0, liftPasses = 0;
    void* liftBuffer = nullptr;
    bool boardedSeen = false;
    bool loggedBoardedState = false;
    unsigned lastRemoved = 0, lastRequested = 0;
    bool restoredRequested[kRestoredCount]{};
    ULONGLONG nextBoard = 0, nextDoors = 0;
};
inline Runtime state;

inline bool within(float x, float y, float px, float py, float radius) {
    float dx = x - px, dy = y - py;
    return dx * dx + dy * dy < radius * radius;
}

inline bool iplActive(std::uint64_t hash) {
    return vh::invoke<BOOL>(kIsIplActiveHash, hash) != 0;
}

inline void repairStarletIpls(ULONGLONG now) {
    bool removed = false, requested = false;
    unsigned removeCount = 0, requestCount = 0;
    for (unsigned i = 0; i < kBoardedCount; ++i) {
        if (!iplActive(kBoardedIpls[i])) continue;
        if (i < kBoardedWindowCount) state.boardedSeen = true;
        if (!state.boardedSeen) continue;
        vh::invoke<void>(kRemoveIplHash, kBoardedIpls[i]);
        removed = true; ++removeCount;
    }
    if (removed) {
        for (unsigned i = 0; i < kRestoredCount; ++i) state.restoredRequested[i] = false;
    }
    if (state.boardedSeen) {
        for (unsigned i = 0; i < kRestoredCount; ++i) {
            if (!iplActive(kRestoredIpls[i]) && !state.restoredRequested[i]) {
                vh::invoke<void>(kRequestIplHash, kRestoredIpls[i]);
                state.restoredRequested[i] = true;
                requested = true; ++requestCount;
            }
        }
    }
    if (!state.loggedBoardedState) {
        state.loggedBoardedState = true;
        char line[180];
        std::snprintf(line, sizeof(line), "All Safe Houses Starlet: boarded-seen=%d, removed=%u, requested=%u", state.boardedSeen, removeCount, requestCount);
        logLine(line);
    } else if (removed || requested) {
        char line[180];
        std::snprintf(line, sizeof(line), "All Safe Houses Starlet: removed %u boarded states; requested %u intact states", removeCount, requestCount);
        logLine(line);
    }
    state.lastRemoved = removeCount; state.lastRequested = requestCount;
}

// The Y Hotel lift is gated by two game condition records for its 7th floor.
// Each starts with the same two 64-bit marker values and holds the chapter
// condition hash at +0x20. The game's lift native only changes the runtime
// floor bitset and did not expose floor 7, so clear that one condition field
// only in records matching the full marker. Reference YHotelSafehouse scans the
// game's heap from 0x110000000 to 0x140000000. Stay inside that range and read
// it in small pieces over several frames so the scan does not hitch gameplay.
inline bool patchLiftRecord(std::uintptr_t record, const unsigned char* data) {
    std::uint64_t first, second;
    std::uint32_t condition;
    std::memcpy(&first, data, sizeof(first));
    std::memcpy(&second, data + 8, sizeof(second));
    std::memcpy(&condition, data + 0x20, sizeof(condition));
    if (first != kLiftCondition || second != kLiftCondition || condition != kChapterCondition) return false;
    *reinterpret_cast<volatile std::uint32_t*>(record + 0x20) = 0;
    state.liftPatched++;
    char line[190];
    std::snprintf(line, sizeof(line), "All Safe Houses Y Hotel lift: cleared 7th-floor condition record %p", reinterpret_cast<void*>(record));
    logLine(line);
    return true;
}

inline void repairYHotelLift(ULONGLONG now) {
    (void)now;
    if (!state.liftBuffer) {
        state.liftBuffer = VirtualAlloc(nullptr, 1024 * 1024, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!state.liftBuffer) return;
    }
    if (!state.liftScanStarted) {
        state.liftScanStarted = true;
        state.liftCursor = 0x110000000ull;
        logLine("All Safe Houses Y Hotel lift: looking for floor 7 condition records.");
    }
    // Once both the regular and fallback record are handled, this scan is done.
    if (state.liftPatched >= 2) { state.liftCursor = 0x140000000ull; return; }
    constexpr std::uintptr_t kScanEnd = 0x140000000ull;
    constexpr std::size_t kScanSlice = 1024 * 1024;
    std::uintptr_t cursor = state.liftCursor;
    unsigned budget = 4;
    while (cursor < kScanEnd && budget--) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<void*>(cursor), &info, sizeof(info)) != sizeof(info)) { cursor = kScanEnd; break; }
        std::uintptr_t regionEnd = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (regionEnd <= cursor) { cursor = kScanEnd; break; }
        if (regionEnd > kScanEnd) regionEnd = kScanEnd;
        bool readable = info.State == MEM_COMMIT && !(info.Protect & (PAGE_GUARD | PAGE_NOACCESS));
        if (!readable) { cursor = regionEnd; continue; }
        std::size_t want = regionEnd - cursor;
        if (want > kScanSlice) want = kScanSlice;
        SIZE_T got = 0;
        if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(cursor), state.liftBuffer, want, &got) && got >= 0x30) {
            auto bytes = reinterpret_cast<const unsigned char*>(state.liftBuffer);
            for (std::size_t i = 0; i + 0x30 <= got; ++i) {
                std::uint64_t marker;
                std::memcpy(&marker, bytes + i, sizeof(marker));
                if (marker != kLiftCondition) continue;
                patchLiftRecord(cursor + i, bytes + i);
            }
            // Keep the last 0x30 bytes for the next slice so a record that
            // straddles a slice boundary is still seen in full.
            cursor += got > 0x30 && got == want ? got - 0x30 : got;
        } else {
            cursor += want;
        }
    }
    state.liftCursor = cursor;
    if (cursor >= kScanEnd) {
        state.liftPasses++;
        char line[190];
        std::snprintf(line, sizeof(line), "All Safe Houses Y Hotel lift: scan pass %u complete; patched=%u.", state.liftPasses, state.liftPatched);
        logLine(line);
        if (state.liftPatched) state.liftCursor = cursor;
        else state.liftCursor = 0x110000000ull;
    }
}

inline void repairDoor(Door& door, std::uint64_t handle, ULONGLONG now) {
    if (!handle) { door.next = now + 1000; return; }
    bool locked = vh::invoke<bool>(kIsLockedDoor, handle) != 0;
    if (!locked) {
        if (door.step) {
            char line[180];
            std::snprintf(line, sizeof(line), "All Safe Houses access: %s confirmed unlocked.", door.name);
            logLine(line);
        }
        door.step = 0; door.reported = false; door.next = now + 2000;
        return;
    }
    if (!door.reported) {
        door.reported = true;
        char line[180];
        std::snprintf(line, sizeof(line), "All Safe Houses access: %s is locked; unlocking.", door.name);
        logLine(line);
    }
    switch (door.step) {
    case 0: vh::invoke<void>(kRequestSetDoorFlags, handle, true, 1, 0, 0); door.step = 1; break;
    case 1: vh::invoke<void>(kRequestSetDoorFlags, handle, true, 0, 1, 0); door.step = 2; break;
    case 2: vh::invoke<void>(kSetDoorLockState, handle, 0); door.step = 3; break;
    case 3: vh::invoke<void>(kSetDoorAccessType, handle, kUnlockedAccessType); door.step = 4; break;
    default:
        vh::invoke<void>(kSetDoorOpenRatio, handle, 1.0f, false, 1);
        door.step = 1; door.next = now + 1000;
        return;
    }
    door.next = now + 250;
}

inline void update(ULONGLONG now, const Vector3& player) {
    const bool nearBayside = within(-475.0f, 1232.0f, player.x, player.y, 220.0f);
    const bool nearYHotel = within(2000.0f, 1590.0f, player.x, player.y, 220.0f);
    const bool nearStarlet = within(-5350.0f, 3478.0f, player.x, player.y, 450.0f);

    if (nearStarlet && now >= state.nextBoard) {
        state.nextBoard = now + 500;
        repairStarletIpls(now);
    }
    repairYHotelLift(now);
    if (now < state.nextDoors) return;
    state.nextDoors = now + 500;
    for (auto& door : doors) {
        bool relevant = (door.site == Site::Bayside && nearBayside) ||
                        (door.site == Site::YHotel && nearYHotel) ||
                        (door.site == Site::Starlet && nearStarlet);
        if (!relevant || now < door.next) continue;
        std::uint64_t handle = door.id;
        if (door.lookup) handle = vh::invoke<std::uint64_t>(kGetDoorFromHash, door.id);
        repairDoor(door, handle, now);
    }
}

}}
