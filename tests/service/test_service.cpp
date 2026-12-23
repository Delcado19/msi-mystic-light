#include "../OffscreenTestPlatform.h"
#include "service/ServiceProtocol.h"
#include "service/ServiceRuntime.h"
#include "service/ServicePanel.h"
#include <QCryptographicHash>
#include <QMenu>
#include <QSettings>
#include <QStatusBar>
#include <QTreeWidget>
#include <QPushButton>
#include <QLabel>
#include <QAction>
#include <QDir>
#include <QGuiApplication>
#include <QDoubleSpinBox>
#include <mutex>
#include <QtTest>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QProcess>
#include <QFile>
#include <QLocalSocket>
#include <QtEndian>
#include <QElapsedTimer>
#include <atomic>
#include <future>
#include <memory>
#include <thread>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#endif
// Explicit member-pointer instantiation lets this test inspect existing caches without a production test API.
template<class Tag, typename Tag::Type Member> struct TestMember {
    friend typename Tag::Type testMember(Tag) { return Member; }
};
struct RuntimeDocument {
    using Type=std::unique_ptr<LightingDocument> ServiceRuntime::*;
    friend Type testMember(RuntimeDocument);
};
struct DocumentFrames {
    using Type=QMap<QString,QImage> LightingDocument::*;
    friend Type testMember(DocumentFrames);
};
template struct TestMember<RuntimeDocument,&ServiceRuntime::document_>;
template struct TestMember<DocumentFrames,&LightingDocument::frameCache_>;

namespace {
QJsonObject cmd(const QString& op) {return {{"version",1},{"op",op}};}
QJsonObject project(const DeviceProfile& profile, bool secondEndpoint=false) {
    ComponentDefinition strip;strip.id="fixture-strip";strip.name="Fixture strip";strip.positions={{0,0},{1,0}};strip.mapping={0,1};
    LightingDocument document({{strip.id,strip}},nullptr,{profile});
    const auto placement=document.addComponent(strip.id);document.addLayer(EffectKind::StaticColor);
    ChannelAssignment assignment;assignment.endpoint="fake-hid-path";assignment.profileId=profile.id;assignment.channelId="JARGB1";assignment.software=true;assignment.placements={placement};document.assignChannel(assignment);
    if(secondEndpoint) {
        assignment.id=QUuid::createUuid();assignment.endpoint="second-hid-path";
        assignment.placements={document.addComponent(strip.id)};document.assignChannel(assignment);
    }
    QTemporaryDir folder;if(!folder.isValid())throw std::runtime_error("fixture directory");const auto path=folder.path()+"/project.json";document.save(path);QFile input(path);if(!input.open(QIODevice::ReadOnly))throw std::runtime_error("fixture read");
    auto result=cmd("project");result["project"]=StudioService::decode(input.readAll());result["enabled"]=true;result["playing"]=true;result["seconds"]=1.;return result;
}
struct Recording {std::atomic_int writes{0},opens{0};std::atomic_bool present{true};};
class Transport:public IHidDevice {
public:
    explicit Transport(std::shared_ptr<Recording> r):record(std::move(r)){++record->opens;}
    bool open(std::uint16_t,std::uint16_t)override{return false;}
    void close()override{opened=false;}
    bool isOpen()const override{return opened;}
    bool sendFeatureReport(const std::uint8_t*,std::size_t)override{++record->writes;return record->present;}
    std::shared_ptr<Recording> record;bool opened=true;
};
ComponentCatalog fixtureCatalog(){ComponentDefinition strip;strip.id="fixture-strip";strip.name="Fixture strip";strip.positions={{0,0},{1,0}};strip.mapping={0,1};return {{strip.id,strip}};}
void assign(LightingWindow& window,const DeviceProfile& profile,const QString& endpoint,const QString& channel="JARGB1"){
    ChannelAssignment a;a.endpoint=endpoint;a.profileId=profile.id;a.channelId=channel;a.software=true;
    a.placements={window.document().addComponent("fixture-strip")};window.document().assignChannel(a);
}
QString outputKey(const QString& endpoint,const DeviceProfile& profile,const QString& channel="JARGB1"){return endpoint+QChar('\n')+profile.id+QChar('\n')+channel;}
QTreeWidgetItem* connectorRow(LightingWindow& window,const QString& endpoint,const QString& channel="JARGB1"){
    for(QTreeWidgetItemIterator it(window.findChild<QTreeWidget*>("layoutComponents"));*it;++it){
        const auto data=(*it)->data(0,Qt::UserRole+1).toMap();if(data.value("path")==endpoint && data.value("channelId")==channel)return *it;}
    return nullptr;
}
QAction* moreAction(LightingWindow& window,const QString& text){
    auto* menu=window.findChild<QPushButton*>("removeHardwareComponent")->menu();emit menu->aboutToShow();
    for(auto* a:menu->actions())if(a->text()==text)return a;
    return nullptr;
}
DeviceIdentity identity(){DeviceIdentity d;d.path="fake-hid-path";d.vendorId=0xdb0;d.productId=0x76;d.boardManufacturer="Micro-Star International Co., Ltd.";d.boardModel="MPG B850 EDGE TI WIFI (MS-7E62)";return d;}
struct Child {
    QProcess process;
    ~Child(){process.kill();process.waitForFinished(3000);}
};
}
class ServiceTest:public QObject {
 Q_OBJECT
private slots:
 void initTestCase() { // Never the owner's settings: the panel stores since when a device is missing.
    QVERIFY(settingsDirectory_.isValid());
    QCoreApplication::setOrganizationName("LightingStudioTests");QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDirectory_.path());
 }
 void patternTickSkipsRaster();
 void protocolBounds();
 void absentDevicesHaveOwnSection();
 void persistedPlaybackAndAtomicReject();
 void customComponentsSurviveRestart();
 void identifyCommand();
 void fakeOutputPauseAndResume();
 void backgroundScanKeepsAnswering();
 void conflictsThroughService();
 void authenticatedPipe();
 void editorSynchronization();
 void persistedPauseAndReconnect();
 void offlineEndpointKeepsHealthyOutput();
 void hungDriverCallKeepsAnswering();
 void finishedWorkerIsReopened();
 void authorizationRunsOffTheServiceThread();
 void deviceNumbersMatchMenu();
 void pauseFollowsDeviceSelection();
 void reopenReinitializesOutputs();
 void unprobedEndpointStaysClosed();
 void hungScanIsAbandoned();
 void projectEditKeepsRunningOutput();
 void scopeChangeReopensAfterOneScan();
 void editorRestoresServiceSnapshot();
 void identifyKeepsQueuedEditorState();
 void serviceErrorAnnouncedInStatusBar();
 void identicalDevicesAreNumbered();
 void pauseSelectedReachesService();
 void retryDelays();
 void missingDeviceIsLeftAlone();
 void failingDeviceIsRetriedAlone();
 void usedDeviceIsCheckedOncePerMinute();
 void continuousEditsStreamToService();
 void canvasDragStreamsBeforeRelease();
private:
 QTemporaryDir settingsDirectory_;
};
// Owner concept 2026-11-30: unplugged devices sit in a closed section, count in words, and only they can be removed.
void ServiceTest::absentDevicesHaveOwnSection() {
    // Since 2026-12-08 an unplugged device is a row of the one Devices list (state Not connected); its actions are in More.
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window(fixtureCatalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    assign(window,profile,"path-a");assign(window,profile,"path-b");
    struct State{std::mutex mutex;QStringList retried;QString second="Not connected";};auto state=std::make_shared<State>();
    ServicePanel panel(window,[state,profile](const QJsonObject& request){
        const std::lock_guard<std::mutex> lock(state->mutex);
        if(request.value("op")=="retry")state->retried.append(request.value("endpoint").toString());
        const auto row=[&](const QString& endpoint,const QString& s){return QJsonObject{{"endpoint",endpoint},{"profileId",profile.id},{"channel","JARGB1"},{"key",outputKey(endpoint,profile)},{"state",s},{"error",s=="Not responding"?"Fixture failure":""}};};
        return QJsonObject{{"ok",true},{"enabled",true},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"outputs",QJsonArray{row("path-b",state->second),row("path-a","Running")}},{"error",""}};
    });window.installOutputPanel(&panel);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto key="notConnected/"+QString::fromLatin1(QCryptographicHash::hash("path-b",QCryptographicHash::Md5).toHex());
    QSettings().setValue(key,QDateTime::currentSecsSinceEpoch()-31*86400);
    panel.activate();
    QTRY_COMPARE(window.outputStates().value(outputKey("path-b",profile)),QString("Not connected"));
    QTRY_VERIFY(connectorRow(window,"path-b")->text(1).endsWith("Not connected"));
    // Owner 2026-12-08: unplugged devices sit in their own branch, closed until opened; connected ones stay outside it.
    auto* absent=connectorRow(window,"path-b")->parent()->parent();QVERIFY(absent);QCOMPARE(absent->text(0),QString("Not connected (1)"));
    QVERIFY(!connectorRow(window,"path-a")->parent()->parent());
    {auto* list=window.findChild<QTreeWidget*>("layoutComponents");auto* view=window.findChild<QTreeView*>("hardwareComponents");
     const auto index=list->model()->index(list->indexOfTopLevelItem(absent),0);QVERIFY(!view->isExpanded(index));
     view->expand(index);window.document().addLayer(EffectKind::StaticColor);QTest::qWait(50); // a rebuild keeps it open
     auto* again=connectorRow(window,"path-b")->parent()->parent();QVERIFY(view->isExpanded(list->model()->index(list->indexOfTopLevelItem(again),0)));}
    QVERIFY(panel.findChildren<QTreeWidget*>().isEmpty()); // one list: the panel keeps none of its own (owner 2026-12-07)
    auto* pill=window.findChild<QLabel*>("toolbarOutputStatus");
    QVERIFY(pill->text().contains("1 not connected"));QVERIFY(pill->text().contains("#f85149\">&#9679;</span> 0"));
    // Offered once after 30 days.
    auto* status=window.findChild<QLabel*>("outputStatus");QVERIFY(status->text().contains("30 days"));QCOMPARE(QSettings().value(key).toLongLong(),0);
    window.findChild<QAction*>("workspaceHardware")->trigger();window.resize(1440,900);QTest::qWait(50);
    QDir().mkpath(TEST_SERVICE_ARTIFACT_DIR);QVERIFY(window.grab().save(QString(TEST_SERVICE_ARTIFACT_DIR)+"/not-connected-"+QGuiApplication::platformName()+".png"));
    window.findChild<QTreeWidget*>("layoutComponents")->setCurrentItem(connectorRow(window,"path-b"));
    QVERIFY(moreAction(window,"Remove device from project")->isEnabled());QVERIFY(!moreAction(window,"Try again")->isEnabled());
    QVERIFY(!moreAction(window,"Assign to another device...")->isEnabled());
    // A failing device: an error of its own (the state's tooltip), retried on request, not removable.
    {const std::lock_guard<std::mutex> lock(state->mutex);state->second="Not responding";}
    QTRY_COMPARE_WITH_TIMEOUT(window.outputStates().value(outputKey("path-b",profile)),QString("Not responding"),4000);
    QVERIFY(!QSettings().contains(key));QVERIFY(!status->text().contains("30 days"));QVERIFY(status->text().contains("Fixture failure"));
    QCOMPARE(connectorRow(window,"path-b")->toolTip(1),QString("Fixture failure"));
    QVERIFY(!moreAction(window,"Remove device from project")->isEnabled());
    moreAction(window,"Try again")->trigger();
    QTRY_VERIFY([&]{const std::lock_guard<std::mutex> lock(state->mutex);return state->retried==QStringList{"path-b"};}());
    window.document().history()->setClean();window.closing();
}

