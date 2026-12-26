#include <QApplication>
#include "backends/AuxiliaryHardware.h"
#include <QFileInfo>
#include <algorithm>
#include <stdexcept>
#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include "modules/ModuleRegistry.h"
#include "components/ComponentCatalog.h"
#include "discovery/HardwareDiscovery.h"
#include "startup/ConflictDialog.h"
#include "platform/DeviceInventory.h"
#include "platform/SystemEvents.h"
#include "editor/HardwareIdentity.h"
#include "editor/LightingWindow.h"
#include "output/HardwareOutput.h"
#include <QDockWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QSplashScreen>
#include <memory>
#include <QStandardPaths>
#include <QLockFile>
#include "editor/AppSession.h"
#include "EventProfiler.h"
#include "service/ServicePanel.h"
#include "service/ServiceProtocol.h"
#include <QAbstractNativeEventFilter>
#include <QTimer>
#include <functional>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <dbt.h>
namespace {
// Any device arrival or removal (DBT_DEVNODES_CHANGED is broadcast to every top-level window); the editor
// rescans so unplugged hardware leaves the canvas (owner report 2026-11-28).
class DeviceChangeFilter final : public QAbstractNativeEventFilter {
    std::function<void()> changed_;
public:
    explicit DeviceChangeFilter(std::function<void()> changed) : changed_(std::move(changed)) {}
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override {
        if(type=="windows_generic_MSG") {
            const auto* msg=static_cast<const MSG*>(message);
            if(msg->message==WM_DEVICECHANGE && msg->wParam==DBT_DEVNODES_CHANGED) changed_();
        }
        return false;
    }
};
class PowerResumeFilter final : public QAbstractNativeEventFilter {
    std::function<void()> resumed_;
public:
    explicit PowerResumeFilter(std::function<void()> resumed) : resumed_(std::move(resumed)) {}
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override {
        if(type=="windows_generic_MSG") {
            const auto* msg=static_cast<const MSG*>(message);
            if(msg->message==WM_POWERBROADCAST && msg->wParam==PBT_APMRESUMEAUTOMATIC) resumed_();
        }
        return false;
    }
};
}
#endif

