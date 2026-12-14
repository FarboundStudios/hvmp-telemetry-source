#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <array>
#include <cassert>
#include <cstdio>
#include "heavymp_content.cpp"

namespace {
struct Node {
    std::array<unsigned char, 128> bytes{};
    Ptr address() {
        return reinterpret_cast<Ptr>(bytes.data());
    }
    void id(unsigned value) {
        memcpy(bytes.data() + 0x14, &value, 4);
    }
    void parent(Node& value) {
        const auto p = value.address();
        memcpy(bytes.data() + 0x50, &p, 8);
    }
};
Node group, menu, mods, extras, academy, play, options, otherMenu, otherMods;
unsigned originalCalls = 0;
bool originalValue = true;
unsigned expectedBrands = 1;
void fakeDealer(Ptr) {
    const auto names = *reinterpret_cast<const std::uint64_t**>(menuEngine + dealerBrandsRva);
    assert(*reinterpret_cast<size_t*>(menuEngine + dealerBrandsRva + sizeof(Ptr)) == expectedBrands);
    std::uint64_t token = names[0];
    const char alphabet[] = "\0"
                            "0123456789abcdefghijklmnopqrstuvwxyz_";
    char decoded[14]{};
    unsigned i = 0;
    while (token && i < 13) {
        decoded[i++] = alphabet[token % 38];
        token /= 38;
    }
    assert(strcmp(decoded, "heavymp") == 0);
    if (expectedBrands == 2) {
        token = names[1];
        i = 0;
        memset(decoded, 0, sizeof(decoded));
        while (token && i < 13) {
            decoded[i++] = alphabet[token % 38];
            token /= 38;
        }
        assert(strcmp(decoded, "hmp_staff") == 0);
    }
}
bool fakeVisible(Ptr) {
    ++originalCalls;
    return originalValue;
}
unsigned originalEventCalls = 0;
unsigned originalLayoutCalls = 0, originalInitCalls = 0;
void fakeSettingsLayout(Ptr) {
    ++originalLayoutCalls;
}
void fakeSettingsInit(Ptr) {
    ++originalInitCalls;
}
bool fakeSettingsEvent(Ptr, Ptr, unsigned, Ptr) {
    ++originalEventCalls;
    return false;
}
Ptr fakeFind(Ptr parent, unsigned id) {
    if (parent != menu.address())
        return 0;
    for (auto* node : {&mods, &extras, &academy, &play, &options}) {
        unsigned value = 0;
        memcpy(&value, node->bytes.data() + 0x14, 4);
        if (value == id)
            return node->address();
    }
    return 0;
}
} // namespace
int main() {
    assert(dealerOwnerResult(0, menuEngine + dealerOwnerReturnRva) == 0);
    heavyMpDealerLoading = true;
    assert(dealerOwnerResult(0, menuEngine + dealerOwnerReturnRva) == 1);
    assert(dealerOwnerResult(0, menuEngine + dealerOwnerReturnRva + 1) == 0);
    assert(dealerOwnerResult(0x1234, menuEngine + dealerOwnerReturnRva) == 0x1234);
    heavyMpDealerLoading = false;
    // The scoped catalog override restores the pre-existing native vector.
    {
        Ptr slots[] = {0x1234, 7};
        menuEngine = reinterpret_cast<Ptr>(slots) - dealerBrandsRva;
        originalDealerOffers = fakeDealer;
        heavyMpDealerOffers(0);
        assert(slots[0] == 0x1234 && slots[1] == 7);
        heavymp_content_staff_access(true);
        expectedBrands = 2;
        heavyMpDealerOffers(0);
        assert(slots[0] == 0x1234 && slots[1] == 7);
        heavymp_content_staff_access(false);
        expectedBrands = 1;
        heavyMpDealerOffers(0);
        menuEngine = 0;
    }
    group.id(100);
    menu.id(101);
    menu.parent(group);
    mods.id(1029);
    extras.id(1090);
    academy.id(1040);
    play.id(1002);
    options.id(1003);
    for (auto* node : {&mods, &extras, &academy, &play, &options})
        node->parent(menu);
    menuFind = fakeFind;
    originalMenuVisibility = fakeVisible;
    // The game relies on r8-r11 surviving these two getters (launch crash otherwise).
    heavyMpVisibilityTarget = reinterpret_cast<void*>(&guardedMenuVisibility);
    originalMenuEnabled = fakeVisible;
    heavyMpEnabledTarget = reinterpret_cast<void*>(&guardedMenuEnabled);
    for (auto* node : {&mods, &play}) {
        assert(heavyMpProbeRegisters(reinterpret_cast<void*>(&heavyMpVisibilityGuard), node->address()) == 1);
        assert(heavyMpProbeRegisters(reinterpret_cast<void*>(&heavyMpEnabledGuard), node->address()) == 1);
    }
    originalCalls = 0;
    menuHiddenMask = 0;
    assert(!guardedMenuVisibility(mods.address()));
    assert(!guardedMenuVisibility(extras.address()));
    assert(!guardedMenuVisibility(academy.address()));
    assert(menuHiddenMask == 7 && originalCalls == 0);
    assert(guardedMenuVisibility(play.address()));
    assert(guardedMenuVisibility(options.address()));
    // A colliding ID in another menu must keep the game's original visibility.
    otherMenu.id(101);
    otherMenu.parent(group);
    otherMods.id(1029);
    otherMods.parent(otherMenu);
    assert(guardedMenuVisibility(otherMods.address()));
    // Missing/changed parent hierarchy must not hide unrelated controls.
    group.id(999);
    assert(guardedMenuVisibility(mods.address()));
    group.id(100);
    originalValue = false;
    assert(!guardedMenuVisibility(options.address()));
    assert(originalCalls == 5);
    // HeavyMP groups are filtered only beneath the dedicated native page root.
    Node settingsRoot, settingsGroup;
    settingsRoot.id(7800);
    settingsGroup.id(7902);
    settingsGroup.parent(settingsRoot);
    nativeSettingsTab = 1;
    assert(nativeSettingsVisibility(settingsGroup.address()) == 0);
    nativeSettingsTab = 2;
    assert(nativeSettingsVisibility(settingsGroup.address()) == 1);
    settingsRoot.id(0);
    assert(nativeSettingsVisibility(settingsGroup.address()) == -1);
    std::array<Ptr, 4> handler{};
    handler[2] = settingsRoot.address();
    settingsRoot.id(7800);
    Node settingButton;
    settingButton.id(8100);
    originalSettingsEvent = fakeSettingsEvent;
    assert(nativeSettingsEvent(reinterpret_cast<Ptr>(handler.data()), settingButton.address(), 5, 0));
    assert(originalEventCalls == 0);
    settingsRoot.id(0);
    assert(!nativeSettingsEvent(reinterpret_cast<Ptr>(handler.data()), settingButton.address(), 5, 0));
    assert(originalEventCalls == 1);
    originalSettingsLayout = fakeSettingsLayout;
    originalSettingsInit = fakeSettingsInit;
    settingsRoot.id(7800);
    nativeSettingsLayout(reinterpret_cast<Ptr>(handler.data()));
    assert(originalLayoutCalls == 0);
    nativeSettingsInit(reinterpret_cast<Ptr>(handler.data()));
    assert(originalInitCalls == 0); // missing ID 100 reproduces the crash trigger
    settingsRoot.id(0);
    nativeSettingsLayout(reinterpret_cast<Ptr>(handler.data()));
    nativeSettingsInit(reinterpret_cast<Ptr>(handler.data()));
    assert(originalLayoutCalls == 1 && originalInitCalls == 1);
    puts("PASS: three launchpad buttons hidden without SDK/refresh; other menus and original visibility "
         "preserved.");
}
