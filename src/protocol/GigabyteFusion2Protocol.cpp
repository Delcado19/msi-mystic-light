// SPDX-License-Identifier: GPL-2.0-or-later
// Protocol logic derived from OpenRGB (https://openrgb.org), GPL-2.0-or-later,
// GigabyteRGBFusion2USBController.cpp/.h, c1274327, by jackun and megadjc.
// Reimplemented and narrowed to calibration reads, CC32 and strip colors;
// see GigabyteFusion2Protocol.h and docs/GIGABYTE_FUSION2_USB.md for provenance.
#include "protocol/GigabyteFusion2Protocol.h"
#include <algorithm>
#include <stdexcept>

namespace GigabyteFusion2 {
namespace {
std::array<std::uint8_t, 3> colorOffsets(std::uint32_t calibration)
{
    const std::array<std::uint8_t, 3> offsets{{std::uint8_t(calibration >> 16),
        std::uint8_t(calibration >> 8), std::uint8_t(calibration)}};
    // Zero means OFF, not RGB; malformed indexes would otherwise overwrite report fields.
    if ((calibration >> 24) != 0 || offsets[0] > 2 || offsets[1] > 2 || offsets[2] > 2 ||
        offsets[0] == offsets[1] || offsets[0] == offsets[2] || offsets[1] == offsets[2])
        throw std::invalid_argument("Invalid Gigabyte header calibration");
    return offsets;
}
}

Report CalibrationRequest(bool extra)
{
    Report report{}; report[0] = 0xcc; report[1] = extra ? 0x61 : 0x60; return report;
}

Report DirectModeReport(std::uint8_t mask)
{
    if (mask == 0 || (mask & ~0x1b) != 0) throw std::invalid_argument("Unknown Gigabyte direct-mode bits");
    Report report{}; report[0] = 0xcc; report[1] = 0x32; report[2] = mask; return report;
}

std::uint32_t HeaderCalibration(const Report& info, int header)
{
    if (info[0] != 0xcc || header < 0 || header > 3)
        throw std::invalid_argument("Invalid Gigabyte calibration response/header");
    const int offset = header < 2 ? 44 + header * 4 : 4 + (header - 2) * 4;
    std::uint32_t calibration = 0;
    for (int byte = 0; byte < 4; ++byte) calibration |= std::uint32_t(info[offset + byte]) << (8 * byte);
    colorOffsets(calibration);
    return calibration;
}

std::vector<Report> StripReports(std::uint8_t command, const std::vector<Color>& colors,
    std::uint32_t calibration)
{
    if (std::find(HeaderCommands.begin(), HeaderCommands.end(), command) == HeaderCommands.end() || colors.empty() || colors.size() > MaxLeds)
        throw std::invalid_argument("Invalid Gigabyte strip command/count");
    const auto offsets = colorOffsets(calibration);
    std::vector<Report> reports;
    reports.reserve((colors.size() + 18) / 19);
    for (std::size_t first = 0; first < colors.size(); first += 19) {
        const auto count = std::min(std::size_t{19}, colors.size() - first);
        Report report{};
        report[0] = 0xcc; report[1] = command;
        report[2] = std::uint8_t(first * 3); report[3] = std::uint8_t((first * 3) >> 8);
        report[4] = std::uint8_t(count * 3);
        // The calibration names the payload position of each component (OpenRGB SetStripColors).
        for (std::size_t led = 0; led < count; ++led)
            for (std::size_t color = 0; color < 3; ++color)
                report[5 + led * 3 + offsets[color]] = colors[first + led][color];
        reports.push_back(report);
    }
    return reports;
}
}
