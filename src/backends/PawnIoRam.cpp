// SPDX-License-Identifier: GPL-2.0-or-later
#include "PawnIoRam.h"
#include <QCoreApplication>
#include <algorithm>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QLibrary>
#include <QMutex>
#include <QMutexLocker>
#include <QDebug>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
namespace {
constexpr auto ramUnavailable="RAM requires the official PawnIO 2.x installation from https://pawnio.eu";
constexpr auto ramAdvice="Install PawnIO 2.x (https://pawnio.eu) if missing, run Lighting Studio as administrator, then use Hardware > Refresh.";
}
#else
// PawnIO is a Windows driver; never tell users of other systems to install it (owner test on CachyOS 2026-12-25).
namespace {
constexpr auto ramUnavailable="RAM lighting is not available on this operating system yet.";
constexpr auto ramAdvice="";
}
#endif

namespace {
QString libraryPath() {
    // Official PawnIO installs here; never load a driver DLL from PATH or the working directory.
    // Audit 2026-11-14: the folder comes from Windows, not from ProgramW6432/ProgramFiles variables,
    // which an elevated portable process may inherit from a manipulated environment.
#ifdef Q_OS_WIN
    PWSTR folder=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles,0,nullptr,&folder))) {CoTaskMemFree(folder);return {};}
    const auto programFiles=QString::fromWCharArray(folder);CoTaskMemFree(folder);
    return QDir(programFiles).filePath("PawnIO/PawnIOLib.dll");
#else
    return {};
