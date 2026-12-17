#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#include "heavymp_notice_packet.h"

static std::vector<unsigned char> packet(const std::string& text, unsigned version = 1, int lengthDelta = 0) {
    std::vector<unsigned char> b(16 + text.size());
    std::memcpy(b.data(), "HMN1", 4);
    std::memcpy(b.data() + 4, &version, 4);
    const unsigned length = static_cast<unsigned>(static_cast<int>(text.size()) + lengthDelta);
    std::memcpy(b.data() + 12, &length, 4);
    std::memcpy(b.data() + 16, text.data(), text.size());
    return b;
}
int main() {
    wchar_t out[280]{};
    auto good = packet("Kicked: mod \xc3\xa9t\xc3\xa9");
    assert(heavyMpNoticePacket(good.data(), good.size(), out));
    assert(std::wstring(out) == L"Kicked: mod été");
    auto wrongVersion = packet("x", 2);
    assert(!heavyMpNoticePacket(wrongVersion.data(), wrongVersion.size(), out));
    auto wrongLength = packet("abc", 1, 1);
    assert(!heavyMpNoticePacket(wrongLength.data(), wrongLength.size(), out));
    auto empty = packet("");
    assert(!heavyMpNoticePacket(empty.data(), empty.size(), out));
    auto large = packet(std::string(257, 'a'));
    assert(!heavyMpNoticePacket(large.data(), large.size(), out));
    auto invalid = packet("\xff\xfe");
    assert(!heavyMpNoticePacket(invalid.data(), invalid.size(), out));
    auto other = packet("ok");
    other[0] = 'X';
    assert(!heavyMpNoticePacket(other.data(), other.size(), out));
    std::puts("PASS: HMN1 notice packet bounds, encoding and framing.");
    return 0;
}
