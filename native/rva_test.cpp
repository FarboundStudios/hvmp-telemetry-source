#include <cassert>
#include <cstdio>
#include <cstring>

#include "heavymp_rva.h"

int main() {
    // Before any executable is identified, addresses are the ETS2 ones.
    assert(heavymp_build() == HeavyMpBuild::ets2);
    assert(heavymp_rva(0x4dfaf0) == 0x4dfaf0);

    assert(!heavymp_build_select(nullptr));
    assert(!heavymp_build_select("0000"));
    assert(heavymp_build() == HeavyMpBuild::ets2);

    assert(heavymp_build_select(HeavyMpGameBuild::atsSha256));
    assert(heavymp_build() == HeavyMpBuild::ats);
    assert(std::strcmp(heavymp_build_version(), "1.62.3.2") == 0);
    assert(std::strcmp(heavymp_build_hash(), HeavyMpGameBuild::atsSha256) == 0);
    // A mapped address changes; an address with no verified ATS equivalent is 0 (guards reject it).
    assert(heavymp_rva(0x4dfaf0) != 0 && heavymp_rva(0x4dfaf0) != 0x4dfaf0);
    assert(heavymp_rva(0x4dfaf1) == 0);
    // The table is strictly sorted and has no empty target.
    for (std::size_t i = 0; i < sizeof(heavympAtsRvas) / sizeof(heavympAtsRvas[0]); ++i) {
        assert(heavympAtsRvas[i].ats != 0);
        if (i)
            assert(heavympAtsRvas[i - 1].ets2 < heavympAtsRvas[i].ets2);
    }
    const HeavyMpLazyRva lazy{0x4dfaf0};
    assert(static_cast<std::uint32_t>(lazy) == heavymp_rva(0x4dfaf0));

    assert(heavymp_build_select(HeavyMpGameBuild::sha256));
    assert(heavymp_build() == HeavyMpBuild::ets2);
    assert(heavymp_rva(0x4dfaf0) == 0x4dfaf0);
    assert(std::strcmp(heavymp_build_version(), "1.62.4.2") == 0);
    std::puts("PASS: ETS2 addresses unchanged, ATS addresses mapped, unknown build refused, missing ATS address is 0.");
    return 0;
}
