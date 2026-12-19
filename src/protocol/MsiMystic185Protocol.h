// SPDX-License-Identifier: GPL-2.0-or-later
// Derived from OpenRGB's MSIMotherboard185Controller (T-bond, Adam Honse; direct mode after Aleksandr
// Garashchenko's mystic-why), revision c1274327. The order and limits follow facts read from MSI's own
// software; no MSI or SignalRGB code is copied. Sources and scope: docs/MSI_MYSTIC_185_PROTOCOL.md.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace MsiMystic185 {
using Settings = std::array<std::uint8_t, 185>; // Feature report 0x52
using Strip = std::array<std::uint8_t, 725>;    // Feature report 0x53
using Color = std::array<std::uint8_t, 3>;      // R, G, B
// Inside every source's limit: MSI resets a JRAINBOW2 count above 200, SignalRGB stops at 120.
constexpr int MaxLeds = 120;

// Turns a settings report that was just read into the base of a new one: never saved, and without the
// Corsair count the firmware adds on every read.
Settings SessionSettings(Settings read);
// Switches one ARGB header (0 or 1) to per-LED colors. Throws std::invalid_argument for other headers.
void EnableStrip(Settings& settings, int header);
// Per-LED colors of one header. Throws for other headers or counts outside 1..MaxLeds.
Strip StripReport(int header, const std::vector<Color>& colors);
}
