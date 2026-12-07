#include "modules/ModuleRegistry.h"
#include "discovery/HardwareDiscovery.h"
#include "hid/FakeHidDevice.h"
#include <QtTest>
#include <QFile>
#include <QDir>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <stdexcept>

class ModulesTest : public QObject {
    Q_OBJECT
private:
    DeviceProfile profile() const { return DeviceProfile::load(TEST_PROFILE_PATH); }
    QJsonObject profileJson() const
    {
        QFile file(TEST_PROFILE_PATH);
        if (!file.open(QIODevice::ReadOnly)) return {};
        return QJsonDocument::fromJson(file.readAll()).object();
    }
    DeviceIdentity identity() const
    {
        DeviceIdentity device;
        device.path = "fake-hid-path";
        device.vendorId = 0x0db0;
        device.productId = 0x0076;
        device.boardManufacturer = "Micro-Star International Co., Ltd.";
        device.boardModel = "MPG B850 EDGE TI WIFI (MS-7E62)";
        return device;
    }

private slots:
    void ownerProfileUnchanged()
    {
        // The owner's qualified channels take precedence over conflicting reference catalogs.
        QFile file(TEST_PROFILE_PATH);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(QCryptographicHash::hash(file.readAll().replace("\r\n", "\n"), QCryptographicHash::Sha256).toHex(),
                 QByteArray("6303616d2f6b2db3626633104ee6887faf4bc89eb2ccc3854d25ba07741ac9db")); // 7d45222 + hardwareStatus line (bd9f7e0)
        const auto owner = profile();
        const QStringList ids{"JARGB1", "JARGB2", "JARGB3", "EZConnector", "IOShield", "JRGB1"};
        const int zones[]{0, 1, 2, 3, 4, 9};
        const int limits[]{120, 120, 120, 120, 11, 1};
        const int areas[]{1024, 1025, 1026, 2048};
        const QStringList nativeModes{"off", "wave", "steady", "flame", "breathing", "color-ring",
                                      "lightning", "recreation", "meteor", "godlike"};
        QCOMPARE(owner.channels.size(), ids.size());
        for (qsizetype i = 0; i < ids.size(); ++i) {
            const auto& channel = owner.channels[i];
            QCOMPARE(channel.id, ids[i]);
            QCOMPARE(channel.address.value("zone").toInt(), zones[i]);
            QCOMPARE(channel.maxLeds, limits[i]);
            QCOMPARE(channel.fixedLeds, i == 5 ? 1 : 0);
            QCOMPARE(channel.direct, i < 5);
            QCOMPARE(channel.nativeModes, nativeModes);
            QCOMPARE(channel.address.contains("area"), i < 4);
            if (i < 4) QCOMPARE(channel.address.value("area").toInt(), areas[i]);
            QCOMPARE(channel.address.value("componentId").toString(), i == 4 ? QString("msi.ioshield") : QString());
        }
    }

    void shippedMsiProfiles()
    {
        ModuleRegistry registry;
        QString error;
        QVERIFY2(registry.load(TEST_MODULE_PATH, &error), qPrintable(error));
        const QDir source(SOURCE_PROFILE_DIR), deployed(DEPLOYED_PROFILE_DIR);
        const auto files = source.entryList({"msi-*.json"}, QDir::Files, QDir::Name);
        QVERIFY(files.size() > 1);
        QCOMPARE(deployed.entryList({"msi-*.json"}, QDir::Files, QDir::Name), files);
        QSet<QString> ids, models;
        QVector<DeviceProfile> boards;
        for (const auto& file : files) {
            try {
                const auto board = DeviceProfile::load(source.filePath(file));
                QVERIFY2(registry.acceptsProfile(board, &error), qPrintable(file + ": " + error));
                QCOMPARE(board.driverId, QString("msi.gen1"));
                const auto model = board.match.value("boardModel").toString().trimmed().toCaseFolded();
                QVERIFY2(!model.isEmpty() && !models.contains(model), qPrintable(file));
                QVERIFY2(!ids.contains(board.id), qPrintable(file));
                ids.insert(board.id); models.insert(model);
                QSet<QString> channels; QSet<int> zones;
                for (const auto& channel : board.channels) {
                    QVERIFY2(!channels.contains(channel.id), qPrintable(file));
                    const int zone = channel.address.value("zone").toInt(-1);
                    QVERIFY2(!zones.contains(zone), qPrintable(file));
                    channels.insert(channel.id); zones.insert(zone);
                }
                // file(GENERATE) uses native newlines; the separate owner hash pins its source bytes verbatim.
                QFile original(source.filePath(file)), copy(deployed.filePath(file));
                QVERIFY(original.open(QIODevice::ReadOnly)); QVERIFY(copy.open(QIODevice::ReadOnly));
                QCOMPARE(copy.readAll().replace("\r\n", "\n"), original.readAll().replace("\r\n", "\n"));
                boards.append(board);
            } catch (const std::exception& exception) {
                QFAIL(qPrintable(file + ": " + QString::fromUtf8(exception.what())));
            }
        }
        for (const auto& board : boards) {
            auto device = identity();
            const auto model = board.match.value("boardModel").toString();
            QCOMPARE(board.matches(device), model == identity().boardModel);
            device.boardModel = model;
            QVERIFY(board.matches(device));
            device.boardModel = " " + model.toLower() + " ";
            QVERIFY(board.matches(device));
            device.boardModel.clear(); QVERIFY(!board.matches(device));
            device.boardModel = "different board"; QVERIFY(!board.matches(device));
            for (const auto& peer : boards) {
                device.boardModel = peer.match.value("boardModel").toString();
                QCOMPARE(board.matches(device), board.id == peer.id);
            }
            HidDescriptor endpoint; endpoint.path = "fake-profile-test";
            endpoint.vendorId = 0x0db0; endpoint.productId = 0x0076;
            QVERIFY(findProfileCandidates({endpoint}, {}, {board}).isEmpty());
            QCOMPARE(findProfileCandidates({endpoint}, {identity().boardManufacturer, model}, boards).size(), 1);
        }
    }

