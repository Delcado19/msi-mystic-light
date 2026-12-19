#include "modules/ModuleRegistry.h"
#include "output/OutputSession.h"
#include "hid/FakeHidDevice.h"
#include <QtTest>
#include <QDir>

namespace {
using Bytes = std::vector<std::uint8_t>;

DeviceProfile profile(const QString& pid = "7d91")
{
    return DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath("mystic185-" + pid + ".json"));
}
DeviceIdentity identity(const DeviceProfile& data)
{
    DeviceIdentity result;
    result.path = "fake"; result.vendorId = 0x1462; result.productId = quint16(data.match.value("productId").toInt());
    result.usagePage = 1; result.usage = 0; result.boardManufacturer = "Micro-Star International Co., Ltd.";
    result.boardModel = "ANY NAME (MS-0000)";
    return result;
}
// A settings report with a recognizable value everywhere except the fields the driver limits.
Bytes settings()
{
    Bytes result(185, 0x11); result[0] = 0x52; result[41] = 10; result[52] = 10; result[62] = 8; result[63] = 10;
    result[35] = 0x80; result[82] = 0x4e; result[184] = 1;
    return result;
}
class StrictHid final : public FakeHidDevice {
public:
    StrictHid() { featureReportResponse = settings(); open(1, 2); }
    bool sendFeatureReport(const std::uint8_t* bytes, std::size_t length) override
    {
        return FakeHidDevice::sendFeatureReport(bytes, length) && int(sentReports.size()) != failAt;
    }
    bool writeOutputReport(const std::uint8_t*, std::size_t) override { ++outputWrites; return false; }
    std::size_t getFeatureReport(std::uint8_t* buffer, std::size_t length) override
    {
        requestedId = buffer[0]; // The base class records the call, not the report number.
        return FakeHidDevice::getFeatureReport(buffer, length);
    }
    int failAt = -1, outputWrites = 0, requestedId = -1;
    // The whole write surface: unsaved 0x52 settings and 0x53 colors for header 0 or 1.
    bool onlyApprovedReports() const
    {
        for (const auto& r : sentReports) {
            const bool enable = r.size() == 185 && r[0] == 0x52 && r[184] == 0;
            const bool colors = r.size() == 725 && r[0] == 0x53 && r[1] == 0x25 && r[2] == 4 && r[3] < 2 && r[4] == 0;
            if (!enable && !colors) return false;
        }
        return outputWrites == 0 && readInputReportCalls == 0;
    }
};
}

