// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "EneRamProtocol.h"
#include <memory>

// The two ENE RAM modules, on every operating system (RamBus.h does the bus access). The name and the "pawnio://"
// endpoints date from the Windows-only version; projects store the endpoints, so they stay the same on Linux.
class PawnIoRam {
public:
    PawnIoRam();
    ~PawnIoRam();
    PawnIoRam(const PawnIoRam&)=delete;
    PawnIoRam& operator=(const PawnIoRam&)=delete;
    static bool runtimeAvailable(QString* error=nullptr);
    bool open(int address);
    bool pushColors(const QVector<RgbColor>& colors);
    QString error() const;
    bool temporarilyUnavailable() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
// Active probing selects ENE read registers, but never changes colors or remaps devices.
// Passive callers only obtain identities verified by an earlier GUI scan.
QVector<int> scanPawnIoRam(bool activeProbe);
QString pawnIoRamDiscoveryError();
// What the user can do about that error on this operating system, or empty.
QString pawnIoRamAdvice();

// Retain historical presence only after a transient bus failure; opening still verifies identity.
QVector<int> reconcilePawnIoRamAddresses(const QVector<int>& previous,const QVector<int>& verified,
                                       const QVector<int>& temporarilyUnavailable);