    void discoveryCandidates()
    {
        auto boardProfile = profile();
        HidDescriptor endpoint;
        endpoint.path = "endpoint-a";
        endpoint.vendorId = 0x0db0; endpoint.productId = 0x76;
        endpoint.interfaceNumber = 0;
        auto second = endpoint; second.path = "endpoint-b"; second.interfaceNumber = 2;
        BoardIdentity board{identity().boardManufacturer, identity().boardModel};
        auto matches = findProfileCandidates({endpoint, second}, board, {boardProfile});
        QCOMPARE(matches.size(), 2); // No unverified first-interface preference.
        QCOMPARE(matches[1].device.path, QString("endpoint-b"));
        QVERIFY(findProfileCandidates({endpoint}, {}, {boardProfile}).isEmpty());
        boardProfile.match.insert("interfaceNumber", 2);
        matches = findProfileCandidates({endpoint, second}, board, {boardProfile});
        QCOMPARE(matches.size(), 1);
        QCOMPARE(matches[0].device.interfaceNumber, 2);
        second.path.clear();
        QVERIFY(findProfileCandidates({second}, board, {boardProfile}).isEmpty());
        auto alias = boardProfile; alias.id = "another-profile";
        second.path = "endpoint-b";
        QCOMPARE(findProfileCandidates({second}, board, {boardProfile, alias}).size(), 2);
    }

    void descriptorMatching()
    {
        auto board = profile();
        auto device = identity();
        QVERIFY(board.matches(device));
        device.boardModel = "MAG B850 TOMAHAWK MAX WIFI";
        QVERIFY(!board.matches(device));
        device.boardModel.clear();
        QVERIFY(!board.matches(device));
        device = identity();
        device.boardModel = " mpg b850 edge ti wifi (ms-7e62) ";
        QVERIFY(board.matches(device));
        device.productId = 1;
        QVERIFY(!board.matches(device));
        device = identity();
        board.match.insert("interfaceNumber", 2);
        board.match.insert("usagePage", 0xff00);
        board.match.insert("usage", 1);
        QVERIFY(!board.matches(device));
        device.interfaceNumber = 2;
        device.usagePage = 0xff00;
        device.usage = 1;
        QVERIFY(board.matches(device));
        device.usage = 2;
        QVERIFY(!board.matches(device));
        board.match.insert("usagePage", 0);
        board.match.insert("usage", 0);
        device.usagePage = -1;
        device.usage = -1;
        QVERIFY(!board.matches(device));
        device.usagePage = 0;
        device.usage = 0;
        QVERIFY(board.matches(device));
    }

