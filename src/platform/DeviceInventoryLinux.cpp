#include "DeviceInventory.h"
#include <QDir>
#include <QFile>

namespace {
QString text(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
}
quint16 id(const QString& path) { return text(path).toUShort(nullptr, 16); } // "1b1c" (USB) or "0x10de" (PCI)
QStringList entries(const QString& folder)
{
    return QDir(folder).entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot);
}
}

SystemInventory readSysfs(const QString& sysFolder)
{
    SystemInventory result;
    result.biosVendor = text(sysFolder + "/class/dmi/id/bios_vendor");
    result.biosVersion = text(sysFolder + "/class/dmi/id/bios_version");
    const auto usb = sysFolder + "/bus/usb/devices/";
    for (const auto& entry : entries(usb)) {
        const auto folder = usb + entry;
        // Interfaces ("1-2:1.0") have no idVendor; class 09 is a hub.
        const auto vendor = id(folder + "/idVendor");
        if (!vendor || text(folder + "/bDeviceClass") == "09") continue;
        result.devices.append({InventoryDevice::Bus::Usb, vendor, id(folder + "/idProduct"), 0, 0,
            (text(folder + "/manufacturer") + ' ' + text(folder + "/product")).trimmed()});
    }
    const auto pci = sysFolder + "/bus/pci/devices/";
    for (const auto& entry : entries(pci)) {
        const auto folder = pci + entry;
        if (!text(folder + "/class").startsWith("0x03")) continue; // display controllers
        result.devices.append({InventoryDevice::Bus::Pci, id(folder + "/vendor"), id(folder + "/device"),
            id(folder + "/subsystem_vendor"), id(folder + "/subsystem_device"), {}});
    }
    return result;
}

SystemInventory readSystemInventory() { return readSysfs("/sys"); }
