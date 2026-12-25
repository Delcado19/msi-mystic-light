// SPDX-License-Identifier: GPL-2.0-or-later
// RAM access on Linux through the kernel's i2c-piix4 driver and i2c-dev. The kernel selects the controller port and locks
// the bus for each transfer only. Register selection and data are two transfers: a hardware scan between them would move
// the register pointer and send a color block to the wrong register, so every operation holds a lock on the device file.
// It covers all threads and processes of Lighting Studio. Other RGB programs do not take it (Windows has a shared lock).
#include "I2cDevBus.h"
#include "RamBus.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <chrono>
#include <thread>
#include <unistd.h>

namespace {
QString readLine(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromLatin1(file.read(256)).trimmed() : QString{};
}
QString adapterPath()
{
    const int number=findRamAdapter("/sys/bus/i2c/devices");
    return number<0 ? QString{} : QString("/dev/i2c-%1").arg(number);
}
class I2cDevBus final : public RamBus {
public:
    ~I2cDevBus() override { if(file_>=0)::close(file_); }
    bool open(int address) override {
        address_=address;
        file_=::open(QFile::encodeName(adapterPath()).constData(),O_RDWR|O_CLOEXEC);
        if(file_<0) {error=QString("Cannot open the SMBus: %1").arg(std::strerror(errno));return false;}
        // Not I2C_SLAVE_FORCE: an address a kernel driver uses stays refused.
        if(ioctl(file_,I2C_SLAVE,static_cast<unsigned long>(address))<0) {
            error=QString("Cannot select RAM address 0x%1: %2").arg(address,2,16,QLatin1Char('0')).arg(std::strerror(errno));return false;
        }
        return true;
    }
    bool onPrimary(const std::function<bool(EneRamProtocol&)>& operation) override {
        temporaryFailure=false;
        EneRamProtocol protocol(address_,[this](const auto& in,auto& out) {return transfer(in,out);});
        bool result=false;
        const auto lock=withBusLock(file_,[&] {result=operation(protocol);});
        if(lock==LockResult::Busy) {temporaryFailure=true;error="SMBus lock timed out after 250 ms; Lighting Studio is using the bus elsewhere";}
        if(lock==LockResult::Failed)error="SMBus lock failed";
        return result;
    }
private:
    bool transfer(const EneRamProtocol::Input& in,EneRamProtocol::Output& out) {
        I2cTransfer request;
        if(int(in[0])!=address_ || !toI2cTransfer(in,request)) {error="Refused an unexpected SMBus transfer";return false;}
        i2c_smbus_ioctl_data arguments{request.direction,request.command,static_cast<__u32>(request.size),&request.data};
        if(ioctl(file_,I2C_SMBUS,&arguments)<0) {
            const int code=errno;
            temporaryFailure=code==EBUSY || code==EAGAIN || code==ETIMEDOUT;
            error=code==ENXIO ? QString("No RAM lighting answers at address 0x%1").arg(address_,2,16,QLatin1Char('0'))
                              : QString("SMBus transfer failed: %1").arg(std::strerror(code));
            return false;
        }
        if(request.direction==I2C_SMBUS_READ)out[0]=request.data.byte;
        return true;
    }
    int file_=-1,address_=0;
};
}

int findRamAdapter(const QString& i2cDevices)
{
    const QDir folder(i2cDevices);
    for(const auto& entry:folder.entryList({"i2c-*"},QDir::Dirs|QDir::NoDotAndDotDot)) {
        // Port 0 is the port the Windows path selects too; the RAM modules were verified there.
        if(!readLine(folder.filePath(entry+"/name")).startsWith("SMBus PIIX4 adapter port 0 at "))continue;
        const QDir controller=QFileInfo(QFileInfo(folder.filePath(entry)).canonicalFilePath()).dir();
        if(readLine(controller.filePath("vendor"))!="0x1022" || readLine(controller.filePath("device"))!="0x790b")continue;
        bool valid=false;const int number=entry.mid(4).toInt(&valid);
        if(valid)return number;
    }
    return -1;
}

bool toI2cTransfer(const EneRamProtocol::Input& in,I2cTransfer& out)
{
    if(in[0]!=0x71 && in[0]!=0x73)return false;
    // EneRamProtocol's size numbers are those of the PawnIO module, which took them from Linux.
    const bool read=in[1]==1 && in[2]==0x81 && in[3]==I2C_SMBUS_BYTE_DATA;
    const bool select=in[1]==0 && in[2]==0 && in[3]==I2C_SMBUS_WORD_DATA;
    const bool byte=in[1]==0 && in[2]==1 && in[3]==I2C_SMBUS_BYTE_DATA;
    const bool block=in[1]==0 && in[2]==3 && in[3]==I2C_SMBUS_BLOCK_DATA && (in[4]&255)==3;
    if(!read && !select && !byte && !block)return false;
    out={};out.direction=read ? I2C_SMBUS_READ : I2C_SMBUS_WRITE;out.command=quint8(in[2]);out.size=int(in[3]);
    if(select)out.data.word=quint16(in[4]);
    if(byte)out.data.byte=quint8(in[4]);
    if(block)for(int i=0;i<4;++i)out.data.block[i]=quint8(in[4]>>(8*i)); // length 3, then the colors
    return true;
}

LockResult withBusLock(int file,const std::function<void()>& operation)
{
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);
    while(flock(file,LOCK_EX|LOCK_NB)!=0) {
        if(errno!=EWOULDBLOCK && errno!=EINTR)return LockResult::Failed;
        if(std::chrono::steady_clock::now()>=deadline)return LockResult::Busy;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    struct Release {int file;~Release(){flock(file,LOCK_UN);}} release{file};
    operation();
    return LockResult::Locked;
}

std::unique_ptr<RamBus> createRamBus() {return std::make_unique<I2cDevBus>();}
QString ramBusAdvice() {return {};} // The errors below already say what to do.
bool ramBusAvailable(QString* error)
{
    const auto path=adapterPath();
    QString problem;
    if(path.isEmpty())problem="RAM lighting needs an AMD SMBus controller (kernel module i2c-piix4); none was found.";
    else if(::access(QFile::encodeName(path).constData(),R_OK|W_OK)!=0)
        problem="RAM access is not set up. Run installer/install.sh --ram from the unpacked package, then restart Lighting Studio.";
    if(error)*error=problem;
    return problem.isEmpty();
}
