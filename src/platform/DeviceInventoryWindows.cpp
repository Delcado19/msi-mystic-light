#include "DeviceInventory.h"
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <windows.h>
#include <initguid.h>
#include <devguid.h>
#include <devpkey.h>
#include <setupapi.h>

namespace {
// REG_SZ, REG_MULTI_SZ and DEVPROP strings alike: UTF-16, parts separated by NUL.
QStringList strings(const QByteArray& data)
{
    return QString::fromWCharArray(reinterpret_cast<const wchar_t*>(data.constData()), data.size() / qsizetype(sizeof(wchar_t)))
        .split(QChar(0), Qt::SkipEmptyParts);
}
QStringList registryProperty(HDEVINFO set, SP_DEVINFO_DATA& device, DWORD property)
{
    DWORD size = 0; SetupDiGetDeviceRegistryPropertyW(set, &device, property, nullptr, nullptr, 0, &size);
    QByteArray data(qsizetype(size), 0);
    if (!size || !SetupDiGetDeviceRegistryPropertyW(set, &device, property, nullptr, reinterpret_cast<BYTE*>(data.data()), size, nullptr)) return {};
    return strings(data);
}
// The product string the device itself reported. Not FriendlyName: a user can put a personal name there.
QString busReportedName(HDEVINFO set, SP_DEVINFO_DATA& device)
{
    DEVPROPTYPE type = 0; DWORD size = 0;
    SetupDiGetDevicePropertyW(set, &device, &DEVPKEY_Device_BusReportedDeviceDesc, &type, nullptr, 0, &size, 0);
    QByteArray data(qsizetype(size), 0);
    if (!size || !SetupDiGetDevicePropertyW(set, &device, &DEVPKEY_Device_BusReportedDeviceDesc, &type, reinterpret_cast<BYTE*>(data.data()), size, nullptr, 0)
        || type != DEVPROP_TYPE_STRING) return {};
    return strings(data).value(0).trimmed();
}
void append(QVector<InventoryDevice>& result, const GUID* deviceClass, const wchar_t* enumerator)
{
    const auto set = SetupDiGetClassDevsW(deviceClass, enumerator, nullptr, DIGCF_PRESENT | (deviceClass ? 0 : DIGCF_ALLCLASSES));
    if (set == INVALID_HANDLE_VALUE) return;
    SP_DEVINFO_DATA device{}; device.cbSize = sizeof(device);
    for (DWORD index = 0; SetupDiEnumDeviceInfo(set, index, &device); ++index) {
        auto entry = parseHardwareId(registryProperty(set, device, SPDRP_HARDWAREID).value(0));
        if (!entry) continue;
        const auto compatible = registryProperty(set, device, SPDRP_COMPATIBLEIDS);
        // Hubs, with the Windows 8+ hub driver (USB\USB20_HUB, USB\USB30_HUB) or by device class.
        static const QRegularExpression hub(R"(^USB\\(USB\d+_HUB|Class_09))", QRegularExpression::CaseInsensitiveOption);
        if (compatible.indexOf(hub) >= 0) continue;
        entry->name = busReportedName(set, device);
        // For a graphics card the bus knows only "VGA controller"; the driver's description names the chip.
        if (entry->name.isEmpty() || entry->bus == InventoryDevice::Bus::Pci) entry->name = registryProperty(set, device, SPDRP_DEVICEDESC).value(0).trimmed();
        result.append(*entry);
    }
    SetupDiDestroyDeviceInfoList(set);
}
}

std::optional<InventoryDevice> parseHardwareId(const QString& hardwareId)
{
    static const QRegularExpression usb(R"(^USB\\VID_([0-9A-F]{4})&PID_([0-9A-F]{4})(?!.*&MI_))", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression pci(R"(^PCI\\VEN_([0-9A-F]{4})&DEV_([0-9A-F]{4})&SUBSYS_([0-9A-F]{4})([0-9A-F]{4}))", QRegularExpression::CaseInsensitiveOption);
    const auto hex = [](const QRegularExpressionMatch& match, int group) { return match.captured(group).toUShort(nullptr, 16); };
    if (const auto match = usb.match(hardwareId); match.hasMatch())
        return InventoryDevice{InventoryDevice::Bus::Usb, hex(match, 1), hex(match, 2), 0, 0, {}};
    if (const auto match = pci.match(hardwareId); match.hasMatch()) // SUBSYS is model first, then maker
        return InventoryDevice{InventoryDevice::Bus::Pci, hex(match, 1), hex(match, 2), hex(match, 4), hex(match, 3), {}};
    return {};
}

QVector<InventoryDevice> memoryModules(const QByteArray& table)
{
    QVector<InventoryDevice> result;
    const auto byte = [&](qsizetype at) { return at < table.size() ? quint8(table[at]) : quint8(0); };
    for (qsizetype start = 0; start + 4 <= table.size();) {
        const int type = byte(start), length = byte(start + 1);
        if (length < 4 || start + length > table.size()) break; // damaged table
        // The strings follow the structure, each ends with NUL, an empty one ends the set.
        QStringList texts; qsizetype at = start + length;
        while (at < table.size() && table[at]) {
            const auto end = table.indexOf('\0', at);
            if (end < 0) return result;
            texts.append(QString::fromLatin1(table.mid(at, end - at)).trimmed()); at = end + 1;
        }
        // Memory device: size 0x0C (0 = empty slot), manufacturer 0x17, part number 0x1A. 0x18 is the serial: never read.
        if (type == 17 && length > 0x1A && (byte(start + 0x0C) || byte(start + 0x0D))) {
            const auto field = [&](int offset) { const int number = byte(start + offset); return number ? texts.value(number - 1) : QString(); };
            const auto name = (field(0x17) + ' ' + field(0x1A)).trimmed();
            result.append({InventoryDevice::Bus::Memory, 0, 0, 0, 0, name.isEmpty() ? QString("Memory module") : name});
        }
        at += texts.isEmpty() ? 2 : 1;
        if (type == 127) break; // end of table
        start = at;
    }
    return result;
}

SystemInventory readSystemInventory()
{
    SystemInventory result;
    const QSettings bios("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\BIOS", QSettings::NativeFormat);
    result.biosVendor = bios.value("BIOSVendor").toString().trimmed(); result.biosVersion = bios.value("BIOSVersion").toString().trimmed();
    append(result.devices, nullptr, L"USB");
    append(result.devices, &GUID_DEVCLASS_DISPLAY, nullptr);
    // Windows' own copy of the SMBIOS table; behind an 8-byte header. The modules themselves are not asked.
    if (const auto size = GetSystemFirmwareTable('RSMB', 0, nullptr, 0); size > 8) {
        QByteArray data(qsizetype(size), 0);
        if (GetSystemFirmwareTable('RSMB', 0, data.data(), size) == size) result.devices += memoryModules(data.mid(8));
    }
    return result;
}
