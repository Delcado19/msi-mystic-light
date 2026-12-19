// SPDX-License-Identifier: GPL-2.0-or-later
// Derived from OpenRGB, see MsiMystic185Protocol.h. Byte map: docs/MSI_MYSTIC_185_PROTOCOL.md.
#include "protocol/MsiMystic185Protocol.h"
#include <algorithm>
#include <stdexcept>

namespace MsiMystic185 {
namespace {
void requireHeader(int header)
{
    if (header != 0 && header != 1) throw std::invalid_argument("Unknown MSI ARGB header");
}
}

Settings SessionSettings(Settings s)
{
    s[184] = 0; // 1 would write the settings to the board's flash
    // The firmware reports the Corsair device count (bits 2-7) one too high; MSI subtracts it after each read.
    if (s[62] >= 4) s[62] = std::uint8_t(s[62] - 4);
    // MSI's own limits before every write of this report.
    for (const int count : {41, 52}) if (s[count] > 200) s[count] = 100;
    if (((s[62] >> 2) + 1) * s[63] > 240 || (s[63] > 200 && s[53] != 0x25)) { s[62] = 5 << 2; s[63] = 12; }
    return s;
}

void EnableStrip(Settings& s, int header)
{
    requireHeader(header);
    const int record = header == 0 ? 31 : 42;
    s[record] = 0x25;                                                 // per-LED mode
    s[record + 4] = std::uint8_t((s[record + 4] & 0x80) | 0x29);      // full brightness, medium speed
    s[record + 8] |= 0x80;                                            // own colors, not rainbow
    s[record + 10] = std::uint8_t(MaxLeds);
    // MSI's per-LED switch: JRGB and JPIPE follow the onboard zone, the ARGB and Corsair headers do not.
    s[78] |= 0x80;
    s[82] = std::uint8_t((s[82] & ~0x0e) | 0x31);
}

Strip StripReport(int header, const std::vector<Color>& colors)
{
    requireHeader(header);
    if (colors.empty() || colors.size() > std::size_t(MaxLeds)) throw std::invalid_argument("Invalid MSI LED count");
    Strip report{}; // LEDs behind the strip stay off
    report[0] = 0x53; report[1] = 0x25; report[2] = 0x04; report[3] = std::uint8_t(header);
    auto out = report.begin() + 5;
    for (const auto& color : colors) out = std::copy(color.begin(), color.end(), out);
    return report;
}
}
