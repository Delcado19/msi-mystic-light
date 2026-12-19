// SPDX-License-Identifier: GPL-2.0-or-later
// ASRock Polychrome USB (26CE:01A2) live colors. Derived from OpenRGB's GPL-2.0-or-later
// ASRockPolychromeUSBController (written by reading it, not copied) and corrected by static analysis of ASRock's own
// PolychromeRGB 2.0.223, which wins where they differ. Evidence, differences and limits:
// docs/ASROCK_POLYCHROME_USB_PROTOCOL.md.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace AsrockPolychrome {
constexpr int ZoneCount = 8;
constexpr int MaxZoneLeds = 120; // ASRock's own per-zone color buffer
using Report = std::array<std::uint8_t, 65>; // Byte 0 is the (unused) report ID.
struct Color {
    std::uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b; }
};
struct Zones {
    std::array<std::uint8_t, ZoneCount> leds{}; // As reported, also for zones the board does not have
    std::uint8_t active = 0;                    // Bit per zone
    bool has(int zone) const { return (active >> zone & 1) && leds[std::size_t(zone)] > 0; }
};
using ZoneColors = std::array<std::vector<Color>, ZoneCount>;

Report ActiveZonesRequest();
Report LedCountRequest();
// One frame always covers the whole board: the active zones back to back, missing colors black.
std::vector<Report> FrameReports(const Zones& zones, const ZoneColors& colors);
}
