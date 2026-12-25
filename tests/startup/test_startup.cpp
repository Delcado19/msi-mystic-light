#include "../OffscreenTestPlatform.h"
#include "startup/ConflictDialog.h"
#include "startup/DeviceConflicts.h"
#include <QtTest>
#include <QTableWidget>
#include <QPushButton>
#include <QLabel>
#include <QTimer>
#include <QFontDatabase>
#include <stdexcept>

class FakeProcesses final : public IConflictProcesses {
public:
    QVector<ConflictProcess> running{{11, "SignalRgb.exe", "C:/rgb/SignalRgb.exe", "Potential writer", 100, false},
        {22, "OpenRGB.exe", "C:/rgb/OpenRGB.exe", "Potential writer", 200, false}};
    QVector<quint32> graceful, forced, elevated;
    QString stopElevated(const ConflictProcess& process) override {
        elevated.append(process.pid); running.removeIf([&](const auto& p) { return p.pid == process.pid; }); return {};
    }
    bool denied = false, failScan = false, restart = false, services = false;
    bool stopsServices() const override { return services; }
    int exitScanDelay = 0;
    QMap<quint32,int> pendingExits;
    ConflictService adminService{"SignalRgb.Service",42,true,ConflictService::Running,true,"\"C:/rgb/SignalRgbService.exe\""};
    bool adminSupported=false,adminRestarts=false,adminNeverStops=false,clearOnAdminError=false,adminActive=false,failScanOnAdminRequest=false;
    QString adminQueryError,adminRequestError,adminPollError;
    int adminRequests=0,adminPendingPolls=2;
    QString querySignalRgbService(ConflictService& out) override {
        out=adminService;return adminSupported?adminQueryError:QString("Service query unavailable");
    }
    QString requestSignalRgbAdminStop(quint32 pid) override {
        if(adminActive)return "An administrator service-stop request is already active";
        ++adminRequests;
        if(pid!=adminService.pid)return "Service identity changed";
        if(clearOnAdminError)running.clear();
        if(failScanOnAdminRequest)failScan=true;
        adminActive=adminRequestError.isEmpty();
        return adminRequestError;
    }
    QString pollSignalRgbAdminStop(bool& pending) override {
        pending=adminPendingPolls-- > 0;
        if(!pending)adminActive=false;
        if(pending)return {}; // Match the native contract: a live controller has no exit result yet.
        if(!adminPollError.isEmpty() || adminNeverStops)return adminPollError;
        if(adminRestarts) {
            adminService.pid=142;running={{142,"SignalRgbService.exe",{},"service",0,false}};
        } else {adminService.state=ConflictService::Stopped;adminService.pid=0;running.clear();}
        return {};
    }
    QVector<ConflictProcess> scan() override {
        if (failScan) throw std::runtime_error("Access denied");
        for(auto it=pendingExits.begin();it!=pendingExits.end();) {
            if(it.value()-- > 0){++it;continue;}
            const auto pid=it.key();running.removeIf([=](const auto& process){return process.pid==pid;});it=pendingExits.erase(it);
        }
        return running;
    }
    QString stop(const ConflictProcess& process, bool force) override {
        if (denied) return "Access denied";
        if (!force) { graceful.append(process.pid); return {}; }
        forced.append(process.pid);
        if(exitScanDelay){pendingExits[process.pid]=exitScanDelay;return {};}
        for (int i = 0; i < running.size(); ++i) {
            if (running[i].pid == process.pid) {
                running.removeAt(i);
                if (restart) {
                    auto replacement = process; replacement.pid += 100; replacement.started += 1;
                    running.append(replacement);
                }
                break;
            }
        }
        return {};
    }
};

class FakeServices final : public IConflictServices {
public:
    QVector<ConflictService> entries{{"discovered.name", 42, true, ConflictService::Running, true}};
    QString error;
    int stops = 0;
    QString enumerate(QVector<ConflictService>& out) override { out = entries; return error; }
    QString query(const QString&, ConflictService& out) override { out = entries.first(); return error; }
    QString requestStop(const QString& name) override {
        if (name != "discovered.name") return "wrong service";
        ++stops; return error;
    }
};

