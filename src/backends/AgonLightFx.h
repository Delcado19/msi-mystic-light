// SPDX-License-Identifier: GPL-2.0-or-later
// AOC AGON3 AG276QZD2 rear light ("Light FX", ENE controller on WinUSB interface MI_00, USB 05F6:AC37).
// Protocol from a static analysis of the owner's AOC G-Menu, docs/AOC_AGON_LIGHTFX_PROTOCOL.md (2026-12-06).
// Never tested on the real monitor: its profile is "untested", so nothing is sent before the owner opts in.
#pragma once
#include "modules/IDriverModule.h"
#include <QByteArray>
#include <QStringList>
#include <functional>
#include <memory>

class AgonLightFx {
public:
    // One vendor register write: control transfer 0x40/0x80, wValue = register >> 16, wIndex = register & 0xFFFF.
    using Write = std::function<bool(quint32 reg, const QByteArray& data)>;
    using Sleep = std::function<void(int milliseconds)>;
    static constexpr const char* kChannel = "AgonLightFx";
    static constexpr const char* kEndpoint = "winusb://05f6:ac37";
    AgonLightFx(Write write, Sleep sleep) : write_(std::move(write)), sleep_(std::move(sleep)) {}
    // G-Menu's Type1 sequences, with its 100 ms after every write. Deviation from G-Menu: it re-enters before
    // every frame and runs EneEc's Ec_Init first; we enter once and skip Ec_Init (no trim load).
    bool enterSoftwareMode();
    bool leaveSoftwareMode(); // hands the light back to the monitor's own effects
    // Mode 0 (full light), no rainbow, brightness 3 (G-Menu's maximum), speed 3, colour, tick, end byte 0x8E.
    static QByteArray frame(RgbColor color, quint16 tick);
    bool pushColor(RgbColor color, quint16 tick) { return write_(kFrameRegister, frame(color, tick)); }
    static constexpr quint32 kFrameRegister = 0xE9E0;
private:
    bool sequence(const QVector<QPair<quint32, quint8>>& writes);
    Write write_; Sleep sleep_;
};

// Device interface paths of present AGON Light FX interfaces. Lists Windows' device interfaces only; opens nothing.
QStringList agonLightFxInterfacePaths();

// The WinUSB endpoint: opens the interface like G-Menu's EneEc.dll (read/write, exclusive, overlapped), enters
// software mode, and leaves it again in close(). Exclusive: it fails while G-Menu holds the monitor.
class AgonLightFxDevice {
public:
    ~AgonLightFxDevice() { close(); }
    bool open();
    void close();
    bool pushColors(const QVector<RgbColor>& colors);
    QString error() const { return error_; }
private:
    struct Handles;
    std::shared_ptr<Handles> handles_;
    std::unique_ptr<AgonLightFx> protocol_;
    QString error_;
};
