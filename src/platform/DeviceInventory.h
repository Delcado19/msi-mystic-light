#pragma once
#include <QByteArray>
#include <QString>
#include <QVector>
#include <optional>

// Hardware the operating system already lists, also without a HID interface: USB devices, graphics cards and memory
// modules. Reads system lists only; no device is opened and nothing is sent, not even over SMBus. Serial numbers,
// instance IDs and user-given names are never copied. One implementation per operating system, chosen by CMake.
struct InventoryDevice {
    enum class Bus { Usb, Pci, Memory };
    Bus bus = Bus::Usb;
    quint16 vendorId = 0, productId = 0;       // zero for memory, which has no such IDs
    quint16 subVendorId = 0, subProductId = 0; // graphics cards only: the card maker and its model
    QString name;
};
struct SystemInventory {
    QVector<InventoryDevice> devices;
    QString biosVendor, biosVersion;
};
SystemInventory readSystemInventory();

// Windows only (declared for the test). First string of a hardware ID list, e.g. USB\VID_1B1C&PID_0C10&REV_0100 or
// PCI\VEN_10DE&DEV_2C02&SUBSYS_41791458&REV_A1. Empty for parts of a composite device (MI_xx) and everything else.
std::optional<InventoryDevice> parseHardwareId(const QString& hardwareId);
// Windows only (declared for the test). Occupied slots from the SMBIOS structure table (type 17).
QVector<InventoryDevice> memoryModules(const QByteArray& smbiosTable);

// Linux only (declared for the test). Memory is missing there: its SMBIOS table is readable by root only.
SystemInventory readSysfs(const QString& sysFolder);
