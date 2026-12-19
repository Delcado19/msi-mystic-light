// SPDX-License-Identifier: GPL-2.0-or-later
// Derived from OpenRGB's AsusAuraUSBController (Martin Hartl, inlart), revision c1274327. The header records follow
// facts read from ASUS's own software; no ASUS or SignalRGB code is copied. Sources: docs/ASUS_AURA_USB_PROTOCOL.md.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace AsusAuraUsb {
using Report = std::array<std::uint8_t, 65>; // Output and input reports, byte 0 = report ID 0xEC
using Color = std::array<std::uint8_t, 3>;   // R, G, B
constexpr int MaxHeaders = 3, MaxLeds = 120, MaxSlots = 16;

struct Config {
    int headers = 0;                        // ARGB headers the controller reports, 1..MaxHeaders
    std::array<int, MaxHeaders> leds{};     // LEDs a header accepts; 0 = not a plain ARGB strip header, never written
    int slotCount = 0, groupCount = 0;            // Entries SlotRequest and GroupRequest answer for, at most MaxSlots
};

Report ConfigRequest();
bool IsConfigReply(const Report& reply);
// ASUS's own lookup of the effect channel: a slot names its owner, a group lists its slots. Group number = effect channel.
Report SlotRequest(int slot);
Report GroupRequest(int group);
bool IsReplyTo(const Report& request, const Report& reply); // For the two requests above
int SlotHeader(const Report& reply);                        // ARGB header that owns the slot, or -1
int GroupSlots(const Report& reply);                        // Bit mask of the slots in a group
bool SlotUsed(const Report& reply);                         // False: ASUS skips the slot and does not count it
// False for controllers whose headers the sources number differently (0, or 4 and more: Polymo panels).
bool ParseConfig(const Report& reply, Config& config);
// Live colors instead of the built-in effect for one effect channel; not the saved or shutdown setting.
Report DirectMode(int effectChannel);
// Live colors of one header. Throws std::invalid_argument for other headers or counts outside 1..MaxLeds.
std::vector<Report> StripReports(int header, const std::vector<Color>& colors);
}
