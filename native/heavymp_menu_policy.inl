// ETS2 1.62.3.3s: no VFS changes and no SDK dependency. All UI calls execute on
// the game's own menu thread; the bootstrap thread only installs detours.
using MenuOpen = std::uintptr_t (*)(Ptr, const char**, Ptr, Ptr*, Ptr*, Ptr, unsigned char);
using MenuVisibility = bool (*)(Ptr);
using MenuFind = Ptr (*)(Ptr, unsigned);
MenuOpen originalMenuOpen = nullptr;
MenuVisibility originalMenuVisibility = nullptr, originalMenuEnabled = nullptr;
MenuFind menuFind = nullptr;
std::atomic<unsigned> menuHiddenMask{0}, menuHiddenLogged{0};
scs_log_t menuPolicyLogger = nullptr;
Ptr menuEngine = 0;
#include "heavymp_driving_native.inl"
std::atomic<unsigned> menuPolicyState{0}; // 0=pending/solo, 1=active, 2=failed
std::atomic<unsigned> menuDenied{0};
#include "heavymp_dealer.inl"
#include "heavymp_native_settings.inl"

bool restrictedMenu(const char** name) {
    __try {
        return name && *name &&
               (!strcmp(*name, "profile.mod_manager") || !strcmp(*name, "profile.mod_details") ||
                !strcmp(*name, "profile.mod_man_help"));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
std::uintptr_t guardedMenuOpen(Ptr manager, const char** name, Ptr params, Ptr* first, Ptr* second, Ptr args,
                               unsigned char immediate) {
    if (restrictedMenu(name)) {
        ++menuDenied;
        return 0;
    }
    refreshHeavyMpDealerLabel();
    // Run on the game's menu thread before the launchpad script is instantiated.
    // SDK initialization also mounts it, including a launch directly into a profile.
    if (name && *name && (!strcmp(*name, "launchpad") || !strcmp(*name, "profile.launchpad")))
        mountNativeMenu(menuEngine);
    return originalMenuOpen(manager, name, params, first, second, args, immediate);
}
unsigned hiddenLaunchpadEntry(Ptr control) {
    __try {
        const auto id = *reinterpret_cast<unsigned*>(control + 0x14);
        const unsigned bit = id == 1029 ? 1u : id == 1090 ? 2u : id == 1040 ? 4u : 0u;
        if (!bit)
            return 0;
        const auto parent = *reinterpret_cast<Ptr*>(control + 0x50);
        if (!parent || *reinterpret_cast<unsigned*>(parent + 0x14) != 101)
            return 0;
        const auto group = *reinterpret_cast<Ptr*>(parent + 0x50);
        if (!group || *reinterpret_cast<unsigned*>(group + 0x14) != 100)
            return 0;
        // Scope to the launchpad's actual main menu, never an unrelated UI that
        // happens to reuse a numerical control ID. Lookup does not query visibility.
        if (!menuFind || menuFind(parent, id) != control || !menuFind(parent, 1002) ||
            !menuFind(parent, 1029) || !menuFind(parent, 1090) || !menuFind(parent, 1040))
            return 0;
        return bit;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
bool guardedMenuVisibility(Ptr control) {
    const int preference = nativeSettingsVisibility(control);
    if (preference >= 0)
        return preference && originalMenuVisibility(control);
    const unsigned hidden = hiddenLaunchpadEntry(control);
    if (hidden) {
        menuHiddenMask.fetch_or(hidden);
        // Report observed filtering, not just successful installation of detours.
        if (menuPolicyLogger && !(menuHiddenLogged.fetch_or(hidden) & hidden)) {
            menuPolicyLogger(SCS_LOG_TYPE_message,
                             hidden == 1   ? "[HeavyMP UI] Visibility filtered: Mods (1029)."
                             : hidden == 2 ? "[HeavyMP UI] Visibility filtered: Extras (1090)."
                                           : "[HeavyMP UI] Visibility filtered: Driving Academy (1040).");
        }
        return false;
    }
    return originalMenuVisibility(control);
}

bool guardedMenuEnabled(Ptr control) {
    const int preference = nativeSettingsVisibility(control);
    if (preference == 0)
        return false;
    return hiddenLaunchpadEntry(control) ? false : originalMenuEnabled(control);
}

bool installMenuPolicy() {
    menuEngine = reinterpret_cast<Ptr>(GetModuleHandleW(nullptr));
    const unsigned char openBytes[] = {0x48, 0x89, 0x6c, 0x24, 0x18, 0x57, 0x41, 0x56,
                                       0x41, 0x57, 0x48, 0x83, 0xec, 0x40, 0x4d, 0x8b};
    const unsigned char visibilityBytes[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20,
                                             0x8b, 0x51, 0x60, 0x48, 0x8b, 0xd9};
    const unsigned char dealerBytes[] = {0x48, 0x89, 0x4c, 0x24, 0x08, 0x55, 0x53, 0x41,
                                         0x55, 0x41, 0x57, 0x48, 0x8d, 0xac, 0x24, 0x18};
    const unsigned char ownerBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74,
                                        0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x50, 0x48};
    const unsigned char settingsInitBytes[] = {0x40, 0x53, 0x48, 0x81, 0xec, 0xc0, 0, 0, 0, 0x48, 0x8b, 0xd9};
    const unsigned char settingsEventBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74,
                                                0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x40};
    const unsigned char settingsTickBytes[] = {0x41, 0x56, 0x48, 0x83, 0xec, 0x40, 0x4c, 0x8b, 0xf1};
    const unsigned char screenLookupBytes[] = {0x48, 0x8b, 0xc4, 0x55, 0x57, 0x48, 0x8d, 0x68,
                                               0xa1, 0x48, 0x81, 0xec, 0x88, 0,    0,    0};
    const unsigned char settingsLayoutBytes[] = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x48, 0x08, 0x55,
                                                 0x56, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56};
    struct Hook {
        Ptr rva;
        void* callback;
        void** original;
        const unsigned char* signature;
        size_t bytes;
    };
    // Native settings hooks withdrawn after the 2026-10-18 control-type crash.
    // Keep the stock engine handlers untouched until the settings ABI is validated.
    const Hook hooks[] = {
        {heavymp_rva(0x513230), reinterpret_cast<void*>(&guardedMenuOpen), reinterpret_cast<void**>(&originalMenuOpen),
         openBytes, sizeof(openBytes)},
        {heavymp_rva(0x380840), reinterpret_cast<void*>(&heavyMpVisibilityGuard),
         reinterpret_cast<void**>(&originalMenuVisibility), visibilityBytes, sizeof(visibilityBytes)},
        {heavymp_rva(0x3807a0), reinterpret_cast<void*>(&heavyMpEnabledGuard),
         reinterpret_cast<void**>(&originalMenuEnabled), visibilityBytes, sizeof(visibilityBytes)},
        {heavymp_rva(0x1084550), reinterpret_cast<void*>(&heavyMpDealerOffers),
         reinterpret_cast<void**>(&originalDealerOffers), dealerBytes, sizeof(dealerBytes)},
        {heavymp_rva(0x1560d30), reinterpret_cast<void*>(&heavyMpDealerOwner),
         reinterpret_cast<void**>(&originalDealerOwner), ownerBytes, sizeof(ownerBytes)}};
    // Full file hash plus in-memory entry guards: never overwrite another hook.
    for (const auto& h : hooks)
        if (memcmp(reinterpret_cast<void*>(menuEngine + h.rva), h.signature, h.bytes))
            return false;
    const unsigned char textBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74,
                                       0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20};
    if (memcmp(reinterpret_cast<void*>(menuEngine + heavymp_rva(0x3acc30)), textBytes, sizeof(textBytes)))
        return false;
    const auto status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED)
        return false;
    menuFind = reinterpret_cast<MenuFind>(menuEngine + heavymp_rva(0x38f210));
    // Set before any detour can run; see heavymp_register_guard.asm.
    heavyMpVisibilityTarget = reinterpret_cast<void*>(&guardedMenuVisibility);
    heavyMpEnabledTarget = reinterpret_cast<void*>(&guardedMenuEnabled);
    std::vector<void*> created;
    for (const auto& h : hooks) {
        auto address = reinterpret_cast<void*>(menuEngine + h.rva);
        if (MH_CreateHook(address, h.callback, h.original) != MH_OK) {
            for (auto p : created)
                MH_RemoveHook(p);
            return false;
        }
        created.push_back(address);
    }
    for (auto address : created)
        if (MH_EnableHook(address) != MH_OK) {
            for (auto p : created) {
                MH_DisableHook(p);
                MH_RemoveHook(p);
            }
            return false;
        }
    installNativeDriving();
    return true;
}

