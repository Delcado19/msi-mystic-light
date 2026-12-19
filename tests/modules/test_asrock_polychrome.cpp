#include "modules/ModuleRegistry.h"
#include "hid/FakeHidDevice.h"
#include <QtTest>
#include <stdexcept>

namespace {
using Bytes = std::vector<std::uint8_t>;
DeviceProfile profile() { return DeviceProfile::load(TEST_PROFILE_PATH); }
DeviceIdentity identity()
{
    DeviceIdentity device;
    device.path = "fake-hid-path";
    device.vendorId = 0x26ce;
    device.productId = 0x01a2;
    return device;
}
// Answers the two questions by table number; everything else stays unanswered, as ASRock's software expects.
class Board : public FakeHidDevice {
public:
    Board(Bytes leds, std::uint8_t active) : leds_(std::move(leds)), active_(active) { open(1, 2); }
    std::size_t readInputReport(std::uint8_t* buffer, std::size_t length) override
    {
        ++readInputReportCalls;
        if (sentReports.empty() || sentReports.back()[1] != 0x14 || !answers) return 0;
        Bytes reply(64);
        if (sentReports.back()[3] == 2) std::copy(leds_.begin(), leds_.end(), reply.begin() + 4);
        if (sentReports.back()[3] == 1) reply[4] = active_;
        std::copy_n(reply.begin(), std::min(length, reply.size()), buffer);
        return reply.size();
    }
    bool answers = true;
private:
    Bytes leds_;
    std::uint8_t active_;
};
Bytes report(Bytes head) { head.resize(65); return head; }
}

class AsrockPolychromeTest : public QObject {
    Q_OBJECT
    ModuleRegistry modules_;
    std::unique_ptr<DriverInstance> driver(IHidDevice& board)
    {
        QString error;
        auto result = modules_.create(identity(), profile(), board, &error);
        if (!result) qWarning() << error;
        return result;
    }
private slots:
    void initTestCase()
    {
        QString error;
        QVERIFY2(modules_.load(TEST_MODULE_PATH, &error), qPrintable(error));
    }

    void acceptsProfile_rejectsBadInput()
    {
        QString error;
        const auto good = profile();
        QVERIFY2(modules_.acceptsProfile(good, &error), qPrintable(error));
        QVERIFY(good.untested); // Never run on real hardware
        const auto rejected = [&](auto change) { auto bad = good; change(bad); return !modules_.acceptsProfile(bad, &error); };
        QVERIFY(rejected([](DeviceProfile& p) { p.match["vendorId"] = 1; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.match["productId"] = 0x01a6; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.match["usage"] = 1; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.driverId = "other.driver"; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.channels.clear(); }));
        QVERIFY(rejected([](DeviceProfile& p) { p.channels[1].address["zone"] = 0; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.channels[7].address["zone"] = 8; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.channels[2].maxLeds = 121; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.channels[0].maxLeds = 2; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.channels[0].direct = false; }));
        QVERIFY(rejected([](DeviceProfile& p) { p.channels[0].nativeModes = {"static"}; }));
    }

    void frameCarriesActiveZonesBackToBack()
    {
        // RGB1 1, ARGB1 3, chipset 2 are active; RGB2 1 and 30 LEDs of I/O cover are reported but absent: total 37.
        Board board({1, 1, 3, 0, 2, 30, 0, 0}, 0x15);
        const auto bound = driver(board);
        QVERIFY(bound);
        QVERIFY(board.sentReports.empty());
        QVERIFY(bound->driver().pushColors("ARGB1", {{0x11, 0x22, 0x33}, {0x44, 0x55, 0x66}}));
        QVERIFY(!bound->driver().framePending());
        const std::vector<Bytes> expected{
            report({0, 0x14, 0, 2}), report({0, 0x14, 0, 1}),
            // Red, green, blue; the dark 12 V header comes first, the third ARGB LED and the chipset stay dark.
            report({0, 0x10, 0, 0xff, 0xe3, 0, 0, 37, 0, 0, 0, 0, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}),
            report({0, 0x10, 0, 0xff, 0xe4})}; // 18 + 19 = 37
        QVERIFY(board.sentReports == expected);
        QCOMPARE(board.readInputReportCalls, 2); // Frames are not read back.
    }

    void longStripContinuesInE4Reports()
    {
        Board board({0, 0, 120, 120, 0, 0, 0, 80}, 0x8c); // 320 LEDs = 0x0140
        const auto bound = driver(board);
        QVector<RgbColor> strip;
        for (int i = 0; i < 120; ++i) strip.append({quint8(i + 1), 0, 0});
        QVERIFY(bound->driver().pushColors("ARGB1", strip));
        QCOMPARE(board.sentReports.size(), std::size_t(2 + 1 + 16)); // (320 - 18) / 19, rounded up
        QCOMPARE(int(board.sentReports[2][7]), 0x40);
        QCOMPARE(int(board.sentReports[2][8]), 0x01);
        QCOMPARE(int(board.sentReports[2][9 + 17 * 3]), 18);
        QCOMPARE(int(board.sentReports[3][4]), 0xe4);
        QCOMPARE(int(board.sentReports[3][5]), 19);
        QCOMPARE(int(board.sentReports[3][5 + 18 * 3]), 37);
        QCOMPARE(int(board.sentReports[4][5]), 38);
    }

