// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "EneRamProtocol.h"
#include <QString>
#include <functional>
#include <memory>

// The SMBus port the RAM modules sit on. One implementation per operating system, chosen by CMake:
// PawnIoBus.cpp (Windows, PawnIO driver) and I2cDevBus.cpp (Linux, i2c-dev).
class RamBus {
public:
    virtual ~RamBus()=default;
    virtual bool open(int address)=0;
    // Runs the operation on the primary port; false sets error, and temporaryFailure when the bus was only busy.
    virtual bool onPrimary(const std::function<bool(EneRamProtocol&)>& operation)=0;
    QString error;
    bool temporaryFailure=false;
};
std::unique_ptr<RamBus> createRamBus();
bool ramBusAvailable(QString* error);
// What the user can do about a RAM error on this operating system, or empty.
QString ramBusAdvice();
