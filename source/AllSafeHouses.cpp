#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include "main.h"
#include "natives.h"
#include "house_sets.h"
#include "house_ownership_runtime.h"
#include "house_auto.h"
#include "site_repairs.h"

namespace {
constexpr unsigned kBuild = 1794606036;
constexpr size_t kCount = sizeof(kHouseSets) / sizeof(kHouseSets[0]);
HMODULE module;
char baselinePath[MAX_PATH];
char commandPath[MAX_PATH];
bool captured[kCount]{}, previous[kCount]{};
bool haveBaseline = false, enabled = false;
int ownedInterior = 0;
// CMapData.setName64 on levels.rpf@7164cf010 (original house/doors map).
constexpr unsigned long long kHouseMapGroup = 0x084f4247a373a286ull;
struct MapRule { unsigned long long key; bool wanted; bool afterLoad; bool previous; bool touched; const char* label; bool capturable = false; };
MapRule mapRules[] = {
    {kHouseMapGroup, true, false, false, false, "original-interior"},
    {0x2e4c4d8241503be9ull, true, false, false, false, "intact-exterior"},
    {0xb4f08ac777fa0164ull, false, true, false, false, "burned-shell"},
    {0x99830caa3b7c34feull, false, true, false, false, "aftermath-debris"},
#include "exterior_rules.inc"
};
constexpr size_t kExteriorCount = sizeof(mapRules) / sizeof(mapRules[0]) - 4;
bool haveExterior = false;
bool loadingHouse = false, mapsPrepared = false;
bool interiorSuspended = false;
ULONGLONG layoutUntil = 0;
ULONGLONG loadDeadline = 0, nextMapRequest = 0, nextGrant = 0;
house::OwnerBackend ownerBackend;
house::OwnerPreview ownerPreview;
bool ownerBackendReady = false;
house::AutoStart automaticStart;

constexpr std::uint32_t kAllSafehouses[] = {
    0x85e736e9u, 0x2bfc1c7du, 0x3bbf01ddu, 0x5c9c70e7u, 0x01c675fbu,
};
constexpr const char* kAllSafehouseNames[] = {
    "Jason's house", "Port Gellhorn motel", "Bayside Apartment", "unnamed safehouse", "Billionaire penthouse",
};
void grant_all_safehouses(house::OwnerBackend& backend) {
    for (unsigned i = 0; i < 5; ++i) {
        house::OwnerState state;
        if (!backend.read_property(kAllSafehouses[i], state)) {
            logLine((std::string("All Safe Houses: safehouse unavailable ") + kAllSafehouseNames[i]).c_str());
            continue;
        }
        bool changed = false;
        for (auto resident : house::Residents) {
            if (state.contains(resident)) continue;
            backend.add_for(resident, kAllSafehouses[i]);
            changed = true;
        }
        if (!state.active) {
            backend.activate_for(kAllSafehouses[i], true);
            changed = true;
        }
        if (changed) logLine((std::string("All Safe Houses: granted ") + kAllSafehouseNames[i]).c_str());
    }
}
void describeOwners(const char* label, house::OwnerBackend& backend) {
    house::OwnerState state;
    char message[200];
    if (!backend.read(state)) { logLine("All Safe Houses ownership diagnostic: property unavailable."); return; }
    std::snprintf(message, sizeof(message), "All Safe Houses %s: active=%d owners=%u Jason=%d Lucia=%d presence=%08x",
        label, state.active, state.count, state.contains(house::Residents[0]), state.contains(house::Residents[1]), state.presenceFlag);
    logLine(message);
}

bool mapGroupActive(unsigned long long id) { return vh::invoke<BOOL>(0xEF42C48328864646ull, id) != 0; }
void setMapGroup(unsigned long long id, bool active) {
    if (active) vh::invoke<void>(0x85651925A68983A5ull, id);
    else vh::invoke<void>(0x4BFEB469A5C1A308ull, id);
}
void prepareMaps() {
    for (auto& rule : mapRules) {
        rule.touched = false;
        if (rule.capturable && !haveExterior) continue;
        rule.previous = mapGroupActive(rule.key); rule.touched = false;
        char message[180];
        std::snprintf(message, sizeof(message), "All Safe Houses map snapshot: %s key=%016llx active=%d", rule.label, rule.key, rule.previous);
        logLine(message);
    }
    mapsPrepared = true; layoutUntil = GetTickCount64() + 5000;
}
void applyMaps(bool interiorLoaded) {
    if (!mapsPrepared) return;
    for (auto& rule : mapRules) {
        if (rule.capturable && !haveExterior) continue;
        if (rule.afterLoad && !interiorLoaded) continue;
        if (rule.capturable && rule.touched && GetTickCount64() > layoutUntil) continue;
        if (mapGroupActive(rule.key) != rule.wanted) { setMapGroup(rule.key, rule.wanted); rule.touched = true; }
    }
}
void releaseHouseMap() {
    if (!mapsPrepared) return;
    for (auto& rule : mapRules) if (rule.touched) { setMapGroup(rule.key, rule.previous); rule.touched = false; }
    mapsPrepared = false;
}

void tell(const char* message) { logLine(message); }
bool offCommand() {
    FILE* f = std::fopen(commandPath, "rb");
    if (!f) return false;
    char command[32]{}; size_t size = std::fread(command, 1, sizeof(command) - 1, f); std::fclose(f);
    if (!size) return false;
    command[std::strcspn(command, "\r\n ")] = 0;
    if (std::strcmp(command, "off") != 0) return false;
    f = std::fopen(commandPath, "wb"); if (!f) return false;
    std::fclose(f); return true;
}
bool key(int vk) {
    static bool was[256]{};
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool down = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
        (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(vk) & 0x8000);
    bool edge = down && !was[vk]; was[vk] = down; return edge;
}
bool ready(int id) { return id && INTERIOR::IS_VALID_INTERIOR(id) && INTERIOR::IS_INTERIOR_READY(id); }
bool isMainHouse(int id) {
    if (!id || !INTERIOR::IS_VALID_INTERIOR(id) || !nativeExists(0xC3D4FD797BAE1782ull)) return false;
    alignas(16) unsigned char location[64]{}, identity[64]{};
    INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(id, reinterpret_cast<Any>(location), reinterpret_cast<Any>(identity));
    float xyz[3]{}; std::memcpy(xyz, location, sizeof(xyz));
    float dx = xyz[0] + 2350.42578125f, dy = xyz[1] + 5530.53857422f, dz = xyz[2] - 5.98151684f;
    return dx * dx + dy * dy + dz * dz < 1.0f;
}
int houseHandle() {
    // The game's own house script e1986541 uses this exact instance GUID.
    // Reject unrelated coordinate hits, including the structure below the house.
    if (nativeExists(0xABBC7BD3B2060572ull)) {
        unsigned long long guid = 0xe2289c634905fbc6ull;
        int exact = INTERIOR::_0xABBC7BD3B2060572(guid);
        if (isMainHouse(exact)) return exact;
    }
    Vector3 probe; probe.x = -2353.32251f; probe.y = -5531.104492f; probe.z = 7.001284f;
    int spatial = INTERIOR::GET_INTERIOR_AT_COORDS(probe);
    return isMainHouse(spatial) ? spatial : 0;
}
void readSets(int id, bool* values) {
    for (size_t i = 0; i < kCount; i++) values[i] = INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(id, static_cast<int>(kHouseSets[i])) != 0;
}
void describeInterior(const char* label, int id) {
    char message[220];
    if (!ready(id)) { std::snprintf(message, sizeof(message), "All Safe Houses diagnostic %s: handle=%d not ready", label, id); logLine(message); return; }
    alignas(16) unsigned char location[64]{}, identity[64]{};
    if (nativeExists(0xC3D4FD797BAE1782ull)) {
        INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(id, reinterpret_cast<Any>(location), reinterpret_cast<Any>(identity));
    }
    unsigned hash = 0; float xyz[3]{};
    std::memcpy(&hash, identity, sizeof(hash)); std::memcpy(xyz, location, sizeof(xyz));
    std::snprintf(message, sizeof(message), "All Safe Houses diagnostic %s: handle=%d archetype=%08x origin=%.3f,%.3f,%.3f", label, id, hash, xyz[0], xyz[1], xyz[2]);
    logLine(message);
}
void checkAppliedSets(int id) {
    bool actual[kCount]; readSets(id, actual);
    unsigned matches = 0, active = 0;
    for (size_t i = 0; i < kCount; i++) { matches += actual[i] == captured[i]; active += actual[i]; }
    char message[130];
    std::snprintf(message, sizeof(message), "All Safe Houses diagnostic readback: %u/%zu captured states match; %u sets active on handle %d", matches, kCount, active, id);
    logLine(message);
}
void writeSets(int id, const bool* values) {
    // Arguments 0/TRUE match the game's own calls (script e1986541).
    for (size_t i = 0; i < kCount; i++) {
        int hash = static_cast<int>(kHouseSets[i]);
        bool active = INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(id, hash) != 0;
        if (active == values[i]) continue;
        if (values[i]) INTERIOR::ACTIVATE_INTERIOR_ENTITY_SET(id, hash, 0, TRUE);
        else INTERIOR::DEACTIVATE_INTERIOR_ENTITY_SET(id, hash, TRUE);
    }
}
bool loadBaseline() {
    haveExterior = false;
    if (GetPrivateProfileIntA("house", "build", 0, baselinePath) != kBuild ||
        GetPrivateProfileIntA("house", "set_count", 0, baselinePath) != static_cast<int>(kCount)) return false;
    char identity[32];
    GetPrivateProfileStringA("house", "archetype", "", identity, sizeof(identity), baselinePath);
    if (std::strcmp(identity, "0c720b50") != 0) return false;
    for (size_t i = 0; i < kCount; i++) {
        char name[16], value[8]; std::snprintf(name, sizeof(name), "%08x", kHouseSets[i]);
        GetPrivateProfileStringA("sets", name, "", value, sizeof(value), baselinePath);
        if (std::strcmp(value, "0") && std::strcmp(value, "1")) return false;
        captured[i] = value[0] == '1';
    }
    if (GetPrivateProfileIntA("house", "exterior_count", 0, baselinePath) == static_cast<int>(kExteriorCount)) {
        bool complete = true;
        for (auto& rule : mapRules) if (rule.capturable) {
            char name[24], value[8]; std::snprintf(name, sizeof(name), "%016llx", rule.key);
            GetPrivateProfileStringA("exterior", name, "", value, sizeof(value), baselinePath);
            if (std::strcmp(value, "0") && std::strcmp(value, "1")) { complete = false; break; }
            rule.wanted = value[0] == '1';
        }
        haveExterior = complete;
    }
    return true;
}
bool saveBaseline(int id) {
    bool values[kCount]; readSets(id, values);
    char temp[MAX_PATH], backup[MAX_PATH];
    if (std::snprintf(temp, sizeof(temp), "%s.tmp", baselinePath) >= MAX_PATH ||
        std::snprintf(backup, sizeof(backup), "%s.%llu.bak", baselinePath, GetTickCount64()) >= MAX_PATH) return false;
    FILE* f = std::fopen(temp, "wb"); if (!f) return false;
    bool ok = std::fprintf(f, "[house]\r\nbuild=%u\r\narchetype=0c720b50\r\nset_count=%zu\r\nexterior_count=%zu\r\n[sets]\r\n", kBuild, kCount, kExteriorCount) > 0;
    for (size_t i = 0; i < kCount && ok; i++) ok = std::fprintf(f, "%08x=%d\r\n", kHouseSets[i], values[i] ? 1 : 0) > 0;
    if (ok) ok = std::fprintf(f, "[exterior]\r\n") > 0;
    for (const auto& rule : mapRules) if (rule.capturable && ok) ok = std::fprintf(f, "%016llx=%d\r\n", rule.key, mapGroupActive(rule.key) ? 1 : 0) > 0;
    if (std::fclose(f) != 0) ok = false;
    if (!ok) return false;
    if (GetFileAttributesA(baselinePath) != INVALID_FILE_ATTRIBUTES && !CopyFileA(baselinePath, backup, TRUE)) return false;
    if (!MoveFileExA(temp, baselinePath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return false;
    return loadBaseline();
}
// Streaming out is normal travel, not a request to end the restoration. Hold
// map/ownership overrides, and only touch interior sets on a verified loaded
// house. Reacquire and snapshot a new streaming instance before applying sets.
void refreshHouseInterior(int target) {
    if (!enabled) return;
    if (!ready(ownedInterior)) interiorSuspended = true;
    if (!ready(target) || !isMainHouse(target)) return;
    if (target != ownedInterior || interiorSuspended) {
        ownedInterior = target;
        readSets(target, previous);
        interiorSuspended = false; layoutUntil = GetTickCount64() + 5000;
        logLine("All Safe Houses: streamed house reacquired; restoration remains enabled.");
    }
    if (GetTickCount64() <= layoutUntil) { writeSets(target, captured); return; }
    static unsigned reported = ~0u; bool actual[kCount]; readSets(target, actual); unsigned changed = 0;
    for (size_t i = 0; i < kCount; i++) changed += actual[i] != captured[i];
    if (changed != reported) {
        char message[180];
        std::snprintf(message, sizeof(message), "All Safe Houses: the game has changed %u of %zu layout sets; leaving them.", changed, kCount);
        logLine(message); reported = changed;
    }
}
void stop() {
    if (!enabled && !loadingHouse && !mapsPrepared) return;
    if (ownerPreview.engaged()) {
        bool restored = ownerPreview.stop(ownerBackend);
        logLine(restored ? "All Safe Houses: prior owners and active flag restored." : "All Safe Houses: property context changed; stale ownership rollback skipped or incomplete.");
    }
    if (enabled) {
        if (houseHandle() == ownedInterior && ready(ownedInterior)) writeSets(ownedInterior, previous);
        else logLine("All Safe Houses: old interior unloaded; no stale handle was written.");
    }
    releaseHouseMap();
    enabled = false; loadingHouse = false; ownedInterior = 0; interiorSuspended = false;
    tell("House preview off; previous interior and map states requested.");
}
void run() {
    if (getGameVersion() != kBuild) { tell("All Safe Houses: unsupported game build; disabled."); for (;;) WAIT(1000); }
    const unsigned long long required[] = {
        0xA3B96F8F322C9361ull, 0xA89B909E4BE89767ull, 0xA6086093FE83E4CEull,
        0x2BA240376BEA9F2Dull, 0xEDA0A7BDCD7EF35Dull, 0xEE3128C6E8B2F554ull, 0xF85AE000CC47E5D3ull,
        0x85651925A68983A5ull, 0xEF42C48328864646ull, 0x4BFEB469A5C1A308ull,
        0xD1F0E9882BD42914ull, 0x6F9A64F38E2B40A7ull,
        0xB7CB1BED799F158Eull, 0x0430B50DC8065BD9ull,
        0x93551A734004CA67ull, 0x26A8372BB81C7A4Full
    };
    for (auto id : required) if (!nativeExists(id)) { tell("All Safe Houses: required native missing; disabled."); for (;;) WAIT(1000); }
    if (!GetModuleFileNameA(module, baselinePath, MAX_PATH)) { for (;;) WAIT(1000); }
    char* slash = std::strrchr(baselinePath, '\\');
    if (!slash || static_cast<size_t>(slash - baselinePath) + sizeof("AllSafeHouses.early.ini") >= MAX_PATH) { for (;;) WAIT(1000); }
    std::strcpy(slash + 1, "AllSafeHouses.early.ini");
    std::strcpy(commandPath, baselinePath);
    std::strcpy(std::strrchr(commandPath, '\\') + 1, "AllSafeHouses.command");
    haveBaseline = loadBaseline();
    ownerBackendReady = ownerBackend.initialize();
    logLine(ownerBackendReady ? "All Safe Houses: exact-build ownership callbacks verified." : "All Safe Houses: ownership callback guard failed; scenery preview remains available.");
    tell("Key Lento restoration loads automatically. Ctrl+Shift+F11 turns it off.");
    tell("All Safe Houses: LIVE SCRIPT start");
    const bool havePedNative = nativeExists(0xD1F0E9882BD42914ull);
    Ped startupPlayer = PLAYER::PLAYER_PED_ID();
    const bool loadedBeforeWorld = !(startupPlayer.valid() && ENTITY::DOES_ENTITY_EXIST(startupPlayer));
    bool warnedBeforeWorld = false;
    house::OwnerState startupKeyLento;
    ULONGLONG nextOwnerRead = 0;
    bool haveOwnerRead = false;
    ULONGLONG gateSince = 0;
    ULONGLONG nextReadinessLog = 0;
    bool gameplayReady = false;
    bool lastRawReady = false;
    int lastPlayerIndex = -1;
    ULONGLONG nextApply = 0;
    ULONGLONG nextCommand = 0;
    ULONGLONG nextValid = 0;
    for (;;) {
        bool captureKey = key(VK_F6), applyKey = key(VK_F8), stopKey = key(VK_F11);
        if (GetTickCount64() >= nextCommand) { stopKey = offCommand() || stopKey; nextCommand = GetTickCount64() + 500; }
        if (stopKey) {
            automaticStart.cancel();
            bool wasActive = enabled || loadingHouse || mapsPrepared;
            if (enabled || loadingHouse || mapsPrepared) stop();
            else if (!wasActive) tell("House preview is already off.");
        }
        Ped player = PLAYER::PLAYER_PED_ID();
        const ULONGLONG now = GetTickCount64();
        if (now >= nextOwnerRead) {
            haveOwnerRead = ownerBackendReady && ownerBackend.read(startupKeyLento);
            nextOwnerRead = now + 500;
        }
        const bool loadingScreen = DLC::GET_IS_LOADING_SCREEN_ACTIVE();
        const bool playerPresent = player.valid() && ENTITY::DOES_ENTITY_EXIST(player);
        const int playerIndex = playerPresent ? PLAYER::GET_PLAYER_INDEX() : -1;
        const bool playerPlaying = playerIndex >= 0 && PLAYER::IS_PLAYER_PLAYING(playerIndex);
        const bool gameplayCam = CAM::IS_GAMEPLAY_CAM_RENDERING();
        const bool fadedIn = CAM::IS_SCREEN_FADED_IN();
        const bool rawReady = !loadingScreen && playerPresent && haveOwnerRead &&
            playerPlaying && gameplayCam && fadedIn;

        if (rawReady != lastRawReady || playerIndex != lastPlayerIndex) {
            char gateLog[220];
            std::snprintf(gateLog, sizeof(gateLog),
                "All Safe Houses readiness: raw=%d loading=%d ped=%d playing=%d cam=%d faded=%d owner=%d player=%d gate=%d",
                rawReady, loadingScreen, playerPresent, playerPlaying, gameplayCam, fadedIn,
                haveOwnerRead, playerIndex, gameplayReady);
            logLine(gateLog);
            lastRawReady = rawReady;
            lastPlayerIndex = playerIndex;
        } else if (!gameplayReady && now >= nextReadinessLog) {
            char gateLog[220];
            std::snprintf(gateLog, sizeof(gateLog),
                "All Safe Houses readiness: raw=%d loading=%d ped=%d playing=%d cam=%d faded=%d owner=%d player=%d gate=%d",
                rawReady, loadingScreen, playerPresent, playerPlaying, gameplayCam, fadedIn,
                haveOwnerRead, playerIndex, gameplayReady);
            logLine(gateLog);
        }
        if (!gameplayReady && now >= nextReadinessLog) nextReadinessLog = now + 1000;

        if (!rawReady) {
            if (gameplayReady) logLine("All Safe Houses readiness: gameplay gate reset; waiting for the next gameplay state.");
            gameplayReady = false;
            gateSince = 0;
        } else if (!gameplayReady) {
            if (!gateSince) gateSince = now;
            if (now - gateSince >= 1000) {
                gameplayReady = true;
                logLine("All Safe Houses readiness: gameplay gate open.");
            }
        }

        if (gameplayReady && ownerBackendReady && now >= nextGrant) {
            grant_all_safehouses(ownerBackend); nextGrant = now + 3000;
        }
        if (automaticStart.observe(gameplayReady, startupKeyLento, now)) {
            if (loadedBeforeWorld && !warnedBeforeWorld) {
                warnedBeforeWorld = true;
                showNotification("All Safe Houses: memory-only safehouse changes loaded.");
            }
            if (haveBaseline && !enabled && !loadingHouse) {
                prepareMaps();
                // Map requests work away from the house too. Interior writes wait
                // until refreshHouseInterior sees the verified streamed instance.
                applyMaps(true); enabled = true; ownedInterior = 0; interiorSuspended = true;
                auto result = ownerPreview.start(ownerBackend, mapRules[2].previous);
                describeOwners("Key Lento automatic", ownerBackend);
                if (result == house::OwnerResult::Unavailable || result == house::OwnerResult::Failed)
                    logLine("All Safe Houses: automatic Key Lento scenery enabled; interaction ownership failed.");
                nextApply = 0; nextMapRequest = GetTickCount64() + 5000;
            }
            tell(enabled ? "Key Lento restoration enabled automatically." : "Key Lento setup incomplete; check capture and ViceHook.log.");
        }
        if (!player.valid() || !havePedNative || !ENTITY::DOES_ENTITY_EXIST(player)) { WAIT(100); continue; }
        Vector3 p = ENTITY::GET_ENTITY_COORDS(player, FALSE);
        if (enabled) house::site_repairs::update(now, p);
        float dx = p.x + 2351.63f, dy = p.y + 5522.83f;
        bool nearby = dx * dx + dy * dy < 150.0f * 150.0f;
        int target = 0, inside = 0;
        if (nearby) {
            target = houseHandle();
            inside = INTERIOR::GET_INTERIOR_FROM_ENTITY(player);
        }
        bool checkRecords = enabled && (loadingScreen || now >= nextValid);
        if (checkRecords) nextValid = now + 100;
        if (checkRecords && !ownerPreview.valid(ownerBackend)) {
            logLine("All Safe Houses: property registry changed; waiting for loaded save.");
            stop(); automaticStart.reset();
        }
        if (captureKey) {
            if (enabled || loadingHouse) tell("Turn preview off before capturing a baseline.");
            else if (!ready(target) || inside != target) tell("Enter the Key Lento house before capturing.");
            else { haveBaseline = saveBaseline(target); tell(haveBaseline && haveExterior ? "House interior and exterior renovations captured." : "Full house capture failed; check the log."); }
        }
        if (applyKey) {
            automaticStart.cancel();
            describeInterior("house-point", target);
            describeInterior("player", inside);
            if (enabled || loadingHouse) stop();
            else if (!haveBaseline) tell("Capture an early reference baseline first.");
            else if (!nearby) tell("Visit the Key Lento house before enabling.");
            else {
                if (!haveExterior) tell("This capture has no exterior states. Recapture with Ctrl+Shift+F6 in your early save.");
                prepareMaps(); applyMaps(false); loadingHouse = true;
                loadDeadline = GetTickCount64() + 15000; nextMapRequest = GetTickCount64() + 5000;
                tell("Requesting original house map. Wait up to 15 seconds.");
            }
        }
        if (loadingHouse) {
            ULONGLONG now = GetTickCount64();
            if (ready(target)) {
                ownedInterior = target; readSets(target, previous);
                enabled = true; loadingHouse = false; interiorSuspended = false;
                applyMaps(true);
                writeSets(target, captured); checkAppliedSets(target);
                describeInterior("loaded-house", target); nextApply = now + 4000;
                auto ownership = ownerBackendReady ? ownerPreview.start(ownerBackend, mapRules[2].previous) : house::OwnerResult::Unavailable;
                describeOwners("Key Lento restored", ownerBackend);
                if (ownership == house::OwnerResult::Enabled) tell("House restored; Jason/Lucia interaction ownership enabled. Test the bed.");
                else if (ownership == house::OwnerResult::AlreadyOwned) tell("House restored; existing ownership left unchanged.");
                else tell("House restored; interaction ownership unavailable. Check ViceHook.log.");
            } else if (now >= loadDeadline) {
                bool groupActive = mapGroupActive(kHouseMapGroup);
                char message[160];
                std::snprintf(message, sizeof(message), "All Safe Houses load timeout: group_active=%d exact_house_handle=%d", groupActive, target);
                logLine(message); stop();
                tell("House map request timed out; request reverted. No interior sets changed.");
            } else if (now >= nextMapRequest) { applyMaps(false); nextMapRequest = now + 5000; }
        }
        if (enabled && mapsPrepared && GetTickCount64() >= nextMapRequest) { applyMaps(true); nextMapRequest = GetTickCount64() + 5000; }
        if (enabled && GetTickCount64() >= nextApply) { refreshHouseInterior(target); nextApply = GetTickCount64() + 4000; }
        WAIT(0);
    }
}
}
BOOL APIENTRY DllMain(HMODULE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        module = self; DisableThreadLibraryCalls(self); scriptRegister(self, run);
    }
    if (reason == DLL_PROCESS_DETACH) {
        scriptUnregister(self);
    }
    return TRUE;
}
