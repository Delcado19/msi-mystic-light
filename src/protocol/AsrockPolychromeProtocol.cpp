// SPDX-License-Identifier: GPL-2.0-or-later
#include "protocol/AsrockPolychromeProtocol.h"

#include <algorithm>

namespace AsrockPolychrome {
namespace {
Report configRequest(std::uint8_t table)
{
    Report report{};
    report[1] = 0x14; report[3] = table;
    return report;
}
}

Report ActiveZonesRequest() { return configRequest(1); }
Report LedCountRequest() { return configRequest(2); }

std::vector<Report> FrameReports(const Zones& zones, const ZoneColors& colors)
{
    // ASRock announces the sum of all eight counts, including zones the board lacks, and leaves the tail black.
    std::size_t total = 0;
    for (const auto leds : zones.leds) total += leds;
    std::vector<Color> strip;
    for (int zone = 0; zone < ZoneCount; ++zone) {
        if (!zones.has(zone)) continue;
        auto part = colors[std::size_t(zone)];
        part.resize(zones.leds[std::size_t(zone)]);
        strip.insert(strip.end(), part.begin(), part.end());
    }
    strip.resize(total);

    std::vector<Report> reports;
    std::size_t next = 0;
    const auto add = [&](std::uint8_t command, std::size_t offset, std::size_t capacity) {
        Report report{};
        report[1] = 0x10; report[3] = 0xff; report[4] = command;
        if (command == 0xe3) { report[7] = std::uint8_t(total); report[8] = std::uint8_t(total >> 8); }
        for (const auto end = std::min(total, next + capacity); next < end; ++next) {
            report[offset++] = strip[next].r; report[offset++] = strip[next].g; report[offset++] = strip[next].b;
        }
        reports.push_back(report);
    };
    add(0xe3, 9, 18);
    // Exactly 18 LEDs still get one empty E4 report, as in ASRock's loop.
    if (total >= 18) do add(0xe4, 5, 19); while (next < total);
    return reports;
}
}
