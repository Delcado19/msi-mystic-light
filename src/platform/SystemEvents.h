#pragma once
#include <QObject>
#include <QStringList>
#include <functional>

// Tells the program about plugged or unplugged HID devices and about the end of standby, on the caller's thread, until
// owner is destroyed. One implementation per operating system, chosen by CMake. On Windows main.cpp's native event
// filters already do this, so that implementation is empty.
void watchSystemEvents(QObject* owner, std::function<void()> devicesChanged, std::function<void()> resumed);

// Linux only (declared for the test): one line per HID device below /sys/class/hidraw, different after every replug.
QStringList hidrawDevices(const QString& sysClassFolder);
