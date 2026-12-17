#pragma once
// SCS game identifier reported by the host game ("eut2" = Euro Truck Simulator 2, "ats" = American Truck
// Simulator). Set once from scs_telemetry_init before any packet is built; ETS2 stays the default.
#include <cstring>

inline const char*& heavymp_game_id_storage() {
    static const char* id = "eut2";
    return id;
}
inline const char* heavymp_game_id() { return heavymp_game_id_storage(); }

// Returns false for a game HeavyMP does not know. The stored pointer is always a string literal.
inline bool heavymp_game_select(const char* sdkId) {
    if (!sdkId)
        return false;
    if (std::strcmp(sdkId, "eut2") == 0) {
        heavymp_game_id_storage() = "eut2";
        return true;
    }
    if (std::strcmp(sdkId, "ats") == 0) {
        heavymp_game_id_storage() = "ats";
        return true;
    }
    return false;
}