int main(int argc, char** argv)
{
    ProfilingApplication app(argc, argv); // LIGHTING_EVENT_PROFILE=<file> times event deliveries (EventProfiler.h)
    // Product name since 2026-11-18 (owner review): settings live in HKCU\Software\Lighting Studio\Editor
    // and session data in %LOCALAPPDATA%\Lighting Studio\Editor. Data under the old names
    // ("Delcado\MSI Mystic Light Standalone") is not migrated; the owner reinstalled.
    // Uninstall-LightingStudio.ps1 uses the same names.
    app.setOrganizationName("Lighting Studio");
    app.setApplicationName("Editor");
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"module-dir", "Load trusted local driver modules from this directory.", "directory",
        QCoreApplication::applicationDirPath() + "/modules"});
    parser.addOption({"profile-dir", "Read device profiles from this directory.", "directory",
        QCoreApplication::applicationDirPath() + "/profiles"});
    parser.addOption({"component-dir", "Read data-only component definitions from this directory.", "directory",
        QCoreApplication::applicationDirPath() + "/components"});
    parser.addOption({"scan", "List HID and read-only PCI profile candidates without changing lighting."});
    parser.addOption({"probe-ram", "Verify qualified RAM identity; selects read registers but does not write colors."});
    parser.addOption({"inspect", "Validate local catalogs only; do not show the startup conflict dialog."});
    parser.addOption({"editor", "Open the editor without the startup conflict dialog; configured hardware receives the canvas automatically."});
    parser.process(app);
    const auto serviceHost=StudioService::installedHost();
    const bool serviceInstalled=!serviceHost.isEmpty() || QFileInfo::exists(QCoreApplication::applicationDirPath()+"/service.json");
    ModuleRegistry modules;
    bool failed = false;
    for (const auto& error : modules.loadDirectory(parser.value("module-dir"))) {
        qWarning().noquote() << error;
        failed = true;
    }
    qInfo().noquote() << "Loaded driver modules:" << modules.moduleIds().join(", ");
    QVector<DeviceProfile> availableProfiles;
    const QDir profiles(parser.value("profile-dir"));
    if (!profiles.exists()) { qWarning() << "Profile directory does not exist"; failed = true; }
    // Experimental profiles (AJAZZ AK35I V4) only after the explicit opt-in in File > Settings (D1).
    const bool experimental = QSettings().value("devices/ajazzAk35iV4", false).toBool();
    for (const auto& file : deviceProfileFiles(profiles.absolutePath(), experimental)) {
        try {
            const auto profile = DeviceProfile::load(file.absoluteFilePath());
            QString error;
            if (!modules.acceptsProfile(profile, &error)) { qWarning().noquote() << file.fileName() << error; failed = true; }
            else {
                if (std::any_of(availableProfiles.cbegin(), availableProfiles.cend(),
                    [&](const DeviceProfile& existing) { return existing.id == profile.id; }))
                    throw std::invalid_argument("Duplicate device profile ID");
                availableProfiles.append(profile);
                qInfo().noquote() << "Available profile:" << profile.name;
            }
        } catch (const std::exception& error) {
            qWarning().noquote() << file.fileName() << error.what();
            failed = true;
        }
    }
    ComponentCatalog catalog;
    try {
        catalog = loadComponentCatalog(parser.value("component-dir"));
        for (const auto& component : catalog)
            qInfo().noquote() << "Available component:" << hardwareCategory(component) + " | " + hardwareName(component) + " | " + component.id;
    } catch (const std::exception& error) {
        qWarning().noquote() << error.what();
        failed = true;
    }
    if (parser.isSet("probe-ram") && !failed) {
        // Explicit diagnostic: ENE pointer selection is a write, so passive --scan never enters this path.
        const auto candidates=scanAuxiliaryHardware(availableProfiles,true);
        int found=0;
        for(const auto& candidate:candidates) if(candidate.device.transport=="pawnio") {
            ++found;qInfo().noquote()<<"Verified RAM:"<<candidate.profileId<<candidate.device.path;
        }
        qInfo()<<"Verified RAM modules:"<<found;
        return found>0 ? 0 : 1;
    }
    if (parser.isSet("scan") && !failed) {
        try {
            const auto board = readBoardIdentity();
            qInfo().noquote() << "System board:" << board.manufacturer << board.model;
            if (board.manufacturer.isEmpty() || board.model.isEmpty())
                qWarning() << "Board identity incomplete; required board selectors will not match.";
            const auto devices = HidApiDevice::enumerate();
            for (const auto& descriptor : devices) {
                qInfo().noquote() << QString("HID %1:%2 interface=%3 usagePage=%4 usage=%5")
                    .arg(descriptor.vendorId, 4, 16, QLatin1Char('0'))
                    .arg(descriptor.productId, 4, 16, QLatin1Char('0'))
                    .arg(descriptor.interfaceNumber).arg(descriptor.usagePage).arg(descriptor.usage)
                    << QString::fromStdWString(descriptor.product);
                qInfo().noquote() << "  Path:" << QString::fromUtf8(descriptor.path.c_str());
            }
            auto candidates = findProfileCandidates(devices, board, availableProfiles);
            candidates+=scanAuxiliaryHardware(availableProfiles);
            for (const auto& candidate : candidates)
                qInfo().noquote() << "Profile candidate:" << candidate.profileId << candidate.device.path;
            qInfo() << "Matching profile/endpoint pairs:" << candidates.size();
            if (candidates.size() > 1)
                qWarning() << "Multiple candidates; explicit endpoint/profile selection is required.";
        } catch (const std::exception& error) {
            qWarning().noquote() << error.what();
            failed = true;
        }
    }
    if (failed) return 1;
    if (parser.isSet("inspect") || parser.isSet("scan")) return 0;
    // --editor skips only the startup conflict dialog; configured hardware output remains automatic.
    const auto sessionDirectory=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if(!QDir().mkpath(sessionDirectory)) { QMessageBox::warning(nullptr,"Startup failed","Cannot create session directory"); return 1; }
    QLockFile instance(sessionDirectory+"/application.lock"); instance.setStaleLockTime(0);
    if(!instance.tryLock()) {
        if(instance.error()==QLockFile::LockFailedError) QMessageBox::information(nullptr,"Already running","Lighting Studio is already open.");
        else QMessageBox::warning(nullptr,"Startup failed","Cannot lock the session directory");
        return 1;
    }
    // Opening the editor means "Lighting Studio controls the lighting now", so conflicts are offered
    // for stopping in the installed mode too (owner decision 2026-11-16); there the service stops them.
    // It runs after the instance lock so a second start ends at "Already running" without a dialog,
    // and still before any hardware is opened.
    const auto resolveConflicts=[serviceInstalled](QWidget* parent) {
        std::unique_ptr<IConflictProcesses> processes;
        if(serviceInstalled)processes=std::make_unique<ServiceConflictProcesses>();else processes=std::make_unique<SystemConflictProcesses>();
        // No dialog flash when nothing conflicts; a failed scan is shown by the dialog itself.
        try {if(processes->scan().isEmpty())return true;} catch(const std::exception&) {}
        ConflictDialog conflicts(*processes,parent);
        return conflicts.exec()==QDialog::Accepted;
    };
    if(!parser.isSet("editor") && !resolveConflicts(nullptr))return 0;
    QSettings settings;
    // Start screen with the large banner (owner decision 2026-11-26): shown only while startup runs,
    // after the conflict dialog so it never covers it; switched off in File > Settings.
    std::unique_ptr<QSplashScreen> splash;
    if(settings.value("editor/showSplash",true).toBool()) {
        Q_INIT_RESOURCE(branding); // lives in lighting_editor; the window registers it only later
        const QPixmap banner(":/branding/lighting-studio-banner.png");
        if(!banner.isNull()) {
            splash=std::make_unique<QSplashScreen>(banner.scaledToWidth(std::min(900,banner.width()),Qt::SmoothTransformation));
            splash->show();splash->showMessage("Starting Lighting Studio...",Qt::AlignBottom|Qt::AlignHCenter,QColor(234,247,255));
            QCoreApplication::processEvents();
        }
    }
    // One JSON file per user component in a folder the user chooses (plan 2026-11-27 Tasks 3/5). Empty until
    // the first save of an own component asks for it.
    const auto componentFolder=settings.value("components/userFolder").toString();
    const auto legacyLibrary=sessionDirectory+"/custom-components.json";
    LightingWindow window(catalog, [availableProfiles,serviceInstalled,serviceHost] {
        if(serviceInstalled)return serviceInventory(serviceHost.isEmpty()?QCoreApplication::applicationDirPath()+"/lighting_service_host.exe":serviceHost);
        auto candidates=findProfileCandidates(HidApiDevice::enumerate(), readBoardIdentity(), availableProfiles);
        candidates+=scanAuxiliaryHardware(availableProfiles,true); return candidates;
    }, nullptr, availableProfiles,!serviceInstalled,componentFolder);
    window.setLegacyComponentLibrary(legacyLibrary);
    // Missing-hardware assistant: enumeration only, in this process also beside the installed service (listing
    // HID devices opens none of them). The descriptor reader runs only for the device the user picks.
    window.hardwareInventory=[] {
        HardwareSurvey survey;
        const auto board=readBoardIdentity(); survey.boardManufacturer=board.manufacturer; survey.boardModel=board.model;
        const auto system=readSystemInventory(); survey.biosVendor=system.biosVendor; survey.biosVersion=system.biosVersion; survey.inventory=system.devices;
        return survey;
    };
    window.hardwareSurvey=[inventory=window.hardwareInventory] {
        auto survey=inventory();
        for(const auto& d:HidApiDevice::enumerate()) survey.interfaces.append({d.vendorId,d.productId,d.usagePage,d.usage,d.interfaceNumber,
            QString::fromStdWString(d.manufacturer),QString::fromStdWString(d.product),QString::fromUtf8(d.path.c_str())});
        return survey;
    };
    window.readReportDescriptor=[](const QString& path) {
        const auto data=HidApiDevice::reportDescriptor(path.toStdString());
        return QByteArray(reinterpret_cast<const char*>(data.data()),qsizetype(data.size()));
    };
    if(!experimental) {
        const auto all=deviceProfileFiles(profiles.absolutePath(),true), normal=deviceProfileFiles(profiles.absolutePath(),false);
        for(const auto& file:all) if(!normal.contains(file)) {
            try { window.optInProfiles.append(DeviceProfile::load(file.absoluteFilePath())); }
            catch(const std::exception& error) { qWarning().noquote()<<file.fileName()<<error.what(); }
        }
    }
