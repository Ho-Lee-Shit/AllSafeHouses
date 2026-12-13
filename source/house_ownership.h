#pragma once
#include <cstdint>
#include <cstring>

namespace house {
constexpr std::uint32_t Property = 0x85e736e9, Home = 0x4fdf20e8;
constexpr std::uint32_t Residents[] = {0x072b3ff4, 0xd058819f};
struct OwnerState {
    std::uintptr_t registry = 0, record = 0;
    // Record +4 is observed state, not proof of inventory ownership/readiness.
    std::uint32_t presenceFlag = 0, guid[4]{}, owners[16]{};
    unsigned count = 0;
    bool active = false;
    bool contains(std::uint32_t owner) const {
        for (unsigned i = 0; i < count; ++i) if (owners[i] == owner) return true;
        return false;
    }
    bool sameRecord(const OwnerState& other) const {
        return registry == other.registry && record == other.record &&
            presenceFlag == other.presenceFlag && std::memcmp(guid, other.guid, sizeof(guid)) == 0;
    }
};
enum class OwnerResult { Unavailable, AlreadyOwned, Enabled, Failed };
// Backend uses the game's ownership callbacks, including its allocator and
// change events. No game-owned array pointer is replaced with plugin memory.
class OwnerPreview {
    OwnerState before{};
    bool added[2]{}, borrowed = false;
public:
    bool engaged() const { return borrowed; }
    template<class Backend> bool valid(Backend& backend) const {
        OwnerState now;
        return !borrowed || (backend.read(now) && before.sameRecord(now));
    }
    template<class Backend> bool stop(Backend& backend) {
        if (!borrowed) return true;
        OwnerState now;
        bool same = backend.read(now) && before.sameRecord(now);
        if (same) {
            for (int i = 1; i >= 0; --i) {
                if (added[i] && backend.read(now) && before.sameRecord(now) && now.contains(Residents[i]))
                    backend.remove(Residents[i]);
            }
            if (backend.read(now) && before.sameRecord(now)) backend.activate(before.active);
            same = backend.read(now) && before.sameRecord(now) && now.active == before.active;
            for (unsigned i = 0; i < 2; ++i)
                if (added[i] && now.contains(Residents[i])) same = false;
        }
        borrowed = false; added[0] = added[1] = false;
        return same;
    }
    template<class Backend> OwnerResult start(Backend& backend, bool refreshExisting = false) {
        if (borrowed) return valid(backend) ? OwnerResult::Enabled : OwnerResult::Unavailable;
        if (!backend.read(before)) return OwnerResult::Unavailable;
        unsigned missing = 0;
        for (auto resident : Residents) if (!before.contains(resident)) ++missing;
        if (!missing && before.active && !refreshExisting) return OwnerResult::AlreadyOwned;
        if (before.count + missing > 16) return OwnerResult::Unavailable;
        borrowed = true;
        for (unsigned i = 0; i < 2; ++i) {
            if (before.contains(Residents[i])) continue;
            OwnerState now;
            if (!backend.read(now) || !before.sameRecord(now)) { stop(backend); return OwnerResult::Failed; }
            added[i] = true;
            backend.add(Residents[i]);
            if (!backend.read(now) || !before.sameRecord(now) || !now.contains(Residents[i])) {
                stop(backend); return OwnerResult::Failed;
            }
        }
        // The house can be marked active before its intact geometry is streamed
        // in. Re-emit activation after restoring a burned shell, without removing
        // and re-adding existing owners or clearing the presence flag.
        if (before.active && refreshExisting) backend.activate(false);
        backend.activate(true);
        OwnerState now;
        if (!backend.read(now) || !before.sameRecord(now) || !now.active) {
            stop(backend); return OwnerResult::Failed;
        }
        return OwnerResult::Enabled;
    }
};
}