void ServiceTest::patternTickSkipsRaster() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);auto record=std::make_shared<Recording>();
    const auto output=[record,profile](const QVector<OutputFrame>& frames){
        QVector<OutputConnection> result;for(const auto& frame:frames)result.append({frame,[record,profile]{
            ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
            auto session=std::make_unique<OutputSession>();
            if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());
            return session;
        },[record]{return record->present.load();}});return result;
    };
    ServiceRuntime runtime({}, {profile},folder.path(),[profile]{return QVector<ProfileCandidate>{{identity(),profile.id}};},output);
    auto request=project(profile);auto state=request["project"].toObject();auto layers=state["layers"].toArray();
    auto effect=layers[0].toObject();auto source=effect["effect"].toObject();source["type"]="pinwheel";effect["effect"]=source;layers[0]=effect;state["layers"]=layers;request["project"]=state;
    const auto reply=runtime.command(request);QVERIFY2(reply["ok"].toBool(),qPrintable(reply["error"].toString()));
    auto& document=*(runtime.*testMember(RuntimeDocument{}));
    QCOMPARE(document.state().layers.first().effect,EffectKind::Pinwheel);
    auto& cache=document.*testMember(DocumentFrames{});
    QVERIFY2(cache.isEmpty(),"Project preparation built a full canvas frame");
    QTRY_VERIFY(record->writes>1);
    const int writes=record->writes;QTRY_VERIFY(record->writes>writes+2);
    QVERIFY2(cache.isEmpty(),"The service timer tick built a full canvas frame");
    QVERIFY(runtime.status()["error"].toString().isEmpty());
} catch(const std::exception& e){QFAIL(e.what());}

void ServiceTest::protocolBounds(){
    const auto encoded=StudioService::encode(cmd("status"));QCOMPARE(qFromBigEndian<quint32>(encoded.constData()),quint32(encoded.size()-4));
    QCOMPARE(StudioService::decode(encoded.mid(4)),cmd("status"));
    QVERIFY_EXCEPTION_THROWN(StudioService::decode("[]"),std::invalid_argument);
    QVERIFY_EXCEPTION_THROWN(StudioService::decode("{"),std::invalid_argument);
    QVERIFY_EXCEPTION_THROWN(StudioService::decode(QByteArray(StudioService::maximumMessage+1,'x')),std::invalid_argument);
}
void ServiceTest::identifyCommand() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    ServiceRuntime runtime({}, {profile},folder.path(),[]{return QVector<ProfileCandidate>{};},[](const QVector<OutputFrame>&){return QVector<OutputConnection>{};},true);
    const auto request=project(profile);QVERIFY(runtime.command(request).value("ok").toBool());
    const auto id=request.value("project").toObject().value("placements").toArray()[0].toObject().value("id").toString();
    auto identify=cmd("identify");identify["placement"]=id;QVERIFY(runtime.command(identify).value("ok").toBool());
    // Transient: the stored project snapshot does not change.
    QCOMPARE(runtime.command(cmd("snapshot")).value("project"),request.value("project"));
    identify["placement"]=QUuid::createUuid().toString();QVERIFY(!runtime.command(identify).value("ok").toBool());
    identify["placement"]="not-a-uuid";QVERIFY(!runtime.command(identify).value("ok").toBool());
    identify.remove("placement");QVERIFY(!runtime.command(identify).value("ok").toBool());
} catch(const std::exception& e){QFAIL(e.what());}
void ServiceTest::customComponentsSurviveRestart() try {
    QTemporaryDir folder;
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    const auto scan=[] {return QVector<ProfileCandidate>{};};
    const auto output=[](const QVector<OutputFrame>&){return QVector<OutputConnection>{};};
    auto request=project(profile);
    auto referenced=request.value("project").toObject();
    request["componentDefinitions"]=referenced.take("components");
    referenced["schemaVersion"]=25;
    request["project"]=referenced;
    {
        ServiceRuntime runtime({}, {profile},folder.path(),scan,output,true);
        auto incomplete=request;
        incomplete.remove("componentDefinitions");
        QVERIFY(!runtime.command(incomplete).value("ok").toBool());
        QVERIFY(runtime.command(request).value("ok").toBool());
        auto hold=cmd("playback");hold["playing"]=false;hold["seconds"]=12.;
        QVERIFY(runtime.command(hold).value("ok").toBool());
    }
    ServiceRuntime restarted({}, {profile},folder.path(),scan,output,true);
    const auto restored=restarted.command(cmd("snapshot"));
    QCOMPARE(restored.value("project").toObject(),referenced);
    QCOMPARE(restored.value("componentDefinitions"),request.value("componentDefinitions"));
    QCOMPARE(restored.value("seconds").toDouble(),12.);
    QVERIFY(restored.contains("playing")); QCOMPARE(restored.value("playing").toBool(),false); // a restarted clock could still read 12 s
    QCOMPARE(restored.value("outputs").toArray().size(),1);
} catch(const std::exception& error){QFAIL(error.what());}

