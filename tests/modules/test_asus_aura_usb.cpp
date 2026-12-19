#include "modules/ModuleRegistry.h"
#include "output/OutputSession.h"
#include "hid/FakeHidDevice.h"
#include <QtTest>
#include <QDir>

namespace {
using Bytes = std::vector<std::uint8_t>;

DeviceProfile profile(const QString& pid = "19af")
{
    return DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath("asus-aura-" + pid + ".json"));
}
DeviceIdentity identity(const DeviceProfile& data)
{
    DeviceIdentity result;
    result.path = "fake"; result.vendorId = 0x0b05; result.productId = quint16(data.match.value("productId").toInt());
    result.usagePage = 0xff72; result.usage = 0xa1; result.interfaceNumber = 2;
    result.boardManufacturer = "ASUSTeK COMPUTER INC."; result.boardModel = "ANY NAME";
    return result;
}
Bytes reply(const char* table)
{
    const auto data = QByteArray::fromHex(table);
    Bytes result(65, 0); result[0] = 0xec; result[1] = 0x30;
    std::copy(data.begin(), data.end(), result.begin() + 4);
    return result;
}
// Configuration tables real boards reported, published in OpenRGB's issue tracker.
Bytes x670e() { return reply("1E9F03010000 783C00010000 783C00010000 783C00000000 000000040703 01F400000000"); } // issue 5172
Bytes x570() { return reply("1E9F02010000 783C00010000 783C00000000 000000000000 000000050702 01F400000000"); }  // issue 1962

class StrictHid final : public FakeHidDevice {
public:
    explicit StrictHid(std::deque<Bytes> answers = {x670e()}) : replies(std::move(answers)) { open(1, 2); }
    bool writeOutputReport(const std::uint8_t* bytes, std::size_t length) override
    {
        return FakeHidDevice::writeOutputReport(bytes, length) && int(sentReports.size()) != failAt;
    }
    std::size_t readInputReport(std::uint8_t* buffer, std::size_t length) override
    {
        ++readInputReportCalls;
        if (replies.empty()) return 0;
        const auto next = replies.front(); if (replies.size() > 1 || !repeat) replies.pop_front();
        const auto count = std::min(length, next.size()); std::copy_n(next.begin(), count, buffer);
        return count;
    }
    std::deque<Bytes> replies;
    bool repeat = false;
    int failAt = -1;
    // The whole write surface: config request, unsaved direct mode and live colors. No feature reports.
    bool onlyApprovedReports() const
    {
        for (const auto& r : sentReports) {
            if (r.size() != 65 || r[0] != 0xec) return false;
            const bool request = r[1] == 0xb0 && std::all_of(r.begin() + 2, r.end(), [](auto b) { return b == 0; });
            const bool direct = r[1] == 0x35 && r[2] <= 3 && r[3] == 0 && r[4] == 0 && r[5] == 0xff &&
                std::all_of(r.begin() + 6, r.end(), [](auto b) { return b == 0; });
            const bool colors = r[1] == 0x40 && (r[2] & 0x7f) < 3 && r[4] >= 1 && r[4] <= 20 && r[3] + r[4] <= 120;
            if (!request && !direct && !colors) return false;
        }
        return getFeatureReportCalls == 0 && operations.empty();
    }
};
Bytes direct(int channel) { Bytes r(65, 0); r[0] = 0xec; r[1] = 0x35; r[2] = std::uint8_t(channel); r[5] = 0xff; return r; }
}

