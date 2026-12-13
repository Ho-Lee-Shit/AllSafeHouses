#pragma once
#include "house_ownership.h"

namespace house {
// Require a playable ped and stable property records before startup writes.
// Explicit off remains off for this session, rather than being undone next frame.
class AutoStart {
    OwnerState first{};
    std::uint64_t since = 0;
    bool settling = false, armed = true;
public:
    void cancel() { armed = false; settling = false; }
    void reset() { armed = true; settling = false; }
    bool observe(bool playable, const OwnerState& a, std::uint64_t now) {
        if (!armed) return false;
        if (!playable) { settling = false; return false; }
        if (!settling || !first.sameRecord(a)) {
            first = a; since = now; settling = true; return false;
        }
        if (now - since < 3000) return false;
        cancel(); return true;
    }
};
}
