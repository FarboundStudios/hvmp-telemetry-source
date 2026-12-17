#pragma once
// HMN1: a short message for the player, sent by the launcher over loopback.
// Layout: "HMN1", u32 version (1), u32 sequence, u32 byte length (1..256), UTF-8 text.
#include <windows.h>

#include <cstddef>
#include <cstring>

constexpr std::size_t heavyMpNoticeMaxBytes = 256;
// Decodes into out (at most 279 characters + NUL). The sender is trusted for nothing: sizes and encoding are checked.
inline bool heavyMpNoticePacket(const unsigned char* data, std::size_t size, wchar_t (&out)[280]) {
    if (!data || size < 17 || std::memcmp(data, "HMN1", 4) != 0)
        return false;
    unsigned version = 0, length = 0;
    std::memcpy(&version, data + 4, 4);
    std::memcpy(&length, data + 12, 4);
    if (version != 1 || length == 0 || length > heavyMpNoticeMaxBytes || size != 16 + static_cast<std::size_t>(length))
        return false;
    const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, reinterpret_cast<const char*>(data + 16),
                                            static_cast<int>(length), out, 279);
    if (written <= 0)
        return false;
    out[written] = 0;
    return true;
}
