#include "modules/ModuleRegistry.h"
#include "output/HardwareOutput.h"
#include <QtTest>
#include "../hid/FakeHidDevice.h"
#include "components/ComponentCatalog.h"
#include "protocol/AjazzAk35iV4Protocol.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace {
// AJAZZ AK35I V4 owner captures (docs/hardware-inventory/ajazz-ak35i-v4-rgb-fixtures.json).
QJsonObject ajazzTransaction(const QString& name)
{
    QFile file(AJAZZ_FIXTURE_FILE); if (!file.open(QIODevice::ReadOnly)) return {};
    for (const auto& value : QJsonDocument::fromJson(file.readAll()).object().value("transactions").toArray())
        if (value.toObject().value("name").toString() == name) return value.toObject();
    return {};
}
std::vector<std::uint8_t> ajazzNative(const QJsonObject& transaction, const QString& operation, int index)
{
    int seen = 0;
    for (const auto& value : transaction.value("operations").toArray()) {
        const auto op = value.toObject(); if (op.value("operation").toString() != operation) continue;
        if (seen++ != index) continue;
        const auto payload = QByteArray::fromHex(op.value("payload_hex").toString().toLatin1());
        std::vector<std::uint8_t> report{0}; report.insert(report.end(), payload.cbegin(), payload.cend()); return report;
    }
    return {};
}
DeviceProfile ajazzProfile() { return DeviceProfile::load(QString(PROFILE_DIRECTORY) + "/experimental/ajazz-ak35i-v4.json"); }
QVector<RgbColor> ajazzFrame(const QJsonObject& transaction)
{
    QVector<RgbColor> colors(AJAZZ_V4_LEDS);
    const auto lit = transaction.value("input_nonzero_leds").toObject();
    for (int order = 0; order < AJAZZ_V4_LEDS; ++order) {
        const auto rgb = lit.value(QString::number(AJAZZ_V4_LIGHT_IDS[order])).toArray();
        if (!rgb.isEmpty()) colors[order] = {quint8(rgb[0].toInt()), quint8(rgb[1].toInt()), quint8(rgb[2].toInt())};
    }
    return colors;
}
OutputProof ajazzProof()
{
    OutputProof proof; proof.profile = ajazzProfile(); proof.identity.path = "fake-endpoint";
    proof.identity.vendorId = 0x0c45; proof.identity.productId = 0x8009; proof.identity.interfaceNumber = 3;
    proof.identity.usagePage = 0xff13; proof.identity.usage = 1;
    proof.initial.endpoint = proof.identity.path; proof.initial.profileId = proof.profile.id;
    ChannelOutput channel; channel.channelId = "AjazzAk35iV4"; channel.software = true;
    channel.colors = ajazzFrame(ajazzTransaction("direct-frame")); proof.initial.channels = {channel};
    return proof;
}
std::vector<std::uint8_t> tagged(char tag, std::vector<std::uint8_t> bytes) { bytes.insert(bytes.begin(), std::uint8_t(tag)); return bytes; }
}

