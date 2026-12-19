#include "modules/ModuleRegistry.h"
#include "discovery/HardwareDiscovery.h"
#include "output/OutputSession.h"
#include "hid/FakeHidDevice.h"
#include <QtTest>
#include <QDir>
#include <array>

namespace {
const QString manufacturer = "Gigabyte Technology Co., Ltd.";
struct Board { int pid; const char* model; const char* file; int firstZone; int headers = 2; };
const std::array<Board, 16> boards{{
    {0x8297, "X570 GAMING X", "gigabyte-x570-gaming-x.json", 5},
    {0x5702, "H610M D3H DDR4", "gigabyte-h610m-d3h-ddr4.json", 5},
    {0x5711, "B860I AORUS PRO ICE", "gigabyte-b860i-aorus-pro-ice.json", 5},
    {0x8950, "H810M H", "gigabyte-h810m-h.json", 2},
    // Exact model and ARGB commands stated by both OpenRGB and SignalRGB. everyShippedBoard covers all others.
    {0x5702, "B550 AORUS ELITE", "gigabyte-b550-aorus-elite.json", 5},
    {0x5702, "B550 AORUS PRO", "gigabyte-b550-aorus-pro.json", 5},
    {0x5702, "B550M AORUS PRO", "gigabyte-b550m-aorus-pro.json", 5},
    {0x5702, "B550I AORUS PRO AX", "gigabyte-b550i-aorus-pro-ax.json", 5, 1},
    {0x5702, "B760M AORUS ELITE AX", "gigabyte-b760m-aorus-elite-ax.json", 5},
    {0x5702, "Z690 AORUS MASTER", "gigabyte-z690-aorus-master.json", 5},
    {0x8297, "X570 AORUS ELITE", "gigabyte-x570-aorus-elite.json", 5},
    {0x8297, "X570 AORUS ELITE WIFI", "gigabyte-x570-aorus-elite-wifi.json", 5},
    {0x8297, "X570 AORUS PRO WIFI", "gigabyte-x570-aorus-pro-wifi.json", 5},
    {0x8297, "X570 AORUS ULTRA", "gigabyte-x570-aorus-ultra.json", 5},
    {0x5711, "X870E AORUS PRO ICE", "gigabyte-x870e-aorus-pro-ice.json", 5, 3},
    {0x5711, "Z890 GAMING X WIFI7", "gigabyte-z890-gaming-x-wifi7.json", 5, 3}
}};

const std::array<int, 4> commands{{0x58, 0x59, 0x62, 0x63}};

DeviceProfile profile(const Board& board = boards[0])
{
    DeviceProfile result;
    result.id = "test.gigabyte"; result.driverId = "gigabyte.fusion2-usb"; result.name = board.model;
    result.match = {{"vendorId", 0x048d}, {"productId", board.pid}, {"usagePage", 0xff89},
        {"usage", 0xcc}, {"boardManufacturer", manufacturer}, {"boardModel", board.model}};
    for (int slot = 0; slot < board.headers; ++slot) {
        ChannelProfile channel;
        channel.id = QString("Header%1").arg(slot + 1); channel.maxLeds = 120; channel.direct = true;
        channel.address = {{"zone", board.firstZone + slot}, {"command", commands[std::size_t(slot)]}};
        result.channels.append(channel);
    }
    return result;
}
DeviceIdentity identity(const DeviceProfile& data)
{
    DeviceIdentity result;
    result.path = "fake-gigabyte"; result.vendorId = 0x048d;
    result.productId = quint16(data.match["productId"].toInt());
    result.boardManufacturer = manufacturer; result.boardModel = data.match["boardModel"].toString();
    result.usagePage = 0xff89; result.usage = 0xcc;
    return result;
}
using Bytes = std::vector<std::uint8_t>;
Bytes command(int opcode, int value = 0)
{
    Bytes result(64, 0); result[0] = 0xcc; result[1] = std::uint8_t(opcode);
    result[2] = std::uint8_t(value); return result;
}
Bytes info(std::uint32_t first = 0x00010002, std::uint32_t second = 0x00020100)
{
    Bytes result(64, 0); result[0] = 0xcc;
    for (int byte = 0; byte < 4; ++byte) {
        result[44 + byte] = std::uint8_t(first >> (8 * byte));
        result[48 + byte] = std::uint8_t(second >> (8 * byte));
    }
    return result;
}
void replies(FakeHidDevice& hid, int pid = 0x8297, std::uint32_t first = 0x00010002,
    std::uint32_t second = 0x00020100)
{
    hid.featureReportQueue.push_back(info(first, second));
    if (pid == 0x5711) { Bytes extra(64, 0); extra[0] = 0xcc; hid.featureReportQueue.push_back(extra); }
}
class ScriptedHid final : public FakeHidDevice {
public:
    bool sendFeatureReport(const std::uint8_t* bytes, std::size_t length) override
    {
        const bool sent = FakeHidDevice::sendFeatureReport(bytes, length);
        return sent && int(sentReports.size()) != failAt;
    }
    bool writeOutputReport(const std::uint8_t*, std::size_t) override { ++outputWrites; return false; }
    int failAt = -1, outputWrites = 0;
};
bool complete(IDriver& driver, const QString& id, const QVector<RgbColor>& colors)
{
    if (!driver.pushColors(id, colors)) return false;
    if (driver.framePending()) { QTest::qWait(55); if (!driver.pushColors(id, colors)) return false; }
    return !driver.framePending();
}
bool onlyApprovedCommands(const ScriptedHid& hid)
{
    for (const auto& packet : hid.sentReports)
        if (packet.size() != 64 || packet[0] != 0xcc ||
            (packet[1] != 0x60 && packet[1] != 0x61 && packet[1] != 0x32 &&
             packet[1] != 0x58 && packet[1] != 0x59 && packet[1] != 0x62 && packet[1] != 0x63)) return false;
    return hid.outputWrites == 0 && hid.readInputReportCalls == 0;
}
}