class StartupTest : public QObject {
    Q_OBJECT
    QPushButton* button(ConflictDialog& dialog, const char* name) {
        return dialog.findChild<QPushButton*>(name);
    }
private slots:
    void initTestCase() {
#ifdef Q_OS_WIN
        // The offscreen plugin does not populate the native Windows font database.
        QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR") + "/Fonts/segoeui.ttf");
        QApplication::setFont(QFont("Segoe UI", 9));
#endif
    }
    // The LocalSystem service stops conflicts for the installed editor; it must only ever act on
    // entries of its own scan, never on a PID the client merely names (2026-11-16).
    void serviceStopsOnlyItsOwnScan() {
        FakeProcesses processes;
        QCOMPARE(stopListedConflict(processes,999,100,true),QString());   // Unknown PID.
        QCOMPARE(stopListedConflict(processes,11,101,true),QString());    // Reused PID: creation time differs.
        QVERIFY(!stopListedConflict(processes,11,0,true).isEmpty());
        QVERIFY(processes.forced.isEmpty() && processes.graceful.isEmpty());
        QCOMPARE(stopListedConflict(processes,11,100,false),QString());QCOMPARE(processes.graceful,QVector<quint32>{11});
        QCOMPARE(stopListedConflict(processes,11,100,true),QString());QCOMPARE(processes.forced,QVector<quint32>{11});
        // A service-backed dialog needs no separate administrator action.
        processes.services=true;processes.running={{42,"SignalRgbService.exe","C:/rgb/SignalRgbService.exe","service",1,false}};
        ConflictDialog dialog(processes);dialog.show();
        QVERIFY(!button(dialog,"stopSignalRgbServiceAdmin")->isVisible());
        QVERIFY(!dialog.findChild<QLabel*>("conflictStatus")->text().contains("Administrator"));
        QVERIFY(!dialog.findChild<QLabel*>("conflictStatus")->text().contains("choose Ignore"));
    }
    // CodeRabbit PR #10 #28: the portable scan lists programs by name, so it points to Ignore, not Check again.
    void portableScanPointsToIgnore() {
        FakeProcesses processes; processes.services=false;
        processes.running={{42,"iCUE.exe","C:/corsair/iCUE.exe","iCUE",1,false}};
        ConflictDialog dialog(processes); dialog.show();
        QVERIFY(dialog.findChild<QLabel*>("conflictStatus")->text().contains("choose Ignore"));
    }
    // Device-based detection policy (2026-11-16): Windows' own holders and Lighting Studio never count.
    void deviceConflictPolicy() {
        const QStringList own{"C:/Program Files/Lighting Studio/lighting_service_host.exe","C:/Program Files/Lighting Studio/msi_mystic_light.exe"};
        QVERIFY(isExcludedImage("C:\\Windows\\System32\\svchost.exe","C:\\WINDOWS",own));
        // Interface path to device instance ID, used to tell identical controllers apart.
        QCOMPARE(deviceInstanceFromPath("\\\\?\\USB#VID_0db0&PID_0076#a1b2#{a5dcbf10-6530-11d2-901f-00c04fb951ed}"),QString("USB\\VID_0DB0&PID_0076\\A1B2"));
        QCOMPARE(deviceInstanceFromPath("\\\\?\\HID#VID_1532&PID_0099&MI_03#9&47bb1fe&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}"),
            QString("HID\\VID_1532&PID_0099&MI_03\\9&47BB1FE&0&0000"));
        QVERIFY(isExcludedImage("C:/Program Files/Lighting Studio/LIGHTING_SERVICE_HOST.exe","C:\\Windows",own));
        QVERIFY(!isExcludedImage("C:/Program Files (x86)/MSI/MSI Center/Engine/CC_Engine_x64.exe","C:\\Windows",own));
        QVERIFY(!isExcludedImage("C:/WindowsApps/x.exe","C:\\Windows",own));   // Prefix only on a folder boundary.
        QVERIFY(!isExcludedImage({},"C:\\Windows",own));                        // Unknown image is shown, not trusted.
        // The service's guard: which endpoints stay closed, with the program; one verdict per minute (2026-11-30).
        {
            const QString a("\\\\?\\hid#a"),b("\\\\?\\hid#b"),c("\\\\?\\hid#c");
            QStringList busyNow{a,b}; QStringList traced; bool fails=false;
            DeviceConflictMonitor monitor([&](const QString& endpoint){return busyNow.contains(endpoint);},[&](const QStringList& endpoints) {
                traced+=endpoints; QVector<EndpointCheck> checks;
                for(const auto& endpoint:endpoints) { EndpointCheck check; check.endpoint=endpoint; check.checkedAt=QDateTime::currentMSecsSinceEpoch();
                    if(fails) check.error="Fixture trace failed";
                    else if(endpoint==a) { ConflictProcess keeper; keeper.executable="LEDKeeper2.exe"; check.holders={keeper}; }
                    checks.append(check); }
                return checks;
            });
            QString error; auto blocked=monitor.blocked({a,b,c},error);
            QCOMPARE(blocked.keys(),QStringList{a}); QVERIFY(blocked[a].contains("LEDKeeper2.exe")); QVERIFY(error.isEmpty());
            QVERIFY(blocked[a].contains("switch Mystic Light off in MSI Center"));
            QCOMPARE(traced,(QStringList{a,b})); // c is free: no trace for it.
            // A retry of b alone keeps the verdict on a; neither is traced again within the minute.
            monitor.blocked({b},error); QCOMPARE(monitor.blocked({a},error).keys(),QStringList{a}); QCOMPARE(traced.size(),2);
            // Released by the other program: free at once, and traced again when it is taken again.
            busyNow.removeAll(a); QVERIFY(monitor.blocked({a},error).isEmpty());
            busyNow.append(a); fails=true; QVERIFY(monitor.blocked({a},error).isEmpty()); // a failed trace never blocks
            QVERIFY(error.contains("Fixture trace failed")); QCOMPARE(traced.size(),3);
        }
        // Only a sustained writer competes with our ~26 frames/s. USB captures 2026-11-26: Synapse sent
        // 1 frame per 5 s ("Static") or a handful of reports on resume, which blocked the mouse for a minute.
        QVERIFY(!sustainedWriter(5,5,5000,0)); QVERIFY(!sustainedWriter(9,5,5000,0));
        QVERIFY(sustainedWriter(10,5,5000,500)); QVERIFY(sustainedWriter(130,5,5000,30));   // SignalRGB-like effect stream.
        QVERIFY(!sustainedWriter(10,5,0,0));
        // CodeRabbit PR #10: a burst that ended inside the capture (plus one straggler) is no stream.
        QVERIFY(!sustainedWriter(40,1,5000,0)); QVERIFY(!sustainedWriter(40,3,5000,0));
        QVERIFY(sustainedWriter(30,4,5000,40)); // a stream that started one second into the capture
        QVERIFY(!sustainedWriter(10,4,5000,1900)); // touched four clock seconds, silent since second 3.1: it has ended
        QCOMPARE(endpointLabel("\\\\?\\HID#VID_1038&PID_161A&MI_03#9&174f911&0&0000#{4d1e55b2}"),QString("VID_1038&PID_161A&MI_03"));
        // Setup packets seen in the USB trace 2026-11-16: SignalRGB's 90-byte SET_REPORT to interface 3, a GET_REPORT.
        const unsigned char setReport[]{0x21,0x09,0x00,0x03,0x03,0x00,0x5A,0x00}, getReport[]{0xA1,0x01,0x00,0x03,0x00,0x00,0x40,0x00};
        int interfaceNumber=-1;QVERIFY(hidSetReport(setReport,&interfaceNumber));QCOMPARE(interfaceNumber,3);
        QVERIFY(!hidSetReport(getReport,&interfaceNumber));
        QCOMPARE(usbDeviceId("\\??\\USB#VID_0db0&PID_0076#7E6224110401#{a5dcbf10}"),QString("VID_0DB0&PID_0076"));
        QVERIFY(usbDeviceId("\\??\\ROOT#SYSTEM#0000").isEmpty());
        const QString apex="\\\\?\\HID#VID_1038&PID_161A&MI_03#9&174f911&0&0000#{4d1e55b2}",msi="\\\\?\\HID#VID_0DB0&PID_0076#9&167f430f&0&0000#{4d1e55b2}";
        QVERIFY(writeTargets(apex,"VID_1038&PID_161A",3));QVERIFY(!writeTargets(apex,"VID_1038&PID_161A",1));
        QVERIFY(!writeTargets(apex,"VID_1532&PID_0099",3));QVERIFY(writeTargets(msi,"VID_0DB0&PID_0076",0));
        QVERIFY(!writeTargets(msi,{},0));
        QCOMPARE(probeableEndpoints({"\\\\?\\HID#a","pawnio://amd-piix4/0/0x71","nvapi://10de:2c02/1458:4179","\\\\?\\HID#a",
            "\\\\server\\share\\x","\\\\.\\pipe\\x","\\\\?\\UNC\\server\\share","C:\\x","\\\\?\\HID#a/../x"}),QStringList{"\\\\?\\HID#a"});
    }
    // Layout seen on the owner's system 2026-11-16 (PIDs, folders); creation times are illustrative.
    void processFamilyPolicy() {
        const QString app="C:/Users/u/AppData/Local/VortxEngine/app-2.5.86";
        const QVector<ProcessEntry> running{
            {29612,1,50,app+"/Update.exe"},                 // Grandparent in the same folder.
            {29636,29612,100,app+"/SignalRgbLauncher.exe"},
            {32524,29636,200,app+"/Signal-x64/SignalRgb.exe"},
            {3016,32524,300,app+"/Signal-x64/QtWebEngineProcess.exe"},
            {36684,32524,300,app+"/Signal-x64/crashpad_handler.exe"},
            {4000,32524,400,"C:/Program Files/Browser/browser.exe"},    // Child outside the folder.
            {5000,32524,400,"C:/Windows/System32/conhost.exe"},          // Windows image.
            {6000,6001,500,"C:/Program Files (x86)/MSI/MSI Center/Engine/CC_Engine_x64.exe"},
            {6001,700,600,"C:/Windows/explorer.exe"},
            {7000,7001,800,"C:/Tools/x.exe"},{7001,1,900,"C:/Tools/launcher.exe"}};   // Parent newer: reused PID.
        const auto excluded=[](const QString& path){return path.startsWith("C:/Windows/");};
        QCOMPARE(processFamily(running,32524,excluded),(QVector<quint32>{29612,29636,32524,3016,36684}));
        QCOMPARE(processFamily(running,6000,excluded),QVector<quint32>{6000});
        QCOMPARE(processFamily(running,7000,excluded),QVector<quint32>{7000});
        QCOMPARE(processFamily(running,9999,excluded),QVector<quint32>{9999});
    }
    // Service privilege boundary (security review 2026-11-16).
    void stopAllowedPolicy() {
        ConflictProcess suspect{7,"Guard.exe","C:/Program Files/Guard/Guard.exe","May hold VID_0DB0&PID_0076",1,false};
        QVERIFY(!stopAllowed(suspect,false).isEmpty());   // Privileged suspect: never stopped by the service.
        QVERIFY(stopAllowed(suspect,true).isEmpty());     // Plain-user process: the user could stop it anyway.
        suspect.provenHolder=true;QVERIFY(stopAllowed(suspect,false).isEmpty());
        ConflictProcess known{8,"LEDKeeper2.exe","C:/MSI/LEDKeeper2.exe","related",1,false};
        QVERIFY(stopAllowed(known,false).isEmpty());      // Known program: its own verified stop path.
#ifdef Q_OS_WIN
        // A family member that exited with its parent is reported as stopped, not as "higher rights"
        // (owner report 2026-11-17: QtWebEngineProcess under SignalRgb.exe).
        ConflictProcess gone{0x7ffffff0u,"QtWebEngineProcess.exe","C:/rgb/QtWebEngineProcess.exe","family",1,false}; // No process has this PID.
        QVERIFY(!conflictProcessRunning(gone));
        DetectedConflicts detected({gone},"S-1-5-21-1-2-3-4");
        QCOMPARE(detected.stop(gone,true),QString());
#endif
    }
    void exactNamesAndGuards() {
        QVERIFY(!conflictReason("C:/rgb/SignalRgb.EXE").isEmpty());
        QVERIFY(!conflictReason("LEDKeeper2.exe").isEmpty());
        QVERIFY(conflictReason("SomeMSIUpdater.exe").isEmpty());
        QVERIFY(conflictReason("signalrgblauncher.exe").isEmpty());
        QVERIFY(requiresManualStop("LightingService.exe"));QVERIFY(!requiresManualStop("LEDKeeper2.exe"));
        QVERIFY(!conflictReason("SignalRgbService.exe").isEmpty());QVERIFY(!requiresManualStop("SignalRgbService.exe"));
        QVERIFY(conflictReason("SignalRgbServiceUpdater.exe").isEmpty());
        SystemConflictProcesses system;
        system.scan(); // Must not throw on any system: a failed scan opens an empty dialog at every start (Linux, 2026-12-25).
        QVERIFY(!system.stop({}, true).isEmpty());
        ConflictProcess invalid{123, "SignalRgb.exe", {}, "", 0, false};
        QVERIFY(!system.stop(invalid, true).isEmpty());
        invalid.executable = "LEDKeeper2.exe";
        QVERIFY(system.stop(invalid, true).contains("manually"));
    }
    void servicePolicy() {
        ConflictProcess p{42, "SignalRgbService.exe", "C:/rgb/SignalRgbService.exe", "", 10, false};
        FakeServices scm;
        QVERIFY(stopSignalRgbService(p, false, scm).isEmpty()); QCOMPARE(scm.stops, 1);
        QVERIFY(!stopSignalRgbService(p, true, scm).isEmpty()); QCOMPARE(scm.stops, 1);
        scm.entries[0].state = ConflictService::StopPending;
        QVERIFY(stopSignalRgbService(p, true, scm).isEmpty());
        scm.entries[0].state = ConflictService::Stopped;
        QVERIFY(stopSignalRgbService(p, true, scm).isEmpty());
        scm.entries[0].state = ConflictService::Running;
        scm.entries[0].acceptsStop = false;
        QVERIFY(stopSignalRgbService(p, false, scm).contains("accept stop"));
        scm.entries[0].ownProcess = false;
        QVERIFY(stopSignalRgbService(p, false, scm).contains("exclusive"));
        scm.entries[0].ownProcess = true;
        scm.entries.append(scm.entries[0]);
        QVERIFY(stopSignalRgbService(p, false, scm).contains("exclusive"));
        scm.entries.removeLast(); scm.entries[0].pid++;
        QVERIFY(!stopSignalRgbService(p, true, scm).isEmpty());
        scm.error = "Access denied";
        QCOMPARE(stopSignalRgbService(p, false, scm), scm.error);
        QCOMPARE(scm.stops, 1);
    }
    void administratorServiceIdentity_data() {
        QTest::addColumn<QString>("command");QTest::addColumn<bool>("allowed");
        QTest::newRow("quoted")<<QString("\"C:/rgb/SignalRgbService.exe\"")<<true;
        QTest::newRow("spaces-and-arguments")<<QString("\"C:/Program Files/rgb/SignalRgbService.exe\" --service")<<true;
        QTest::newRow("unquoted")<<QString("C:\\rgb\\SIGNALRGBSERVICE.EXE --service")<<true;
        QTest::newRow("custom-install-other-drive")<<QString("\"D:/Applications/My RGB Suite/SignalRgbService.exe\" --service")<<true;
        QTest::newRow("observed-install")<<QString("\"C:/ProgramData/WhirlwindFX/SignalRgb/service/SignalRgbService.exe\"")<<true;
        QTest::newRow("empty")<<QString()<<false;
        QTest::newRow("relative")<<QString("SignalRgbService.exe")<<false;
        QTest::newRow("wrong-name")<<QString("C:/rgb/SignalRgbService.exe.bak")<<false;
        QTest::newRow("unclosed-quote")<<QString("\"C:/rgb/SignalRgbService.exe")<<false;
        QTest::newRow("quote-concatenation")<<QString("\"C:/rgb/SignalRgbService.exe\"suffix")<<false;
        QTest::newRow("unquoted-spaces")<<QString("C:/Program Files/rgb/SignalRgbService.exe")<<false;
        QTest::newRow("unexpanded-variable")<<QString("%ProgramData%/rgb/SignalRgbService.exe")<<false;
        QTest::newRow("unc")<<QString("\\\\server\\rgb\\SignalRgbService.exe")<<false;
        QTest::newRow("device-prefix")<<QString("\\\\?\\C:\\rgb\\SignalRgbService.exe")<<false;
        QTest::newRow("nt-prefix")<<QString("\\??\\C:\\rgb\\SignalRgbService.exe")<<false;
        QTest::newRow("drive-relative")<<QString("C:SignalRgbService.exe")<<false;
        QTest::newRow("invalid-drive-letter")<<QString::fromUtf8("Ä:/rgb/SignalRgbService.exe")<<false;
        QTest::newRow("embedded-null")<<(QString("C:/rgb/")+QChar::Null+"SignalRgbService.exe")<<false;
    }
    void administratorServiceIdentity() {
        QFETCH(QString,command);QFETCH(bool,allowed);
        ConflictService service{"SignalRgb.Service",42,true,ConflictService::Running,true,command};
        // No process path or creation time is available for this protected service.
        const QVector<ConflictProcess> processes{{42,"SignalRgbService.exe",{},"service",0,false}};
        QCOMPARE(signalRgbAdminStopError(service,processes).isEmpty(),allowed);
    }
    void administratorServiceGuardsAndErrors() {
        FakeProcesses fixture;auto service=fixture.adminService;
        const QVector<ConflictProcess> processes{{42,"SignalRgbService.exe",{},"service",0,false}};
        QVERIFY(signalRgbAdminStopError(service,processes).isEmpty());
        auto changed=service;changed.name="Other.Service";QVERIFY(!signalRgbAdminStopError(changed,processes).isEmpty());
        changed=service;changed.pid=0;QVERIFY(!signalRgbAdminStopError(changed,processes).isEmpty());
        changed=service;changed.pid=43;QVERIFY(!signalRgbAdminStopError(changed,processes).isEmpty());
        changed=service;changed.ownProcess=false;QVERIFY(!signalRgbAdminStopError(changed,processes).isEmpty());
        changed=service;changed.acceptsStop=false;QVERIFY(!signalRgbAdminStopError(changed,processes).isEmpty());
        for(auto state:{ConflictService::Other,ConflictService::StopPending,ConflictService::Stopped}) {
            changed=service;changed.state=state;QVERIFY(!signalRgbAdminStopError(changed,processes).isEmpty());
        }
        auto client=processes;client.append({52,"SignalRgb.exe",{},"client",0,false});
        QVERIFY(signalRgbAdminStopError(service,client).contains("Close the SignalRGB application"));
        QVERIFY(!signalRgbAdminStopError(service,{}).isEmpty());
        auto withPath=processes;withPath[0].path="C:/other/SignalRgbService.exe";
        QVERIFY(signalRgbAdminStopError(service,withPath).contains("differs"));
        withPath[0].path="c:/RGB/SignalRgbService.exe";QVERIFY(signalRgbAdminStopError(service,withPath).isEmpty());
        QVERIFY(signalRgbAdminStopExitError(0).isEmpty());QVERIFY(signalRgbAdminStopExitError(1062).isEmpty());
        for(quint32 code:{5u,1223u,1051u,1052u,1061u,1060u,259u,0xffffffffu})
            QVERIFY(signalRgbAdminStopExitError(code).contains(QString::number(code)));
        SystemConflictProcesses native;QVERIFY(!native.requestSignalRgbAdminStop(0).isEmpty());
    }
    void administratorStopLifecycle() {
        FakeProcesses processes;processes.adminSupported=true;
        processes.running={{42,"SignalRgbService.exe",{},"service",0,false}};
        ConflictDialog dialog(processes);dialog.show();auto* stop=button(dialog,"stopSignalRgbServiceAdmin");
        QVERIFY(stop->isEnabled());stop->click();stop->click();QCOMPARE(processes.adminRequests,1);
        QVERIFY(!stop->isEnabled());QVERIFY(!button(dialog,"ignore")->isEnabled());
        QTest::qWait(250);QVERIFY(dialog.isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(dialog.result(),int(QDialog::Accepted),2000);
        QVERIFY(processes.graceful.isEmpty());QVERIFY(processes.forced.isEmpty());
    }
    void administratorStopErrorsStayVisible() {
        for(const auto code:{1223u,5u,1051u,1060u}) {
            FakeProcesses processes;processes.adminSupported=true;processes.running={{42,"SignalRgbService.exe",{},"service",0,false}};
            processes.adminRequestError=signalRgbAdminStopExitError(code);processes.clearOnAdminError=true;
            ConflictDialog dialog(processes);dialog.show();button(dialog,"stopSignalRgbServiceAdmin")->click();QTest::qWait(20);
            QVERIFY(dialog.isVisible());QVERIFY(dialog.findChild<QLabel*>("conflictStatus")->text().contains(QString::number(code)));
            QVERIFY(button(dialog,"ignore")->isEnabled());QCOMPARE(processes.adminRequests,1);button(dialog,"cancel")->click();
        }
        FakeProcesses processes;processes.adminSupported=true;processes.running={{42,"SignalRgbService.exe",{},"service",0,false}};
        processes.adminPollError=signalRgbAdminStopExitError(5);
        ConflictDialog denied(processes);denied.show();button(denied,"stopSignalRgbServiceAdmin")->click();
        QTRY_VERIFY(denied.findChild<QLabel*>("conflictStatus")->text().contains("Windows error 5"));QVERIFY(denied.isVisible());
        button(denied,"cancel")->click();
        processes.adminPollError.clear();processes.adminRestarts=true;processes.adminPendingPolls=0;
        ConflictDialog restarted(processes);restarted.show();button(restarted,"stopSignalRgbServiceAdmin")->click();
        QTRY_VERIFY(restarted.findChild<QLabel*>("conflictStatus")->text().contains("restarted"));
        QVERIFY(restarted.isVisible());QCOMPARE(processes.adminRequests,2);button(restarted,"cancel")->click();
        FakeProcesses failed;failed.adminSupported=true;failed.running={{42,"SignalRgbService.exe",{},"service",0,false}};
        failed.adminRequestError="Administrator request denied";failed.failScanOnAdminRequest=true;
        ConflictDialog combined(failed);combined.show();button(combined,"stopSignalRgbServiceAdmin")->click();
        const auto message=combined.findChild<QLabel*>("conflictStatus")->text();
        QVERIFY(message.contains("scan failed"));QVERIFY(message.contains("request denied"));QVERIFY(combined.isVisible());
        QVERIFY(button(combined,"ignore")->isEnabled());button(combined,"cancel")->click();
    }
    void administratorStopQueryFailureAndCancellation() {
        FakeProcesses processes;processes.adminSupported=true;processes.running={{42,"SignalRgbService.exe",{},"service",0,false}};
        processes.adminQueryError="Service query failed (Windows error 1060)";
        ConflictDialog missing(processes);missing.show();QVERIFY(!button(missing,"stopSignalRgbServiceAdmin")->isEnabled());
        QVERIFY(missing.findChild<QLabel*>("conflictStatus")->text().contains("1060"));button(missing,"cancel")->click();
        processes.adminQueryError.clear();processes.adminNeverStops=true;
        ConflictDialog cancelled(processes);cancelled.show();button(cancelled,"stopSignalRgbServiceAdmin")->click();
        button(cancelled,"cancel")->click();const int remaining=processes.adminPendingPolls;QTest::qWait(250);
        QCOMPARE(processes.adminPendingPolls,remaining);QCOMPARE(processes.adminRequests,1);
        processes.adminActive=false; // A separate fresh fixture operation follows the cancelled UI.
        ConflictDialog failedQuery(processes);failedQuery.show();button(failedQuery,"stopSignalRgbServiceAdmin")->click();
        processes.adminQueryError="Service status unknown";
        QTRY_VERIFY(failedQuery.findChild<QLabel*>("conflictStatus")->text().contains("unknown"));
        QVERIFY(failedQuery.isVisible());button(failedQuery,"cancel")->click();
    }
    void administratorStopTimeoutIsVisible() {
        FakeProcesses processes;processes.adminSupported=true;processes.adminPendingPolls=1000;
        processes.running={{42,"SignalRgbService.exe",{},"service",0,false}};
        ConflictDialog dialog(processes);dialog.show();button(dialog,"stopSignalRgbServiceAdmin")->click();
        QTRY_VERIFY_WITH_TIMEOUT(dialog.findChild<QLabel*>("conflictStatus")->text().contains("timed out"),34000);
        QVERIFY(dialog.isVisible());QVERIFY(button(dialog,"ignore")->isEnabled());QCOMPARE(processes.adminRequests,1);
        button(dialog,"stopSignalRgbServiceAdmin")->click();QCOMPARE(processes.adminRequests,1);
        QVERIFY(dialog.findChild<QLabel*>("conflictStatus")->text().contains("already active"));
        button(dialog,"cancel")->click();
    }
    void serviceDialogPaths() {
        for (const auto* action : {"terminateSelected", "terminateAll"}) {
            FakeProcesses processes;
            processes.running = {{42, "SignalRgbService.exe", "C:/rgb/SignalRgbService.exe", "service", 10, false}};
            ConflictDialog dialog(processes); dialog.show();
            dialog.findChild<QTableWidget*>("conflictTable")->selectRow(0);
            button(dialog, action)->click();
            QCOMPARE(processes.graceful, (QVector<quint32>{42}));
            QTRY_COMPARE_WITH_TIMEOUT(dialog.result(), int(QDialog::Accepted), 2500);
            QVERIFY(!processes.forced.isEmpty());
        }
    }
    void identityGuard() {
        ConflictProcess process{11, "SignalRgb.exe", "C:/rgb/SignalRgb.exe", "", 100, false};
        QVERIFY(matchesProcessIdentity(process, 100, "C:/rgb/signalrgb.EXE"));
        QVERIFY(!matchesProcessIdentity(process, 101, process.path));
        QVERIFY(!matchesProcessIdentity(process, 100, "C:/other/SignalRgb.exe"));
        process.executable = "OpenRGB.exe";
        QVERIFY(!matchesProcessIdentity(process, 100, process.path));
        process.started = 0;
        QVERIFY(!matchesProcessIdentity(process, 0, process.path));
    }
    void nativeReadOnlyScan() {
#ifdef Q_OS_WIN
        SystemConflictProcesses system;
        for (const auto& process : system.scan()) {
            QVERIFY(process.pid != 0);
            QVERIFY(process.pid != QCoreApplication::applicationPid());
            QVERIFY(!conflictReason(process.executable).isEmpty());
        }
#endif
    }
    void ignoreCancelAndEmpty() {
        FakeProcesses processes;
        ConflictDialog dialog(processes);
        QVERIFY(processes.graceful.isEmpty()); QVERIFY(processes.forced.isEmpty());
        QVERIFY(!button(dialog, "terminateSelected")->isEnabled());
        button(dialog, "ignore")->click();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        ConflictDialog cancelled(processes);
        button(cancelled, "cancel")->click();
        QCOMPARE(cancelled.result(), int(QDialog::Rejected));
        QVERIFY(processes.graceful.isEmpty());
        processes.running.clear();
        ConflictDialog empty(processes);
        QTimer::singleShot(1000, &empty, &QDialog::reject);
        QCOMPARE(empty.exec(), int(QDialog::Accepted));
    }
    // One row per program, and a stop still reaches all of its processes (owner review 2026-11-26:
    // Razer Synapse showed ten identical rows). The text recommends switching lighting off first.
    void groupsProcessesOfOneProgram() {
        FakeProcesses processes;
        processes.running={{31,"RazerAppEngine.exe","C:/Razer/RazerAppEngine.exe","Same program as RazerAppEngine.exe; may start it again",300,false},
            {32,"RazerAppEngine.exe","C:/Razer/RazerAppEngine.exe","Sends lighting commands to VID_1532&PID_0099&MI_03",301,false},
            {33,"razerappengine.exe","c:/razer/razerappengine.exe","Same program as RazerAppEngine.exe; may start it again",302,false},
            {22,"OpenRGB.exe","C:/rgb/OpenRGB.exe","Potential writer",200,false}};
        ConflictDialog dialog(processes);
        dialog.show();
        auto* table = dialog.findChild<QTableWidget*>("conflictTable");
        QCOMPARE(table->rowCount(), 2);
        QCOMPARE(table->item(0,1)->text(), QString("3 processes"));
        QVERIFY(table->item(0,3)->text().startsWith("Sends lighting commands"));
        bool recommends=false;
        for(auto* label:dialog.findChildren<QLabel*>()) recommends|=label->text().contains("switch off their lighting");
        QVERIFY(recommends);
        table->selectRow(0);
        button(dialog, "terminateSelected")->click();
        QCOMPARE(processes.graceful, (QVector<quint32>{31,32,33}));
        QTRY_COMPARE_WITH_TIMEOUT(processes.forced.size(), 3, 2500);
        auto forced=processes.forced; std::sort(forced.begin(),forced.end()); QCOMPARE(forced,(QVector<quint32>{31,32,33}));
        QCOMPARE(table->rowCount(), 1); QCOMPARE(table->item(0,0)->text(),QString("OpenRGB.exe"));
        button(dialog, "cancel")->click();
    }
    void selectionAndAll() {
        FakeProcesses processes;
        ConflictDialog dialog(processes);
        dialog.show();
        auto* table = dialog.findChild<QTableWidget*>("conflictTable");
        QVERIFY(dialog.grab().save("startup-conflicts-preview.png"));
        table->selectRow(1);
        button(dialog, "terminateSelected")->click();
        QCOMPARE(processes.graceful, (QVector<quint32>{22}));
        QVERIFY(!button(dialog, "ignore")->isEnabled());
        QTRY_COMPARE_WITH_TIMEOUT(processes.forced.size(), 1, 2500);
        QCOMPARE(processes.forced[0], quint32(22));
        QCOMPARE(table->rowCount(), 1);
        button(dialog, "terminateAll")->click();
        QTRY_COMPARE_WITH_TIMEOUT(processes.forced.size(), 2, 2500);
        QTRY_COMPARE(dialog.result(), int(QDialog::Accepted));
    }
    // UAC per stop (owner decision 2026-11-17): a row the service may not stop goes only through the
    // administrator path, never through the service request.
    void elevatedRowsUseAdministratorStop() {
        FakeProcesses processes; processes.running[0].elevatedStop = true;
        ConflictDialog dialog(processes); dialog.show();
        auto* table = dialog.findChild<QTableWidget*>("conflictTable");
        QVERIFY(table->item(0, 3)->text().contains("administrator approval"));
        button(dialog, "terminateAll")->click();
        QTRY_COMPARE_WITH_TIMEOUT(processes.elevated, (QVector<quint32>{11}), 2500);
        QCOMPARE(processes.graceful, (QVector<quint32>{22})); QTRY_COMPARE_WITH_TIMEOUT(processes.forced, (QVector<quint32>{22}), 2500);
        QTRY_COMPARE(dialog.result(), int(QDialog::Accepted));
    }
    void asynchronousExitNeedsOneClick() {
        FakeProcesses processes;processes.exitScanDelay=3;
        ConflictDialog dialog(processes);dialog.show();
        QTest::mouseClick(button(dialog,"terminateAll"),Qt::LeftButton);
        QCOMPARE(processes.graceful.size(),2);
        QVERIFY(!button(dialog,"terminateAll")->isEnabled());
        QTRY_COMPARE_WITH_TIMEOUT(dialog.result(),int(QDialog::Accepted),2500);
        QCOMPARE(processes.forced,(QVector<quint32>{11,22}));QVERIFY(processes.running.isEmpty());
    }
    void terminationDeadlineIsVisible() {
        FakeProcesses processes;processes.exitScanDelay=10000;
        ConflictDialog dialog(processes);dialog.show();button(dialog,"terminateAll")->click();
        QTRY_VERIFY_WITH_TIMEOUT(button(dialog,"terminateAll")->isEnabled(),4000);
        QCOMPARE(processes.forced.size(),2);QCOMPARE(processes.running.size(),2);
        QVERIFY(dialog.findChild<QLabel*>("conflictStatus")->text().contains("Still running after termination"));
        button(dialog,"cancel")->click();
    }
    void verificationScanFailureStaysVisible() {
        FakeProcesses processes;processes.exitScanDelay=3;
        ConflictDialog dialog(processes);dialog.show();button(dialog,"terminateAll")->click();
        QTRY_COMPARE_WITH_TIMEOUT(processes.forced.size(),2,2500);processes.failScan=true;
        QTRY_VERIFY(dialog.findChild<QLabel*>("conflictStatus")->text().contains("scan failed"));
        QVERIFY(dialog.isVisible());QVERIFY(button(dialog,"ignore")->isEnabled());
        QVERIFY(!button(dialog,"terminateAll")->isEnabled());button(dialog,"cancel")->click();
    }
    void deniedAndRestarted() {
        FakeProcesses processes;
        processes.denied = true;
        ConflictDialog dialog(processes);
        dialog.show();
        button(dialog, "terminateAll")->click();
        QTRY_VERIFY_WITH_TIMEOUT(button(dialog, "terminateAll")->isEnabled(), 2500);
        QVERIFY(dialog.findChild<QLabel*>("conflictStatus")->text().contains("Access denied"));
        QCOMPARE(dialog.findChild<QTableWidget*>("conflictTable")->rowCount(), 2);
        processes.denied = false; processes.restart = true;
        button(dialog, "terminateAll")->click();
        QTRY_COMPARE_WITH_TIMEOUT(processes.forced.size(), 2, 2500);
        QCOMPARE(dialog.findChild<QTableWidget*>("conflictTable")->rowCount(), 2);
        QVERIFY(dialog.isVisible());
    }
    void cancellationPreventsForce() {
        FakeProcesses processes;
        ConflictDialog dialog(processes);
        dialog.show();
        button(dialog, "terminateAll")->click();
        button(dialog, "cancel")->click();
        QTest::qWait(1400);
        QVERIFY(processes.forced.isEmpty());
    }
    void scanFailure() {
        FakeProcesses processes; processes.failScan = true;
        ConflictDialog dialog(processes);
        QVERIFY(dialog.findChild<QLabel*>("conflictStatus")->text().contains("scan failed"));
        QVERIFY(!button(dialog, "terminateAll")->isEnabled());
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
    }
};
QTEST_MAIN(StartupTest)
#include "test_startup.moc"
