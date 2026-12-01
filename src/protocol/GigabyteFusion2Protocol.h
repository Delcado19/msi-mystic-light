// SPDX-License-Identifier: GPL-2.0-or-later
// Derived from OpenRGB's GigabyteRGBFusion2USBController.cpp/.h, revision
// c1274327 (jackun, megadjc): RefreshHardwareInfo, DecodeCalibrationBuffer,
// SetStripBuiltinEffectState and SetStripColors/PktRGB. Reimplemented for
// Lighting Studio; no SignalRGB code or device-table code is copied.
// Source comparison and deliberately restricted scope: docs/GIGABYTE_FUSION2_USB.md.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace GigabyteFusion2 {
using Report = std::array<std::uint8_t, 64>;
using Color = std::array<std::uint8_t, 3>; // Logical R, G, B.
constexpr int MaxLeds = 120;

// Only the approved read requests and direct-mode bits are constructible.
Report CalibrationRequest(bool extra);
Report DirectModeReport(std::uint8_t mask);
// Throws std::invalid_argument for OFF/malformed calibration or an unknown header.
std::uint32_t HeaderCalibration(const Report& info, int header);
// 19 LEDs per zero-padded feature report; byte offsets are little-endian.
// Throws for unknown commands, invalid calibration, or counts outside 1..120.
std::vector<Report> StripReports(std::uint8_t command, const std::vector<Color>& colors,
    std::uint32_t calibration);
}
