#include "heavymp_devtools.h"

#include <cstdio>

namespace {
// Same layout as the engine cvar: vtable, name at +8, value text at +0xB1.
bool fakeSet(void* object, const char* text) {
    strcpy_s(static_cast<char*>(object) + 0xB1, 0x60, text);
    return true;
}
constexpr std::size_t imageSize = HeavyMpDevTools::developerCvar + 0x200;
std::uint8_t* image = nullptr;
void* consoleTable[2];
void* developerTable[2];
// Places a jump to the fake setter at the offset the engine uses.
std::uint8_t* stub(std::size_t offset) {
    std::uint8_t* code = image + offset;
    const auto target = &fakeSet;
    code[0] = 0x48; // mov rax, target
    code[1] = 0xB8;
    std::memcpy(code + 2, &target, 8);
    code[10] = 0xFF; // jmp rax
    code[11] = 0xE0;
    return code;
}
std::uint8_t* makeCvar(std::size_t offset, const char* name, void** table, const char* value) {
    std::uint8_t* object = image + offset;
    std::memcpy(object, &table, sizeof(table));
    strcpy_s(reinterpret_cast<char*>(object + 8), 0x20, name);
    fakeSet(object, value);
    return object;
}
void packet(HeavyMpDevTools& tools, unsigned mode, std::uint64_t now) {
    unsigned char data[16] = {'H', 'M', 'K', '1', 1};
    data[8] = static_cast<unsigned char>(mode);
    tools.packet(data, sizeof(data), now);
}
} // namespace

int main() {
    image = static_cast<std::uint8_t*>(
        VirtualAlloc(nullptr, imageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!image)
        return 1;
    consoleTable[1] = stub(HeavyMpDevTools::plainSet);
    developerTable[1] = stub(HeavyMpDevTools::atomicSet);
    auto* console = makeCvar(HeavyMpDevTools::consoleCvar, "g_console", consoleTable, "0");
    auto* developer = makeCvar(HeavyMpDevTools::developerCvar, "g_developer", developerTable, "1");
    auto is = [&](char a, char b) { return console[0xB1] == a && developer[0xB1] == b; };

    HeavyMpDevTools tools;
    tools.image(image, imageSize);
    if (tools.apply(10) || !is('0', '1'))
        return 2;
    packet(tools, HeavyMpDevTools::block, 1000);
    if (!tools.apply(1000) || !is('0', '0'))
        return 3;
    console[0xB1] = '1'; // the player cannot turn it back on
    tools.apply(1100);
    if (!is('0', '0'))
        return 4;
    packet(tools, HeavyMpDevTools::allow, 1200);
    if (!tools.apply(1200) || !is('1', '1'))
        return 5;
    // No packet for three seconds: the player's own values come back.
    if (!tools.apply(4300) || !is('0', '1'))
        return 6;
    packet(tools, HeavyMpDevTools::allow, 5000);
    tools.apply(5000);
    tools.release();
    if (!is('0', '1'))
        return 7;
    unsigned char bad[16] = {'H', 'M', 'K', '1', 1, 0, 0, 0, 3};
    if (tools.packet(bad, sizeof(bad), 6000) || tools.packet(bad, 12, 6000))
        return 8;

    // Another game build: nothing may be written.
    developerTable[1] = consoleTable[1];
    HeavyMpDevTools other;
    other.image(image, imageSize);
    packet(other, HeavyMpDevTools::allow, 1000);
    const char* refused = other.apply(1000);
    if (!refused || !std::strstr(refused, "NOT enforced") || !is('0', '1'))
        return 9;
    std::puts("Devtools: block, allow, restore, stale feed and unknown game build passed.");
    return 0;
}
