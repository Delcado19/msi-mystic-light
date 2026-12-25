// SPDX-License-Identifier: GPL-2.0-or-later
#include "PawnIoRam.h"
#include "RamBus.h"
#include <algorithm>
#include <QMutex>
#include <QMutexLocker>
#include <QDebug>

namespace {
QMutex cacheMutex;
QVector<int> verifiedAddresses;
QString discoveryError;
}
struct PawnIoRam::Impl {
    std::unique_ptr<RamBus> bus=createRamBus();
    RamFrameCache frame;
    int address=0;
    bool ready=false, sent=false;
};
PawnIoRam::PawnIoRam():impl_(std::make_unique<Impl>()) {}
PawnIoRam::~PawnIoRam()=default;
QString PawnIoRam::error() const {return impl_->bus->error;}
bool PawnIoRam::temporarilyUnavailable() const {return impl_->bus->temporaryFailure;}
bool PawnIoRam::runtimeAvailable(QString* error) {return ramBusAvailable(error);}
bool PawnIoRam::open(int address) {
    if(address!=0x71 && address!=0x73) {impl_->bus->error="Unsupported RAM address";return false;}
    if(impl_->ready)return false;
    impl_=std::make_unique<Impl>(); // A failed open must not retain handles across retries.
    auto& bus=*impl_->bus;impl_->address=address;
    if(!ramBusAvailable(&bus.error) || !bus.open(address))return false;
    impl_->ready=bus.onPrimary([](auto& protocol) {return protocol.verify();});
    if(!impl_->ready && bus.error.isEmpty())bus.error="RAM identity rejected: expected ENE AUDA0-E6K5-0101 with 8 LEDs";
    if(impl_->ready)qInfo().noquote()<<QString("RAM 0x%1: ENE identity verified").arg(address,2,16,QLatin1Char('0'));
    return impl_->ready;
}
bool PawnIoRam::pushColors(const QVector<RgbColor>& colors) {
    if(!impl_->ready || colors.size()!=8)return false;
    const auto now=std::chrono::steady_clock::now();const auto* previous=impl_->frame.previous(now);
    if(previous && std::equal(colors.cbegin(),colors.cend(),previous->cbegin(),[](const auto& a,const auto& b){return a.r==b.r && a.g==b.g && a.b==b.b;}))return true; // No bus access at all.
    const bool success=impl_->bus->onPrimary([&](auto& protocol) {
        if(!protocol.pushColors(colors,previous))return false;
        return impl_->sent || protocol.verifyDirectColors(colors,&impl_->bus->error);
    });
    if(!success) {
        impl_->frame.failed();
        if(impl_->bus->error.isEmpty())impl_->bus->error="RAM direct frame transfer failed";
        qWarning().noquote()<<QString("RAM 0x%1: %2").arg(impl_->address,2,16,QLatin1Char('0')).arg(impl_->bus->error);
        return false;
    }
    impl_->frame.sent(colors,now);
    if(!impl_->sent) {
        QByteArray rgb; for(const auto& c:colors){rgb.append(char(c.r));rgb.append(char(c.g));rgb.append(char(c.b));}
        qInfo().noquote()<<QString("RAM 0x%1: first Canvas frame verified by register readback; RGB=%2")
            .arg(impl_->address,2,16,QLatin1Char('0')).arg(QString::fromLatin1(rgb.toHex()));
        impl_->sent=true;
    }
    return true;
}
QVector<int> reconcilePawnIoRamAddresses(const QVector<int>& previous,const QVector<int>& verified,
                                       const QVector<int>& temporarilyUnavailable)
{
    QVector<int> result;
    for(int address:{0x71,0x73})if(verified.contains(address) ||
        (previous.contains(address) && temporarilyUnavailable.contains(address)))result.append(address);
    return result;
}
QVector<int> scanPawnIoRam(bool activeProbe) {
    if(!activeProbe) {QMutexLocker lock(&cacheMutex);return verifiedAddresses;}
    QVector<int> result,temporary;QString error;
    if(!PawnIoRam::runtimeAvailable(&error))qWarning().noquote()<<error;
    else for(int address:{0x71,0x73}) {
        PawnIoRam ram;if(ram.open(address))result.append(address);
        else {if(ram.temporarilyUnavailable())temporary.append(address);if(error.isEmpty())error=ram.error();qWarning().noquote()<<QString("RAM probe 0x%1: %2").arg(address,2,16,QLatin1Char('0')).arg(ram.error());}
    }
    QMutexLocker lock(&cacheMutex);
    // A busy discovery scan must not make a healthy RAM worker fail its cached presence check.
    const auto current=reconcilePawnIoRamAddresses(verifiedAddresses,result,temporary);
    if(current!=result)error+="; retaining previously verified RAM presence until the next probe";
    verifiedAddresses=current;discoveryError=error;return current;
}
QString pawnIoRamAdvice() {return ramBusAdvice();}
QString pawnIoRamDiscoveryError() {QMutexLocker lock(&cacheMutex);return discoveryError;}
