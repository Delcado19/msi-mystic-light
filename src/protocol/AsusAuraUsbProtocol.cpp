// SPDX-License-Identifier: GPL-2.0-or-later
// Derived from OpenRGB, see AsusAuraUsbProtocol.h.
#include "AsusAuraUsbProtocol.h"

#include <algorithm>
#include <stdexcept>

namespace AsusAuraUsb {
namespace {
Report report(std::uint8_t command)
{
    Report result{}; result[0] = 0xec; result[1] = command;
    return result;
}
}

Report ConfigRequest() { return report(0xb0); }

bool IsConfigReply(const Report& reply) { return reply[0] == 0xec && reply[1] == 0x30; }

Report SlotRequest(int slot) { auto result = report(0x31); result[2] = std::uint8_t(slot); return result; }
Report GroupRequest(int group) { auto result = report(0x32); result[2] = std::uint8_t(group); return result; }

bool IsReplyTo(const Report& request, const Report& reply) { return std::equal(request.begin(), request.begin() + 3, reply.begin()); }

int SlotHeader(const Report& reply)
{
    // Byte 3: 0x10 for onboard LEDs, 0x20 + header for ARGB. Byte 22 numbers Gen2 sub-strips, 0 is the header itself.
    const int header = reply[3] - 0x20;
    return header >= 0 && header < MaxHeaders && reply[22] == 0 ? header : -1;
}

int GroupSlots(const Report& reply) { return reply[4] << 8 | reply[5]; }
bool SlotUsed(const Report& reply) { return (reply[4] | reply[5]) != 0; }

bool ParseConfig(const Report& reply, Config& config)
{
    if (!IsConfigReply(reply) || reply[6] < 1 || reply[6] > MaxHeaders) return false;
    config = {}; config.headers = reply[6];
    config.slotCount = std::min<int>(reply[32], MaxSlots); config.groupCount = std::min<int>(reply[33], MaxSlots);
    for (int header = 0; header < config.headers; ++header) {
        // Six bytes per header: present, type, LED count (high, low), two unused here.
        const auto* record = reply.data() + 7 + 6 * header;
        // ASUS drives types 0 and 5 as plain strips. 2 is a Gen2 strip, the others are LEDs built into the board.
        // Byte 36 + header counts Gen2 sub-strips.
        if (record[0] == 0 || (record[1] != 0 && record[1] != 5) || reply[std::size_t(36 + header)] != 0) continue;
        const int leds = record[2] << 8 | record[3];
        config.leds[std::size_t(header)] = record[1] == 0 ? MaxLeds : std::min(leds, MaxLeds);
    }
    return true;
}

Report DirectMode(int effectChannel)
{
    if (effectChannel < 0 || effectChannel >= MaxSlots) throw std::invalid_argument("Invalid ASUS Aura effect channel");
    auto result = report(0x35);
    result[2] = std::uint8_t(effectChannel); result[5] = 0xff;
    return result;
}

std::vector<Report> StripReports(int header, const std::vector<Color>& colors)
{
    if (header < 0 || header >= MaxHeaders || colors.empty() || colors.size() > MaxLeds)
        throw std::invalid_argument("Invalid ASUS Aura ARGB frame");
    constexpr std::size_t perReport = 20;
    std::vector<Report> result;
    for (std::size_t start = 0; start < colors.size(); start += perReport) {
        const auto count = std::min(perReport, colors.size() - start);
        auto next = report(0x40);
        // Bit 7 shows the whole strip at once, so only the last report carries it.
        next[2] = std::uint8_t(header | (start + count == colors.size() ? 0x80 : 0));
        next[3] = std::uint8_t(start); next[4] = std::uint8_t(count);
        for (std::size_t i = 0; i < count; ++i) std::copy(colors[start + i].begin(), colors[start + i].end(), next.begin() + std::ptrdiff_t(5 + 3 * i));
        result.push_back(next);
    }
    return result;
}
}
