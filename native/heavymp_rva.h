#pragma once
// Address set selection. Every engine address in the bridge is written as an ETS2 1.62.4.2 RVA and goes
// through heavymp_rva(). For ETS2 the value is returned unchanged; for the one ATS build we validated
// it is looked up in a table. An ATS address missing from the table is 0, which no guard accepts, so
// a feature without a verified address stays off instead of touching the wrong memory.
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "heavymp_game_build.h"

struct HeavyMpRvaPair {
    std::uint32_t ets2, ats;
};
inline constexpr HeavyMpRvaPair heavympAtsRvas[] = {
#include "heavymp_ats_rvas.inc"
};

enum class HeavyMpBuild { none, ets2, ats };
inline HeavyMpBuild& heavymp_build_storage() {
    static HeavyMpBuild build = HeavyMpBuild::ets2; // before any check: ETS2 addresses, as in earlier releases
    return build;
}
inline HeavyMpBuild heavymp_build() { return heavymp_build_storage(); }

// Selects the address set for the executable whose SHA-256 (lowercase hex) is given. Unknown = false.
inline bool heavymp_build_select(const char* sha256Hex) {
    if (!sha256Hex)
        return false;
    if (std::strcmp(sha256Hex, HeavyMpGameBuild::sha256) == 0) {
        heavymp_build_storage() = HeavyMpBuild::ets2;
        return true;
    }
    if (std::strcmp(sha256Hex, HeavyMpGameBuild::atsSha256) == 0) {
        heavymp_build_storage() = HeavyMpBuild::ats;
        return true;
    }
    return false;
}
inline const char* heavymp_build_hash() {
    return heavymp_build() == HeavyMpBuild::ats ? HeavyMpGameBuild::atsSha256 : HeavyMpGameBuild::sha256;
}
inline const char* heavymp_build_version() {
    return heavymp_build() == HeavyMpBuild::ats ? HeavyMpGameBuild::atsVersion : HeavyMpGameBuild::version;
}

inline std::uint32_t heavymp_rva(std::uint32_t ets2) {
    if (heavymp_build() != HeavyMpBuild::ats)
        return ets2;
    std::size_t lo = 0, hi = sizeof(heavympAtsRvas) / sizeof(heavympAtsRvas[0]);
    while (lo < hi) {
        const std::size_t mid = (lo + hi) / 2;
        if (heavympAtsRvas[mid].ets2 < ets2)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < sizeof(heavympAtsRvas) / sizeof(heavympAtsRvas[0]) && heavympAtsRvas[lo].ets2 == ets2
               ? heavympAtsRvas[lo].ats
               : 0;
}

// For constants that exist before the executable is identified (namespace scope): resolved when read.
struct HeavyMpLazyRva {
    std::uint32_t ets2;
    operator std::uint32_t() const { return heavymp_rva(ets2); }
};