class PeripheralTest : public QObject {
    Q_OBJECT
private slots:
    void experimentalProfileInactiveByDefault();
    void ajazzProfileAccepted() {
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto profile=ajazzProfile();
        QVERIFY2(modules.acceptsProfile(profile,&error),qPrintable(error));
        const auto rejected=[&](const std::function<void(DeviceProfile&)>& change) { auto copy=profile; change(copy); return !modules.acceptsProfile(copy,&error); };
        QVERIFY(rejected([](DeviceProfile& p){p.match["usagePage"]=0xff68;}));   // TFT collection
        QVERIFY(rejected([](DeviceProfile& p){p.match["productId"]=0xfefe;}));   // 2.4 GHz receiver
        QVERIFY(rejected([](DeviceProfile& p){p.match["usage"]=0x61;}));
        QVERIFY(rejected([](DeviceProfile& p){p.channels[0].fixedLeds=104;}));
        QVERIFY(rejected([](DeviceProfile& p){p.channels[0].id="Other";}));
        QVERIFY(rejected([](DeviceProfile& p){p.channels[0].nativeModes={"static"};}));
        // Component: 105 distinct positions, addresses in XML order.
        const auto component=loadComponentDefinition(QString(COMPONENT_DIRECTORY)+"/hardware.keyboard.AJAZZ AK35I V4 (ISO-DE).5e48a8f2.json");
        QCOMPARE(component.positions.size(),105);
        {QSet<QPair<double,double>> unique; for(const auto& p:component.positions) unique.insert({p.x(),p.y()}); QCOMPARE(unique.size(),105);}
        for(int i=0;i<105;++i) QCOMPARE(component.mapping[i],i);
    }
    void ajazzFrameSequence() {
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto proof=ajazzProof(); const auto frame=ajazzTransaction("direct-frame");
        FakeHidDevice device; QVERIFY(device.open(0,0));
        auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY2(driver,qPrintable(error));
        QVERIFY(device.operations.empty()); // constructionSendsNothing
        const auto start=ajazzTransaction("global-blue-brightness2");
        device.featureReportQueue={ajazzNative(start,"get",0),ajazzNative(frame,"get",0),ajazzNative(frame,"get",1)};
        const auto colors=proof.initial.channels[0].colors;
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        std::vector<std::vector<std::uint8_t>> expected{tagged('S',ajazzNative(start,"set",0)),{'G'}};
        expected.push_back(tagged('S',ajazzNative(frame,"set",0))); expected.push_back({'G'});
        for(int chunk=1;chunk<=8;++chunk) expected.push_back(tagged('S',ajazzNative(frame,"set",chunk)));
        expected.push_back(tagged('S',ajazzNative(frame,"set",9))); expected.push_back({'G'});
        QCOMPARE(device.operations.size(),expected.size());
        for(std::size_t i=0;i<expected.size();++i) QVERIFY2(device.operations[i]==expected[i],qPrintable(QString("operation %1").arg(i)));
        // Later frames are not re-armed with START.
        device.operations.clear(); device.featureReportQueue={ajazzNative(frame,"get",0),ajazzNative(frame,"get",1)};
        const auto next=ajazzTransaction("direct-frame-next");
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",ajazzFrame(next)));
        QCOMPARE(device.operations.size(),std::size_t(12)); // 04 20, ACK, 8 data, 04 02, ACK
        QCOMPARE(device.operations[0],tagged('S',ajazzNative(next,"set",0)));
        QCOMPARE(device.operations[8],tagged('S',ajazzNative(next,"set",7)));
    }
    void shortAckStopsTransaction() {
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto proof=ajazzProof(); const auto frame=ajazzTransaction("direct-frame");
        const auto start=ajazzNative(ajazzTransaction("global-blue-brightness2"),"get",0);
        auto badStatus=ajazzNative(frame,"get",0); badStatus[4]=0x02; // neither done, pending nor busy
        auto wrongOpcode=ajazzNative(frame,"get",1); // 04 02 reply where 04 20 is expected
        for(const auto& reply:{std::vector<std::uint8_t>(10,0),badStatus,wrongOpcode,std::vector<std::uint8_t>{}}) {
            FakeHidDevice device; QVERIFY(device.open(0,0));
            auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY(driver);
            device.featureReportQueue={start,reply};
            // The output still faults at once (no blind replay), and says which step got which answer (owner report
            // 2026-11-30: a short dropout, the message named neither).
            QString reason; try { driver->driver().pushColors("AjazzAk35iV4",proof.initial.channels[0].colors); } catch(const std::exception& e) { reason=QString::fromUtf8(e.what()); }
            QVERIFY2(reason.contains("04 20"),qPrintable(reason)); QVERIFY2(reason.contains(QString("%1 bytes").arg(reply.size())),qPrintable(reason));
            QCOMPARE(device.operations.size(),std::size_t(4)); // START, ACK, 04 20, failed ACK: no data chunk follows
        }
        FakeHidDevice device; QVERIFY(device.open(0,0));
        auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY(driver);
        device.featureReportQueue={std::vector<std::uint8_t>(65,0)};
        QVERIFY_EXCEPTION_THROWN(driver->driver().pushColors("AjazzAk35iV4",proof.initial.channels[0].colors),std::runtime_error);
        QCOMPARE(device.operations.size(),std::size_t(2)); // failed START ACK: nothing else
        FakeHidDevice deaf; QVERIFY(deaf.open(0,0)); deaf.sendSucceeds=false;
        auto refused=modules.create(proof.identity,proof.profile,deaf,&error); QVERIFY(refused);
        QString reason; try { refused->driver().pushColors("AjazzAk35iV4",proof.initial.channels[0].colors); } catch(const std::exception& e) { reason=QString::fromUtf8(e.what()); }
        QVERIFY2(reason.contains("04 18") && reason.contains("not sent"),qPrintable(reason));
    }
    void busyKeyboardSkipsFrames() {
        // Owner hardware test 2026-11-26: status 00/FF phases of ~2 s; they must not fault the output.
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto proof=ajazzProof(); const auto frame=ajazzTransaction("direct-frame");
        const auto start=ajazzNative(ajazzTransaction("global-blue-brightness2"),"get",0);
        // Byte 4 is written below; a missing capture file would make that write out of bounds (CodeRabbit PR #10).
        for(const int ack:{0,1}) QVERIFY2(ajazzNative(frame,"get",ack).size()==AJAZZ_V4_REPORT,qPrintable(QString("direct-frame, get %1").arg(ack)));
        auto busy=ajazzNative(frame,"get",0); busy[4]=0xFF;
        auto pending=ajazzNative(frame,"get",0); pending[4]=0x00;
        FakeHidDevice device; QVERIFY(device.open(0,0));
        auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY(driver);
        const auto colors=proof.initial.channels[0].colors;
        // FF: frame skipped after the header, no data chunk is sent.
        device.featureReportQueue={start,busy};
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        QCOMPARE(device.operations.size(),std::size_t(4)); // START, ACK, 04 20, busy ACK
        // 00 is re-read (no second SET) and a later 01 completes the frame normally.
        device.operations.clear(); device.featureReportQueue={pending,pending,ajazzNative(frame,"get",0),ajazzNative(frame,"get",1)};
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        QCOMPARE(device.operations.size(),std::size_t(14)); // 04 20, G, G, G, 8 data, 04 02, G
        QCOMPARE(device.operations[1],std::vector<std::uint8_t>{'G'}); QCOMPARE(device.operations[4][0],std::uint8_t('S'));
        // A keyboard that stays busy fails visibly after 150 skipped frames in a row.
        for(int frameIndex=1;frameIndex<=151;++frameIndex) {
            device.featureReportQueue={busy};
            bool ok=false; QString reason; try { ok=driver->driver().pushColors("AjazzAk35iV4",colors); } catch(const std::exception& e) { reason=QString::fromUtf8(e.what()); }
            QCOMPARE(ok,frameIndex<=150); QCOMPARE(reason.contains("busy"),frameIndex>150);
        }
    }
    void unansweredCommandIsNeverOverwritten() {
        // Firmware teardown 2026-12-06: a new SET over an unhandled 04 02 hangs the keyboard on FF for ~2 s.
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto proof=ajazzProof(); const auto frame=ajazzTransaction("direct-frame");
        const auto start=ajazzNative(ajazzTransaction("global-blue-brightness2"),"get",0);
        for(const int ack:{0,1}) QVERIFY2(ajazzNative(frame,"get",ack).size()==AJAZZ_V4_REPORT,qPrintable(QString("direct-frame, get %1").arg(ack)));
        auto pendingHeader=ajazzNative(frame,"get",0); pendingHeader[4]=0x00;
        auto pendingEnd=ajazzNative(frame,"get",1); pendingEnd[4]=0x00;
        const std::vector<std::uint8_t> get{'G'};
        FakeHidDevice device; QVERIFY(device.open(0,0));
        auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY(driver);
        const auto colors=proof.initial.channels[0].colors;
        // 04 20 reads 00 four times: frame skipped.
        device.featureReportQueue={start,pendingHeader,pendingHeader,pendingHeader,pendingHeader};
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        QCOMPARE(device.operations.size(),std::size_t(7)); // START, G, 04 20, 4 x G
        // Still 00 on the next frame: only reads, no SET.
        device.operations.clear(); device.featureReportQueue={pendingHeader,pendingHeader,pendingHeader,pendingHeader};
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        QCOMPARE(device.operations,(std::vector<std::vector<std::uint8_t>>(4,get)));
        // The late 01 arms the frame: data chunks and 04 02 follow without a second header.
        device.operations.clear(); device.featureReportQueue={ajazzNative(frame,"get",0),ajazzNative(frame,"get",1)};
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        QCOMPARE(device.operations.size(),std::size_t(11)); // G, 8 data, 04 02, G
        QCOMPARE(device.operations[1],tagged('S',ajazzNative(frame,"set",1)));
        QCOMPARE(device.operations[9],tagged('S',ajazzNative(frame,"set",9)));
        // 04 02 reads 00: the next frame waits for its 01 before sending a new header.
        device.operations.clear(); device.featureReportQueue={ajazzNative(frame,"get",0),pendingEnd,pendingEnd,pendingEnd,pendingEnd};
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        device.operations.clear(); device.featureReportQueue={ajazzNative(frame,"get",1),ajazzNative(frame,"get",0),ajazzNative(frame,"get",1)};
        QVERIFY(driver->driver().pushColors("AjazzAk35iV4",colors));
        QCOMPARE(device.operations.size(),std::size_t(13)); // G (late 01), 04 20, G, 8 data, 04 02, G
        QCOMPARE(device.operations[0],get); QCOMPARE(device.operations[1],tagged('S',ajazzNative(frame,"set",0)));
        QVERIFY(!driver->driver().framePending());
    }
    void busyKeyboardKeepsLastFrame() {
        // CodeRabbit PR #10: a busy answer dropped the frame; with the preview stopped no newer one followed.
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto proof=ajazzProof(); const auto frame=ajazzTransaction("direct-frame");
        const auto start=ajazzNative(ajazzTransaction("global-blue-brightness2"),"get",0);
        for(const int ack:{0,1}) QVERIFY2(ajazzNative(frame,"get",ack).size()==AJAZZ_V4_REPORT,qPrintable(QString("direct-frame, get %1").arg(ack)));
        auto busy=ajazzNative(frame,"get",0); busy[4]=0xFF;
        auto owned=std::make_unique<FakeHidDevice>(); auto* device=owned.get(); QVERIFY(device->open(0,0));
        OutputSession session; QVERIFY2(session.connect(modules,proof.identity,proof.profile,std::move(owned)),qPrintable(session.error()));
        QVERIFY(session.stage(proof.initial));
        device->featureReportQueue={start,busy};
        QVERIFY(session.flush()); QVERIFY(session.hasPendingFrame()); QCOMPARE(device->operations.size(),std::size_t(4));
        // The scheduler flushes every 33 ms without a new frame: the kept one goes out once the keyboard answers.
        device->operations.clear(); device->featureReportQueue={ajazzNative(frame,"get",0),ajazzNative(frame,"get",1)};
        QVERIFY(session.flush()); QVERIFY(!session.hasPendingFrame()); QCOMPARE(device->operations.size(),std::size_t(12));
        for(int chunk=0;chunk<8;++chunk) QCOMPARE(device->operations[2+chunk],tagged('S',ajazzNative(frame,"set",chunk+1)));
        device->operations.clear(); QVERIFY(session.flush()); QVERIFY(device->operations.empty()); // sent once
        // A busy closing ACK keeps the frame as well; a newer frame replaces it instead of queueing.
        QVERIFY(session.stage(proof.initial)); device->featureReportQueue={ajazzNative(frame,"get",0),[&]{auto reply=ajazzNative(frame,"get",1); reply[4]=0xFF; return reply;}()};
        QVERIFY(session.flush()); QVERIFY(session.hasPendingFrame());
        const auto next=ajazzTransaction("direct-frame-next"); auto newer=proof.initial; newer.channels[0].colors=ajazzFrame(next);
        QVERIFY(session.stage(newer)); device->operations.clear(); device->featureReportQueue={ajazzNative(frame,"get",0),ajazzNative(frame,"get",1)};
        QVERIFY(session.flush()); QVERIFY(!session.hasPendingFrame()); QCOMPARE(device->operations.size(),std::size_t(12));
        QCOMPARE(device->operations[8],tagged('S',ajazzNative(next,"set",7)));
        // A keyboard that never recovers still fails visibly, now also without newer frames.
        QVERIFY(session.stage(newer));
        for(int attempt=1;attempt<=151;++attempt) { device->featureReportQueue={busy}; QCOMPARE(session.flush(),attempt<=150); }
        QCOMPARE(session.state(),OutputSession::State::Faulted);
    }
    void previewAcceptsAjazzProfile() {
        // The output review gate serializes a frame without hardware; ACK reads must not break it.
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto proof=ajazzProof(); const auto frame=ajazzTransaction("direct-frame");
        const auto reports=previewOutputReports(modules,proof);
        QCOMPARE(reports.size(),11); // START, 04 20, 8 data, 04 02
        const auto native=[](const std::vector<std::uint8_t>& bytes){return QByteArray(reinterpret_cast<const char*>(bytes.data()),qsizetype(bytes.size()));};
        QCOMPARE(reports[0],native(ajazzNative(ajazzTransaction("global-blue-brightness2"),"set",0)));
        for(int i=1;i<11;++i) QCOMPARE(reports[i],native(ajazzNative(frame,"set",i-1)));
        QCOMPARE(previewOutputReports(modules,proof),reports); // stable for the connect-time recheck
    }
    void invalidFrameSendsNothing() {
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        const auto proof=ajazzProof();
        FakeHidDevice device; QVERIFY(device.open(0,0));
        auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY(driver);
        QVERIFY(!driver->driver().pushColors("AjazzAk35iV4",QVector<RgbColor>(104)));
        QVERIFY(!driver->driver().pushColors("Other",proof.initial.channels[0].colors));
        device.close(); QVERIFY(!driver->driver().pushColors("AjazzAk35iV4",proof.initial.channels[0].colors));
        QVERIFY(device.operations.empty());
    }
    void pairing() {
        HidDescriptor led; led.path="led"; led.vendorId=0x1e7d; led.productId=0x307a; led.interfaceNumber=3; led.usagePage=1;
        auto control=led; control.path="control"; control.interfaceNumber=1; control.usagePage=11;
        const auto identity=deviceIdentity(led,{});
        QCOMPARE(vulcanControlIdentity(identity,{led,control}).path,QString("control"));
        QVERIFY_EXCEPTION_THROWN(vulcanControlIdentity(identity,{led}),std::runtime_error);
        auto second=led; second.path="other-led";
        QVERIFY_EXCEPTION_THROWN(vulcanControlIdentity(identity,{led,second,control}),std::runtime_error);
        control.productId=0x3098;
        QVERIFY_EXCEPTION_THROWN(vulcanControlIdentity(identity,{led,control}),std::runtime_error);
    }
    void reports() {
        ModuleRegistry modules; QString error; QVERIFY2(modules.load(PERIPHERAL_MODULE_PATH,&error),qPrintable(error));
        for(const auto& model:QStringList{"kone-2e27","basilisk-0099","apex3-161a","vulcan-307a"}) {
            auto profile=DeviceProfile::load(QString(PROFILE_DIRECTORY)+"/"+model+".json");
            QVERIFY(modules.acceptsProfile(profile,&error));
            OutputProof proof; proof.profile=profile; proof.identity.path="fake-endpoint";
            proof.identity.vendorId=profile.match["vendorId"].toInt(); proof.identity.productId=profile.match["productId"].toInt();
            proof.identity.interfaceNumber=profile.match["interfaceNumber"].toInt(); proof.identity.usagePage=profile.match["usagePage"].toInt(-1);
            proof.initial.endpoint=proof.identity.path; proof.initial.profileId=profile.id;
            ChannelOutput channel; channel.channelId=profile.channels[0].id; channel.software=true;
            channel.colors.fill({12,34,56},profile.channels[0].fixedLeds); proof.initial.channels={channel};
            const auto reports=previewOutputReports(modules,proof);
            QCOMPARE(reports.size(),model.startsWith("vulcan") ? 8 : model.startsWith("basilisk") ? 3 : 2);
            if(model.startsWith("vulcan")) { QCOMPARE(reports[0],QByteArray::fromHex("150001")); QCOMPARE(reports[1].size(),65); }
            if(model.startsWith("apex")) {
                QCOMPARE(reports[0].size(),33); QCOMPARE(quint8(reports[0][3]),100); QCOMPARE(reports[1].mid(3,3),QByteArray::fromHex("0c2238"));
                // Brightness only once per session; later frames send colors only (audit 2026-11-14).
                FakeHidDevice device; QVERIFY(device.open(0,0)); // proof.profile: the loop's profile.match[...] reads above inserted null keys into profile.
                auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY2(driver,qPrintable(error));
                QVERIFY(driver->driver().pushColors(channel.channelId,channel.colors)); QVERIFY(driver->driver().pushColors(channel.channelId,channel.colors));
                QCOMPARE(device.sentReports.size(),std::size_t(3)); QCOMPARE(int(device.sentReports[2][1]),0x0B);
            }
            if(model.startsWith("basilisk")) {
                // Brightness 255 first (Synapse "brightness off" leaves the device at 0), then colors + custom mode.
                QCOMPARE(reports[0].size(),91); QCOMPARE(reports[0].mid(6,6),QByteArray::fromHex("030f040000ff"));
                QCOMPARE(quint8(reports[0][89]),quint8(0x03^0x0f^0x04^0xff));
                QCOMPARE(reports[1].mid(14,3),QByteArray::fromHex("0c2238"));
                // An unchanged frame sends nothing until the refresh interval, a changed one colors + custom mode (owner
                // report 2026-11-30: scroll wheel failures; the mouse got ~50 reports/s even for a static color).
                FakeHidDevice device; QVERIFY(device.open(0,0));
                auto driver=modules.create(proof.identity,proof.profile,device,&error); QVERIFY2(driver,qPrintable(error));
                QVERIFY(driver->driver().pushColors(channel.channelId,channel.colors)); QVERIFY(driver->driver().pushColors(channel.channelId,channel.colors));
                QCOMPARE(device.sentReports.size(),std::size_t(3));
                auto changed=channel.colors; changed[0]={1,2,3};
                QVERIFY(driver->driver().pushColors(channel.channelId,changed));
                QCOMPARE(device.sentReports.size(),std::size_t(5)); QCOMPARE(int(device.sentReports[4][8]),0x02);
                QTest::qSleep(1100);
                QVERIFY(driver->driver().pushColors(channel.channelId,changed));
                QCOMPARE(device.sentReports.size(),std::size_t(8)); QCOMPARE(int(device.sentReports[5][8]),0x04);
            }
            if(model.startsWith("kone")) { QCOMPARE(reports[0].size(),6); QCOMPARE(reports[1].size(),46); }
            profile.channels[0].fixedLeds=1; QVERIFY(!modules.acceptsProfile(profile,&error));
            proof.initial.channels[0].colors.clear(); QVERIFY_EXCEPTION_THROWN(previewOutputReports(modules,proof),std::runtime_error);
        }
    }
};
void PeripheralTest::experimentalProfileInactiveByDefault()
{
    // Decision D1 (2026-11-26): the V4 profile shares VID:PID with AK820 MAX PLUS / V3 MAX and loads only on opt-in.
    const auto names = [](const QFileInfoList& files) { QStringList result; for (const auto& file : files) result.append(file.fileName()); return result; };
    const auto off = names(deviceProfileFiles(QString(PROFILE_DIRECTORY), false));
    QVERIFY(!off.isEmpty()); QVERIFY(!off.contains("ajazz-ak35i-v4.json"));
    const auto on = names(deviceProfileFiles(QString(PROFILE_DIRECTORY), true));
    QVERIFY(on.contains("ajazz-ak35i-v4.json")); QCOMPARE(on.size(), off.size() + 1);
}

QTEST_GUILESS_MAIN(PeripheralTest)
#include "test_peripherals.moc"
