// SPDX-License-Identifier: GPL-2.0-or-later
#include "AgonLightFx.h"
#include <QDebug>
#include <QThread>
#ifdef Q_OS_WIN
#include <windows.h>
#include <setupapi.h>
#include <winusb.h>
#endif

bool AgonLightFx::sequence(const QVector<QPair<quint32, quint8>>& writes)
{
    for(const auto& [reg, value] : writes) {
        if(!write_(reg, QByteArray(1, char(value)))) return false;
        sleep_(100); // G-Menu's pause after every register write
    }
    return true;
}

bool AgonLightFx::enterSoftwareMode()
{
    return sequence({{0x0023, 0x00}, {0xE021, 0x10}, {0xE031, 0x10}, {0xE02F, 0x01}, {0xE03F, 0x01}});
}

bool AgonLightFx::leaveSoftwareMode()
{
    return sequence({{0xE021, 0x00}, {0xE031, 0x00}, {0xE02F, 0x01}, {0xE03F, 0x01}, {0x0023, 0x04}});
}

QByteArray AgonLightFx::frame(RgbColor color, quint16 tick)
{
    QByteArray bytes(10, '\0');
    bytes[2] = 3; bytes[3] = 3;
    bytes[4] = char(color.r); bytes[5] = char(color.g); bytes[6] = char(color.b);
    bytes[7] = char(tick & 0xFF); bytes[8] = char(tick >> 8);
    bytes[9] = char(0x8E);
    return bytes;
}

#ifdef Q_OS_WIN
namespace {
// Device interface GUID of the monitor's MI_00 (registry "DeviceInterfaceGUIDs"); EneEc.dll searches the same one.
const GUID agonInterface = {0x6987B675, 0x8CBC, 0x4BD3, {0xA5, 0x57, 0xC6, 0x27, 0xCE, 0xA2, 0x23, 0xDC}};
}

QStringList agonLightFxInterfacePaths()
{
    QStringList paths;
    const HDEVINFO set = SetupDiGetClassDevsW(&agonInterface, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if(set == INVALID_HANDLE_VALUE) return paths;
    SP_DEVICE_INTERFACE_DATA data{}; data.cbSize = sizeof(data);
    for(DWORD index = 0; SetupDiEnumDeviceInterfaces(set, nullptr, &agonInterface, index, &data); ++index) {
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(set, &data, nullptr, 0, &size, nullptr);
        if(size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        QByteArray buffer(int(size), '\0');
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if(!SetupDiGetDeviceInterfaceDetailW(set, &data, detail, size, nullptr, nullptr)) continue;
        const auto path = QString::fromWCharArray(detail->DevicePath);
        if(path.contains("vid_05f6&pid_ac37", Qt::CaseInsensitive)) paths.append(path);
    }
    SetupDiDestroyDeviceInfoList(set);
    return paths;
}

struct AgonLightFxDevice::Handles {
    HANDLE file = INVALID_HANDLE_VALUE;
    WINUSB_INTERFACE_HANDLE usb = nullptr;
    ~Handles() { if(usb) WinUsb_Free(usb); if(file != INVALID_HANDLE_VALUE) CloseHandle(file); }
};

bool AgonLightFxDevice::open()
{
    close();
    const auto paths = agonLightFxInterfacePaths();
    if(paths.size() != 1) { error_ = paths.isEmpty() ? "AOC AGON Light FX not found" : "More than one AOC AGON Light FX found"; return false; }
    auto handles = std::make_shared<Handles>();
    handles->file = CreateFileW(reinterpret_cast<LPCWSTR>(paths.front().utf16()), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
    if(handles->file == INVALID_HANDLE_VALUE) {
        const auto code = GetLastError();
        // Exclusive like G-Menu: while G-Menu runs it holds the interface (it was running on the owner's PC, 2026-12-06).
        error_ = code == ERROR_ACCESS_DENIED || code == ERROR_SHARING_VIOLATION
            ? "AOC AGON Light FX is in use by another program (close AOC G-Menu)"
            : QString("AOC AGON Light FX could not be opened (error %1)").arg(code);
        return false;
    }
    if(!WinUsb_Initialize(handles->file, &handles->usb)) {
        handles->usb = nullptr; error_ = QString("WinUSB initialisation failed (error %1)").arg(GetLastError()); return false;
    }
    const std::weak_ptr<Handles> weak = handles;
    auto protocol = std::make_unique<AgonLightFx>(
        [weak](quint32 reg, const QByteArray& data) {
            const auto h = weak.lock(); if(!h) return false;
            WINUSB_SETUP_PACKET setup{0x40, 0x80, USHORT(reg >> 16), USHORT(reg & 0xFFFF), USHORT(data.size())};
            ULONG sent = 0;
            return WinUsb_ControlTransfer(h->usb, setup, reinterpret_cast<PUCHAR>(const_cast<char*>(data.constData())),
                ULONG(data.size()), &sent, nullptr) && sent == ULONG(data.size());
        },
        [](int milliseconds) { QThread::msleep(milliseconds); });
    handles_ = handles;
    if(!protocol->enterSoftwareMode()) {
        error_ = QString("AOC AGON Light FX rejected software mode (error %1)").arg(GetLastError()); handles_.reset(); return false;
    }
    protocol_ = std::move(protocol);
    qInfo() << "Monitor: AOC AGON Light FX in software mode";
    return true;
}

void AgonLightFxDevice::close()
{
    if(protocol_ && handles_ && !protocol_->leaveSoftwareMode()) qWarning() << "Monitor: AOC AGON Light FX did not accept leaving software mode";
    protocol_.reset(); handles_.reset();
}

bool AgonLightFxDevice::pushColors(const QVector<RgbColor>& colors)
{
    if(!protocol_ || colors.size() != 1) return false;
    if(protocol_->pushColor(colors.front(), quint16(GetTickCount() & 0xFFFF))) return true;
    error_ = QString("AOC AGON Light FX write failed (error %1)").arg(GetLastError());
    return false;
}
#else
QStringList agonLightFxInterfacePaths() { return {}; }
struct AgonLightFxDevice::Handles {};
bool AgonLightFxDevice::open() { error_ = "WinUSB is Windows only"; return false; }
void AgonLightFxDevice::close() { protocol_.reset(); handles_.reset(); }
bool AgonLightFxDevice::pushColors(const QVector<RgbColor>&) { return false; }
#endif