class MsiMystic185Test : public QObject {
    Q_OBJECT
    ModuleRegistry modules_;
private slots:
    void initTestCase()
    {
        QString error;
        QVERIFY2(modules_.load(TEST_MODULE_PATH, &error), qPrintable(error));
        QCOMPARE(modules_.moduleIds(), QStringList{"msi.mystic185"});
    }
    void everyShippedProfile()
    {
        const auto files = QDir(PROFILE_DIRECTORY).entryList({"mystic185-*.json"});
        QCOMPARE(files.size(), 69);
        for (const auto& file : files) {
            const auto data = DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath(file));
            QString error; QVERIFY2(modules_.acceptsProfile(data, &error), qPrintable(file + error));
            QVERIFY(data.untested);
            QCOMPARE(file, QString("mystic185-%1.json").arg(data.match.value("productId").toInt(), 4, 16, QChar('0')));
            QVERIFY(data.matches(identity(data))); // any model name: the product ID is the MS number
            auto other = identity(data); other.boardManufacturer = "Other"; QVERIFY(!data.matches(other));
            StrictHid hid;
            auto instance = modules_.create(identity(data), data, hid, &error); QVERIFY2(instance, qPrintable(error));
            QVERIFY(hid.operations.empty()); // creating a driver touches nothing
        }
    }
    void strictProfileValidation()
    {
        const auto good = profile(); QString error;
        const auto reject = [&](const DeviceProfile& bad) { return !modules_.acceptsProfile(bad, &error) && !error.isEmpty(); };
        QVERIFY(!reject(good));
        auto bad = good; bad.driverId = "msi.gen1"; QVERIFY(reject(bad));
        for (const auto& key : good.match.keys()) { bad = good; bad.match.remove(key); QVERIFY2(reject(bad), qPrintable(key)); }
        for (int pid : {0x7c56, 0x7c84, 0x7d70, 0x7b85, 0x0076}) { bad = good; bad.match["productId"] = pid; QVERIFY(reject(bad)); }
        bad = good; bad.match["productId"] = 0x7d91 + 0.5; QVERIFY(reject(bad));
        bad = good; bad.match["vendorId"] = 0x0db0; QVERIFY(reject(bad));
        bad = good; bad.match["interfaceNumber"] = 0; QVERIFY(reject(bad));
        bad = good; bad.match["productId"] = 0x7d73; QVERIFY(reject(bad)); // one header only
        bad = good; bad.channels.clear(); QVERIFY(reject(bad));
        bad = good; bad.channels[1].address = bad.channels[0].address; QVERIFY(reject(bad));
        bad = good; bad.channels[1].id = bad.channels[0].id; QVERIFY(reject(bad));
        for (const QJsonValue header : {QJsonValue(2), QJsonValue(-1), QJsonValue(0.5), QJsonValue("0")}) {
            bad = good; bad.channels[0].address["header"] = header; QVERIFY(reject(bad));
        }
        bad = good; bad.channels[0].address["save"] = true; QVERIFY(reject(bad));
        for (int count : {0, 121}) { bad = good; bad.channels[0].maxLeds = count; QVERIFY(reject(bad)); }
        bad = good; bad.channels[0].nativeModes = {"static"}; QVERIFY(reject(bad));
    }
    void goldenReports()
    {
        StrictHid hid; const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
        auto& driver = instance->driver();
        QVERIFY(driver.pushColors("JRAINBOW1", {{1,2,3},{4,5,6}})); QVERIFY(driver.framePending());
        QCOMPARE(hid.operations.size(), std::size_t{2}); // read first, then the one settings report
        QCOMPARE(hid.operations[0][0], std::uint8_t('G')); QCOMPARE(hid.requestedId, 0x52);
        auto expected = settings();
        expected[184] = 0; expected[62] = 4; expected[31] = 0x25; expected[35] = 0xa9; expected[39] = 0x91; expected[41] = 120;
        expected[78] = 0x91; expected[82] = 0x71;
        QVERIFY(hid.sentReports[0] == expected);
        // Inside the 100 ms after the settings report nothing is sent.
        QVERIFY(driver.pushColors("JRAINBOW1", {{1,2,3},{4,5,6}})); QVERIFY(driver.framePending());
        QCOMPARE(hid.sentReports.size(), std::size_t{1});
        QTest::qWait(110);
        QVERIFY(driver.pushColors("JRAINBOW1", {{1,2,3},{4,5,6}})); QVERIFY(!driver.framePending());
        Bytes strip(725, 0); const Bytes head{0x53,0x25,4,0,0,1,2,3,4,5,6}; std::copy(head.begin(), head.end(), strip.begin());
        QVERIFY(hid.sentReports[1] == strip);
        // The second header keeps the first one enabled and does not read again (a read would raise byte 62).
        QVERIFY(driver.pushColors("JRAINBOW2", {{7,8,9}})); QVERIFY(driver.framePending());
        expected[42] = 0x25; expected[46] = 0x29; expected[50] = 0x91; expected[52] = 120;
        QVERIFY(hid.sentReports[2] == expected); QCOMPARE(hid.getFeatureReportCalls, 1);
        QTest::qWait(110);
        QVERIFY(driver.pushColors("JRAINBOW2", {{7,8,9}}));
        QCOMPARE(hid.sentReports[3][3], std::uint8_t(1)); QCOMPARE(hid.sentReports[3][5], std::uint8_t(7));
        // Colors only from here on, 13 ms apart.
        QElapsedTimer timer; timer.start();
        for (int i = 0; i < 4; ++i) QVERIFY(driver.pushColors(i % 2 ? "JRAINBOW2" : "JRAINBOW1", {{quint8(i),0,0}}));
        QVERIFY(timer.elapsed() >= 38);
        for (std::size_t i = 4; i < hid.sentReports.size(); ++i) QCOMPARE(hid.sentReports[i].size(), std::size_t{725});
        QVERIFY(!driver.pushColors("JRAINBOW1", QVector<RgbColor>(121))); QVERIFY(!driver.pushColors("JRAINBOW1", {}));
        QVERIFY(!driver.pushColors("JRAINBOW3", {{1,1,1}})); QVERIFY(!driver.setNativeMode("JRAINBOW1", {}));
        QVERIFY(hid.onlyApprovedReports());
    }
    void limitsOutOfRangeSettings()
    {
        StrictHid hid; auto raw = settings(); raw[41] = 240; raw[52] = 240; raw[62] = 0; raw[63] = 250; hid.featureReportResponse = raw;
        const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr);
        QVERIFY(instance->driver().pushColors("JRAINBOW1", {{1,1,1}}));
        const auto& sent = hid.sentReports.at(0);
        QCOMPARE(int(sent[52]), 100); QCOMPARE(int(sent[62]), 20); QCOMPARE(int(sent[63]), 12);
    }
    void wrongControllerIsNeverWritten()
    {
        auto wrongId = settings(); wrongId[0] = 0x50;
        for (const auto& answer : {Bytes{}, Bytes(112, 0x52), Bytes(162, 0x52), Bytes(163, 0x52), Bytes(184, 0x52), Bytes(187, 0x52), wrongId}) {
            StrictHid hid; hid.featureReportResponse = answer;
            const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr);
            for (int i = 0; i < 3; ++i) QVERIFY(!instance->driver().pushColors("JRAINBOW1", {{1,1,1}}));
            QVERIFY(hid.sentReports.empty()); QCOMPARE(hid.outputWrites, 0);
        }
    }
    void failedWriteStartsOver()
    {
        for (int failAt : {1, 2}) {
            StrictHid hid; hid.failAt = failAt;
            const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr); auto& driver = instance->driver();
            if (failAt == 2) { QVERIFY(driver.pushColors("JRAINBOW1", {{1,1,1}})); QTest::qWait(110); }
            QVERIFY(!driver.pushColors("JRAINBOW1", {{1,1,1}})); QVERIFY(!driver.framePending());
            QVERIFY(driver.pushColors("JRAINBOW1", {{1,1,1}})); QVERIFY(driver.framePending());
            QCOMPARE(hid.getFeatureReportCalls, 2); QCOMPARE(hid.sentReports.back().size(), std::size_t{185});
            QVERIFY(hid.onlyApprovedReports());
        }
    }
    void sessionDeliversBothHeaders()
    {
        auto hid = std::make_unique<StrictHid>(); auto* observed = hid.get();
        const auto data = profile(); const auto device = identity(data);
        OutputSession session; QVERIFY(session.connect(modules_, device, data, std::move(hid)));
        OutputFrame frame{device.path, data.id, {}};
        frame.channels.append({"JRAINBOW1", true, {}, {{1,2,3}}}); frame.channels.append({"JRAINBOW2", true, {}, {{4,5,6}}});
        QVERIFY(session.stage(frame));
        for (int i = 0; i < 20 && (i == 0 || session.hasPendingFrame()); ++i) { QVERIFY(session.flush()); QTest::qWait(30); }
        QVERIFY(!session.hasPendingFrame());
        QSet<int> lit; for (const auto& r : observed->sentReports) if (r[0] == 0x53) lit.insert(r[3]);
        QCOMPARE(lit, (QSet<int>{0, 1})); QVERIFY(observed->onlyApprovedReports());
    }
};
QTEST_GUILESS_MAIN(MsiMystic185Test)
#include "test_msi_mystic185.moc"
