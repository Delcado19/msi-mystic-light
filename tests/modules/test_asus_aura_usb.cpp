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

// Synthetic slot and group tables that fit the two configurations above; no real answers to EC 31/32 are published.
constexpr int unused = 0xff;
struct Lookup { std::vector<int> owners, groups; }; // owner byte per slot, slot mask per group
const Lookup x670eLookup{{0x10, 0x10, 0x10, 0x10, 0x20, 0x21, 0x22}, {0x10, 0x20, 0x40}};      // headers on channels 0..2
const Lookup x570Lookup{{0x10, 0x10, 0x10, 0x10, 0x10, 0x20, 0x21}, {0, 0x20, 0x40}};          // empty group first: 1..2

class StrictHid final : public FakeHidDevice {
public:
    explicit StrictHid(std::deque<Bytes> answers = {x670e()}, Lookup table = {}) : replies(std::move(answers)), lookup(std::move(table)) { open(1, 2); }
    bool writeOutputReport(const std::uint8_t* bytes, std::size_t length) override
    {
        return FakeHidDevice::writeOutputReport(bytes, length) && int(sentReports.size()) != failAt;
    }
    std::size_t readInputReport(std::uint8_t* buffer, std::size_t length) override
    {
        ++readInputReportCalls;
        const auto& request = sentReports.back();
        const auto& table = request[1] == 0x31 ? lookup.owners : lookup.groups;
        if (request[1] == 0x31 || request[1] == 0x32) {
            if (request[2] >= table.size()) return 0; // Firmware without the lookup does not answer
            if (staleLookup > 0) { --staleLookup; Bytes other(65, 0); other[0] = 0xec; other[1] = request[1]; other[2] = 0xff; std::copy(other.begin(), other.end(), buffer); return 65; }
            Bytes answer(65, 0); answer[0] = 0xec; answer[1] = request[1]; answer[2] = request[2];
            if (request[1] == 0x31) { answer[3] = std::uint8_t(table[request[2]]); answer[5] = table[request[2]] == unused ? 0 : 1; }
            else { answer[4] = std::uint8_t(table[request[2]] >> 8); answer[5] = std::uint8_t(table[request[2]]); }
            std::copy(answer.begin(), answer.end(), buffer); return 65;
        }
        if (replies.empty()) return 0;
        const auto next = replies.front(); if (replies.size() > 1 || !repeat) replies.pop_front();
        const auto count = std::min(length, next.size()); std::copy_n(next.begin(), count, buffer);
        return count;
    }
    std::deque<Bytes> replies;
    Lookup lookup;
    int staleLookup = 0;
    std::vector<int> directChannels() const { std::vector<int> r; for (const auto& s : sentReports) if (s[1] == 0x35) r.push_back(s[2]); return r; }
    bool repeat = false;
    int failAt = -1;
    // The whole write surface: requests, unsaved direct mode and live colors. No feature reports.
    bool onlyApprovedReports() const
    {
        for (const auto& r : sentReports) {
            if (r.size() != 65 || r[0] != 0xec) return false;
            const bool request = r[1] == 0xb0 && std::all_of(r.begin() + 2, r.end(), [](auto b) { return b == 0; });
            const bool direct = r[1] == 0x35 && r[2] < 16 && r[3] == 0 && r[4] == 0 && r[5] == 0xff &&
                std::all_of(r.begin() + 6, r.end(), [](auto b) { return b == 0; });
            const bool colors = r[1] == 0x40 && (r[2] & 0x7f) < 3 && r[4] >= 1 && r[4] <= 20 && r[3] + r[4] <= 120;
            const bool query = (r[1] == 0x31 || r[1] == 0x32) && r[2] < 16 && std::all_of(r.begin() + 3, r.end(), [](auto b) { return b == 0; });
            if (!request && !direct && !colors && !query) return false;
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
        QCOMPARE(hid.sentReports.size(), std::size_t{9}); // one unanswered slot request, then SignalRGB's way
        QVERIFY(hid.sentReports[0] == request);
        for (int channel = 0; channel <= 3; ++channel) QVERIFY(hid.sentReports[std::size_t(2 + channel)] == direct(channel));
        const int heads[3][3] = {{0x01, 0, 20}, {0x01, 20, 20}, {0x81, 40, 1}};
        for (int part = 0; part < 3; ++part) {
            const auto& r = hid.sentReports[std::size_t(6 + part)];
            QCOMPARE(int(r[1]), 0x40);
            for (int i = 0; i < 3; ++i) QCOMPARE(int(r[std::size_t(2 + i)]), heads[part][i]);
            for (int led = 0; led < 20; ++led) for (int c = 0; c < 3; ++c)
                QCOMPARE(int(r[std::size_t(5 + 3 * led + c)]), led < heads[part][2] ? heads[part][1] + led + 100 * c : 0);
        }
        // No further requests; a header's first frame repeats the switch.
        QVERIFY(out.pushColors("ARGB1", {{1,2,3}})); QCOMPARE(hid.sentReports.size(), std::size_t{14}); QCOMPARE(int(hid.sentReports[13][2]), 0x80);
        QVERIFY(out.pushColors("ARGB1", {{1,2,3}})); QCOMPARE(hid.sentReports.size(), std::size_t{15});
        QVERIFY(out.pushColors("ARGB3", QVector<RgbColor>(120))); QCOMPARE(hid.sentReports.size(), std::size_t{25});
        QVERIFY(!out.pushColors("ARGB1", QVector<RgbColor>(121))); QVERIFY(!out.pushColors("ARGB1", {}));
        QVERIFY(!out.pushColors("ARGB4", {{1,1,1}})); QVERIFY(!out.setNativeMode("ARGB1", {}));
        QCOMPARE(hid.sentReports.size(), std::size_t{25}); QVERIFY(hid.onlyApprovedReports());
    }
    void onlyTheUsedChannelIsSwitched()
    {
        const auto channels = [this](const Bytes& config, const Lookup& lookup, const QStringList& ids, int stale = 0) {
            StrictHid hid({config}, lookup); hid.staleLookup = stale; auto instance = driver(hid);
            for (int frame = 0; frame < 2; ++frame) for (const auto& id : ids) if (!instance->driver().pushColors(id, {{1,1,1}})) return std::vector<int>{-1};
            return hid.onlyApprovedReports() ? hid.directChannels() : std::vector<int>{-2};
        };
        using Channels = std::vector<int>;
        QCOMPARE(channels(x670e(), x670eLookup, {"ARGB2"}), (Channels{1}));
        QCOMPARE(channels(x670e(), x670eLookup, {"ARGB3", "ARGB1"}, 3), (Channels{2, 0}));
        QCOMPARE(channels(x570(), x570Lookup, {"ARGB1", "ARGB2"}), (Channels{1, 2})); // leading empty group is not counted
        // Unused slots are not counted, and a channel may be above the number of headers.
        const Lookup shifted{{unused, unused, 0x10, 0x10, 0x10, 0x10, 0x20, 0x21, 0x22}, {0, 0, 0, 0, 0, 0x40, 0x80, 0x100}};
        QCOMPARE(channels(x670e(), shifted, {"ARGB1", "ARGB3"}), (Channels{5, 7}));
        auto last = shifted; last.groups = std::vector<int>(15, 0); last.groups.push_back(0x1c0);
        QCOMPARE(channels(x670e(), last, {"ARGB1"}), (Channels{15}));
        // A header in no group, or a group request without an answer: every channel, as before.
        auto partial = x670eLookup; partial.groups = {0x10, 0x20, 0x08};
        QCOMPARE(channels(x670e(), partial, {"ARGB3"}), (Channels{0, 1, 2, 3}));
        QCOMPARE(channels(x670e(), partial, {"ARGB1"}), (Channels{0}));
        partial.groups = {0x10};
        QCOMPARE(channels(x670e(), partial, {"ARGB1"}), (Channels{0, 1, 2, 3}));
        // All groups empty: the search ends at 16.
        auto config = x670e(); partial.groups = std::vector<int>(40, 0);
        QCOMPARE(channels(config, partial, {"ARGB1"}), (Channels{0, 1, 2, 3}));
        config[32] = config[33] = 0xff; partial = {std::vector<int>(255, 0x10), std::vector<int>(255, 1)};
        QCOMPARE(channels(config, partial, {"ARGB1"}), (Channels{0, 1, 2, 3}));
        config[32] = 0xff; partial = {std::vector<int>(255, unused), {1}};
        QCOMPARE(channels(config, partial, {"ARGB1"}), (Channels{0, 1, 2, 3}));
    }
    void missingHeaderIsNeverWritten()
    {
        StrictHid hid({x570()}); auto instance = driver(hid); auto& out = instance->driver();
        QVERIFY(!out.pushColors("ARGB3", {{1,1,1}})); QCOMPARE(hid.directChannels().size(), std::size_t{0}); // only questions
        QVERIFY(out.pushColors("ARGB2", {{1,1,1}}));
        QCOMPARE(hid.directChannels(), (std::vector<int>{0, 1, 2})); QCOMPARE(hid.sentReports.size(), std::size_t{6});
        QVERIFY(hid.onlyApprovedReports());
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
        auto subStrips = x670e(); subStrips[36] = 1;
        for (const auto& answer : {absent, subStrips}) {
            StrictHid hid({answer}); auto instance = driver(hid); QVERIFY(!instance->driver().pushColors("ARGB1", {{1,1,1}}));
            QVERIFY(hid.directChannels().empty());
        }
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
        for (int failAt : {1, 12, 13}) { // configuration, direct mode, colors; 2..11 are the ten lookup requests
            StrictHid hid({x670e()}, x670eLookup); hid.repeat = true; hid.failAt = failAt; auto instance = driver(hid); auto& out = instance->driver();
            QVERIFY(!out.pushColors("ARGB1", {{1,1,1}}));
            const auto before = hid.sentReports.size(); QCOMPARE(int(before), failAt);
            QVERIFY(out.pushColors("ARGB1", {{1,1,1}}));
            QCOMPARE(hid.sentReports.size(), before + 13); QCOMPARE(int(hid.sentReports[before][1]), 0xb0);
            QVERIFY(hid.onlyApprovedReports());
        }
    }
    void failedLookupFallsBack()
    {
        for (int failAt = 2; failAt <= 11; ++failAt) {
            StrictHid hid({x670e()}, x670eLookup); hid.failAt = failAt; auto instance = driver(hid);
            QVERIFY(instance->driver().pushColors("ARGB1", {{1,1,1}}));
            QCOMPARE(hid.directChannels(), (std::vector<int>{0, 1, 2, 3}));
        }
    }
    void sessionDeliversAllHeaders()
    {
        auto hid = std::make_unique<StrictHid>(std::deque<Bytes>{x670e()}, x670eLookup); auto* observed = hid.get();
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