#ifdef Q_OS_WIN
    static DeviceChangeFilter deviceChanges([&window]{window.hardwareChanged();});
    app.installNativeEventFilter(&deviceChanges);
#endif
    // Earlier builds kept own components in custom-components.json; projects reference them, so ask for the
    // folder now (before the session restore) instead of at the first save.
    if(componentFolder.isEmpty() && QFileInfo::exists(legacyLibrary)) { if(splash)splash->hide(); window.ensureComponentFolder(); if(splash)splash->show(); }
    OutputPanel* outputPanel=nullptr;ServicePanel* servicePanel=nullptr;
    if(serviceInstalled) {
        // Fail closed if the installed service is unavailable; never race it with direct GUI writes.
        servicePanel=new ServicePanel(window);window.installOutputPanel(servicePanel);
    } else {
        // Register HID notifications on a helper thread at startup: CM_Register_Notification does not promise
        // to return quickly and must stay off the event loop. Until it finishes, outputs use the one-second
        // check; start() never waits for it (CodeRabbit review PR #4).
        std::thread([]{(void)OutputScheduler::deviceNotifications();}).detach();
        outputPanel=new OutputPanel(window,[availableProfiles,directory=parser.value("module-dir")](QWidget* parent,const QVector<OutputFrame>& frames) {
            return authorizeHardwareOutput(parent,availableProfiles,frames,directory);
        },&window);
        window.installOutputPanel(outputPanel);
        QObject::connect(outputPanel,&OutputPanel::outputStateChanged,&window,&LightingWindow::setOutputState);
#ifdef Q_OS_WIN
        // Portable mode has no service to handle power events; USB devices need a moment after resume.
        static PowerResumeFilter resume([outputPanel]{QTimer::singleShot(3000,outputPanel,&OutputPanel::reconnectAfterResume);});
        app.installNativeEventFilter(&resume);
#endif
    }
    // Linux; empty on Windows, where the native event filters above do the same.
    watchSystemEvents(&window,[&window]{window.hardwareChanged();},[outputPanel]{if(outputPanel)outputPanel->reconnectAfterResume();});
    AppSession session(window,settings,QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/recovery.lighting.json");
    bool recovered=false;
    session.restore([&window,&recovered] {
        recovered=QMessageBox::question(&window,"Recover unsaved project","Recover the unsaved project from the previous session?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::Yes)==QMessageBox::Yes;
        return recovered;
    });
    // The editor used a new settings namespace; restore existing chains rather than silently starting empty.
    const auto previous=qEnvironmentVariable("APPDATA")+"/MsiMysticLightApp/settings.json";
    if(!serviceInstalled && window.projectFile().isEmpty() && window.document().state().assignments.isEmpty() && QFileInfo::exists(previous))
        window.restoreLegacyHardware(previous);
    // No tray and no logon start (owner decision 2026-11-25): a hidden editor rendered its preview at
    // 60 fps beside the service, which already plays the lights. Closing the window ends the process.
    if(serviceInstalled)window.setRenderWhenMinimized(false);
    window.show();
    if(splash)splash->finish(&window);
    if(servicePanel)servicePanel->activate(recovered);else outputPanel->enableAutomaticOutput();
    const int code=app.exec();
    return code;
}