#endif
}
QMutex cacheMutex;
QVector<int> verifiedAddresses;
QString discoveryError;
}
struct PawnIoRam::Impl {
    QLibrary library{libraryPath()};
    QString error;
    int address=0;
    bool ready=false, sent=false, temporaryFailure=false;
#ifdef Q_OS_WIN
    using Open=HRESULT(WINAPI*)(HANDLE*);
    using Load=HRESULT(WINAPI*)(HANDLE,const unsigned char*,SIZE_T);
    using Execute=HRESULT(WINAPI*)(HANDLE,const char*,const ULONG64*,SIZE_T,ULONG64*,SIZE_T,SIZE_T*);
    using Close=HRESULT(WINAPI*)(HANDLE);
    Execute execute=nullptr; Close close=nullptr; HANDLE handle=nullptr,mutex=nullptr;
    RamFrameCache frame;
    ~Impl() { if(handle && close)close(handle);if(mutex)CloseHandle(mutex); }
    bool call(const char* name,const quint64* in,size_t count,quint64* out,size_t capacity,size_t expected) {
        SIZE_T returned=0;
        const auto status=execute(handle,name,in,count,out,capacity,&returned);
        if(FAILED(status) || returned!=expected) {
            temporaryFailure=FAILED(status) && (status==HRESULT_FROM_WIN32(ERROR_BUSY) ||
                status==HRESULT_FROM_WIN32(ERROR_TIMEOUT) || status==HRESULT_FROM_WIN32(ERROR_SEM_TIMEOUT));
            error=QString("PawnIO %1 failed (0x%2, returned %3/%4)").arg(name).arg(quint32(status),8,16,QLatin1Char('0')).arg(returned).arg(expected);
            return false;
        }
        return true;
    }
    bool locked(const std::function<bool()>& operation) {
        temporaryFailure=false;
        const auto wait=WaitForSingleObject(mutex,250);
        if(wait==WAIT_TIMEOUT) {temporaryFailure=true;error="SMBus lock timed out after 250 ms; another controller may be using the bus";return false;}
        if(wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED) {error=QString("SMBus lock wait failed (Windows error %1)").arg(GetLastError());return false;}
        struct Release {HANDLE handle;~Release(){ReleaseMutex(handle);}} release{mutex};
        return operation();
    }
    bool onPrimary(const std::function<bool(EneRamProtocol&)>& operation) {
        return locked([&] {
            quint64 primary=0,previous=0;
            if(!call("ioctl_piix4_port_sel",&primary,1,&previous,1,1))return false;
            EneRamProtocol protocol(address,[&](const auto& in,auto& out) {
                // Simple reads return one cell; block/byte writes return none.
                const size_t count=in[1]==1 ? 1 : 0;
                return call("ioctl_smbus_xfer",in.data(),in.size(),out.data(),count,count);
            });
            const bool result=operation(protocol);
            // A failed restore attempt must not replace the operation's own error and transient flag.
            const bool transient=temporaryFailure;const auto operationError=error;
            // Another SMBus user expects its port back; one retry covers a transient controller busy state.
            const bool restored=call("ioctl_piix4_port_sel",&previous,1,&primary,1,1) || call("ioctl_piix4_port_sel",&previous,1,&primary,1,1);
            if(!result){temporaryFailure=transient;error=operationError;}
            return result && restored;
        });
    }
#endif
};
PawnIoRam::PawnIoRam():impl_(std::make_unique<Impl>()) {}
PawnIoRam::~PawnIoRam()=default;
QString PawnIoRam::error() const {return impl_->error;}
bool PawnIoRam::temporarilyUnavailable() const {return impl_->temporaryFailure;}
bool PawnIoRam::runtimeAvailable(QString* error) {
#ifdef Q_OS_WIN
    QLibrary library(libraryPath());
    using Version=HRESULT(WINAPI*)(ULONG*);
    const auto version=reinterpret_cast<Version>(library.resolve("pawnio_version"));
    ULONG value=0;
    if(version && SUCCEEDED(version(&value)) && (value>>16)==2) {if(error)error->clear();return true;}
#endif
    if(error)*error=ramUnavailable;
    return false;
}
bool PawnIoRam::open(int address) {
    if(address!=0x71 && address!=0x73) {impl_->error="Unsupported RAM address";return false;}
    if(impl_->ready)return false;
    impl_=std::make_unique<Impl>(); // A failed open must not retain handles across retries.
    if(!runtimeAvailable(&impl_->error))return false;
#ifdef Q_OS_WIN
    auto& p=*impl_;p.address=address;
    const auto open=reinterpret_cast<Impl::Open>(p.library.resolve("pawnio_open"));
    const auto load=reinterpret_cast<Impl::Load>(p.library.resolve("pawnio_load"));
    p.execute=reinterpret_cast<Impl::Execute>(p.library.resolve("pawnio_execute"));
    p.close=reinterpret_cast<Impl::Close>(p.library.resolve("pawnio_close"));
    if(!open || !load || !p.execute || !p.close) {p.error="PawnIO library is missing required entry points";return false;}
    QFile module(QCoreApplication::applicationDirPath()+"/third_party/pawnio/SmbusPIIX4.bin");
    if(!module.open(QIODevice::ReadOnly) || module.size()!=42404) {p.error="Signed AMD SMBus module is missing";return false;}
    const auto blob=module.readAll();
    if(QCryptographicHash::hash(blob,QCryptographicHash::Sha256).toHex()!="91f9b4b1c39e3d399ce48477a89d8f6bd3e58a2241064a4daec3a1513dff56e5") {
        p.error="AMD SMBus module integrity check failed";return false;
    }
    // A foreign service can grant synchronization but deny MUTEX_ALL_ACCESS; never loosen its ACL.
    p.mutex=CreateMutexExW(nullptr,L"Global\\Access_SMBUS.HTP.Method",0,SYNCHRONIZE|MUTEX_MODIFY_STATE);
    if(!p.mutex) {p.error=QString("Cannot open the shared SMBus lock (Windows error %1)").arg(GetLastError());return false;}
    if(!p.locked([&] {
        const auto status=open(&p.handle);
        if(FAILED(status)) {p.error=QString("Cannot open PawnIO (0x%1); verify driver installation and access permissions").arg(quint32(status),8,16,QLatin1Char('0'));return false;}
        const auto loaded=load(p.handle,reinterpret_cast<const unsigned char*>(blob.constData()),blob.size());
        if(FAILED(loaded)) {p.error=QString("Signed PawnIO AMD module rejected or chipset unsupported (0x%1)").arg(quint32(loaded),8,16,QLatin1Char('0'));return false;}
        std::array<quint64,3> identity{};
        if(!p.call("ioctl_identity",nullptr,0,identity.data(),3,3))return false;
        if((identity[2]&0xffffffff)!=0x790b1022) {p.error="Unsupported AMD SMBus controller";return false;}
        return true;
    }))return false;
    p.ready=p.onPrimary([](auto& protocol) {return protocol.verify();});
    if(!p.ready && p.error.isEmpty())p.error="RAM identity rejected: expected ENE AUDA0-E6K5-0101 with 8 LEDs";
    if(p.ready)qInfo().noquote()<<QString("RAM 0x%1: ENE identity verified via PawnIO").arg(address,2,16,QLatin1Char('0'));
    return p.ready;
#else
    return false;
#endif
}
bool PawnIoRam::pushColors(const QVector<RgbColor>& colors) {
#ifdef Q_OS_WIN
    if(!impl_->ready || colors.size()!=8)return false;
    const auto now=std::chrono::steady_clock::now();const auto* previous=impl_->frame.previous(now);
    if(previous && std::equal(colors.cbegin(),colors.cend(),previous->cbegin(),[](const auto& a,const auto& b){return a.r==b.r && a.g==b.g && a.b==b.b;}))return true; // No bus access at all.
    const bool success=impl_->onPrimary([&](auto& protocol) {
        if(!protocol.pushColors(colors,previous))return false;
        return impl_->sent || protocol.verifyDirectColors(colors,&impl_->error);
    });
    if(!success) {
        impl_->frame.failed();
        if(impl_->error.isEmpty())impl_->error="RAM direct frame transfer failed";
        qWarning().noquote()<<QString("RAM 0x%1: %2").arg(impl_->address,2,16,QLatin1Char('0')).arg(impl_->error);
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
#else
    Q_UNUSED(colors);return false;
#endif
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
QString pawnIoRamAdvice() {return QString::fromLatin1(ramAdvice);}
QString pawnIoRamDiscoveryError() {QMutexLocker lock(&cacheMutex);return discoveryError;}