class AsusAuraUsbTest : public QObject {
    Q_OBJECT
    ModuleRegistry modules_;
    std::unique_ptr<DriverInstance> driver(StrictHid& hid) { const auto data = profile(); return modules_.create(identity(data), data, hid, nullptr); }
private slots:
    void initTestCase()
    {
        QString error;
        QVERIFY2(modules_.load(TEST_MODULE_PATH, &error), qPrintable(error));
        QCOMPARE(modules_.moduleIds(), QStringList{"asus.aura-usb"});
    }
    void everyShippedProfile()
    {
        const auto files = QDir(PROFILE_DIRECTORY).entryList({"asus-aura-*.json"});
        QCOMPARE(files, (QStringList{"asus-aura-18f3.json", "asus-aura-1939.json", "asus-aura-19af.json", "asus-aura-1aa6.json", "asus-aura-1bed.json"}));
        for (const auto& file : files) {
            const auto data = DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath(file));
            QString error; QVERIFY2(modules_.acceptsProfile(data, &error), qPrintable(file + error));
            QVERIFY(data.untested);
            QCOMPARE(file, QString("asus-aura-%1.json").arg(data.match.value("productId").toInt(), 4, 16, QChar('0')));
            QVERIFY(data.matches(identity(data)));
            auto other = identity(data); other.boardManufacturer = "Other"; QVERIFY(!data.matches(other));
            other = identity(data); other.interfaceNumber = 0; QVERIFY(!data.matches(other));
            StrictHid hid; QVERIFY(modules_.create(identity(data), data, hid, &error));
            QVERIFY(hid.sentReports.empty()); QCOMPARE(hid.readInputReportCalls, 0); // creating a driver touches nothing
        }
    }
    void strictProfileValidation()
    {
        const auto good = profile(); QString error;
        const auto reject = [&](const DeviceProfile& bad) { return !modules_.acceptsProfile(bad, &error) && !error.isEmpty(); };
        QVERIFY(!reject(good));
        auto bad = good; bad.driverId = "msi.gen1"; QVERIFY(reject(bad));
        for (const auto& key : good.match.keys()) { bad = good; bad.match.remove(key); QVERIFY2(reject(bad), qPrintable(key)); }
        for (int pid : {0x1867, 0x1872, 0x18a3, 0x18a5, 0x1889, 0x1b29}) { bad = good; bad.match["productId"] = pid; QVERIFY(reject(bad)); }
        bad = profile("18f3"); bad.match["usagePage"] = 1; QVERIFY(reject(bad));
        bad = good; bad.match["boardModel"] = "X"; QVERIFY(reject(bad));
        bad = good; bad.channels.clear(); QVERIFY(reject(bad));
        bad = good; bad.channels[1].address = bad.channels[0].address; QVERIFY(reject(bad));
        bad = good; bad.channels[1].id = bad.channels[0].id; QVERIFY(reject(bad));
        for (const QJsonValue header : {QJsonValue(3), QJsonValue(-1), QJsonValue(0.5), QJsonValue("0")}) {
            bad = good; bad.channels[0].address["header"] = header; QVERIFY(reject(bad));
        }
        bad = good; bad.channels[0].address["save"] = true; QVERIFY(reject(bad));
        for (int count : {0, 121}) { bad = good; bad.channels[0].maxLeds = count; QVERIFY(reject(bad)); }
        bad = good; bad.channels[0].nativeModes = {"static"}; QVERIFY(reject(bad));
    }
    void goldenReports()
    {
        // An unrelated report before the answer is skipped.
        Bytes stale(65, 0); stale[0] = 0xec; stale[1] = 0x02;
        StrictHid hid({stale, x670e()}); auto instance = driver(hid); auto& out = instance->driver();
        QVector<RgbColor> colors; for (int i = 0; i < 41; ++i) colors.append({quint8(i), quint8(100 + i), quint8(200 + i)});
        QVERIFY(out.pushColors("ARGB2", colors)); QVERIFY(!out.framePending());
        Bytes request(65, 0); request[0] = 0xec; request[1] = 0xb0;
        QCOMPARE(hid.sentReports.size(), std::size_t{8});
        QVERIFY(hid.sentReports[0] == request);
        for (int channel = 0; channel <= 3; ++channel) QVERIFY(hid.sentReports[std::size_t(1 + channel)] == direct(channel));
        const int heads[3][3] = {{0x01, 0, 20}, {0x01, 20, 20}, {0x81, 40, 1}};
        for (int part = 0; part < 3; ++part) {
            const auto& r = hid.sentReports[std::size_t(5 + part)];
            QCOMPARE(int(r[1]), 0x40);
            for (int i = 0; i < 3; ++i) QCOMPARE(int(r[std::size_t(2 + i)]), heads[part][i]);
            for (int led = 0; led < 20; ++led) for (int c = 0; c < 3; ++c)
                QCOMPARE(int(r[std::size_t(5 + 3 * led + c)]), led < heads[part][2] ? heads[part][1] + led + 100 * c : 0);
        }
        // Colors only from here on.
        QVERIFY(out.pushColors("ARGB1", {{1,2,3}})); QCOMPARE(hid.sentReports.size(), std::size_t{9}); QCOMPARE(int(hid.sentReports[8][2]), 0x80);
        QVERIFY(out.pushColors("ARGB3", QVector<RgbColor>(120))); QCOMPARE(hid.sentReports.size(), std::size_t{15});
        QVERIFY(!out.pushColors("ARGB1", QVector<RgbColor>(121))); QVERIFY(!out.pushColors("ARGB1", {}));
        QVERIFY(!out.pushColors("ARGB4", {{1,1,1}})); QVERIFY(!out.setNativeMode("ARGB1", {}));
        QCOMPARE(hid.sentReports.size(), std::size_t{15}); QVERIFY(hid.onlyApprovedReports());
    }
    void missingHeaderIsNeverWritten()
    {
        StrictHid hid({x570()}); auto instance = driver(hid); auto& out = instance->driver();
        QVERIFY(!out.pushColors("ARGB3", {{1,1,1}})); QCOMPARE(hid.sentReports.size(), std::size_t{1}); // only the question
        QVERIFY(out.pushColors("ARGB2", {{1,1,1}}));
        QCOMPARE(hid.sentReports.size(), std::size_t{5}); QVERIFY(hid.sentReports[3] == direct(2)); // channels 0..2, then colors
        QCOMPARE(hid.readInputReportCalls, 1); QVERIFY(hid.onlyApprovedReports());
    }
    void headerTypes()
    {
        // Byte 8 is the type of the first header, 9 and 10 its LED count.
        for (int type = 0; type < 256; ++type) {
            auto answer = x670e(); answer[8] = std::uint8_t(type); answer[10] = 30;
            StrictHid hid({answer}); auto instance = driver(hid); auto& out = instance->driver();
            QCOMPARE(out.pushColors("ARGB1", QVector<RgbColor>(30)), type == 0 || type == 5);
            QCOMPARE(out.pushColors("ARGB1", QVector<RgbColor>(31)), type == 0); // a plain header takes 120 whatever it states
        }
        auto absent = x670e(); absent[7] = 0;
        StrictHid hid({absent}); auto instance = driver(hid); QVERIFY(!instance->driver().pushColors("ARGB1", {{1,1,1}}));
    }
    void unknownControllerGetsOnlyTheQuestion()
    {
        auto none = x670e(); none[6] = 0;
        auto polymo = x670e(); polymo[6] = 4; // header numbers are shifted on some of these boards
        auto wrongId = x670e(); wrongId[0] = 0x01;
        auto wrongReply = x670e(); wrongReply[1] = 0x02;
        auto tooShort = x670e(); tooShort.resize(20);
        for (const auto& answer : {Bytes{}, none, polymo, wrongId, wrongReply, tooShort}) {
            StrictHid hid({answer}); hid.repeat = true; auto instance = driver(hid);
            QVERIFY(!instance->driver().pushColors("ARGB1", {{1,1,1}}));
            QCOMPARE(hid.sentReports.size(), std::size_t{1}); QCOMPARE(int(hid.sentReports[0][1]), 0xb0);
            QVERIFY(hid.readInputReportCalls <= 8);
        }
    }
    void failedWriteStartsOver()
    {
        for (int failAt = 1; failAt <= 6; ++failAt) { // question, four direct-mode reports, colors
            StrictHid hid; hid.repeat = true; hid.failAt = failAt; auto instance = driver(hid); auto& out = instance->driver();
            QVERIFY(!out.pushColors("ARGB1", {{1,1,1}}));
            const auto before = hid.sentReports.size(); QCOMPARE(int(before), failAt);
            QVERIFY(out.pushColors("ARGB1", {{1,1,1}}));
            QCOMPARE(hid.sentReports.size(), before + 6); QCOMPARE(int(hid.sentReports[before][1]), 0xb0);
            QVERIFY(hid.onlyApprovedReports());
        }
    }
    void sessionDeliversAllHeaders()
    {
        auto hid = std::make_unique<StrictHid>(); auto* observed = hid.get();
        const auto data = profile(); const auto device = identity(data);
        OutputSession session; QVERIFY(session.connect(modules_, device, data, std::move(hid)));
        OutputFrame frame{device.path, data.id, {}};
        for (const auto* id : {"ARGB1", "ARGB2", "ARGB3"}) frame.channels.append({id, true, {}, {{1,2,3}}});
        QVERIFY(session.stage(frame)); QVERIFY(session.flush()); QVERIFY(!session.hasPendingFrame());
        QSet<int> lit; for (const auto& r : observed->sentReports) if (r[1] == 0x40) lit.insert(r[2]);
        QCOMPARE(lit, (QSet<int>{0x80, 0x81, 0x82})); QVERIFY(observed->onlyApprovedReports());
    }
};
QTEST_GUILESS_MAIN(AsusAuraUsbTest)
#include "test_asus_aura_usb.moc"
