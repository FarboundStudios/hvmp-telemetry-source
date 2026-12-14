#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdio>
#include <fstream>
HWND testForeground = nullptr;
HWND testGetForegroundWindow() {
    return testForeground;
}
#define GetForegroundWindow testGetForegroundWindow
#include "heavymp_content.cpp"
#undef GetForegroundWindow
namespace {
unsigned forwarded = 0;
void fakePress(Ptr action, ULONGLONG time, Ptr duration, unsigned char source, unsigned char flag,
               unsigned first, unsigned second) {
    assert(time == 123 && duration == 456 && source == 3 && flag == 4 && first == 5 && second == 6);
    ++forwarded;
    *reinterpret_cast<unsigned*>(action + 0xf8) = 2;
}
std::string submittedText;
unsigned submittedIcon = 99, ticks = 0;
void fakeSubmit(Ptr, const char** text, unsigned icon, Ptr, unsigned priority, unsigned short flags) {
    assert(priority == 2 && flags == 0xffff);
    submittedText = *text;
    submittedIcon = icon;
}
void fakeTick(Ptr) {
    ++ticks;
}
} // namespace
int main(int argc, char** argv) {
    assert(argc == 2);
    std::ifstream file(argv[1], std::ios::binary);
    assert(file);
    std::vector<unsigned char> exe((std::istreambuf_iterator<char>(file)), {});
    unsigned pe = 0;
    memcpy(&pe, exe.data() + 60, 4);
    unsigned short count = 0, optional = 0;
    memcpy(&count, exe.data() + pe + 6, 2);
    memcpy(&optional, exe.data() + pe + 20, 2);
    size_t offset = 0;
    constexpr unsigned consumeRva = 0x1f93f0, consumeBytes = 0x70;
    for (unsigned i = 0; i < count; ++i) {
        const auto p = pe + 24 + optional + 40 * i;
        unsigned rva = 0, size = 0, raw = 0;
        memcpy(&rva, exe.data() + p + 12, 4);
        memcpy(&size, exe.data() + p + 16, 4);
        memcpy(&raw, exe.data() + p + 20, 4);
        if (consumeRva >= rva && consumeRva + consumeBytes <= rva + size)
            offset = raw + consumeRva - rva;
    }
    assert(offset && offset + consumeBytes <= exe.size());
    const unsigned char expected[] = {0x83, 0x79, 0x50, 0x01, 0x75, 0x5a, 0x48, 0x8b,
                                      0x81, 0xf0, 0,    0,    0,    0x48, 0x85, 0xc0};
    assert(!memcmp(exe.data() + offset, expected, sizeof(expected)));
    // Execute the unmodified stock consume routine in this isolated test process.
    // It only examines the supplied action/expression and acknowledges held state.
    auto consume = VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    assert(consume);
    memcpy(consume, exe.data() + offset, consumeBytes);
    DWORD protect = 0;
    assert(VirtualProtect(consume, 4096, PAGE_EXECUTE_READ, &protect));
    FlushInstructionCache(GetCurrentProcess(), consume, consumeBytes);
    menuEngine = reinterpret_cast<Ptr>(consume) - consumeRva;
    originalActionPress = fakePress;
    nativeInputReady = true;
    WNDCLASSW cls{};
    cls.lpfnWndProc = DefWindowProcW;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"NativeActionTest";
    assert(RegisterClassW(&cls));
    testForeground =
        CreateWindowW(cls.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, cls.hInstance, nullptr);
    assert(testForeground);
    std::array<unsigned char, 0x130> action{};
    std::array<unsigned char, 0x200> expression{};
    const auto a = reinterpret_cast<Ptr>(action.data());
    *reinterpret_cast<Ptr*>(action.data()) = menuEngine + 0x22453f0;
    *reinterpret_cast<Ptr*>(action.data() + 0xf0) = reinterpret_cast<Ptr>(expression.data());
    *reinterpret_cast<float*>(action.data() + 0x40) = .5f;
    *reinterpret_cast<float*>(action.data() + 0x48) = 1.5f;
    *reinterpret_cast<unsigned*>(action.data() + 0x50) = 1;
    *reinterpret_cast<float*>(expression.data() + 0x178) = 1;
    auto press = [&] { nativeActionPress(a, 123, 456, 3, 4, 5, 6); };
    heavymp_content_driving(10, true);
    for (const auto name : {"menu", "pause", "advmouse", "navmap", "adjuster", "advoptions", "services"}) {
        *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken(name);
        *reinterpret_cast<unsigned*>(action.data() + 0xf8) = 0;
        press();
        assert(forwarded == 0 && *reinterpret_cast<unsigned*>(action.data() + 0xf8) == 1);
    }
    assert(blockedInputActions == 7);
    *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken("menu");
    heavymp_content_driving(-10, true);
    press();
    assert(forwarded == 0);
    // The real stock consume routine releases the latch when the source is released.
    *reinterpret_cast<float*>(expression.data() + 0x178) = 0;
    reinterpret_cast<void (*)(Ptr)>(consume)(a);
    assert(*reinterpret_cast<unsigned*>(action.data() + 0xf8) == 0);
    heavymp_content_driving(0, true);
    press();
    assert(forwarded == 1);
    heavymp_content_driving(10, false);
    press();
    assert(forwarded == 2);
    heavymp_content_driving(10, true);
    localDrivingAt = GetTickCount64() - 1600;
    press();
    assert(forwarded == 3);
    heavymp_content_driving(10, true);
    *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken("horn");
    press();
    assert(forwarded == 4);
    *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken("light");
    press();
    assert(forwarded == 5);
    *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken("throttle");
    press();
    assert(forwarded == 6);
    *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken("menu");
    *reinterpret_cast<Ptr*>(action.data()) = 0;
    press();
    assert(forwarded == 7);
    *reinterpret_cast<Ptr*>(action.data()) = menuEngine + 0x22453f0;
    *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken("showhud");
    press();
    assert(forwarded == 8);
    *reinterpret_cast<ULONGLONG*>(action.data() + 8) = heavyMpActionToken("advzoomout");
    press();
    assert(forwarded == 9);
    // Existing native notification bridge is retained.
    nativeNoticeReady = true;
    nativeHudEngine = reinterpret_cast<Ptr>(&fakeSubmit) - 0x622fa0;
    originalNoticeTick = fakeTick;
    std::array<unsigned char, 96> manager{};
    manager[0x38] = manager[0x3b] = 1;
    assert(enqueueNativeNotice(L"Annonce officielle", true));
    nativeNoticeTick(reinterpret_cast<Ptr>(manager.data()));
    assert(ticks == 1 && submittedText == "Annonce officielle" && submittedIcon == 2);
    assert(enqueueNativeNotice(L"Arrêt nécessaire", false));
    nativeNoticeTick(reinterpret_cast<Ptr>(manager.data()));
    assert(submittedIcon == 1 && nativeNotices.empty());
    DestroyWindow(testForeground);
    VirtualFree(consume, 0, MEM_RELEASE);
    puts("PASS: seven menu actions blocked while driving; F3 and F5 actions and driving controls forwarded; "
         "native HUD retained.");
}