void ServiceTest::persistedPlaybackAndAtomicReject() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    const auto scan=[] {return QVector<ProfileCandidate>{};};const auto output=[](const QVector<OutputFrame>&){return QVector<OutputConnection>{};};
    ServiceRuntime runtime({}, {profile},folder.path(),scan,output,true);
    auto request=project(profile);QVERIFY(runtime.command(request).value("ok").toBool());
    auto hold=cmd("playback");hold["playing"]=false;hold["seconds"]=12.5;QVERIFY(runtime.command(hold).value("ok").toBool());
    QFile saved(folder.path()+"/playback.json");QVERIFY(saved.open(QIODevice::ReadOnly));const auto before=saved.readAll();saved.close();
    auto invalid=request;auto bad=request.value("project").toObject();bad["schemaVersion"]=999;invalid["project"]=bad;
    QVERIFY(!runtime.command(invalid).value("ok").toBool());QCOMPARE(runtime.status().value("seconds").toDouble(),12.5);
    QVERIFY(saved.open(QIODevice::ReadOnly));QCOMPARE(saved.readAll(),before);saved.close();
    auto unknown=cmd("execute");unknown["register"]=123;QVERIFY(!runtime.command(unknown).value("ok").toBool());
    auto mismatch=cmd("status");mismatch["version"]=2;QVERIFY(!runtime.command(mismatch).value("ok").toBool());
    ServiceRuntime restored({}, {profile},folder.path(),scan,output,true);
    QCOMPARE(restored.status().value("seconds").toDouble(),12.5);QVERIFY(!restored.status().value("playing").toBool());
    QCOMPARE(restored.status().value("outputs").toArray().size(),1);
    auto wrap=cmd("playback");wrap["playing"]=true;wrap["seconds"]=86399.95;
    QVERIFY(restored.command(wrap).value("ok").toBool());QTest::qWait(100);
    QVERIFY(restored.status().value("seconds").toDouble()<1.0);
    auto snapshot=restored.command(cmd("snapshot"));QCOMPARE(snapshot.value("project"),request.value("project"));
} catch(const std::exception& e){QFAIL(e.what());}
void ServiceTest::fakeOutputPauseAndResume() try {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);auto record=std::make_shared<Recording>();
    const auto output=[record,profile](const QVector<OutputFrame>& frames){
        QVector<OutputConnection> result;for(const auto& frame:frames)result.append({frame,[record,profile]{
            ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
            auto session=std::make_unique<OutputSession>();if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());return session;
        },[record]{return record->present.load();}});return result;
    };
    // The fixture endpoint is discovered, so the device guard may probe it.
    ServiceRuntime runtime({}, {profile},folder.path(),[profile]{return QVector<ProfileCandidate>{{identity(),profile.id}};},output);
    QVERIFY(runtime.command(project(profile)).value("ok").toBool());QTRY_VERIFY(record->writes>1);
    const auto key=runtime.status().value("outputs").toArray()[0].toObject().value("key");
    auto pause=cmd("channels");pause["keys"]=QJsonArray{key};pause["paused"]=true;QVERIFY(runtime.command(pause).value("ok").toBool());
    QTest::qWait(100);const int count=record->writes;QTest::qWait(130);QCOMPARE(record->writes.load(),count);
    pause["paused"]=false;QVERIFY(runtime.command(pause).value("ok").toBool());QTRY_VERIFY(record->writes>count);
    runtime.suspend(true);const int suspended=record->writes;QTest::qWait(100);QCOMPARE(record->writes.load(),suspended);
    runtime.suspend(false);QTRY_VERIFY(record->writes>suspended);
    // Device-based guard (2026-11-16): an endpoint this service holds is never probed and keeps its output.
    QStringList probed{"unset"};
    runtime.setOutputGuard([&probed](const QStringList& targets,QString&){probed=targets;return QMap<QString,QString>{};});
    QVERIFY(runtime.command(cmd("scan")).value("ok").toBool());QVERIFY(probed.isEmpty());
    // A free endpoint is probed; while another program holds it, it stays closed and is explained.
    auto off=cmd("output");off["enabled"]=false;QVERIFY(runtime.command(off).value("ok").toBool());
    runtime.setOutputGuard([](const QStringList& targets,QString&){QMap<QString,QString> used;for(const auto& t:targets)used[t]="Fixture: Other.exe";return used;});
    auto on=cmd("output");on["enabled"]=true;const auto blocked=runtime.command(on);
    QVERIFY(blocked.value("error").toString().contains("(Fixture: Other.exe)"));
    // The device itself names the program too (owner concept 2026-11-30).
    QCOMPARE(blocked.value("outputs").toArray()[0].toObject().value("state").toString(),QString("Conflict"));
    QCOMPARE(blocked.value("outputs").toArray()[0].toObject().value("error").toString(),QString("Fixture: Other.exe"));
    const int blockedWrites=record->writes;QTest::qWait(100);QCOMPARE(record->writes.load(),blockedWrites);
    runtime.setOutputGuard({});runtime.command(cmd("scan"));QTRY_VERIFY(record->writes>blockedWrites);
    auto stop=cmd("output");stop["enabled"]=false;QVERIFY(runtime.command(stop).value("ok").toBool());const int stopped=record->writes;QTest::qWait(100);QCOMPARE(record->writes.load(),stopped);
    QVERIFY(!runtime.status().value("enabled").toBool());
} catch(const std::exception& e){QFAIL(e.what());}
// Slow hardware discovery must not make the service deaf (owner report 2026-11-16: the editor's
// 1.5 s connect timed out while a ~6.5 s scan ran on the pipe thread).
void ServiceTest::backgroundScanKeepsAnswering() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    auto hold=std::make_shared<std::atomic_bool>(true);auto scans=std::make_shared<std::atomic_int>(0);
    // The first scan, started by the constructor, blocks like slow discovery.
    const auto scan=[hold,scans] {
        if(scans->fetch_add(1)==0)while(hold->load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
        return QVector<ProfileCandidate>{};
    };
    ServiceRuntime runtime({}, {profile},folder.path(),scan,[](const QVector<OutputFrame>&){return QVector<OutputConnection>{};});
    struct Release {std::shared_ptr<std::atomic_bool> hold;~Release(){hold->store(false);}} release{hold};   // Never leave the worker blocked.
    runtime.setBackgroundScan(true);QTRY_COMPARE(scans->load(),1);
    bool status=false;runtime.command(cmd("status"),[&status](const QJsonObject& reply){status=reply.value("ok").toBool();});
    QVERIFY(status);
    // A scan command is answered by a scan that started after it, not by the one already running.
    QJsonObject scanned;runtime.command(cmd("scan"),[&scanned](const QJsonObject& reply){scanned=reply;});
    QTest::qWait(50);QVERIFY(scanned.isEmpty());
    hold->store(false);QTRY_VERIFY(!scanned.isEmpty());
    QCOMPARE(scans->load(),2);QVERIFY(scanned.value("ok").toBool());
} catch(const std::exception& e){QFAIL(e.what());}
// Editor side of the service-backed conflict dialog: the 64-bit creation time must survive JSON.
void ServiceTest::conflictsThroughService() {
    QList<QJsonObject> sent;
    ServiceConflictProcesses processes([&sent](const QJsonObject& request)->QJsonObject {
        sent.append(request);
        if(request.value("op")=="conflicts")return {{"ok",true},{"conflicts",QJsonArray{QJsonObject{{"pid",4242},{"started","133000000000000001"},
            {"executable","LEDKeeper2.exe"},{"path","C:/fixture/LEDKeeper2.exe"},{"reason","fixture"},{"manualStop",false}}}}};
        return {{"ok",true},{"stopError","Fixture refusal"}};
    });
    const auto list=processes.scan();QCOMPARE(list.size(),1);
    QCOMPARE(list[0].pid,quint32(4242));QCOMPARE(list[0].started,quint64(133000000000000001ULL));QCOMPARE(list[0].executable,QString("LEDKeeper2.exe"));
    // Forced only: the non-forced step also posts a local close request to the real PID.
    QCOMPARE(processes.stop(list[0],true),QString("Fixture refusal"));
    QCOMPARE(sent.last().value("op").toString(),QString("stopConflict"));QCOMPARE(sent.last().value("pid").toInt(),4242);
    QCOMPARE(sent.last().value("started").toString(),QString("133000000000000001"));QVERIFY(sent.last().value("force").toBool());
    // Administrator stop: the editor runs the host with exactly this PID and creation time.
    QStringList launched;quint32 exit=3;QString launchError;
    ServiceConflictProcesses elevated([](const QJsonObject&)->QJsonObject{return {{"ok",true},{"conflicts",QJsonArray{QJsonObject{
        {"pid",4243},{"started","133000000000000002"},{"executable","Launcher.exe"},{"path","C:/fixture/Launcher.exe"},{"reason","fixture"},{"elevatedStop",true}}}}};},
        [&](const QStringList& arguments,quint32& code){launched=arguments;code=exit;return launchError;});
    const auto approved=elevated.scan();QVERIFY(approved[0].elevatedStop);QVERIFY(!list[0].elevatedStop);
    QVERIFY(elevated.stopElevated(approved[0]).contains("identity changed"));
    QCOMPARE(launched,(QStringList{"--stop-process","4243","133000000000000002"}));
    exit=0;QCOMPARE(elevated.stopElevated(approved[0]),QString());
    launchError="Administrator approval was declined";QCOMPARE(elevated.stopElevated(approved[0]),launchError);
    QVERIFY(!elevated.stopElevated(list[0]).isEmpty()); // Not marked: never elevated.
#ifdef Q_OS_WIN
    // The helper itself rejects malformed and system-reserved PIDs before touching any process.
    QCOMPARE(QProcess::execute(SERVICE_HOST_PATH,{"--stop-process","not-a-pid","1"}),2);
    QCOMPARE(QProcess::execute(SERVICE_HOST_PATH,{"--stop-process","4","1"}),1);
#endif
    ServiceConflictProcesses offline([](const QJsonObject&)->QJsonObject{throw std::runtime_error("Lighting service unavailable");});
    QVERIFY_EXCEPTION_THROWN(offline.scan(),std::runtime_error);QCOMPARE(offline.stop(list[0],true),QString("Lighting service unavailable"));
}
void ServiceTest::authenticatedPipe(){
#ifdef Q_OS_WIN
    QTemporaryDir folder;const auto pipe="LightingStudio.Test."+QUuid::createUuid().toString(QUuid::WithoutBraces);
    Child host;host.process.setProgram(SERVICE_HOST_PATH);host.process.setArguments({"--simulate","--state-dir",folder.path(),"--pipe",pipe});host.process.start();QVERIFY(host.process.waitForStarted());
    QJsonObject reply;bool connected=false;
    for(int i=0;i<40 && !connected;++i){try{reply=StudioService::request(cmd("status"),SERVICE_HOST_PATH,true,pipe);connected=true;}catch(const std::exception&){QTest::qWait(50);}}
    QVERIFY2(connected,host.process.readAllStandardError().constData());QVERIFY(reply.value("simulation").toBool());
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    auto upload=project(profile);auto large=upload.value("project").toObject();large["fixturePadding"]=QString(2*1024*1024,'x');upload["project"]=large;
    QVERIFY(StudioService::request(upload,SERVICE_HOST_PATH,true,pipe).value("ok").toBool());
    QCOMPARE(StudioService::request(cmd("snapshot"),SERVICE_HOST_PATH,true,pipe).value("project").toObject(),large);
    host.process.kill();QVERIFY(host.process.waitForFinished(3000));host.process.start();QVERIFY(host.process.waitForStarted());
    bool restored=false;
    for(int i=0;i<40 && !restored;++i){try{reply=StudioService::request(cmd("snapshot"),SERVICE_HOST_PATH,true,pipe);restored=true;}catch(const std::exception&){QTest::qWait(50);}}
    QVERIFY(restored);QCOMPARE(reply.value("project").toObject(),large);
    QVERIFY_EXCEPTION_THROWN(StudioService::request(cmd("status"),"C:/invalid-host.exe",true,pipe),std::runtime_error);
    QVERIFY_EXCEPTION_THROWN(StudioService::request(cmd("execute"),SERVICE_HOST_PATH,true,pipe),std::runtime_error);
    QLocalSocket malformed;malformed.connectToServer(pipe);QVERIFY(malformed.waitForConnected(1500));
    QByteArray oversized(4,0);qToBigEndian<quint32>(StudioService::maximumMessage+1,oversized.data());malformed.write(oversized);malformed.waitForBytesWritten(1500);QVERIFY(malformed.waitForDisconnected(1500));
    QVERIFY(StudioService::request(cmd("status"),SERVICE_HOST_PATH,true,pipe).value("ok").toBool());
    {
        // The pipe DACL admits only SYSTEM, the server account and the owner: no Everyone/Users entries.
        QLocalSocket probe;probe.connectToServer(pipe);QVERIFY(probe.waitForConnected(1500));
        PACL dacl=nullptr;PSECURITY_DESCRIPTOR descriptor=nullptr;
        QCOMPARE(GetSecurityInfo(reinterpret_cast<HANDLE>(probe.socketDescriptor()),SE_KERNEL_OBJECT,DACL_SECURITY_INFORMATION,nullptr,nullptr,&dacl,nullptr,&descriptor),DWORD(ERROR_SUCCESS));
        LPWSTR text=nullptr;QVERIFY(ConvertSecurityDescriptorToStringSecurityDescriptorW(descriptor,SDDL_REVISION_1,DACL_SECURITY_INFORMATION,&text,nullptr));
        const auto sddl=QString::fromWCharArray(text);LocalFree(text);
        QVERIFY2(sddl.startsWith("D:P"),qPrintable(sddl));
        for(const auto* broad:{";;;WD)",";;;AU)",";;;BU)",";;;AN)"})QVERIFY2(!sddl.contains(broad),qPrintable(sddl));
        // Compare SIDs, not SDDL text: Windows prints well-known accounts as aliases (CI runs as LA).
        PSID owner=nullptr;QVERIFY(ConvertStringSidToSidW(reinterpret_cast<LPCWSTR>(StudioService::currentUserSid().utf16()),&owner));
        bool ownerListed=false;
        for(DWORD i=0;i<dacl->AceCount;++i){void* ace=nullptr;if(GetAce(dacl,i,&ace) && static_cast<ACE_HEADER*>(ace)->AceType==ACCESS_ALLOWED_ACE_TYPE && EqualSid(&static_cast<ACCESS_ALLOWED_ACE*>(ace)->SidStart,owner))ownerListed=true;}
        LocalFree(owner);LocalFree(descriptor);
        QVERIFY2(ownerListed,qPrintable(sddl));
        // A second host cannot take over a pipe name that is already served (pipe squatting).
        Child squatter;squatter.process.setProgram(SERVICE_HOST_PATH);squatter.process.setArguments({"--simulate","--state-dir",folder.path()+"/squat","--pipe",pipe});
        squatter.process.start();QVERIFY(squatter.process.waitForFinished(10000));QVERIFY(squatter.process.exitCode()!=0);
        QVERIFY2(squatter.process.readAllStandardError().contains("Cannot bind service pipe"),"squatter failed for another reason");
    }
    Child unauthorized;const auto other=pipe+".denied";unauthorized.process.setProgram(SERVICE_HOST_PATH);unauthorized.process.setArguments({"--simulate","--state-dir",folder.path()+"/other","--pipe",other,"--owner","S-1-5-21-1-2-3-9999"});unauthorized.process.start();QVERIFY(unauthorized.process.waitForStarted());QTest::qWait(400);
    QVERIFY_EXCEPTION_THROWN(StudioService::request(cmd("status"),SERVICE_HOST_PATH,true,other),std::runtime_error);
#else
    QSKIP("Windows named-pipe authentication");
#endif
}