    void channelLabelAndKind()
    {
        auto json = profileJson();
        auto channels = json["channels"].toArray();
        auto channel = channels[0].toObject();
        channel.insert("label", "JARGB_V2_1");
        channel.insert("kind", "argb-5v");
        channels[0] = channel;
        json.insert("channels", channels);
        const auto labelled = DeviceProfile::fromJson(json).channels.first();
        QCOMPARE(channelDisplayName(labelled), QString("JARGB_V2_1"));
        QCOMPARE(channelKindText(labelled), QString("5 V ARGB"));
        channel.remove("label");
        channel.remove("kind");
        channels[0] = channel;
        json.insert("channels", channels);
        const auto plain = DeviceProfile::fromJson(json).channels.first();
        QCOMPARE(channelDisplayName(plain), plain.id);
        QVERIFY(channelKindText(plain).isEmpty());
        channel.insert("kind", "rgb-12v");
        channels[0] = channel;
        json.insert("channels", channels);
        QCOMPARE(channelKindText(DeviceProfile::fromJson(json).channels.first()), QString("12 V RGB"));
        channel.insert("kind", "argb-12v");
        channels[0] = channel;
        json.insert("channels", channels);
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::fromJson(json), std::invalid_argument);
    }

    void invalidProfiles()
    {
        auto json = profileJson();
        json.insert("schemaVersion", 2);
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::fromJson(json), std::invalid_argument);
        json = profileJson();
        auto match = json["match"].toObject();
        match.insert("boardModle", "misspelled-selector");
        json.insert("match", match);
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::fromJson(json), std::invalid_argument);
        json = profileJson();
        match = json["match"].toObject();
        match.insert("vendorId", 3504.5);
        json.insert("match", match);
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::fromJson(json), std::invalid_argument);
        json = profileJson();
        auto channels = json["channels"].toArray();
        channels.append(channels[0]);
        json.insert("channels", channels);
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::fromJson(json), std::invalid_argument);
        json = profileJson();
        channels = json["channels"].toArray();
        auto channel = channels[0].toObject();
        channel.insert("fixedLeds", 121);
        channels[0] = channel;
        json.insert("channels", channels);
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::fromJson(json), std::invalid_argument);
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        QFile file(temporary.filePath("broken.json"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{broken");
        file.close();
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::load(file.fileName()), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(DeviceProfile::load(temporary.filePath("missing.json")), std::invalid_argument);
    }

    void loadingAndCompatibility()
    {
        ModuleRegistry registry;
        QString error;
        QVERIFY(!registry.load("missing.dll", &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!registry.load(INCOMPATIBLE_MODULE_PATH, &error));
        QVERIFY(error.contains("Incompatible"));
        QVERIFY(!registry.load(MISSING_INTERFACE_PATH, &error));
        QVERIFY(error.contains("interface"));
        QVERIFY2(registry.load(TEST_MODULE_PATH, &error), qPrintable(error));
        QVERIFY(error.isEmpty());
        QCOMPARE(registry.moduleIds(), QStringList{"msi.gen1"});
        QVERIFY(!registry.load(TEST_MODULE_PATH, &error));
        QVERIFY(error.contains("Duplicate"));
        auto board = profile();
        QVERIFY(registry.acceptsProfile(board, &error));
        board.driverId = "absent.driver";
        QVERIFY(!registry.acceptsProfile(board, &error));
        QVERIFY(error.contains("not loaded"));
        QTemporaryDir emptyDirectory;
        QVERIFY(emptyDirectory.isValid());
        QVERIFY(registry.loadDirectory(emptyDirectory.path()).isEmpty());
        QVERIFY(!registry.loadDirectory(emptyDirectory.filePath("missing")).isEmpty());
    }

    void moduleAddressValidation()
    {
        ModuleRegistry registry;
        QString error;
        QVERIFY(registry.load(TEST_MODULE_PATH, &error));
        auto board = profile();
        board.channels[0].address.insert("zone", 18);
        QVERIFY(!registry.acceptsProfile(board, &error));
        board = profile();
        board.channels[0].address.insert("area", 0x0300);
        QVERIFY(!registry.acceptsProfile(board, &error));
        board = profile();
        board.channels[1].address.insert("zone", 0);
        QVERIFY(!registry.acceptsProfile(board, &error));
        board = profile();
        board.channels[0].nativeModes.append("invented-mode");
        QVERIFY(!registry.acceptsProfile(board, &error));
        board = profile();
        board.match.remove("boardModel");
        QVERIFY(!registry.acceptsProfile(board, &error));
    }

    void independentProtocol()
    {
        ModuleRegistry registry;
        QString error;
        QVERIFY(registry.load(TEST_MODULE_PATH, &error));
        QVERIFY(registry.load(VIRTUAL_MODULE_PATH, &error));
        const auto json = QJsonDocument::fromJson(R"({
            "schemaVersion":1,"id":"test.device","driverId":"test.virtual","name":"Virtual device",
            "match":{"vendorId":123,"productId":456},
            "channels":[{"id":"Virtual","maxLeds":1,"fixedLeds":1,"direct":true,"nativeModes":[],"address":{}}]
        })").object();
        const auto deviceProfile = DeviceProfile::fromJson(json);
        DeviceIdentity device;
        device.path = "virtual-path";
        device.vendorId = 123;
        device.productId = 456;
        FakeHidDevice transport;
        QVERIFY(transport.open(123, 456));
        auto instance = registry.create(device, deviceProfile, transport, &error);
        QVERIFY2(instance != nullptr, qPrintable(error));
        QVERIFY(instance->driver().pushColors("Virtual", {{10, 20, 30}}));
        QVERIFY(transport.sentReports.back() == std::vector<std::uint8_t>({1, 10, 20, 30}));
    }

    void driverLifetimeAndCreation()
    {
        FakeHidDevice transport;
        QVERIFY(transport.open(1, 2));
        std::unique_ptr<DriverInstance> instance;
        {
            ModuleRegistry registry;
            QString error;
            QVERIFY(registry.load(TEST_MODULE_PATH, &error));
            auto wrongDevice = identity();
            wrongDevice.boardModel.clear();
            QVERIFY(!registry.create(wrongDevice, profile(), transport, &error));
            wrongDevice = identity();
            wrongDevice.path.clear();
            QVERIFY(!registry.create(wrongDevice, profile(), transport, &error));
            QVERIFY(transport.sentReports.empty());
            instance = registry.create(identity(), profile(), transport, &error);
            QVERIFY2(instance != nullptr, qPrintable(error));
            QVERIFY(transport.sentReports.empty());
        }
        // The driver remains callable after the registry is destroyed.
        QCOMPARE(instance->driver().discoverLeds().status, DiscoveryStatus::Unknown);
        QVERIFY(transport.sentReports.empty());
        QVERIFY(instance->driver().setNativeMode("IOShield", NativeEffect{}));
        QCOMPARE(transport.sentReports.size(), std::size_t{1});
    }

    void driverWritesAndFailures()
    {
        ModuleRegistry registry;
        QString error;
        QVERIFY(registry.load(TEST_MODULE_PATH, &error));
        FakeHidDevice transport;
        auto instance = registry.create(identity(), profile(), transport, &error);
        QVERIFY(instance != nullptr);
        auto& driver = instance->driver();
        QVERIFY(!driver.pushColors("JARGB1", {{1, 2, 3}}));
        QVERIFY(transport.open(1, 2));
        QVERIFY(!driver.pushColors("IOShield", QVector<RgbColor>(12)));
        QVERIFY(!driver.pushColors("JRGB1", {{1, 2, 3}}));
        QVERIFY(!driver.pushColors("unknown", {{1, 2, 3}}));
        QVERIFY(!driver.pushColors("JARGB1", {}));
        QVERIFY(!driver.pushColors("JARGB1", QVector<RgbColor>(121)));
        NativeEffect invalid;
        invalid.brightness = 6;
        QVERIFY(!driver.setNativeMode("JARGB1", invalid));
        QVERIFY(transport.sentReports.empty());
        NativeEffect native;
        native.id = "breathing";
        native.colors = {{11, 22, 33}};
        QVERIFY(driver.setNativeMode("JARGB2", native));
        QVERIFY(driver.pushColors("JARGB1", {{1, 2, 3}, {4, 5, 6}}));
        QCOMPARE(transport.sentReports.size(), std::size_t{3});
        const auto& arm = transport.sentReports[1];
        QCOMPARE(arm[1], 9);
        QCOMPARE(arm[17], 4); // The other channel retains native Breathing.
        QCOMPARE(arm[18], 11);
        const auto& colors = transport.sentReports[2];
        QCOMPARE(colors.size(), std::size_t{727});
        QCOMPARE(colors[0], 0x51);
        QCOMPARE(colors[2], 4);
        QCOMPARE(colors[6], 2);
        QCOMPARE(colors[7], 1);
        QCOMPARE(colors[12], 6);
        QVERIFY(driver.pushColors("JARGB1", {{7, 8, 9}}));
        QCOMPARE(transport.sentReports.size(), std::size_t{4});
        for (const auto& report : transport.sentReports)
            if (report[0] == 0x50) QCOMPARE(report[289], 0);
        transport.sendSucceeds = false;
        QVERIFY(!driver.pushColors("JARGB1", {{1, 2, 3}}));
        transport.sendSucceeds = true;
        QVERIFY(driver.pushColors("JARGB1", {{1, 2, 3}}));
        QCOMPARE(transport.sentReports[5][0], 0x50); // Retry rearms after a failed write.
        transport.sendSucceeds = false;
        native.colors = {{99, 88, 77}};
        QVERIFY(!driver.setNativeMode("JARGB2", native));
        transport.sendSucceeds = true;
        QVERIFY(driver.setNativeMode("IOShield", NativeEffect{}));
        QCOMPARE(transport.sentReports.back()[18], 11); // Failed settings were not committed.
        const auto before = transport.sentReports.size();
        QVERIFY(driver.pushColors("JARGB1", {{1, 2, 3}}));
        QCOMPARE(transport.sentReports.size(), before + 2);
        QCOMPARE(transport.sentReports[before][0], 0x50);
    }
};

QTEST_APPLESS_MAIN(ModulesTest)
#include "test_modules.moc"
