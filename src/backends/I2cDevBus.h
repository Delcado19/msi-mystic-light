// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "EneRamProtocol.h"
#include <QString>
#include <functional>
#include <linux/i2c.h>

// Number N of the /dev/i2c-N that is port 0 of the AMD SMBus controller 1022:790b, or -1.
int findRamAdapter(const QString& i2cDevices);
struct I2cTransfer { quint8 direction=0,command=0; int size=0; i2c_smbus_data data{}; };
// Only the four transfers EneRamProtocol makes, only to 0x71 and 0x73; everything else is refused.
bool toI2cTransfer(const EneRamProtocol::Input& in,I2cTransfer& out);
enum class LockResult { Locked, Busy, Failed };
// Runs the operation while this file descriptor holds the exclusive lock; waits up to 250 ms for it like the Windows path.
LockResult withBusLock(int file,const std::function<void()>& operation);
