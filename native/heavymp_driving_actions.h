#pragma once
#include <cstdint>
// ETS2 token_t alphabet. These are action names, independent of keyboard layout
// and of whether the binding came from a keyboard, controller or steering wheel.
constexpr std::uint64_t heavyMpActionToken(const char* name) {
    std::uint64_t value = 0, power = 1;
    for (unsigned i = 0; name[i]; ++i) {
        const char c = name[i];
        const unsigned digit = c >= 'a' && c <= 'z'   ? c - 'a' + 11
                               : c >= '0' && c <= '9' ? c - '0' + 1
                               : c == '_'             ? 37
                                                      : 0;
        value += digit * power;
        power *= 38;
    }
    return value;
}
inline const char* heavyMpRestrictedAction(std::uint64_t token) {
    switch (token) {
    case heavyMpActionToken("menu"):
        return "menu";
    case heavyMpActionToken("pause"):
        return "pause";
    case heavyMpActionToken("advmouse"):
        return "advmouse";
    case heavyMpActionToken("navmap"):
        return "navmap";
    case heavyMpActionToken("adjuster"):
        return "adjuster";
    case heavyMpActionToken("advoptions"):
        return "advoptions";
    case heavyMpActionToken("services"):
        return "services";
    default:
        return nullptr;
    }
}
