#include "SystemEvents.h"
#include <QDir>
#include <QFileInfo>
#include <QTimer>
#include <ctime>

namespace {
// Time spent in standby since boot: CLOCK_BOOTTIME keeps running there, CLOCK_MONOTONIC stands still.
qint64 standbyMilliseconds()
{
    const auto read = [](clockid_t clock) { timespec time{}; clock_gettime(clock, &time); return qint64(time.tv_sec) * 1000 + time.tv_nsec / 1000000; };
    const auto monotonic = read(CLOCK_MONOTONIC);
    return read(CLOCK_BOOTTIME) - monotonic;
}
}

QStringList hidrawDevices(const QString& sysClassFolder)
{
    QStringList devices;
    // The link target names the HID instance, whose number grows with every connection; hidrawN alone is reused.
    for (const auto& entry : QDir(sysClassFolder).entryInfoList({"hidraw*"}, QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot))
        devices.append(entry.fileName() + ' ' + entry.symLinkTarget());
    return devices;
}

// Polling needs neither D-Bus nor libudev and reads only the kernel's own list; no device is opened.
void watchSystemEvents(QObject* owner, std::function<void()> devicesChanged, std::function<void()> resumed)
{
    auto* timer = new QTimer(owner);
    QObject::connect(timer, &QTimer::timeout, owner, [owner, devicesChanged = std::move(devicesChanged), resumed = std::move(resumed),
        devices = hidrawDevices("/sys/class/hidraw"), standby = standbyMilliseconds()]() mutable {
        if (const auto now = hidrawDevices("/sys/class/hidraw"); now != devices) { devices = now; devicesChanged(); }
        if (const auto now = standbyMilliseconds(); now - standby > 500) {
            standby = now; QTimer::singleShot(3000, owner, resumed); // USB devices need a moment, as on Windows.
        }
    });
    timer->start(2000);
}