void earlyMenuReceipt(const std::wstring& root, const std::vector<unsigned char>& request, unsigned error) {
    auto b = std::vector<unsigned char>(request.begin(), request.begin() + 48);
    memcpy(b.data(), error ? "HMEF" : "HMEB", 4);
    put32(b, 4, error);
    const auto temporary = root + L"menu-early-response.tmp", target = root + L"menu-early-response.bin";
    HANDLE f = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    DWORD n = 0;
    const bool okay = WriteFile(f, b.data(), 48, &n, nullptr) && n == 48;
    CloseHandle(f);
    if (okay)
        MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    else
        DeleteFileW(temporary.c_str());
}
DWORD WINAPI earlyMenuThread(void*) {
    // Keep code alive even if ETS2 unloads an SDK plugin after rejected consent.
    // The game retains these detours until process exit; SDK shutdown does
    // not remove them while its launchpad is still alive.
    HMODULE retained = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&earlyMenuThread), &retained))
        return 0;
    try {
        wchar_t appdata[32768]{};
        const auto n = GetEnvironmentVariableW(L"APPDATA", appdata, 32768);
        if (!n || n >= 32768)
            return 0;
        const std::wstring root = std::wstring(appdata) + L"\\heavymp-launcher\\";
        std::vector<unsigned char> request;
        if (waitForLaunchClaim(root, request, 10000) != LaunchRequest::ready)
            return 0; // Solo: no hooks.
        const bool okay =
            arguments() && supported() && hex(request.data() + 80) == heavymp_build_hash() && installMenuPolicy();
        menuPolicyState = okay ? 1u : 2u;
        earlyMenuReceipt(root, request, okay ? 0 : 112);
    } catch (...) {
        menuPolicyState = 2;
    }
    return 0;
}
void logMenuPolicy(scs_log_t log) {
    if (!log)
        return;
    menuPolicyLogger = log;
    log(nativeInputReady ? SCS_LOG_TYPE_message : SCS_LOG_TYPE_warning,
        nativeInputReady ? "[HeavyMP driving] Native action activation guard active "
                           "(keyboard/controller/remapped bindings)."
                         : "[HeavyMP driving] Native action guard unavailable; menu protection NOT active.");
    log(nativeNoticeReady ? SCS_LOG_TYPE_message : SCS_LOG_TYPE_warning,
        nativeNoticeReady ? "[HeavyMP HUD] Stock ETS2 notification queue active; no overlay window."
                          : "[HeavyMP HUD] Stock notification API unavailable.");
    const auto state = menuPolicyState.load();
    if (state == 1)
        log(SCS_LOG_TYPE_message,
            "[HeavyMP UI early] Native guard installed; launchpad visibility filtering active for Mods, "
            "Extras and Driving Academy (observed filtering logged separately).");
    else if (state == 2)
        log(SCS_LOG_TYPE_error,
            "[HeavyMP UI early] Native mod-manager guard failed; launcher must reject this session.");
}
