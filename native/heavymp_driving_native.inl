// Native input action activation while driving; no OS keyboard hooks.
// Notifications are rendered by heavymp_hud.inl.
#include "heavymp_driving_actions.h"
std::atomic<float> localDrivingSpeed{0};
std::atomic<bool> localDrivingActive{false};
std::atomic<ULONGLONG> localDrivingAt{0}, lastDrivingWarning{0};
std::atomic<bool> nativeInputReady{false};
using ActionPress = void (*)(Ptr, ULONGLONG, Ptr, unsigned char, unsigned char, unsigned, unsigned);
ActionPress originalActionPress = nullptr;
std::atomic<unsigned> blockedInputActions{0};

bool drivingInputActive() {
    if (!nativeInputReady || !heavyMpMoving(localDrivingSpeed.load(), localDrivingActive.load(),
                                            GetTickCount64(), localDrivingAt.load()))
        return false;
    const HWND foreground = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(foreground, &pid);
    if (pid != GetCurrentProcessId())
        return false;
    wchar_t cls[128]{};
    GetClassNameW(foreground, cls, 128);
    return wcsncmp(cls, L"HeavyMP", 7) != 0;
}
void warnDrivingInput(const char* action) {
    const auto now = GetTickCount64();
    auto previous = lastDrivingWarning.load();
    if (now - previous < 2500 || !lastDrivingWarning.compare_exchange_strong(previous, now))
        return;
    if (menuPolicyLogger) {
        char line[192]{};
        sprintf_s(line, "[HeavyMP driving] Blocked native action=%s speed=%.2f km/h total=%u", action,
                  static_cast<double>(localDrivingSpeed.load()) * 3.6, blockedInputActions.load());
        menuPolicyLogger(SCS_LOG_TYPE_message, line);
    }
    enqueueNativeNotice(L"Stop your vehicle (0 km/h) to open this menu.", false);
}
const char* restrictedInputAction(Ptr action) {
    __try {
        if (*reinterpret_cast<Ptr*>(action) != menuEngine + heavymp_rva(0x2247580))
            return nullptr;
        return heavyMpRestrictedAction(*reinterpret_cast<ULONGLONG*>(action + 8));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}
void nativeActionPress(Ptr action, ULONGLONG time, Ptr duration, unsigned char source, unsigned char flag,
                       unsigned first, unsigned second) {
    const auto name = restrictedInputAction(action);
    if (name && drivingInputActive()) {
        // The stock consumer acknowledges an input without emitting its pressed
        // event or executing its command. Its held state prevents delayed activation
        // after stopping; the game's evaluator resets it when the binding is released.
        reinterpret_cast<void (*)(Ptr)>(menuEngine + heavymp_rva(0x1f9600))(action);
        ++blockedInputActions;
        warnDrivingInput(name);
        return;
    }
    originalActionPress(action, time, duration, source, flag, first, second);
}
bool installNativeActions() {
    const unsigned char pressBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20,
                                        0x83, 0x79, 0x50, 0x01, 0x49, 0x8b, 0xf9, 0x48, 0x8b, 0xd9};
    const unsigned char consumeBytes[] = {0x83, 0x79, 0x50, 0x01, 0x75, 0x5a, 0x48, 0x8b,
                                          0x81, 0xf0, 0x00, 0x00, 0x00, 0x48, 0x85, 0xc0};
    auto target = reinterpret_cast<void*>(menuEngine + heavymp_rva(0x1f9800));
    if (memcmp(target, pressBytes, sizeof(pressBytes)) ||
        memcmp(reinterpret_cast<void*>(menuEngine + heavymp_rva(0x1f9600)), consumeBytes, sizeof(consumeBytes)) ||
        *reinterpret_cast<Ptr*>(menuEngine + heavymp_rva(0x2247580)) != menuEngine + heavymp_rva(0x1f9470))
        return false;
    if (MH_CreateHook(target, reinterpret_cast<void*>(&nativeActionPress),
                      reinterpret_cast<void**>(&originalActionPress)) != MH_OK)
        return false;
    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        return false;
    }
    nativeInputReady = true;
    return true;
}
bool installNativeDriving() {
    // Already fingerprint-gated by installMenuPolicy(). The HUD carries the warning.
    installNativeHud(menuEngine);
    return installNativeActions();
}