    void reportCountFollowsAsrocksLoop()
    {
        for (const auto& [leds, reports] : {std::pair{17, 1}, {18, 2}, {19, 2}, {37, 2}, {38, 3}}) {
            Board board({0, 0, std::uint8_t(leds), 0, 0, 0, 0, 0}, 0x04);
            QVERIFY(driver(board)->driver().pushColors("ARGB1", {{1, 2, 3}}));
            QCOMPARE(int(board.sentReports.size()) - 2, reports);
        }
    }

    void zonesShareOneFrameEvery50Milliseconds()
    {
        Board board({1, 0, 2, 0, 0, 0, 0, 0}, 0x05);
        const auto bound = driver(board);
        auto& out = bound->driver();
        QVERIFY(out.pushColors("RGB1", {{1, 2, 3}}));
        QCOMPARE(board.sentReports.size(), std::size_t(3));
        QVERIFY(out.pushColors("ARGB1", {{4, 5, 6}}));
        QVERIFY(out.framePending());
        QCOMPARE(board.sentReports.size(), std::size_t(3));
        QTest::qWait(60);
        QVERIFY(out.pushColors("RGB1", {{1, 2, 3}}));
        QVERIFY(!out.framePending());
        QCOMPARE(board.sentReports.size(), std::size_t(4));
        QVERIFY(board.sentReports[3] == report({0, 0x10, 0, 0xff, 0xe3, 0, 0, 3, 0, 1, 2, 3, 4, 5, 6}));
        // Already sent with the frame above: nothing left to do, so a still picture does not repeat at full rate.
        QVERIFY(out.pushColors("ARGB1", {{4, 5, 6}}));
        QVERIFY(!out.framePending());
        QCOMPARE(board.sentReports.size(), std::size_t(4));
    }

    void neverSavesOrChangesTheBoardConfiguration()
    {
        Board board({1, 1, 80, 80, 5, 4, 6, 80}, 0xff);
        const auto bound = driver(board);
        for (const auto& channel : profile().channels) {
            QVERIFY(bound->driver().pushColors(channel.id, {{9, 9, 9}}));
            QTest::qWait(55);
        }
        for (const auto& sent : board.sentReports)
            QVERIFY(sent[1] == 0x14 || (sent[1] == 0x10 && sent[3] == 0xff && (sent[4] == 0xe3 || sent[4] == 0xe4)));
        QVERIFY(!bound->driver().setNativeMode("RGB1", {}));
    }

    void refusesWhatTheBoardDoesNotHave()
    {
        Board board({1, 1, 2, 30, 0, 0, 0, 0}, 0x15); // Header 2 inactive, chipset active without LEDs
        const auto bound = driver(board);
        auto& out = bound->driver();
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, out.pushColors("ARGB2", {{1, 2, 3}}));
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, out.pushColors("PCH", {{1, 2, 3}}));
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, out.pushColors("ARGB1", {{1, 2, 3}, {1, 2, 3}, {1, 2, 3}}));
        QVERIFY(!out.pushColors("RGB1", {}));
        QVERIFY(!out.pushColors("NoSuchChannel", {{1, 2, 3}}));
        QCOMPARE(board.sentReports.size(), std::size_t(2)); // Only the two questions
    }

    void sendsNoColorsWithoutAPlausibleAnswer()
    {
        const auto refused = [&](Board& board) {
            const auto bound = driver(board);
            const bool pushed = bound->driver().pushColors("RGB1", {{1, 2, 3}});
            for (const auto& sent : board.sentReports) if (sent[1] != 0x14) return false;
            return !pushed;
        };
        Board silent({1, 0, 0, 0, 0, 0, 0, 0}, 1); silent.answers = false;
        Board tooLong({1, 0, 121, 0, 0, 0, 0, 0}, 1);
        Board nothingActive({1, 0, 0, 0, 0, 0, 0, 0}, 0);
        QVERIFY(refused(silent));
        QVERIFY(refused(tooLong));
        QVERIFY(refused(nothingActive));
        Board failing({1, 0, 0, 0, 0, 0, 0, 0}, 1); failing.sendSucceeds = false;
        QVERIFY(refused(failing));
        Board closed({1, 0, 0, 0, 0, 0, 0, 0}, 1);
        const auto bound = driver(closed);
        closed.close();
        QVERIFY(!bound->driver().pushColors("RGB1", {{1, 2, 3}}));
    }
};

QTEST_GUILESS_MAIN(AsrockPolychromeTest)
#include "test_asrock_polychrome.moc"