void ServiceTest::persistedPauseAndReconnect() {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    auto record=std::make_shared<Recording>();
    const auto output=[record,profile](const QVector<OutputFrame>& frames){
        QVector<OutputConnection> result;for(const auto& frame:frames)result.append({frame,[record,profile]{
            ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
            auto session=std::make_unique<OutputSession>();if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());return session;
        },[record]{return record->present.load();}});return result;
    };
    {
        ServiceRuntime runtime({}, {profile},folder.path(),[]{return QVector<ProfileCandidate>{};},output);
        auto request=project(profile);QVERIFY(runtime.command(request).value("ok").toBool());QTRY_VERIFY(record->writes>0);
        record->present=false;QTRY_COMPARE_WITH_TIMEOUT(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Not responding"),2500);
        record->present=true;QVERIFY(runtime.command(cmd("scan")).value("ok").toBool());QTRY_COMPARE(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Running"));
        auto pause=cmd("channels");pause["keys"]=QJsonArray{runtime.status().value("outputs").toArray()[0].toObject().value("key")};pause["paused"]=true;QVERIFY(runtime.command(pause).value("ok").toBool());
        // Updating effects must retain channel pause state and persisted locks.
        QVERIFY(runtime.command(request).value("ok").toBool());QCOMPARE(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Paused"));
    }
    ServiceRuntime restored({}, {profile},folder.path(),[]{return QVector<ProfileCandidate>{};},output);
    QCOMPARE(restored.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Paused"));
}
// Owner report 2026-11-17: dragging a component updated the lights only seconds later, because
// every project edit closed all outputs until the next scan reopened them.
void ServiceTest::projectEditKeepsRunningOutput() try {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);auto record=std::make_shared<Recording>();
    const auto output=[record,profile](const QVector<OutputFrame>& frames){
        QVector<OutputConnection> result;for(const auto& frame:frames)result.append({frame,[record,profile]{
            ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
            auto session=std::make_unique<OutputSession>();if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());return session;
        },[record]{return record->present.load();}});return result;
    };
    auto scans=std::make_shared<int>(0);
    ServiceRuntime runtime({}, {profile},folder.path(),[profile,scans]{++*scans;return QVector<ProfileCandidate>{{identity(),profile.id}};},output);
    QVERIFY(runtime.command(project(profile)).value("ok").toBool());QTRY_VERIFY(record->writes>1);QCOMPARE(record->opens.load(),1);
    // Same endpoint, profile and channel, different placement: the running output continues, and no
    // hardware scan starts (a drag sends one project per step; owner review 2026-11-17).
    const int scansBefore=*scans;
    QVERIFY(runtime.command(project(profile)).value("ok").toBool());
    const int writes=record->writes;QTRY_VERIFY_WITH_TIMEOUT(record->writes>writes,200);
    QCOMPARE(record->opens.load(),1);QCOMPARE(*scans,scansBefore);
    // The 5 s retry scans nothing while every output runs (owner report 2026-11-18, color jumps at rest).
    QTest::qWait(5600);QCOMPARE(*scans,scansBefore);
    // Once the output is gone, the retry scans again to reopen it.
    record->present=false;QTRY_VERIFY_WITH_TIMEOUT(*scans>scansBefore,8000);
} catch(const std::exception& e){QFAIL(e.what());}
// Final review 2026-11-17: a project edit that changes a device's output scope (another channel)
// must reopen that device after one scan, not two, and never report it as hung meanwhile.
void ServiceTest::scopeChangeReopensAfterOneScan() try {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);auto record=std::make_shared<Recording>();
    const auto output=[record,profile](const QVector<OutputFrame>& frames){
        QVector<OutputConnection> result;for(const auto& frame:frames)result.append({frame,[record,profile]{
            ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
            auto session=std::make_unique<OutputSession>();if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());return session;
        },[record]{return record->present.load();}});return result;
    };
    // Scans are counted, not only opens: two back-to-back scans could also open the output once (CodeRabbit review 2026-11-18).
    auto scans=std::make_shared<std::atomic_int>(0);
    ServiceRuntime runtime({}, {profile},folder.path(),[profile,scans]{++*scans;return QVector<ProfileCandidate>{{identity(),profile.id}};},output);
    runtime.setOutputGuard([](const QStringList&,QString&){return QMap<QString,QString>{};});runtime.setBackgroundScan(true);
    runtime.command(project(profile),[](const QJsonObject&){});QTRY_COMPARE(record->opens.load(),1);
    QTRY_COMPARE(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Running"));
    const int scansBefore=scans->load();
    auto moved=project(profile);auto document=moved["project"].toObject();auto assignments=document["assignments"].toArray();
    auto first=assignments[0].toObject();first["channelId"]="JARGB2";assignments[0]=first;document["assignments"]=assignments;moved["project"]=document;
    QJsonObject reply;runtime.command(moved,[&reply](const QJsonObject& r){reply=r;});QVERIFY(reply.value("ok").toBool());
    // The 5 s retry would be the second scan; one scan must be enough.
    QTRY_COMPARE_WITH_TIMEOUT(record->opens.load(),2,3000);
    QTRY_COMPARE(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Running"));
    QCOMPARE(scans->load(),scansBefore+1);
    QVERIFY(runtime.status().value("outputs").toArray()[0].toObject().value("channel").toString()=="JARGB2");
} catch(const std::exception& e){QFAIL(e.what());}
// A scan hung in the driver is given up at its deadline: callers get a reply with an error, no
// second scan piles up while it hangs, and scanning resumes once it returns (CodeRabbit 2026-11-17).
void ServiceTest::hungScanIsAbandoned() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    auto hold=std::make_shared<std::atomic_bool>(true);auto scans=std::make_shared<std::atomic_int>(0);
    const auto scan=[hold,scans] {
        if(scans->fetch_add(1)==0)while(hold->load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
        return QVector<ProfileCandidate>{};
    };
    struct Release {std::shared_ptr<std::atomic_bool> hold;~Release(){hold->store(false);}} release{hold};
    ServiceRuntime runtime({}, {profile},folder.path(),scan,[](const QVector<OutputFrame>&){return QVector<OutputConnection>{};});
    runtime.setBackgroundScan(true);runtime.setScanDeadline(300);QTRY_COMPARE(scans->load(),1);
    QJsonObject first;runtime.command(cmd("scan"),[&first](const QJsonObject& reply){first=reply;});
    QTRY_VERIFY_WITH_TIMEOUT(!first.isEmpty(),3000);
    QVERIFY(first.value("error").toString().contains("did not finish"));
    QJsonObject second;runtime.command(cmd("scan"),[&second](const QJsonObject& reply){second=reply;});
    QTRY_VERIFY_WITH_TIMEOUT(!second.isEmpty(),3000);QCOMPARE(scans->load(),1); // No second stuck worker.
    hold->store(false);QTest::qWait(50);
    QJsonObject third;runtime.command(cmd("scan"),[&third](const QJsonObject& reply){third=reply;});
    QTRY_VERIFY_WITH_TIMEOUT(!third.isEmpty(),3000);QVERIFY(scans->load()>=2);
} catch(const std::exception& e){QFAIL(e.what());}
// With a conflict guard, an endpoint is opened only after a scan probed it for other writers
// (CodeRabbit review 2026-11-16: endpoints added or freed during a scan were opened unchecked).
void ServiceTest::unprobedEndpointStaysClosed() try {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);auto record=std::make_shared<Recording>();
    auto discovered=std::make_shared<std::atomic_bool>(false);
    const auto output=[record,profile](const QVector<OutputFrame>& frames){
        QVector<OutputConnection> result;for(const auto& frame:frames)result.append({frame,[record,profile]{
            ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
            auto session=std::make_unique<OutputSession>();if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());return session;
        },[record]{return record->present.load();}});return result;
    };
    const auto scan=[discovered,profile]{return discovered->load()?QVector<ProfileCandidate>{{identity(),profile.id}}:QVector<ProfileCandidate>{};};
    ServiceRuntime runtime({}, {profile},folder.path(),scan,output);
    QStringList probed;runtime.setOutputGuard([&probed](const QStringList& targets,QString&){probed=targets;return QMap<QString,QString>{};});
    QVERIFY(runtime.command(project(profile)).value("ok").toBool());
    QVERIFY(probed.isEmpty());QTest::qWait(100);QCOMPARE(record->opens.load(),0); // Not discovered, so not probed.
    discovered->store(true);QVERIFY(runtime.command(cmd("scan")).value("ok").toBool());
    QCOMPARE(probed,QStringList{"fake-hid-path"});QTRY_COMPARE(record->opens.load(),1);
} catch(const std::exception& e){QFAIL(e.what());}
// After another program was stopped, every output is opened (and so initialized) again once,
// however many stops arrive (owner report 2026-11-17: the Vulcan flickered after Terminate all).
void ServiceTest::reopenReinitializesOutputs() try {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);auto record=std::make_shared<Recording>();
    const auto output=[record,profile](const QVector<OutputFrame>& frames){
        QVector<OutputConnection> result;for(const auto& frame:frames)result.append({frame,[record,profile]{
            ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
            auto session=std::make_unique<OutputSession>();if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());return session;
        },[record]{return record->present.load();}});return result;
    };
    ServiceRuntime runtime({}, {profile},folder.path(),[profile]{return QVector<ProfileCandidate>{{identity(),profile.id}};},output);
    QVERIFY(runtime.command(project(profile)).value("ok").toBool());QTRY_VERIFY(record->writes>1);
    QCOMPARE(record->opens.load(),1);
    QVERIFY(runtime.command(cmd("reopen")).value("ok").toBool());runtime.reopenOutputs();
    QTRY_COMPARE_WITH_TIMEOUT(record->opens.load(),2,4000);
    const int writes=record->writes;QTRY_VERIFY(record->writes>writes);
    QTest::qWait(2000);QCOMPARE(record->opens.load(),2); // Two requests, one reopen.
} catch(const std::exception& e){QFAIL(e.what());}
// A driver call that never returns must not make the service deaf (dump 2026-11-17: the main
// thread joined a worker stuck in HidD_GetSerialNumberString on the MSI controller).
void ServiceTest::hungDriverCallKeepsAnswering() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    auto hold=std::make_shared<std::atomic_bool>(true);auto opens=std::make_shared<std::atomic_int>(0);
    struct Release {std::shared_ptr<std::atomic_bool> hold;~Release(){hold->store(false);}} release{hold};
    const auto output=[hold,opens](const QVector<OutputFrame>& frames) {
        QVector<OutputConnection> result;
        for(const auto& frame:frames)result.append({frame,[hold,opens]()->std::unique_ptr<OutputSession> {
            opens->fetch_add(1);while(hold->load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
            return nullptr;
        },{}});
        return result;
    };
    ServiceRuntime runtime({}, {profile},folder.path(),[]{return QVector<ProfileCandidate>{};},output);
    QVERIFY(runtime.command(project(profile)).value("ok").toBool());QTRY_COMPARE(opens->load(),1);
    // Switching output off stops the hung worker; the command returns within its bounded wait.
    // (A project edit no longer stops running outputs at all, see projectEditKeepsRunningOutput.)
    auto off=cmd("output");off["enabled"]=false;auto on=cmd("output");on["enabled"]=true;
    QElapsedTimer timer;timer.start();
    QVERIFY(runtime.command(off).value("ok").toBool());
    QVERIFY2(timer.elapsed()<5000,"output stop blocked on the hung worker");
    QVERIFY(runtime.command(on).value("ok").toBool());
    // A worker that hung in an earlier call is not waited for again on the next stop.
    timer.restart();QVERIFY(runtime.command(off).value("ok").toBool());
    QVERIFY2(timer.elapsed()<300,"output stop waited again for an earlier hung worker");
    QVERIFY(runtime.command(on).value("ok").toBool());
    for(int i=0;i<3;++i)QVERIFY(runtime.command(cmd("scan")).value("ok").toBool());
    QCOMPARE(opens->load(),1); // No second stuck worker on the same endpoint.
    QCOMPARE(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Not responding"));
    // Once the call returns, the old worker is reaped and the endpoint is opened again.
    hold->store(false);QTest::qWait(50);
    QVERIFY(runtime.command(cmd("scan")).value("ok").toBool());QTRY_COMPARE(opens->load(),2);
    QVERIFY(!runtime.status().value("outputs").toArray()[0].toObject().value("error").toString().contains("driver call"));
} catch(const std::exception& e){QFAIL(e.what());}
// CodeRabbit PR #10: a worker that came back after its one-second wait kept its endpoint closed until a full scan.
void ServiceTest::finishedWorkerIsReopened() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    auto hold=std::make_shared<std::atomic_bool>(true);auto opens=std::make_shared<std::atomic_int>(0);
    struct Release {std::shared_ptr<std::atomic_bool> hold;~Release(){hold->store(false);}} release{hold};
    ServiceRuntime runtime({}, {profile},folder.path(),[]{return QVector<ProfileCandidate>{};},[hold,opens](const QVector<OutputFrame>& frames) {
        QVector<OutputConnection> result;
        for(const auto& frame:frames)result.append({frame,[hold,opens]()->std::unique_ptr<OutputSession> {
            opens->fetch_add(1);while(hold->load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
            return nullptr;
        },{}});
        return result;
    });
    QVERIFY(runtime.command(project(profile)).value("ok").toBool());QTRY_COMPARE(opens->load(),1);
    auto off=cmd("output");off["enabled"]=false;auto on=cmd("output");on["enabled"]=true;
    QVERIFY(runtime.command(off).value("ok").toBool());QVERIFY(runtime.command(on).value("ok").toBool());
    QCOMPARE(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Not responding"));
    // Nothing but the once-a-second check runs from here on.
    hold->store(false);QTRY_VERIFY_WITH_TIMEOUT(opens->load()>=2,6000);
} catch(const std::exception& e){QFAIL(e.what());}
// CodeRabbit PR #10: authorization enumerates HID devices and loads modules; a device that hangs there froze the pipe.
void ServiceTest::authorizationRunsOffTheServiceThread() try {
    QTemporaryDir folder;QVERIFY(folder.isValid());const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);auto record=std::make_shared<Recording>();
    auto hold=std::make_shared<std::atomic_bool>(true);auto calls=std::make_shared<std::atomic_int>(0);auto onMain=std::make_shared<std::atomic_bool>(false);
    auto opened=std::make_shared<QStringList>();auto guard=std::make_shared<std::mutex>();
    struct Release {std::shared_ptr<std::atomic_bool> hold;~Release(){hold->store(false);}} release{hold};
    const auto main=std::this_thread::get_id();
    ServiceRuntime runtime({}, {profile},folder.path(),[profile]{return QVector<ProfileCandidate>{{identity(),profile.id}};},
        [=](const QVector<OutputFrame>& frames) {
            QVector<OutputConnection> result;if(frames.isEmpty())return result;
            ++*calls;if(std::this_thread::get_id()==main)*onMain=true;
            else while(hold->load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
            for(const auto& frame:frames)result.append({frame,[=] {
                {const std::lock_guard<std::mutex> lock(*guard);opened->append(frame.channels.first().channelId);}
                ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
                auto session=std::make_unique<OutputSession>();if(!session->connect(modules,identity(),profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());return session;
            },{}});
            return result;
        });
    runtime.setOutputGuard([](const QStringList&,QString&){return QMap<QString,QString>{};});runtime.setBackgroundScan(true);
    runtime.command(project(profile),[](const QJsonObject&){});QTRY_VERIFY(calls->load()>0);
    QVERIFY2(!*onMain,"authorization ran on the thread that answers the pipe");
    QElapsedTimer timer;timer.start();bool answered=false;runtime.command(cmd("status"),[&](const QJsonObject& r){answered=r.value("ok").toBool();});
    QVERIFY(answered);QVERIFY(timer.elapsed()<200);
    // Edited while the device is being prepared: the old channel is never opened, the new one is.
    auto moved=project(profile);auto document=moved["project"].toObject();auto assignments=document["assignments"].toArray();
    auto first=assignments[0].toObject();first["channelId"]="JARGB2";assignments[0]=first;document["assignments"]=assignments;moved["project"]=document;
    QJsonObject reply;runtime.command(moved,[&reply](const QJsonObject& r){reply=r;});QVERIFY(reply.value("ok").toBool());
    hold->store(false);
    QTRY_COMPARE_WITH_TIMEOUT(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Running"),8000);
    const std::lock_guard<std::mutex> lock(*guard);QCOMPARE(*opened,QStringList{"JARGB2"});
} catch(const std::exception& e){QFAIL(e.what());}
void ServiceTest::offlineEndpointKeepsHealthyOutput() {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    auto first=std::make_shared<Recording>(),second=std::make_shared<Recording>();
    bool firstAvailable=false,secondAvailable=false;QVector<OutputFrame> requested;
    const auto output=[&](const QVector<OutputFrame>& frames) {
        requested=frames;QVector<OutputConnection> result;
        for(const auto& frame:frames) {
            const bool isSecond=frame.endpoint=="second-hid-path";
            if(isSecond?!secondAvailable:!firstAvailable)continue;
            auto record=isSecond?second:first;auto device=identity();device.path=frame.endpoint;
            result.append({frame,[record,device,profile] {
                ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
                auto session=std::make_unique<OutputSession>();
                if(!session->connect(modules,device,profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());
                return session;
            },[record]{return record->present.load();}});
        }
        return result;
    };
    ServiceRuntime runtime({}, {profile},folder.path(),[]{return QVector<ProfileCandidate>{};},output);
    QVERIFY(runtime.command(project(profile,true)).value("ok").toBool());
    QVERIFY(runtime.command(cmd("scan")).value("ok").toBool());
    QCOMPARE(first->opens.load(),0);QCOMPARE(second->opens.load(),0);
    QCOMPARE(runtime.status().value("outputs").toArray()[0].toObject().value("state").toString(),QString("Not responding"));
    firstAvailable=true;runtime.command(cmd("scan"));QTRY_VERIFY(first->writes>0);
    for(int i=0;i<3;++i)QVERIFY(runtime.command(cmd("scan")).value("ok").toBool());
    QCOMPARE(first->opens.load(),1);QCOMPARE(requested.size(),1);QCOMPARE(requested[0].endpoint,QString("second-hid-path"));
    QCOMPARE(runtime.status().value("outputs").toArray()[1].toObject().value("state").toString(),QString("Not responding"));
    const int writes=first->writes;QTRY_VERIFY(first->writes>writes);
    secondAvailable=true;runtime.command(cmd("scan"));QTRY_VERIFY(second->writes>0);
    QCOMPARE(first->opens.load(),1);QCOMPARE(second->opens.load(),1);
    auto invalid=project(profile,true);invalid["seconds"]=-1.;
    QVERIFY(!runtime.command(invalid).value("ok").toBool());
    QCOMPARE(first->opens.load(),1);QCOMPARE(second->opens.load(),1);
    // A fault on B must not reinitialize A either; factories use distinct verified identities.
    second->present=false;QTRY_COMPARE_WITH_TIMEOUT(runtime.status().value("outputs").toArray()[1].toObject().value("state").toString(),QString("Not responding"),2500);
    second->present=true;runtime.command(cmd("scan"));QTRY_COMPARE(second->opens.load(),2);
    QTRY_COMPARE(runtime.status().value("outputs").toArray()[1].toObject().value("state").toString(),QString("Running"));
    QCOMPARE(first->opens.load(),1);
}
// Owner concept 2026-11-30: four states instead of one full hardware scan every 5 s while anything is missing.
void ServiceTest::retryDelays() {
    QCOMPARE(ServiceRuntime::retryDelay(0),1000);QCOMPARE(ServiceRuntime::retryDelay(1),5000);QCOMPARE(ServiceRuntime::retryDelay(2),15000);
    QCOMPARE(ServiceRuntime::retryDelay(3),60000);QCOMPARE(ServiceRuntime::retryDelay(4),300000);QCOMPARE(ServiceRuntime::retryDelay(99),300000);
    if(const auto paths=OutputScheduler::presentHidPaths())for(const auto& path:*paths)QVERIFY2(path.startsWith("\\\\?\\hid#"),qPrintable(path));
}
namespace {
// Two endpoints; a factory for an endpoint in failing throws. opens counts factory calls per endpoint.
struct Rig {
    DeviceProfile profile=DeviceProfile::load(TEST_PROFILE_PATH);
    QTemporaryDir folder;
    std::shared_ptr<Recording> record=std::make_shared<Recording>();
    QSet<QString> listed{"fake-hid-path","second-hid-path"};
    QString failing;int scans=0;QStringList targeted;
    std::mutex mutex;QMap<QString,int> opens;
    std::unique_ptr<ServiceRuntime> runtime;
    void start() {
        runtime=std::make_unique<ServiceRuntime>(ComponentCatalog{},QVector<DeviceProfile>{profile},folder.path(),
            [this]{++scans;return found();},[this](const QVector<OutputFrame>& frames) {
            QVector<OutputConnection> result;
            for(const auto& frame:frames)if(listed.contains(frame.endpoint))result.append({frame,[this,endpoint=frame.endpoint] {
                {const std::lock_guard<std::mutex> lock(mutex);++opens[endpoint];if(endpoint==failing)throw std::runtime_error("Fixture driver failure");}
                ModuleRegistry modules;QString error;if(!modules.load(TEST_MODULE_PATH,&error))throw std::runtime_error(error.toStdString());
                auto session=std::make_unique<OutputSession>();auto device=identity();device.path=endpoint;
                if(!session->connect(modules,device,profile,std::make_unique<Transport>(record)))throw std::runtime_error(session->error().toStdString());
                return session;
            },{}});
            return result;
        });
        runtime->setPresence([this]{return std::optional<QSet<QString>>(listed);});
        runtime->setTargetedScan([this](const QStringList& ids){targeted+=ids;return found();});
        // The constructor queues one full scan. Let it run now: with fast workers a test read the counter before it.
        QTRY_COMPARE(scans,1);
    }
    QVector<ProfileCandidate> found() {QVector<ProfileCandidate> result;for(const auto& path:listed){auto device=identity();device.path=path;result.append({device,profile.id});}return result;}
    QJsonObject output(int index) {return runtime->status().value("outputs").toArray()[index].toObject();}
    QString state(int index) {return output(index).value("state").toString();}
    int count(const QString& endpoint) {const std::lock_guard<std::mutex> lock(mutex);return opens.value(endpoint);}
};
}
void ServiceTest::missingDeviceIsLeftAlone() try {
    Rig rig;rig.listed.remove("second-hid-path");rig.start();
    QVERIFY(rig.runtime->command(project(rig.profile,true)).value("ok").toBool());
    QTRY_COMPARE(rig.state(0),QString("Running"));
    QVERIFY(rig.runtime->command(cmd("scan")).value("ok").toBool());
    QCOMPARE(rig.state(1),QString("Not connected"));QCOMPARE(rig.output(1).value("error").toString(),QString());
    const int scans=rig.scans;const auto targeted=rig.targeted;
    QTest::qWait(7000);
    // Edits (a drag sends one project per step) and unplugging something else scan nothing either.
    QVERIFY(rig.runtime->command(project(rig.profile,true)).value("ok").toBool());
    OutputScheduler::deviceChanged();QTest::qWait(3000);
    QCOMPARE(rig.scans,scans);QCOMPARE(rig.targeted,targeted);
    // Plugged in: output continues by itself, the healthy device stays open.
    rig.listed.insert("second-hid-path");OutputScheduler::deviceChanged();
    QTRY_COMPARE_WITH_TIMEOUT(rig.state(1),QString("Running"),4000);
    QCOMPARE(rig.scans,scans+1);QCOMPARE(rig.count("fake-hid-path"),1);QCOMPARE(rig.count("second-hid-path"),1);
    rig.runtime.reset();
} catch(const std::exception& e){QFAIL(e.what());}
void ServiceTest::failingDeviceIsRetriedAlone() try {
    Rig rig;rig.failing="second-hid-path";rig.start();
    QVERIFY(rig.runtime->command(project(rig.profile,true)).value("ok").toBool());
    QTRY_COMPARE(rig.state(0),QString("Running"));QTRY_COMPARE(rig.state(1),QString("Not responding"));
    QCOMPARE(rig.output(1).value("error").toString(),QString("Fixture driver failure"));
    const int scans=rig.scans;const int opened=rig.count("second-hid-path");
    QTRY_VERIFY_WITH_TIMEOUT(rig.count("second-hid-path")>opened,4000); // 1 s: a short dropout ends soon (owner decision 2026-11-30)
    QTest::qWait(9000);const int later=rig.count("second-hid-path");    // then 5 s
    QTest::qWait(8000);QCOMPARE(rig.count("second-hid-path"),later);    // then 15 s
    QCOMPARE(rig.scans,scans);QVERIFY(!rig.targeted.isEmpty());QCOMPARE(rig.count("fake-hid-path"),1);
    // "Try again" does not wait, and an unknown endpoint is refused.
    {const std::lock_guard<std::mutex> lock(rig.mutex);rig.failing.clear();}
    auto again=cmd("retry");again["endpoint"]="unknown";QVERIFY(!rig.runtime->command(again).value("ok").toBool());
    again["endpoint"]="second-hid-path";QVERIFY(rig.runtime->command(again).value("ok").toBool());
    QTRY_COMPARE(rig.state(1),QString("Running"));QCOMPARE(rig.scans,scans);QCOMPARE(rig.count("fake-hid-path"),1);
    rig.runtime.reset();
} catch(const std::exception& e){QFAIL(e.what());}
void ServiceTest::usedDeviceIsCheckedOncePerMinute() try {
    Rig rig;rig.start();int probes=0;
    rig.runtime->setOutputGuard([&probes](const QStringList& targets,QString&){
        QMap<QString,QString> used;if(targets.contains("second-hid-path")){++probes;used["second-hid-path"]="Fixture: Other.exe";}return used;});
    QVERIFY(rig.runtime->command(project(rig.profile,true)).value("ok").toBool());
    QTRY_COMPARE(rig.state(0),QString("Running"));QCOMPARE(rig.state(1),QString("Conflict"));
    QVERIFY(rig.runtime->status().value("error").toString().contains("Fixture: Other.exe"));
    const int before=probes,scans=rig.scans;QTest::qWait(8000);QCOMPARE(probes,before);QCOMPARE(rig.scans,scans);
    QCOMPARE(rig.count("second-hid-path"),0);
    // A project without the device no longer reports its conflict.
    QVERIFY(rig.runtime->command(project(rig.profile)).value("ok").toBool());
    QCOMPARE(rig.runtime->status().value("error").toString(),QString());
    rig.runtime.reset();
} catch(const std::exception& e){QFAIL(e.what());}
void ServiceTest::editorSynchronization() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window({},[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    struct State{std::mutex mutex;QList<QJsonObject> requests;};auto state=std::make_shared<State>();
    ServicePanel panel(window,[state](const QJsonObject& request){
        std::lock_guard<std::mutex> lock(state->mutex);state->requests.append(request);
        return QJsonObject{{"ok",true},{"enabled",false},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"outputs",QJsonArray{}}};
    });window.installOutputPanel(&panel);panel.activate();QTest::qWait(200);
    window.document().addEmptyLayer();
    const auto count=[state](const QString& op){std::lock_guard<std::mutex> lock(state->mutex);int count=0;for(const auto& r:state->requests)if(r.value("op")==op)++count;return count;};
    QTRY_VERIFY(count("project")>0);
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        for(const auto& request:state->requests)if(request.value("op")=="project")QVERIFY(!request.value("enabled").toBool());
    }
    auto* playback=window.findChild<QPushButton*>("playPreview");playback->setChecked(!playback->isChecked());QTRY_VERIFY(count("playback")>0);
    window.findChild<QAction*>("workspaceHardware")->trigger();window.resize(1440,900);window.show();QTest::qWait(50);
    QDir().mkpath(TEST_SERVICE_ARTIFACT_DIR);QVERIFY(window.grab().save(QString(TEST_SERVICE_ARTIFACT_DIR)+"/service-hardware-"+QGuiApplication::platformName()+".png"));
    window.document().addEmptyLayer();const int before=count("project");
    // A close immediately after an edit must synchronously confirm the last project.
    window.closing();QVERIFY(count("project")>before);
}
// Owner review 2026-11-17: during a drag the lights must follow, so edits that never pause still
// reach the service while they happen, not only after the drag ends.
void ServiceTest::continuousEditsStreamToService() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window({},[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    auto projects=std::make_shared<std::atomic_int>(0);
    ServicePanel panel(window,[projects](const QJsonObject& request){
        if(request.value("op")=="project")++*projects;
        return QJsonObject{{"ok",true},{"enabled",true},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"outputs",QJsonArray{}}};
    });window.installOutputPanel(&panel);panel.activate();QTest::qWait(200);
    QElapsedTimer drag;drag.start();
    while(drag.elapsed()<1000){window.document().addEmptyLayer();QTest::qWait(30);}
    QVERIFY2(projects->load()>=4,qPrintable(QString::number(projects->load())+" project updates during 1 s of edits"));
    window.closing();
}
// Owner review 2026-11-18: R17 sent the drag only on release, because the canvas keeps a drag out of
// the document until then. The service must get the moved effect while the button is still down.
void ServiceTest::canvasDragStreamsBeforeRelease() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window({},[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    window.resize(1200,800);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    struct State{std::mutex mutex;QList<double> centers;};auto state=std::make_shared<State>();
    ServicePanel panel(window,[state](const QJsonObject& request){
        if(request.value("op")=="project") {
            const auto layers=request.value("project").toObject().value("layers").toArray();
            std::lock_guard<std::mutex> lock(state->mutex);
            if(!layers.isEmpty())state->centers.append(layers[0].toObject().value("effect").toObject().value("centerX").toDouble());
        }
        return QJsonObject{{"ok",true},{"enabled",true},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"outputs",QJsonArray{}}};
    });window.installOutputPanel(&panel);panel.activate();QTest::qWait(200);
    window.findChild<QAction*>("workspaceEffects")->trigger();
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");QVERIFY(canvas->isVisible());
    window.findChild<QAction*>("create_circle")->trigger();QTest::qWait(50); // Adds and selects it like the menu.
    const double before=window.document().state().layers[0].center.x();
    const auto start=canvas->viewportPoint(window.document().state().layers[0].center).toPoint();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,start);
    for(int step=1;step<=6;++step){QTest::mouseMove(canvas,start+QPoint(step*15,0));QTest::qWait(60);}
    QTest::qWait(300); // Still pressed: the document holds the old center, the service must not.
    QCOMPARE(window.document().state().layers[0].center.x(),before);
    bool streamed=false;{std::lock_guard<std::mutex> lock(state->mutex);for(double center:state->centers)if(center>before+1)streamed=true;}
    QVERIFY(streamed);
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,start+QPoint(90,0));
    window.closing();
}

void ServiceTest::editorRestoresServiceSnapshot() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window({},[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    QTemporaryDir files;window.document().addEmptyLayer();window.saveProject(files.path()+"/old-project.json");
    QFile original(window.projectFile());QVERIFY(original.open(QIODevice::ReadOnly));const auto oldBytes=original.readAll();original.close();
    const auto remote=project(profile).value("project");std::atomic_int uploads{0};
    ServicePanel panel(window,[remote,&uploads](const QJsonObject& request){
        if(request.value("op")=="project")++uploads;
        return QJsonObject{{"ok",true},{"enabled",true},{"playing",false},{"seconds",7.},{"project",remote},{"devices",QJsonArray{}},{"outputs",QJsonArray{}}};
    });panel.activate();
    QTRY_COMPARE(window.document().state().assignments.size(),1);QVERIFY(window.projectFile().isEmpty());
    QCOMPARE(window.previewSeconds(),7.);QVERIFY(window.document().history()->isClean());
    QCOMPARE(uploads.load(),0);QVERIFY(original.open(QIODevice::ReadOnly));QCOMPARE(original.readAll(),oldBytes);
    window.closing();
}
// CodeRabbit review 2026-11-15: identify must not re-enable a queued Stop or drop a project the full queue rejected.
void ServiceTest::identifyKeepsQueuedEditorState() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window({},[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    struct State{std::mutex mutex;QList<QJsonObject> requests;};auto state=std::make_shared<State>();
    ServicePanel panel(window,[state](const QJsonObject& request){
        std::lock_guard<std::mutex> lock(state->mutex);state->requests.append(request);
        return QJsonObject{{"ok",true},{"enabled",true},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"outputs",QJsonArray{}}};
    });window.installOutputPanel(&panel);panel.activate();
    // Wait for the processed snapshot, not a fixed delay: identify is dropped until then (CodeRabbit review 2026-11-18).
    QTRY_VERIFY(panel.findChild<QLabel*>("outputStatus")->text().startsWith("Service connected"));
    const auto ops=[state](const QString& op){std::lock_guard<std::mutex> lock(state->mutex);QList<QJsonObject> found;for(const auto& r:state->requests)if(r.value("op")==op)found.append(r);return found;};
    QVERIFY(ops("project").isEmpty());
    // Stop is still queued when identify sends the pending project; the snapshot must keep output off.
    window.document().addEmptyLayer();panel.stopOutput();emit window.identifyRequested(QUuid::createUuid());
    QTRY_COMPARE(ops("identify").size(),1);QVERIFY(!ops("project").first().value("enabled").toBool());
    // With a full queue identify cannot queue the project; it must stay dirty and reach the service later.
    const int before=ops("project").size();window.document().addEmptyLayer();
    for(int i=0;i<16;++i)panel.stopOutput();
    emit window.identifyRequested(QUuid::createUuid());
    QTRY_VERIFY_WITH_TIMEOUT(ops("project").size()>before,5000);
    window.closing();
}
// Owner report 2026-11-30: "Pause selected" showed no effect on the Basilisk. Runs the real runtime behind the panel.
void ServiceTest::pauseSelectedReachesService() {
    QTemporaryDir folder;const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    ServiceRuntime runtime({}, {profile},folder.path(),[profile]{return QVector<ProfileCandidate>{{identity(),profile.id}};},[](const QVector<OutputFrame>&){return QVector<OutputConnection>{};});
    auto upload=project(profile);QVERIFY(runtime.command(upload).value("ok").toBool());
    LightingWindow window({},[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    // The worker waits for this thread, so destroying the panel or flushing on close with a request in flight would
    // wait forever (CodeRabbit PR #10). Once closing, requests are refused, and the last one is served first.
    std::atomic_bool closing{false};std::atomic_int inFlight{0};
    ServicePanel panel(window,[&](const QJsonObject& request){
        struct Count{std::atomic_int& n;Count(std::atomic_int& value):n(value){++n;}~Count(){--n;}} count(inFlight);
        if(closing)throw std::runtime_error("Test is closing");
        QJsonObject reply;QMetaObject::invokeMethod(&runtime,[&]{reply=runtime.command(request);},Qt::BlockingQueuedConnection);return reply;});
    const auto drain=qScopeGuard([&]{closing=true;while(inFlight)QCoreApplication::processEvents(QEventLoop::AllEvents,20);window.closing();});
    window.installOutputPanel(&panel);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));panel.activate();
    // The editor restores the service's project, so the Devices list shows its connector with the service's state.
    const auto key=outputKey(identity().path,profile);
    QTRY_VERIFY_WITH_TIMEOUT(window.outputStates().contains(key),5000);QTRY_VERIFY(connectorRow(window,identity().path));
    window.findChild<QTreeWidget*>("layoutComponents")->setCurrentItem(connectorRow(window,identity().path));
    QTest::qWait(2600); // two status refreshes must not lose the choice
    window.findChild<QPushButton*>("pauseDevice")->click();
    QTRY_COMPARE_WITH_TIMEOUT(window.outputStates().value(key),QString("Paused"),5000);
    // Edits stream a project; the pause must survive them.
    window.document().addLayer(EffectKind::StaticColor);QTest::qWait(2500);
    QCOMPARE(window.outputStates().value(key),QString("Paused"));
    window.findChild<QPushButton*>("resumeDevice")->click();QTRY_VERIFY_WITH_TIMEOUT(window.outputStates().value(key)!="Paused",5000);
}

// CodeRabbit PR #10: two identical controllers gave rows that differed only in a tooltip.
void ServiceTest::identicalDevicesAreNumbered() {
    // One name per device (owner 2026-12-07): profile name, " #n" ordered by endpoint, the same in the list and menus.
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window(fixtureCatalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    assign(window,profile,"path-b");assign(window,profile,"path-a");assign(window,profile,"path-a","JARGB2");
    QCOMPARE(window.deviceName(profile.id,"path-a"),profile.name+" #1");
    QCOMPARE(window.deviceName(profile.id,"path-b"),profile.name+" #2");
    QTreeWidgetItem* board=connectorRow(window,"path-b")->parent();QVERIFY(board);QCOMPARE(board->text(0),profile.name+" #2");
    window.document().removeDevice("path-b",profile.id);
    QCOMPARE(window.deviceName(profile.id,"path-a"),profile.name); // a single device needs no number
    QCOMPARE(connectorRow(window,"path-a")->parent()->text(0),profile.name);
    // Own name (owner 2026-12-07): wins over the profile name, saved with the project, undoable, moves with the setup.
    const auto deviceKey=[&](const QString& endpoint){return endpoint+QChar('\n')+profile.id;};
    window.askDeviceName=[](const QString& current){return std::optional<QString>(current.isEmpty() ? "  Desk board " : "");};
    window.findChild<QTreeWidget*>("layoutComponents")->setCurrentItem(connectorRow(window,"path-a"));
    auto* rename=moreAction(window,"Rename device...");QVERIFY(rename && rename->isEnabled());rename->trigger();
    QCOMPARE(window.deviceName(profile.id,"path-a"),QString("Desk board"));QCOMPARE(connectorRow(window,"path-a")->parent()->text(0),QString("Desk board"));
    QTemporaryDir dir;const auto file=dir.filePath("named.lighting.json");try{window.document().save(file);}catch(const std::exception& e){QFAIL(e.what());}
    LightingDocument reopened(fixtureCatalog(),nullptr,{profile});try{reopened.load(file);}catch(const std::exception& e){QFAIL(e.what());}
    QCOMPARE(reopened.state().deviceNames.value(deviceKey("path-a")),QString("Desk board"));
    window.document().history()->undo();QCOMPARE(window.deviceName(profile.id,"path-a"),profile.name);
    window.document().history()->redo();QCOMPARE(window.deviceName(profile.id,"path-a"),QString("Desk board"));
    QVERIFY(window.document().reassignDevice("path-a","path-z",profile.id));
    QCOMPARE(window.deviceName(profile.id,"path-z"),QString("Desk board"));QVERIFY(!window.document().state().deviceNames.contains(deviceKey("path-a")));
    // Empty restores the product name; an over-long name is refused.
    window.findChild<QTreeWidget*>("layoutComponents")->setCurrentItem(connectorRow(window,"path-z"));moreAction(window,"Rename device...")->trigger();
    QCOMPARE(window.deviceName(profile.id,"path-z"),profile.name);
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument,window.document().renameDevice("path-z",profile.id,QString(65,'x')));
    window.document().history()->setClean();window.closing();
}

// CodeRabbit PR #10: "Assign to another device" counted the connected devices only, so "#2" there was not "#2" in the list.
void ServiceTest::deviceNumbersMatchMenu() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    const auto candidates=[profile]{QVector<ProfileCandidate> result;for(const QString path:{"path-b","path-c","path-new","path-new2"}){auto device=identity();device.path=path;result.append({device,profile.id});}return result;};
    // Two new devices: with exactly one, discovery would hand it the missing path-a setup by itself (owner 2026-11-30).
    LightingWindow window(fixtureCatalog(),candidates,nullptr,{profile});
    for(const QString path:{"path-a","path-b","path-c"})assign(window,profile,path);
    ServicePanel panel(window,[profile](const QJsonObject&){
        const auto row=[&](const QString& endpoint,const QString& state){return QJsonObject{{"endpoint",endpoint},{"profileId",profile.id},{"channel","JARGB1"},{"key",outputKey(endpoint,profile)},{"state",state},{"error",""}};};
        return QJsonObject{{"ok",true},{"enabled",true},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"error",""},
            {"outputs",QJsonArray{row("path-a","Not connected"),row("path-b","Running"),row("path-c","Running")}}};
    });window.installOutputPanel(&panel);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));panel.activate();
    QTRY_COMPARE(window.discoveredHardware().size(),4);QTRY_COMPARE(window.outputStates().value(outputKey("path-a",profile)),QString("Not connected"));
    QCOMPARE(connectorRow(window,"path-b")->parent()->text(0),profile.name+" #2");
    window.findChild<QTreeWidget*>("layoutComponents")->setCurrentItem(connectorRow(window,"path-a"));
    auto* assignAction=moreAction(window,"Assign to another device...");QVERIFY(assignAction && assignAction->isEnabled());
    QMenu* assign=assignAction->menu();QVERIFY(assign);QCOMPARE(assign->actions().size(),4);
    // The menu uses the list's names: path-new is in the list too (discovered), so it carries its number.
    for(auto* action:assign->actions()) {
        const auto text=action->text();
        if(action->toolTip()=="path-b")QVERIFY2(text==profile.name+" #2 (replaces its current setup)",qPrintable(text));
        else if(action->toolTip()=="path-c")QVERIFY2(text==profile.name+" #3 (replaces its current setup)",qPrintable(text));
        else if(action->toolTip()=="path-new")QVERIFY2(text==profile.name+" #4",qPrintable(text));
        else QVERIFY2(action->toolTip()=="path-new2" && text==profile.name+" #5",qPrintable(text));
    }
    window.document().history()->setClean();window.closing();
}
// Owner report 2026-11-30: "Pause selected" did nothing. The mouse was chosen in the Devices list above, the button only
// read the output list below, and its hint was overwritten within a second. Since 2026-12-08 there is one list and one bar.
void ServiceTest::pauseFollowsDeviceSelection() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);
    LightingWindow window({},[profile]{return QVector<ProfileCandidate>{{identity(),profile.id}};},nullptr,{profile});
    struct State{std::mutex mutex;QList<QJsonObject> sent;QSet<QString> paused;bool reject=false,enabled=true;};auto state=std::make_shared<State>();
    ServicePanel panel(window,[state,profile](const QJsonObject& request){
        const std::lock_guard<std::mutex> lock(state->mutex);
        if(request.value("op")=="channels"){state->sent.append(request);if(state->reject)throw std::runtime_error("Fixture rejection");
            for(const auto& k:request.value("keys").toArray())if(request.value("paused").toBool())state->paused.insert(k.toString());else state->paused.remove(k.toString());}
        if(request.value("op")=="output")state->enabled=request.value("enabled").toBool();
        QJsonArray outputs;for(const QString channel:{"JARGB1","JARGB2"}){const auto key=outputKey(identity().path,profile,channel);
            outputs.append(QJsonObject{{"endpoint",identity().path},{"profileId",profile.id},{"channel",channel},{"key",key},{"state",!state->enabled?"Stopped":state->paused.contains(key)?"Paused":"Running"},{"error",""}});}
        return QJsonObject{{"ok",true},{"enabled",state->enabled},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"error",""},{"outputs",outputs}};
    });window.installOutputPanel(&panel);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto drain=qScopeGuard([&]{window.closing();});
    window.findChild<QAction*>("workspaceHardware")->trigger();panel.activate();
    QTRY_COMPARE(window.discoveredHardware().size(),1);QTRY_COMPARE(window.outputStates().size(),2);
    QTest::qWait(200); // the first service reply queues a hardware scan whose result message would replace the hint below
    auto* pause=window.findChild<QPushButton*>("pauseDevice");auto* resume=window.findChild<QPushButton*>("resumeDevice");QVERIFY(pause && resume);
    QVERIFY(panel.findChildren<QTreeWidget*>().isEmpty()); // one list: the panel keeps none of its own (owner 2026-12-07)
    const auto sent=[state]{const std::lock_guard<std::mutex> lock(state->mutex);return state->sent;};
    auto* devices=window.findChild<QTreeWidget*>("layoutComponents");
    // The list the user sees on this page is a second view on the Layout list; R57 listened to the hidden one.
    auto* shown=window.findChild<QTreeView*>("hardwareComponents");QVERIFY(shown->isVisible());QVERIFY(!devices->isVisible());
    const auto click=[&](QTreeWidgetItem* item){const auto index=devices->indexFromItem(item);shown->scrollTo(index);QTest::mouseClick(shown->viewport(),Qt::LeftButton,Qt::NoModifier,shown->visualRect(index).center());};
    const auto find=[&](const QString& channel){for(QTreeWidgetItemIterator it(devices);*it;++it)if((*it)->data(0,Qt::UserRole+1).toMap().value("channelId")==channel)return *it;return static_cast<QTreeWidgetItem*>(nullptr);};
    // Nothing chosen, or a connector without an output: Pause/Resume selected are disabled and send nothing (the service
    // would refuse an unknown channel). Owner 2026-12-08: named "... selected" as before.
    QCOMPARE(pause->text(),QString("Pause selected"));QCOMPARE(resume->text(),QString("Resume selected"));
    devices->setCurrentItem(nullptr);devices->clearSelection();QTest::qWait(50);QVERIFY(!pause->isEnabled());QVERIFY(!resume->isEnabled());
    click(find("JARGB3"));QTest::qWait(50);QVERIFY(!pause->isEnabled());QVERIFY(sent().isEmpty());
    QTRY_VERIFY2(find("JARGB2")->text(1).endsWith("Running"),qPrintable(find("JARGB2")->text(1)));
    click(find("JARGB2"));QTest::qWait(1300);QTest::mouseClick(pause,Qt::LeftButton);QTRY_COMPARE(sent().size(),1);
    QCOMPARE(sent().first().value("keys").toArray(),QJsonArray{outputKey(identity().path,profile,"JARGB2")});QVERIFY(sent().first().value("paused").toBool());
    // Running -> Paused where it was chosen, with its drawn symbol; only that one, and it survives edits.
    QTRY_VERIFY2(find("JARGB2")->text(1).endsWith("Paused"),qPrintable(find("JARGB2")->text(1)));
    QVERIFY(!find("JARGB2")->icon(1).isNull());QVERIFY(find("JARGB1")->text(1).endsWith("Running"));
    QCOMPARE(find("JARGB2")->parent()->text(1),QString("Mixed"));
    window.document().addLayer(EffectKind::StaticColor);QTest::qWait(50);QVERIFY(find("JARGB2")->text(1).endsWith("Paused"));
    // Stopped is its own state, not Paused.
    const auto press=[&](const QString& text){for(auto* b:panel.findChildren<QPushButton*>())if(b->text()==text)QTest::mouseClick(b,Qt::LeftButton);};
    press("Stop all output");QTRY_VERIFY(find("JARGB2")->text(1).endsWith("Stopped"));QVERIFY(find("JARGB1")->text(1).endsWith("Stopped"));
    // Resume all shows Connecting at once on the stopped outputs, with the accent dot, before the service answers (owner
    // 2026-12-08: nothing seemed to happen); the single pause stays.
    // Render for the layout review (owner 2026-12-08: output buttons now form the footer of the Devices list).
    window.findChild<QAction*>("workspaceHardware")->trigger();window.resize(1600,900);click(find("JARGB1"));QTest::qWait(50);
    {auto* list=window.findChild<QTreeView*>("hardwareComponents");auto* footer=window.findChild<QWidget*>("outputPanel");
     QCOMPARE(footer->mapTo(&window,QPoint()).x(),list->mapTo(&window,QPoint()).x()); // footer lines up with the list
     QVERIFY(footer->mapTo(&window,QPoint()).y()>list->mapTo(&window,QPoint()).y());}
    QDir().mkpath(TEST_SERVICE_ARTIFACT_DIR);QVERIFY(window.grab().save(QString(TEST_SERVICE_ARTIFACT_DIR)+"/devices-page-"+QGuiApplication::platformName()+".png"));
    press("Resume all output");QVERIFY2(find("JARGB1")->text(1).endsWith("Connecting"),qPrintable(find("JARGB1")->text(1)));
    QVERIFY(!find("JARGB1")->icon(1).isNull());
    QTRY_VERIFY(find("JARGB2")->text(1).endsWith("Paused"));QTRY_VERIFY(find("JARGB1")->text(1).endsWith("Running"));
    click(find("JARGB2"));resume->click();QTRY_VERIFY(find("JARGB2")->text(1).endsWith("Running"));
    // A device row stands for all its connectors that have an output.
    click(find("JARGB2")->parent());pause->click();QTRY_VERIFY(find("JARGB1")->text(1).endsWith("Paused"));QVERIFY(find("JARGB2")->text(1).endsWith("Paused"));
    QCOMPARE(find("JARGB2")->parent()->text(1),QString("Paused"));
    resume->click();QTRY_VERIFY(find("JARGB1")->text(1).endsWith("Running"));
    // A refused command stays readable too.
    {const std::lock_guard<std::mutex> lock(state->mutex);state->reject=true;}
    click(find("JARGB2"));pause->click();QTRY_VERIFY(window.statusBar()->currentMessage().contains("Fixture rejection"));
    QTest::qWait(1500);QVERIFY(window.statusBar()->currentMessage().contains("Fixture rejection"));
}
// A device blocked by the service guard used to stay dark with no visible reason (owner report 2026-11-26).
void ServiceTest::serviceErrorAnnouncedInStatusBar() {
    const auto profile=DeviceProfile::load(TEST_PROFILE_PATH);LightingWindow window({},[]{return QVector<ProfileCandidate>{};},nullptr,{profile});
    const QString blocked="Another program sends lighting commands (VID_1532&PID_0099&MI_03: RazerAppEngine.exe). Switch off the lighting in that program, or choose Resolve conflicts.";
    ServicePanel panel(window,[blocked](const QJsonObject&){
        return QJsonObject{{"ok",true},{"enabled",true},{"playing",false},{"seconds",0.},{"devices",QJsonArray{}},{"outputs",QJsonArray{}},{"error",blocked}};
    });window.installOutputPanel(&panel);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));panel.activate();
    QTRY_VERIFY(window.statusBar()->findChild<QLabel*>("serviceNotice"));
    auto* notice=window.statusBar()->findChild<QLabel*>("serviceNotice");
    QTRY_COMPARE(notice->text(),blocked);
    // Normal status-bar widgets hide behind temporary messages; the notice must not.
    window.statusBar()->showMessage("No supported controller detected.");QCoreApplication::processEvents();
    QVERIFY(notice->isVisible());
    window.closing();
}
QTEST_MAIN(ServiceTest)
#include "test_service.moc"
