#include "platform/DeviceInventory.h"
#include <QtTest>

// Windows only. readSystemInventory() reads Windows' own lists of this PC; nothing is opened or sent.
class DeviceInventoryTest : public QObject {
    Q_OBJECT
private slots:
    void hardwareIds() {
        const auto usb = parseHardwareId("USB\\VID_1B1C&PID_0c10&REV_0100"); QVERIFY(usb && usb->bus == InventoryDevice::Bus::Usb);
        QCOMPARE(usb->vendorId, quint16(0x1b1c)); QCOMPARE(usb->productId, quint16(0x0c10));
        const auto card = parseHardwareId("PCI\\VEN_10DE&DEV_2C02&SUBSYS_41791458&REV_A1"); QVERIFY(card && card->bus == InventoryDevice::Bus::Pci);
        QCOMPARE(card->vendorId, quint16(0x10de)); QCOMPARE(card->productId, quint16(0x2c02));
        QCOMPARE(card->subVendorId, quint16(0x1458)); QCOMPARE(card->subProductId, quint16(0x4179));
        // Part of a composite device, root hub, virtual display, nothing.
        for (const auto* id : {"USB\\VID_1B1C&PID_0C10&REV_0100&MI_01", "USB\\ROOT_HUB30&VID1022&PID43FC", "ROOT\\BasicDisplay", ""}) QVERIFY2(!parseHardwareId(id), id);
    }
    void memoryFromSmbios() {
        const auto module = [](char size, const QByteArray& strings) {
            QByteArray entry(0x1B, 0); entry[0] = 17; entry[1] = 0x1B; entry[0x0C] = size;
            entry[0x17] = 1; entry[0x18] = 2; entry[0x1A] = 3; return entry + strings;
        };
        const QByteArray board = QByteArray::fromHex("0204000000") + QByteArray(1, 0); // structure without strings: two NUL
        const auto used = module(24, QByteArray("ADATA\0SECRET\0AX5U6000 \0\0", 24)), empty = module(0, QByteArray("None\0None\0None\0\0", 16));
        const auto end = QByteArray::fromHex("7F0400000000");
        const auto modules = memoryModules(board + used + empty + used + end);
        QCOMPARE(modules.size(), 2); QCOMPARE(modules[0].name, QString("ADATA AX5U6000")); // never the serial number
        QVERIFY(modules[0].bus == InventoryDevice::Bus::Memory);
        const auto table = board + used; // a cut table must not be read past its end
        for (qsizetype size = 0; size < table.size(); ++size) QVERIFY(memoryModules(table.left(size)).size() <= 1);
    }
    void thisComputer() {
        QElapsedTimer timer; timer.start(); const auto found = readSystemInventory(); const auto milliseconds = timer.elapsed();
        for (const auto& device : found.devices) {
            qInfo("%d %04X:%04X/%04X:%04X %s", int(device.bus), device.vendorId, device.productId, device.subVendorId, device.subProductId, qPrintable(device.name));
            QVERIFY(device.bus == InventoryDevice::Bus::Memory || device.vendorId);
            QVERIFY2(!device.name.endsWith(" Hub"), qPrintable(device.name));
        }
        qInfo("%lld ms, BIOS %s", milliseconds, qPrintable(found.biosVersion));
    }
};
QTEST_GUILESS_MAIN(DeviceInventoryTest)
#include "test_device_inventory.moc"
