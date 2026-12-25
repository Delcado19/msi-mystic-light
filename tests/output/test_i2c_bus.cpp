#include "backends/I2cDevBus.h"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
#include <fcntl.h>
#include <unistd.h>

// Linux only: which adapter the RAM path uses, and which transfers can leave it. No real bus is opened.
class I2cBusTest : public QObject {
    Q_OBJECT
    static void write(const QString& path,const QByteArray& text) { QFile file(path);QVERIFY(file.open(QIODevice::WriteOnly));file.write(text); }
    static void adapter(const QTemporaryDir& root,const QString& controller,int number,const QByteArray& name,const QByteArray& vendor,const QByteArray& device) {
        const auto pci=root.filePath("devices/"+controller),entry=QString("i2c-%1").arg(number);
        QVERIFY(QDir().mkpath(pci+"/"+entry));QVERIFY(QDir().mkpath(root.filePath("bus")));
        write(pci+"/vendor",vendor+"\n");write(pci+"/device",device+"\n");write(pci+"/"+entry+"/name",name+"\n");
        QVERIFY(QFile::link(pci+"/"+entry,root.filePath("bus/"+entry)));
    }
private slots:
    void findsOnlyThePrimaryAmdPort() {
        QTemporaryDir root;
        adapter(root,"0000:03:00.0",0,"NVIDIA i2c adapter 1 at 3:00.0","0x10de","0x2c02");
        adapter(root,"0000:00:14.0",12,"SMBus PIIX4 adapter port 2 at 0b00","0x1022","0x790b");
        adapter(root,"0000:00:15.0",13,"SMBus PIIX4 adapter port 0 at 0b00","0x1002","0x4385");
        QCOMPARE(findRamAdapter(root.filePath("bus")),-1);
        adapter(root,"0000:00:14.0",11,"SMBus PIIX4 adapter port 0 at 0b00","0x1022","0x790b");
        QCOMPARE(findRamAdapter(root.filePath("bus")),11);
        QCOMPARE(findRamAdapter(root.filePath("missing")),-1);
    }
    void translatesTheProtocolExactly() {
        QVector<I2cTransfer> sent;
        EneRamProtocol ram(0x73,[&](const auto& in,auto& out){I2cTransfer t;if(!toI2cTransfer(in,t))return false;sent.append(t);out[0]=0;return true;});
        QVERIFY(ram.pushColors(QVector<RgbColor>(8,{11,22,33})));QCOMPARE(sent.size(),20);
        QCOMPARE(int(sent[0].direction),I2C_SMBUS_WRITE);QCOMPARE(sent[0].size,I2C_SMBUS_WORD_DATA);
        QCOMPARE(int(sent[0].command),0);QCOMPARE(int(sent[0].data.word),0x2080); // register 0x8020, high byte first on the bus
        QCOMPARE(sent[1].size,I2C_SMBUS_BYTE_DATA);QCOMPARE(int(sent[1].command),1);QCOMPARE(int(sent[1].data.byte),1);
        const auto& block=sent[5];QCOMPARE(block.size,I2C_SMBUS_BLOCK_DATA);QCOMPARE(int(block.command),3);
        QCOMPARE(QByteArray(reinterpret_cast<const char*>(block.data.block),4),QByteArray("\x03\x0b\x21\x16",4)); // R, B, G
        sent.clear();(void)ram.verify();
        QCOMPARE(int(sent[1].direction),I2C_SMBUS_READ);QCOMPARE(int(sent[1].command),0x81);QCOMPARE(sent[1].size,I2C_SMBUS_BYTE_DATA);
    }
    void scanNeverCutsIntoAWrite() {
        // A hardware scan opens the device a second time while the output worker writes; it must wait, then report "busy".
        QTemporaryDir root;const auto path=QFile::encodeName(root.filePath("bus"));
        const int worker=::open(path.constData(),O_RDWR|O_CREAT|O_CLOEXEC,0600),scan=::open(path.constData(),O_RDWR|O_CLOEXEC);
        QVERIFY(worker>=0 && scan>=0);
        bool scanned=false;auto during=LockResult::Locked;
        const auto writing=withBusLock(worker,[&]{during=withBusLock(scan,[&]{scanned=true;});});
        QVERIFY(writing==LockResult::Locked);QVERIFY(during==LockResult::Busy);QVERIFY(!scanned);
        QVERIFY(withBusLock(scan,[&]{scanned=true;})==LockResult::Locked);QVERIFY(scanned);
        ::close(worker);::close(scan);QVERIFY(withBusLock(-1,[]{})==LockResult::Failed);
    }
    void refusesEverythingElse() {
        I2cTransfer t;
        for(quint64 address:{0x18u,0x50u,0x57u,0x70u,0x72u,0x77u,0x171u})QVERIFY(!toI2cTransfer({address,0,1,2,1},t)); // SPD and others
        QVERIFY(!toI2cTransfer({0x71,0,0,0},t));QVERIFY(!toI2cTransfer({0x71,0,2,2,1},t));
        QVERIFY(!toI2cTransfer({0x71,0,3,5,32},t)); // longer block than one LED
        QVERIFY(toI2cTransfer({0x71,0,1,2,1},t));
    }
};
QTEST_GUILESS_MAIN(I2cBusTest)
#include "test_i2c_bus.moc"
