#pragma once
#include "output/HardwareOutput.h"
#include <QElapsedTimer>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimer>
#include <atomic>
#include <mutex>
#include <thread>
// Owns the persisted playback session. No client file paths or plugin paths enter this API.
class ServiceRuntime : public QObject {
public:
    using Scan=std::function<QVector<ProfileCandidate>()>;
    using Connect=std::function<QVector<OutputConnection>(const QVector<OutputFrame>&)>;
    ServiceRuntime(ComponentCatalog catalog,QVector<DeviceProfile> profiles,QString directory,Scan scan,Connect connect,bool simulation=false);
    using Reply=std::function<void(const QJsonObject&)>;
    ~ServiceRuntime() override;
    // Synchronous form; only valid while background scanning is off (tests, inline use).
    QJsonObject command(const QJsonObject& command);
    // Replies once the command took effect; commands that rescan hardware reply after that scan.
    void command(const QJsonObject& command,const Reply& reply);
    // Run hardware discovery and the conflict guard on a worker so the caller's thread (the service
    // pipe) keeps answering; a scan took ~6.5 s on the owner's system (measured 2026-11-16).
    void setBackgroundScan(bool value) { background_=value; }
    // A background scan running longer than this is abandoned (default 12 s; tests shorten it).
    void setScanDeadline(int milliseconds) { scanDeadline_.setInterval(milliseconds); }
    QJsonObject status() const;
    void suspend(bool suspended);
    // Returns the endpoints another program writes to, each with the text naming it; error reports a check that
    // could not run. Only those endpoints stay closed; the others connect (owner decision 2026-11-16).
    using Guard=std::function<QMap<QString,QString>(const QStringList& endpoints,QString& error)>;
    void setOutputGuard(Guard guard) { guard_=std::move(guard); }
    // Unreachable devices (owner concept 2026-11-30). Before, one missing device started a full hardware scan every
    // 5 s, which read the USB strings of every HID device. Now a device Windows does not list is left alone until it
    // is plugged in; a listed one that fails is retried alone, 1 s, 5 s, 15 s, 1 min, then every 5 min; one in use by
    // another program is checked once a minute. A full scan runs only at start, resume, plug-in and on request.
    // Lower-case HID paths Windows lists now; without it (or with an empty optional) every endpoint counts as listed.
    using Presence=std::function<std::optional<QSet<QString>>()>;
    void setPresence(Presence presence) { presence_=std::move(presence); }
    // Discovery for these profiles only; without it a retry uses the full scan.
    using TargetedScan=std::function<QVector<ProfileCandidate>(const QStringList& profileIds)>;
    void setTargetedScan(TargetedScan scan) { targeted_=std::move(scan); }
    static int retryDelay(int attempt); // Milliseconds before retry number attempt (0 is the first).
    // Configured endpoints this service does not hold (a hung retired worker counts as holding).
    // Used by the periodic guard; the editor's conflict dialog checks the whole inventory instead.
    QStringList probeTargets() const;
    QVector<ProfileCandidate> inventory() const { return inventory_; }
    // Reopens (and so re-initializes) every output shortly after another program was stopped; calls
    // within 1.5 s collapse into one. Owner report 2026-11-17: after "Terminate all" stopped SignalRGB,
    // the Roccat Vulcan flickered until a project change reopened it (cause inferred, not proven).
    void reopenOutputs() { reopen_.start(); }
private:
    // Returns the endpoints the new project needs opened now; those already known as unreachable keep their retry time.
    QStringList loadBundle(const QJsonObject& bundle,bool persist);
    void persist();
    void tick();
    // probed: endpoints the guard checked in this scan; with a guard only those may be newly opened.
    // full: whole inventory; otherwise only targets were discovered and only they may change.
    struct ScanResult { QVector<ProfileCandidate> inventory; QString error; QMap<QString,QString> blocked; QStringList probed,targets;
        QVector<OutputFrame> asked; QVector<OutputConnection> prepared; QString connectError; bool scanFailed=false,guarded=false,full=true; };
    void poll(); // Once a second: plug-in events and due retries; touches no device when there are none.
    void retry(const QStringList& endpoints);
    bool missing(const QString& endpoint) const; // Windows does not list it (or it is an offline planning endpoint).
    void refreshPresence() { if(presence_)hid_=presence_(); }
    Scan scanFor(const QStringList& targets) const;
    static ScanResult runScan(const Scan& scan,const Guard& guard,const QStringList& targets,const Connect& connect,QVector<OutputFrame> frames);
    QVector<OutputFrame> framesFor(const QStringList& targets) const; // What a scan of these endpoints may connect.
    void reconnect(std::function<void()> done={});
    void startScan();
    void finishScan(const ScanResult& result);
    void abandonScan(); // Deadline reached: give up the running scan and answer its callers.
    QString scanStuckError() const {
        return "Hardware discovery did not finish within "+QString::number(scanDeadline_.interval()/1000.0)+" s; a device may not respond. Retrying once it returns";
    }
    // Shared with the scan worker so it never needs `this`; owner is cleared by the destructor.
    struct ScanMailbox { std::mutex mutex; ServiceRuntime* owner=nullptr; std::atomic_bool finished{false}; };
    void applyScan(const ScanResult& result);
    void stopConnections();
    void retireAndWait(const std::function<bool(int)>& unwanted); // Retire matching connections, bounded wait.
    // A worker can hang inside a driver call without timeout (dump 2026-11-17: hidapi's
    // HidD_GetSerialNumberString on the MSI controller 0DB0:0076 never returned, and the main thread
    // joined it forever, so the pipe stopped answering). Stopped workers are therefore never joined on
    // this thread while alive: they wait in retired_ and keep their endpoint closed until they end.
    void retire(int index);
    void reap();
    bool retiring(const QString& endpoint) const;
    double seconds() const;
    QString directory_, error_;
    ComponentCatalog catalog_;
    QVector<DeviceProfile> profiles_;
    std::unique_ptr<LightingDocument> document_;
    Scan scan_;
    Connect connect_;
    Guard guard_;
    Presence presence_;
    TargetedScan targeted_;
    std::optional<QSet<QString>> hid_; // Last presence_ result.
    quint64 seenGeneration_=0,handledGeneration_=0;
    // Endpoints that should run but do not. The key "" is a failed full scan.
    struct Retry { int attempt=0; qint64 due=0,runningSince=0; };
    QHash<QString,Retry> retries_;
    QMap<QString,QString> inUse_; // Endpoint -> text naming the program that writes to it.
    QElapsedTimer uptime_;
    QVector<ProfileCandidate> inventory_;
    std::vector<std::unique_ptr<OutputScheduler>> connections_;
    QVector<OutputFrame> scopes_;
    QVector<quint64> generations_;
    struct Retired { std::unique_ptr<OutputScheduler> scheduler; QString endpoint; };
    std::vector<Retired> retired_;
    QSet<QString> paused_;
    QJsonObject project_;
    QJsonArray componentDefinitions_;
    QTimer render_,retry_,reopen_,scanDeadline_;
    QElapsedTimer clock_;
    QElapsedTimer identifyClock_; // Identify flash expires in the service itself, even if the editor closes.
    double offset_=0;
    bool enabled_=true,playing_=true,suspended_=false,simulation_=false;
    // Background scan: one worker at a time. waiting_ is answered by the running scan, next_ by the
    // following one, so a reply never reports a scan that started before its command.
    std::thread scanner_;
    std::shared_ptr<ScanMailbox> mailbox_=std::make_shared<ScanMailbox>();
    std::shared_ptr<ScanMailbox> abandoned_; // A scan given up at its deadline, until its worker returns.
    std::vector<std::function<void()>> waiting_,next_;
    QStringList nextTargets_; // Retries for the next scan; a full scan covers them.
    bool background_=false,scanning_=false,scanFull_=false,scanNeeded_=false;
};
