// SPDX-License-Identifier: GPL-2.0-or-later
// RAM access on Windows through the PawnIO driver.
#include "RamBus.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QLibrary>
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>

namespace {
QString libraryPath() {
    // Official PawnIO installs here; never load a driver DLL from PATH or the working directory.
    // Audit 2026-11-14: the folder comes from Windows, not from ProgramW6432/ProgramFiles variables,
    // which an elevated portable process may inherit from a manipulated environment.
    PWSTR folder=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles,0,nullptr,&folder))) {CoTaskMemFree(folder);return {};}
    const auto programFiles=QString::fromWCharArray(folder);CoTaskMemFree(folder);
    return QDir(programFiles).filePath("PawnIO/PawnIOLib.dll");
}
class PawnIoBus final : public RamBus {
public:
    ~PawnIoBus() override { if(handle && close)close(handle);if(mutex)CloseHandle(mutex); }
    bool open(int address) override;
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
    bool onPrimary(const std::function<bool(EneRamProtocol&)>& operation) override {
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
private:
    QLibrary library{libraryPath()};
    int address=0;
    using Open=HRESULT(WINAPI*)(HANDLE*);
    using Load=HRESULT(WINAPI*)(HANDLE,const unsigned char*,SIZE_T);
    using Execute=HRESULT(WINAPI*)(HANDLE,const char*,const ULONG64*,SIZE_T,ULONG64*,SIZE_T,SIZE_T*);
    using Close=HRESULT(WINAPI*)(HANDLE);
    Execute execute=nullptr; Close close=nullptr; HANDLE handle=nullptr,mutex=nullptr;
};
bool PawnIoBus::open(int address) {
    auto& p=*this;p.address=address;
    const auto open=reinterpret_cast<Open>(p.library.resolve("pawnio_open"));
    const auto load=reinterpret_cast<Load>(p.library.resolve("pawnio_load"));
    p.execute=reinterpret_cast<Execute>(p.library.resolve("pawnio_execute"));
    p.close=reinterpret_cast<Close>(p.library.resolve("pawnio_close"));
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
    return true;
}
}

std::unique_ptr<RamBus> createRamBus() {return std::make_unique<PawnIoBus>();}
QString ramBusAdvice() {return "Install PawnIO 2.x (https://pawnio.eu) if missing, run Lighting Studio as administrator, then use Hardware > Refresh.";}
bool ramBusAvailable(QString* error) {
    QLibrary library(libraryPath());
    using Version=HRESULT(WINAPI*)(ULONG*);
    const auto version=reinterpret_cast<Version>(library.resolve("pawnio_version"));
    ULONG value=0;
    if(version && SUCCEEDED(version(&value)) && (value>>16)==2) {if(error)error->clear();return true;}
    if(error)*error="RAM requires the official PawnIO 2.x installation from https://pawnio.eu";
    return false;
}