class GigabyteFusion2Test : public QObject {
    Q_OBJECT
    ModuleRegistry modules_;
private slots:
    void initTestCase()
    {
        QString error;
        QVERIFY2(modules_.load(TEST_MODULE_PATH, &error), qPrintable(error));
        QCOMPARE(modules_.moduleIds(), QStringList{"gigabyte.fusion2-usb"});
    }
    void profilesAndPassiveLifecycle()
    {
        for (const auto& board : boards) {
            const auto data = DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath(board.file));
            QString error; QVERIFY2(modules_.acceptsProfile(data, &error), qPrintable(error));
            QCOMPARE(data.channels.size(), board.headers);
            QCOMPARE(data.match, profile(board).match);
            for (int slot = 0; slot < board.headers; ++slot) {
                QCOMPARE(data.channels[slot].address, profile(board).channels[slot].address);
                QCOMPARE(data.channels[slot].maxLeds, 120);
                QVERIFY(data.channels[slot].direct); QVERIFY(data.channels[slot].nativeModes.isEmpty());
            }
            ScriptedHid hid;
            auto driver = modules_.create(identity(data), data, hid, &error);
            QVERIFY2(driver, qPrintable(error)); // Even a closed transport is inert at construction.
            QCOMPARE(driver->driver().discoverLeds().status, DiscoveryStatus::Unknown);
            QVERIFY(!driver->driver().framePending());
            QVERIFY(hid.operations.empty());
            QVERIFY(!driver->driver().pushColors(data.channels[0].id, {{1,2,3}}));
            QVERIFY(hid.operations.empty());
            QVERIFY(hid.open(0x048d, std::uint16_t(board.pid)));
            replies(hid, board.pid);
            QVERIFY(complete(driver->driver(), data.channels[0].id, {{1,2,3}}));
            QVERIFY(onlyApprovedCommands(hid));
            const auto before = hid.operations.size(); driver.reset(); QCOMPARE(hid.operations.size(), before);
        }
    }
    void everyShippedBoard()
    {
        // Counts as qualified on 2026-12-19 (docs/GIGABYTE_FUSION2_USB.md): controller -> header count -> boards.
        const QMap<int, QMap<int, int>> expected{{0x5702, {{1, 73}, {2, 208}}}, {0x5711, {{1, 1}, {2, 23}, {3, 125}, {4, 6}}},
            {0x8297, {{1, 3}, {2, 6}}}, {0x8950, {{1, 1}, {2, 13}}}};
        QMap<int, QMap<int, int>> counts; QSet<QString> ids, matches;
        for (const auto& file : QDir(PROFILE_DIRECTORY).entryInfoList({"gigabyte-*.json"})) {
            const auto data = DeviceProfile::load(file.filePath());
            if (data.driverId != "gigabyte.fusion2-usb") continue;
            const auto name = file.fileName();
            QString error; QVERIFY2(modules_.acceptsProfile(data, &error), qPrintable(name + error));
            const auto model = data.match["boardModel"].toString(); const int pid = data.match["productId"].toInt();
            QVERIFY2(data.untested && data.name.startsWith("Gigabyte " + model), qPrintable(name));
            // Two profiles for one board and controller would make the assignment ambiguous.
            const auto key = model.toLower() + QString::number(pid);
            QVERIFY2(!ids.contains(data.id) && !matches.contains(key), qPrintable(name)); ids.insert(data.id); matches.insert(key);
            for (int slot = 0; slot < data.channels.size(); ++slot) // No gaps: a single header is always the first one.
                QCOMPARE(data.channels[slot].address["command"].toInt(), commands[std::size_t(slot)]);
            ++counts[pid][int(data.channels.size())];
        }
        QCOMPARE(counts, expected);
        for (const auto* file : {"gigabyte-b550i-aorus-pro-ax.json", "gigabyte-b760i-aorus-pro.json", "gigabyte-b760i-aorus-pro-ddr4.json",
                 // Command 59 is the IO cover there; both ARGB headers share command 58 (Gigabyte's zone map and OpenRGB).
                 "gigabyte-x570-aorus-master.json", "gigabyte-x570-aorus-xtreme.json"})
            QCOMPARE(DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath(file)).channels.size(), 1);
        // Three headers in OpenRGB, two in Gigabyte's own table, which decides.
        for (const auto* file : {"gigabyte-b840m-h.json", "gigabyte-b650e-aorus-stealth-ice.json"})
            QCOMPARE(DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath(file)).channels.size(), 2);
    }
    void strictProfileValidation()
    {
        const auto good = profile(); QString error;
        const auto reject = [&](const DeviceProfile& bad) {
            return !modules_.acceptsProfile(bad, &error) && !error.isEmpty();
        };
        auto bad = good; bad.driverId = "other"; QVERIFY(reject(bad));
        for (const auto& key : good.match.keys()) {
            bad = good; bad.match.remove(key); QVERIFY2(reject(bad), qPrintable(key));
        }
        for (const auto& key : {"vendorId", "productId", "usagePage", "usage"}) {
            for (const QJsonValue value : {QJsonValue(1), QJsonValue(1.5), QJsonValue("1"), QJsonValue(true)}) {
                bad = good; bad.match[key] = value; QVERIFY2(reject(bad), key);
            }
        }
        bad = good; bad.match["boardManufacturer"] = "Gigabyte"; QVERIFY(reject(bad));
        for (const QJsonValue model : {QJsonValue(" "), QJsonValue(7)}) { bad = good; bad.match["boardModel"] = model; QVERIFY(reject(bad)); }
        bad = good; bad.match["boardModle"] = "typo"; QVERIFY(reject(bad));
        bad = good; bad.match["interfaceNumber"] = 0; QVERIFY(reject(bad));
        bad = good; bad.match["transport"] = "pawnio"; QVERIFY(reject(bad));
        bad = good; bad.match["vendorId"] = 0x0414; bad.match["productId"] = 0xa100; QVERIFY(reject(bad));
        bad = good; bad.match["productId"] = 0x8950; QVERIFY(reject(bad)); // Other effect zones on this controller.
        bad = good; bad.channels.clear(); QVERIFY(reject(bad));
        bad = good; bad.channels.append(good.channels[0]); QVERIFY(reject(bad));
        bad = good; bad.channels[1].id = bad.channels[0].id; QVERIFY(reject(bad));
        bad = good; bad.channels[1].address = bad.channels[0].address; QVERIFY(reject(bad));
        for (int count : {0, 121, 1024}) { bad = good; bad.channels[0].maxLeds = count; QVERIFY(reject(bad)); }
        bad = good; bad.channels[0].fixedLeds = 1; QVERIFY(reject(bad));
        bad = good; bad.channels[0].direct = false; QVERIFY(reject(bad));
        bad = good; bad.channels[0].nativeModes = {"static"}; QVERIFY(reject(bad));
        bad = good; bad.channels[0].id = " "; QVERIFY(reject(bad));
        for (const auto& key : {"zone", "command"}) {
            bad = good; bad.channels[0].address.remove(key); QVERIFY(reject(bad));
            bad = good; bad.channels[0].address[key] = 2.5; QVERIFY(reject(bad));
            bad = good; bad.channels[0].address[key] = "5"; QVERIFY(reject(bad));
        }
        bad = good; bad.channels[0].address["zone"] = 0; QVERIFY(reject(bad));
        bad = good; bad.channels[0].address["command"] = 0x59; QVERIFY(reject(bad));
        bad = good; bad.channels[0].address["save"] = true; QVERIFY(reject(bad));
        bad = good; bad.channels[0].kind = "rgb-12v"; QVERIFY(reject(bad));
        // Headers 3 and 4 exist on IT5711 only, each with its own zone.
        const auto four = profile({0x5711, "X870E AORUS MASTER", "", 5, 4}); QVERIFY(modules_.acceptsProfile(four, &error));
        for (int pid : {0x8297, 0x5702}) { bad = four; bad.match["productId"] = pid; QVERIFY(reject(bad)); }
        bad = profile({0x8950, "H810M H", "", 2, 3}); QVERIFY(reject(bad));
        bad = four; bad.channels[2].address["zone"] = 8; QVERIFY(reject(bad));
        bad = four; bad.channels[2].address["command"] = 0x5a; QVERIFY(reject(bad));
        bad = four; bad.channels[3].address["command"] = 0x64; QVERIFY(reject(bad)); // Onboard strip, not a header.
    }
    void descriptorSelection()
    {
        const auto data = profile();
        HidDescriptor endpoint; endpoint.path = "one"; endpoint.vendorId = 0x048d; endpoint.productId = 0x8297;
        endpoint.usagePage = 0xff89; endpoint.usage = 0xcc; endpoint.interfaceNumber = 0;
        auto other = endpoint; other.path = "two"; other.interfaceNumber = 1;
        const BoardIdentity board{manufacturer, "X570 GAMING X"};
        QCOMPARE(findProfileCandidates({endpoint, other}, board, {data}).size(), 2);
        QVERIFY(findProfileCandidates({endpoint}, {}, {data}).isEmpty());
        other.usage = 1; QVERIFY(findProfileCandidates({other}, board, {data}).isEmpty());
        other = endpoint; other.usagePage = 1; QVERIFY(findProfileCandidates({other}, board, {data}).isEmpty());
    }
    void calibrationGoldenReports()
    {
        // Payload as OpenRGB SetStripColors writes it: position bo_r carries red. Its lookup table labels the two cyclic
        // orders (00020001, 00010200) the other way round than its own DecodeCalibrationBuffer and SetStripColors.
        const std::array<std::uint32_t, 6> calibration{{0x00020100,0x00020001,0x00010002,0x00010200,0x00000102,0x00000201}};
        const std::array<std::array<std::uint8_t, 3>, 6> payload{{
            {{0x56,0x34,0x12}}, {{0x34,0x56,0x12}}, {{0x34,0x12,0x56}},
            {{0x56,0x12,0x34}}, {{0x12,0x34,0x56}}, {{0x12,0x56,0x34}}
        }};
        for (std::size_t order = 0; order < calibration.size(); ++order) {
            ScriptedHid hid; QVERIFY(hid.open(1,2)); replies(hid, 0x8297, calibration[order]);
            const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
            auto& driver = instance->driver();
            QVERIFY(driver.pushColors("Header1", {{0x12,0x34,0x56}})); QVERIFY(driver.framePending());
            QCOMPARE(hid.sentReports.size(), std::size_t{2});
            QVERIFY(hid.sentReports[0] == command(0x60)); QVERIFY(hid.sentReports[1] == command(0x32, 1));
            QCOMPARE(hid.operations.size(), std::size_t{3}); QCOMPARE(hid.operations[1][0], std::uint8_t('G'));
            QTest::qWait(55);
            QVERIFY(driver.pushColors("Header1", {{0x12,0x34,0x56}})); QVERIFY(!driver.framePending());
            auto expected = command(0x58); expected[4] = 3;
            std::copy(payload[order].begin(), payload[order].end(), expected.begin() + 5);
            QVERIFY(hid.sentReports.back() == expected);
            const auto before = hid.operations.size();
            QVERIFY(driver.pushColors("Header1", {{0x12,0x34,0x56}})); QCOMPARE(hid.operations.size(), before);
            QVERIFY(onlyApprovedCommands(hid));
        }
    }
    void stripChunkBoundaries()
    {
        ScriptedHid hid; QVERIFY(hid.open(1,2)); replies(hid);
        const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
        QVERIFY(complete(instance->driver(), "Header1", {{9,8,7}}));
        for (int count : {1,18,19,20,38,119,120}) {
            QVector<RgbColor> colors;
            for (int led = 0; led < count; ++led) colors.append({quint8(led),quint8(led+1),quint8(led+2)});
            const auto before = hid.sentReports.size();
            QVERIFY(instance->driver().pushColors("Header1", colors));
            QCOMPARE(hid.sentReports.size() - before, std::size_t((count+18)/19));
            for (int start = 0, packet = 0; start < count; start += 19, ++packet) {
                const int leds = std::min(19, count-start); auto expected = command(0x58);
                expected[2] = std::uint8_t(start*3); expected[3] = std::uint8_t((start*3)>>8); expected[4] = std::uint8_t(leds*3);
                for (int led = 0; led < leds; ++led) {
                    expected[5+led*3] = colors[start+led].g; expected[6+led*3] = colors[start+led].r;
                    expected[7+led*3] = colors[start+led].b;
                }
                QVERIFY(hid.sentReports[before+std::size_t(packet)] == expected);
            }
        }
        const auto before = hid.operations.size();
        QVERIFY(!instance->driver().pushColors("Header1", {}));
        QVERIFY(!instance->driver().pushColors("Header1", QVector<RgbColor>(121)));
        QVERIFY(!instance->driver().pushColors("unknown", {{1,2,3}}));
        QVERIFY(!instance->driver().setNativeMode("Header1", {}));
        QCOMPARE(hid.operations.size(), before); QVERIFY(onlyApprovedCommands(hid));
    }
    void peersAndFailureInvalidateCaches()
    {
        ScriptedHid hid; QVERIFY(hid.open(1,2)); replies(hid); replies(hid);
        const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
        auto& driver = instance->driver();
        QVERIFY(driver.pushColors("Header1", {{1,2,3}}));
        QVERIFY(driver.pushColors("Header2", {{4,5,6}})); QVERIFY(driver.framePending());
        QCOMPARE(hid.sentReports.size(), std::size_t{4});
        QVERIFY(hid.sentReports[3] == command(0x32,3));
        QTest::qWait(55); QVERIFY(driver.pushColors("Header1", {{1,2,3}}));
        QVERIFY(driver.pushColors("Header2", {{4,5,6}}));
        auto expected = command(0x59); expected[4]=3; expected[5]=6; expected[6]=5; expected[7]=4;
        QVERIFY(hid.sentReports.back() == expected); // Header2 uses its own BGR calibration.
        hid.failAt = int(hid.sentReports.size()) + 1;
        QVERIFY(!driver.pushColors("Header1", {{7,8,9}})); QVERIFY(!driver.framePending());
        hid.failAt = -1; replies(hid);
        const auto retry = hid.sentReports.size();
        QVERIFY(complete(driver, "Header1", {{7,8,9}}));
        QVERIFY(hid.sentReports[retry] == command(0x60));
        QVERIFY(hid.sentReports[retry+1] == command(0x32,3)); // Failure must not drop the peer's session bit.
        replies(hid); const auto peerRetry = hid.sentReports.size();
        QVERIFY(complete(driver, "Header2", {{4,5,6}}));
        QVERIFY(hid.sentReports[peerRetry] == command(0x60));
        QCOMPARE(hid.sentReports.size(), peerRetry+2); // Calibration + full peer frame, no unchanged mask write.
        QVERIFY(onlyApprovedCommands(hid));
    }
    void everyWriteFailureRetriesWholeFrame()
    {
        // Fail calibration request, mode activation, and every chunk of a 120-LED frame.
        for (int failAt = 1; failAt <= 9; ++failAt) {
            ScriptedHid hid; QVERIFY(hid.open(1,2)); replies(hid); hid.failAt = failAt;
            const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
            QVector<RgbColor> colors(120, {1,2,3});
            bool result = instance->driver().pushColors("Header1", colors);
            if (result) { QTest::qWait(55); result = instance->driver().pushColors("Header1", colors); }
            QVERIFY(!result); QVERIFY(!instance->driver().framePending());
            hid.featureReportQueue.clear(); replies(hid); hid.failAt = -1;
            const auto retry = hid.sentReports.size();
            QVERIFY(complete(instance->driver(), "Header1", colors));
            QCOMPARE(hid.sentReports.size(), retry+9);
            QVERIFY(hid.sentReports[retry] == command(0x60)); QVERIFY(hid.sentReports[retry+1] == command(0x32,1));
            for (int packet = 0; packet < 7; ++packet) {
                const auto& report = hid.sentReports[retry+2+std::size_t(packet)];
                QCOMPARE(report[1], std::uint8_t(0x58));
                QCOMPARE(int(report[2]) | (int(report[3])<<8), packet*57);
            }
            const auto unchanged = hid.operations.size();
            QVERIFY(instance->driver().pushColors("Header1", colors)); QCOMPARE(hid.operations.size(), unchanged);
            QVERIFY(onlyApprovedCommands(hid));
        }
    }
    void invalidCalibrationNeverArms()
    {
        std::vector<Bytes> badReplies{Bytes{}, Bytes(63, 0), info(0), info(0x00000001),
            info(0x00030100), info(0x01010002)};
        auto wrongId = info(); wrongId[0]=0; badReplies.push_back(wrongId);
        for (const auto& response : badReplies) {
            ScriptedHid hid; QVERIFY(hid.open(1,2)); hid.featureReportQueue.push_back(response);
            const auto data = profile(); auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
            QVERIFY(!instance->driver().pushColors("Header1", {{1,2,3}}));
            QCOMPARE(hid.sentReports.size(), std::size_t{1}); QVERIFY(hid.sentReports[0] == command(0x60));
            replies(hid); QVERIFY(complete(instance->driver(), "Header1", {{1,2,3}}));
            QVERIFY(onlyApprovedCommands(hid));
        }
    }
    void secondControllerIsRefused()
    {
        // Boards with two controllers list both under one profile. Number 1 drives onboard LEDs with the same commands,
        // so it must be refused right after the identifying read, with a reason the user can act on.
        const auto data = DeviceProfile::load(QDir(PROFILE_DIRECTORY).filePath("gigabyte-z790-aorus-master.json"));
        const auto device = identity(data);
        auto hid = std::make_unique<ScriptedHid>(); QVERIFY(hid->open(1,2));
        auto secondary = info(); secondary[2] = 1; hid->featureReportQueue.push_back(secondary);
        {
            ScriptedHid direct; QVERIFY(direct.open(1,2)); direct.featureReportQueue.push_back(secondary);
            auto instance = modules_.create(device, data, direct, nullptr); QVERIFY(instance);
            QVERIFY_THROWS_EXCEPTION(std::runtime_error, instance->driver().pushColors("Header1", {{1,2,3}}));
            QCOMPARE(direct.sentReports.size(), std::size_t{1}); QVERIFY(direct.sentReports[0] == command(0x60));
            QVERIFY(!instance->driver().framePending());
        }
        OutputSession session; QVERIFY(session.connect(modules_, device, data, std::move(hid)));
        OutputFrame frame{device.path, data.id, {}}; frame.channels.append({"Header1", true, {}, {{1,2,3}}});
        QVERIFY(session.stage(frame)); QVERIFY(!session.flush());
        QVERIFY2(session.error().contains("second lighting controller"), qPrintable(session.error()));
    }
    void it5711ExtraReadAndFailures()
    {
        for (int failure = 0; failure < 4; ++failure) {
            ScriptedHid hid; QVERIFY(hid.open(1,2)); hid.featureReportQueue.push_back(info());
            Bytes extra(64,0); extra[0]=0xcc;
            if (failure==0) hid.failAt=2;
            if (failure==1) extra.resize(63);
            if (failure==2) extra[0]=0;
            hid.featureReportQueue.push_back(extra);
            const auto data = profile(boards[2]); auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
            const bool result = instance->driver().pushColors("Header1", {{1,2,3}});
            QCOMPARE(result, failure==3);
            QVERIFY(hid.sentReports[0] == command(0x60)); QVERIFY(hid.sentReports[1] == command(0x61));
            if (failure!=3) {
                QCOMPARE(hid.sentReports.size(), std::size_t{2});
                hid.failAt=-1; hid.featureReportQueue.clear(); replies(hid, 0x5711);
            }
            QVERIFY(complete(instance->driver(), "Header1", {{1,2,3}}));
            QVERIFY(onlyApprovedCommands(hid));
        }
    }
    void it5711ThirdAndFourthHeader()
    {
        // Command, direct-mode bit and CC61 slot as OpenRGB and Gigabyte's own software state them. Each header gets a
        // different order, so a swapped slot shows up in the payload.
        Bytes extra(64, 0); extra[0] = 0xcc; extra[4] = 1; extra[6] = 2; extra[9] = 1; extra[10] = 2; // 00020001, 00020100
        ScriptedHid hid; QVERIFY(hid.open(1,2));
        const auto data = profile({0x5711, "X870E AORUS MASTER", "", 5, 4});
        auto instance = modules_.create(identity(data), data, hid, nullptr); QVERIFY(instance);
        auto& driver = instance->driver();
        const std::array<int, 4> masks{{0x01, 0x03, 0x0b, 0x1b}};
        const std::array<std::array<std::uint8_t, 3>, 4> payload{{{{0x34,0x12,0x56}}, {{0x56,0x34,0x12}}, {{0x34,0x56,0x12}}, {{0x56,0x34,0x12}}}};
        for (std::size_t header = 0; header < 4; ++header) {
            hid.featureReportQueue.push_back(info()); hid.featureReportQueue.push_back(extra);
            const auto before = hid.sentReports.size();
            QVERIFY(complete(driver, data.channels[int(header)].id, {{0x12,0x34,0x56}}));
            QCOMPARE(hid.sentReports.size(), before + 4);
            QVERIFY(hid.sentReports[before] == command(0x60)); QVERIFY(hid.sentReports[before + 1] == command(0x61));
            QVERIFY(hid.sentReports[before + 2] == command(0x32, masks[header])); // Peers keep their bits.
            auto expected = command(commands[header]); expected[4] = 3;
            std::copy(payload[header].begin(), payload[header].end(), expected.begin() + 5);
            QVERIFY(hid.sentReports.back() == expected);
        }
        QVERIFY(onlyApprovedCommands(hid));

        // Header 3 alone switches only its own bit; an OFF slot fails before any switch and does not affect header 1.
        ScriptedHid single; QVERIFY(single.open(1,2));
        auto other = modules_.create(identity(data), data, single, nullptr); QVERIFY(other);
        replies(single, 0x5711);
        QVERIFY(!other->driver().pushColors("Header3", {{1,2,3}})); QCOMPARE(single.sentReports.size(), std::size_t{2});
        replies(single, 0x5711); QVERIFY(complete(other->driver(), "Header1", {{1,2,3}}));
        QVERIFY(single.sentReports[4] == command(0x32, 0x01));
        ScriptedHid third; QVERIFY(third.open(1,2)); third.featureReportQueue.push_back(info(0, 0)); third.featureReportQueue.push_back(extra);
        auto alone = modules_.create(identity(data), data, third, nullptr); QVERIFY(alone);
        QVERIFY(complete(alone->driver(), "Header3", {{1,2,3}})); QVERIFY(third.sentReports[2] == command(0x32, 0x08));
        QVERIFY(onlyApprovedCommands(single)); QVERIFY(onlyApprovedCommands(third));
    }
    void outputSessionRetainsStaticFrame()
    {
        auto hid = std::make_unique<ScriptedHid>(); auto* observed = hid.get();
        QVERIFY(hid->open(1,2)); replies(*hid); replies(*hid);
        const auto data = profile(); const auto device = identity(data);
        OutputSession session; QVERIFY(session.connect(modules_, device, data, std::move(hid)));
        OutputFrame frame{device.path, data.id, {}};
        frame.channels.append({"Header1", true, {}, {{1,2,3}}});
        frame.channels.append({"Header2", true, {}, {{4,5,6}}});
        QVERIFY(session.stage(frame)); QVERIFY(session.flush()); QVERIFY(session.hasPendingFrame());
        QCOMPARE(observed->sentReports.size(), std::size_t{4});
        QTest::qWait(55); QVERIFY(session.flush()); QVERIFY(!session.hasPendingFrame());
        QCOMPARE(observed->sentReports.size(), std::size_t{6});
        QVERIFY(session.stage(frame)); QVERIFY(session.flush());
        QCOMPARE(observed->sentReports.size(), std::size_t{6});
        QVERIFY(onlyApprovedCommands(*observed));
    }
};
QTEST_GUILESS_MAIN(GigabyteFusion2Test)
#include "test_gigabyte_fusion2.moc"
