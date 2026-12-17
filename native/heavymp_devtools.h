#pragma once
// Server policy for the ETS2 console and developer keys (g_console, g_developer).
// The launcher sends HMK1 with mode 0 (not on a server), 1 (allowed) or
// 2 (blocked). Everything here runs on the game thread.
#include <windows.h>

#include <cstdint>

#include "heavymp_rva.h"
#include <cstdlib>
#include <cstring>

class HeavyMpDevTools {
  public:
    // ETS2 1.62.3.3s. An object is only touched when its name and setter match.
    static constexpr std::size_t consoleCvar = 0x2e64890, developerCvar = 0x36ac400, plainSet = 0x326b50,
                                 atomicSet = 0x326cc0;
    static constexpr unsigned none = 0, allow = 1, block = 2;
    static constexpr std::uint64_t staleMs = 3000;

    bool packet(const unsigned char* data, std::size_t size, std::uint64_t now) {
        std::uint32_t version = 0, mode = 0;
        if (size != 16 || std::memcmp(data, "HMK1", 4) != 0)
            return false;
        std::memcpy(&version, data + 4, 4);
        std::memcpy(&mode, data + 8, 4);
        if (version != 1 || mode > block)
            return false;
        wanted = mode;
        at = now;
        return true;
    }
    // Returns a message once when the applied policy changes, otherwise null.
    const char* apply(std::uint64_t now) {
        const unsigned mode = wanted != none && now - at <= staleMs ? wanted : none;
        if (mode == applied && mode != block)
            return nullptr;
        if (mode == applied)
            return set(mode == allow) ? nullptr : fail();
        if (!ready && !(ready = locate()))
            return mode == none ? nullptr : fail();
        if (applied == none && mode != none) {
            original[0] = read(console);
            original[1] = read(developer);
        }
        bool ok = true;
        if (mode == none) {
            ok = write(console, original[0]) && write(developer, original[1]);
        } else {
            ok = set(mode == allow);
        }
        applied = mode;
        if (!ok)
            return fail();
        return mode == allow   ? "[HeavyMP devtools] Console and developer keys allowed by the server."
               : mode == block ? "[HeavyMP devtools] Console and developer keys blocked by the server."
                               : "[HeavyMP devtools] Server policy released; previous game settings restored.";
    }
    // Plugin shutdown: give the player's own settings back.
    void release() {
        wanted = none;
        apply(at);
    }
    // Test seam: the game image, or a stand-in with the same layout.
    void image(std::uint8_t* base, std::size_t size) {
        root = base;
        length = size;
    }

  private:
    using Setter = bool (*)(void*, const char*);
    std::uint8_t *root = nullptr, *console = nullptr, *developer = nullptr;
    std::size_t length = 0;
    std::uint64_t at = 0;
    unsigned wanted = none, applied = none;
    int original[2]{};
    bool ready = false, reported = false;

    const char* fail() {
        if (reported)
            return nullptr;
        reported = true;
        return "[HeavyMP devtools] This game build does not match; console policy NOT enforced.";
    }
    std::uint8_t* cvar(std::size_t offset, const char* name, std::size_t setter) const {
        if (!root || offset + 0x148 > length)
            return nullptr;
        std::uint8_t* object = root + offset;
        __try {
            if (std::strncmp(reinterpret_cast<const char*>(object + 8), name, 0x20) != 0)
                return nullptr;
            void** table = *reinterpret_cast<void***>(object);
            if (!table || table[1] != root + setter)
                return nullptr;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return nullptr;
        }
        return object;
    }
    bool locate() {
        if (!root) {
            auto* module = reinterpret_cast<std::uint8_t*>(GetModuleHandleW(nullptr));
            const auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
            const auto* headers = reinterpret_cast<IMAGE_NT_HEADERS*>(module + dos->e_lfanew);
            image(module, headers->OptionalHeader.SizeOfImage);
        }
        console = cvar(heavymp_rva(consoleCvar), "g_console", heavymp_rva(plainSet));
        developer = cvar(heavymp_rva(developerCvar), "g_developer", heavymp_rva(atomicSet));
        return console && developer;
    }
    // A cvar may be overridden by a chain of others (+0x120); the last one is
    // the effective value: +0x28 when read only (+0xA1), otherwise +0xB1.
    static int read(const std::uint8_t* object) {
        __try {
            while (const auto* next = *reinterpret_cast<std::uint8_t* const*>(object + 0x120))
                object = next;
            return std::atoi(reinterpret_cast<const char*>(object + (object[0xA1] ? 0x28 : 0xB1)));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return 0;
        }
    }
    static bool write(std::uint8_t* object, int value) {
        if (read(object) == value)
            return true;
        char text[16]{};
        _itoa_s(value, text, 10);
        __try {
            void** table = *reinterpret_cast<void***>(object);
            return reinterpret_cast<Setter>(table[1])(object, text);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool set(bool enabled) {
        return ready && write(console, enabled ? 1 : 0) && write(developer, enabled ? 1 : 0);
    }
};
