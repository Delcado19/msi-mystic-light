#include "hid/HidApiDevice.h"
#include "platform/DeviceInventory.h"
#include "platform/SystemEvents.h"
#include <QDir>
#include <QTemporaryDir>
#include <QtTest>
#include <thread>
#include <vector>

// Linux only, with the real hidapi. No device is opened: the path does not exist and enumeration reads sysfs.
class LinuxSystemTest : public QObject {
    Q_OBJECT
private slots:
    void failingHidCallsFromManyThreads() {
        // Without HidApiLock this freed hidapi's global error text twice.
        std::vector<std::thread> threads;
        for (int i = 0; i < 8; ++i) threads.emplace_back([] {
            for (int round = 0; round < 2000; ++round) { HidApiDevice device; (void)device.openPath("/dev/lighting-studio-does-not-exist"); }
            for (int round = 0; round < 20; ++round) (void)HidApiDevice::enumerate(0xffff, 0xffff);
        });
        for (auto& thread : threads) thread.join();
    }
    void replugIsNoticedEvenWithTheSameNumber() {
        QTemporaryDir root; const auto sys = root.filePath("class");
        QVERIFY(QDir().mkpath(sys)); QVERIFY(hidrawDevices(sys).isEmpty()); QVERIFY(hidrawDevices(root.filePath("missing")).isEmpty());
        const auto plug = [&](const QString& instance) {
            const auto target = root.filePath("devices/" + instance + "/hidraw/hidraw3");
            QFile::remove(sys + "/hidraw3");
            return QDir().mkpath(target) && QFile::link(target, sys + "/hidraw3");
        };
        QVERIFY(plug("0003:1E7D:2E27.0005")); const auto first = hidrawDevices(sys); QCOMPARE(first.size(), 1);
        QCOMPARE(hidrawDevices(sys), first);
        QVERIFY(plug("0003:1E7D:2E27.0006")); QVERIFY(hidrawDevices(sys) != first);
    }
    void inventoryListsUsbDevicesAndGraphicsCards() {
        QTemporaryDir root;
        const auto write = [&](const QString& path, const QByteArray& text) {
            const auto full = root.filePath(path); QFile file(full);
            return QDir().mkpath(QFileInfo(full).path()) && file.open(QIODevice::WriteOnly) && file.write(text + '\n') > 0;
        };
        const QString usb = "bus/usb/devices/", pci = "bus/pci/devices/";
        QVERIFY(write(usb + "1-2/idVendor", "1b1c") && write(usb + "1-2/idProduct", "0c10") && write(usb + "1-2/bDeviceClass", "00")
            && write(usb + "1-2/manufacturer", "Corsair") && write(usb + "1-2/product", "Commander PRO") && write(usb + "1-2/serial", "SECRET"));
        QVERIFY(write(usb + "1-1/idVendor", "05e3") && write(usb + "1-1/idProduct", "0608") && write(usb + "1-1/bDeviceClass", "09")); // hub
        QVERIFY(write(usb + "1-2:1.0/bInterfaceClass", "03")); // interface of 1-2
        QVERIFY(write(pci + "0000:01:00.0/class", "0x030000") && write(pci + "0000:01:00.0/vendor", "0x10de") && write(pci + "0000:01:00.0/device", "0x2c02")
            && write(pci + "0000:01:00.0/subsystem_vendor", "0x1458") && write(pci + "0000:01:00.0/subsystem_device", "0x4179"));
        QVERIFY(write(pci + "0000:00:14.0/class", "0x0c0500") && write(pci + "0000:00:14.0/vendor", "0x1022")); // SMBus controller
        QVERIFY(write("class/dmi/id/bios_version", "1.A0"));
        const auto found = readSysfs(root.path()); QCOMPARE(found.biosVersion, QString("1.A0")); QCOMPARE(found.devices.size(), 2);
        QCOMPARE(found.devices[0].vendorId, quint16(0x1b1c)); QCOMPARE(found.devices[0].productId, quint16(0x0c10));
        QCOMPARE(found.devices[0].name, QString("Corsair Commander PRO")); // and no serial
        QVERIFY(found.devices[1].bus == InventoryDevice::Bus::Pci); QCOMPARE(found.devices[1].productId, quint16(0x2c02));
        QCOMPARE(found.devices[1].subVendorId, quint16(0x1458)); QCOMPARE(found.devices[1].subProductId, quint16(0x4179));
        QVERIFY(readSysfs(root.filePath("missing")).devices.isEmpty());
    }
};
QTEST_GUILESS_MAIN(LinuxSystemTest)
#include "test_linux_system.moc"
