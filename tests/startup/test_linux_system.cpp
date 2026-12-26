#include "hid/HidApiDevice.h"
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
};
QTEST_GUILESS_MAIN(LinuxSystemTest)
#include "test_linux_system.moc"
