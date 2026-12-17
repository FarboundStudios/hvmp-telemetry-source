// ETS2 1.62.3.3s. The mod-offer loader enumerates the brand-name vector,
// not the mounted VFS. Supply only our brand for this synchronous loader call;
// restore the game's vector even if a native exception escapes the loader.
using DealerOffers = void (*)(Ptr);
DealerOffers originalDealerOffers = nullptr;
#include <intrin.h>
#include <cstdio>
using DealerOwner = Ptr (*)(Ptr, Ptr);
DealerOwner originalDealerOwner = nullptr;
thread_local bool heavyMpDealerLoading = false;
thread_local unsigned heavyMpDealerAccepted = 0;
constexpr HeavyMpLazyRva dealerOwnerReturnRva{0x1084886};
constexpr HeavyMpLazyRva dealerBrandsRva{0x2e42958};
Ptr dealerOwnerResult(Ptr result, Ptr caller) {
    // The exact loader call tests only for nonzero, then discards the result.
    // Other callers (and all calls outside our scoped brand load) are unchanged.
    if (!result && heavyMpDealerLoading && caller == menuEngine + dealerOwnerReturnRva) {
        ++heavyMpDealerAccepted;
        return 1;
    }
    return result;
}
Ptr heavyMpDealerOwner(Ptr manager, Ptr owner) {
    const Ptr caller = reinterpret_cast<Ptr>(_ReturnAddress());
    return dealerOwnerResult(originalDealerOwner(manager, owner), caller);
}
void heavyMpDealerOffers(Ptr owner) {
    auto* brands = reinterpret_cast<Ptr*>(menuEngine + dealerBrandsRva);
    auto* count = reinterpret_cast<size_t*>(menuEngine + dealerBrandsRva + sizeof(Ptr));
    const Ptr saved = *brands;
    const size_t savedCount = *count;
    // This vector contains base-38 SCS tokens, not pointers to strings.
    // Alphabet: NUL, 0..9, a..z, _. 0x12ab30b3a8 decodes to "heavymp".
    std::uint64_t staffToken = 0, multiplier = 1;
    for (const char* p = "hmp_staff"; *p; ++p) {
        const unsigned digit = *p == '_' ? 37u : static_cast<unsigned>(*p - 'a' + 11);
        staffToken += digit * multiplier;
        multiplier *= 38;
    }
    const std::uint64_t names[] = {0x12ab30b3a8ULL, staffToken};
    const bool staff = GetTickCount64() < staffVehicleUntil.load();
    const bool previous = heavyMpDealerLoading;
    heavyMpDealerLoading = true;
    heavyMpDealerAccepted = 0;
    *brands = reinterpret_cast<Ptr>(names);
    *count = staff ? 2 : 1;
    __try {
        originalDealerOffers(owner);
        if (menuPolicyLogger) {
            char line[160]{};
            sprintf_s(line, "[HeavyMP dealer] Direct archive offers accepted=%u; loaded offers=%llu.",
                      heavyMpDealerAccepted,
                      static_cast<unsigned long long>(*reinterpret_cast<size_t*>(owner + 0x3b0)));
            menuPolicyLogger(SCS_LOG_TYPE_message, line);
        }
    } __finally {
        *brands = saved;
        *count = savedCount;
        heavyMpDealerLoading = previous;
    }
}
void refreshHeavyMpDealerLabel() {
    __try {
        const char* name = "truck.mod_dealer";
        const char* reference = "truck.dealer_map";
        using Find = Ptr (*)(const char**);
        auto find = reinterpret_cast<Find>(menuEngine + heavymp_rva(0x51e330));
        const Ptr target = find(&name), source = find(&reference);
        if (!target || !source || *reinterpret_cast<Ptr*>(target) != *reinterpret_cast<Ptr*>(source))
            return;
        // Find() returns the descriptor interface 0x20 bytes into the reflected
        // object: actual title/icon/label strings here are +0x30/+0x50/+0x70.
        using Assign = Ptr (*)(Ptr, const char**);
        auto assign = reinterpret_cast<Assign>(menuEngine + heavymp_rva(0xf6360));
        const char* title = "@@tdsel_t@@";
        const char* label = "@@tdsel_link@@";
        const char* icon = "dealers";
        assign(target + 0x30, &title);
        assign(target + 0x50, &icon);
        assign(target + 0x70, &label);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
