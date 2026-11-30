#pragma once
#include "ConflictProcesses.h"
#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QMutex>
#include <QSet>
#include <QStringList>
#include <functional>

// Device-based conflict detection (owner decisions 2026-11-16): a device is in conflict only while
// another process sends lighting commands to it, not because a program runs or holds the device open.
// Read-only experiments that day showed: an exclusive-open probe reports a held HID interface; holding
// is not writing (MSI Center's CC_Engine_x64.exe only reads the MSI controller, LEDKeeper2.exe writes
// only on "Apply" and not at all with Mystic Light switched off); a USB trace names the process that
// dispatches each HID SET_REPORT, even SignalRGB, which hides its handles from inspection.
// RAM (SMBus) and GPU endpoints cannot be checked this way.

struct EndpointCheck {
    QString endpoint;
    QVector<ConflictProcess> holders; // Processes seen writing to it, neither Windows nor Lighting Studio.
    QString error;                    // The capture failed; reported, but it never blocks output.
    qint64 checkedAt = 0;             // Epoch ms of the capture.
    bool blocks() const { return !holders.isEmpty(); }
};

// One HID SET_REPORT seen in a USB trace.
// instance: the physical USB device ("USB\VID_..&PID_..\<serial or port>"), so two identical
// controllers are told apart (CodeRabbit review 2026-11-16). lastSeen: FILETIME of the last write,
// so a PID reused after the writer exited is not mistaken for the writer.
struct UsbWrite { quint32 pid = 0; QString device; int interfaceNumber = -1; int count = 0; QString instance; quint64 lastSeen = 0;
    int silentMs = 0; // From the last write to the end of the capture.
    QSet<quint64> seconds; }; // Distinct clock seconds with a write: tells a stream from a burst.
// "\\?\USB#VID_0DB0&PID_0076#ABC#{guid}" -> "USB\VID_0DB0&PID_0076\ABC" (device instance ID).
QString deviceInstanceFromPath(const QString& interfacePath);

// Policy helpers, unit-tested.
bool isExcludedImage(const QString& path, const QString& systemRoot, const QStringList& ownExecutables);
QString endpointLabel(const QString& endpoint);
// True for a HID SET_REPORT setup packet (8 bytes); interfaceNumber receives wIndex.
bool hidSetReport(const unsigned char* setup, int* interfaceNumber);
// "VID_xxxx&PID_yyyy" from a device path, or empty.
QString usbDeviceId(const QString& path);
// Whether a write to device/interface reaches this HID endpoint.
bool writeTargets(const QString& endpoint, const QString& device, int interfaceNumber);
// Whether `writes` lighting reports in one capture of `milliseconds` amount to a competing effect stream
// (>= 2 per second, spread over all but one second of the capture: a burst that has ended, even with a
// straggler, is none; nor is one silent for the last second - CodeRabbit PR #10). A stream that starts later in the capture is caught by the next
// one, like a program started after it. Sporadic writers (a suite refreshing a static colour, a burst on resume) are
// overwritten by our next frame and must not block output (USB captures 2026-11-26).
// shortcut: threshold derived from Synapse 4 only; re-measure if another suite slips through or is blocked.
bool sustainedWriter(int writes, int activeSeconds, int milliseconds, int silentMs);
// Endpoints with a scheme (pawnio://, nvapi://) are not device files and cannot be probed.
QStringList probeableEndpoints(const QStringList& endpoints);

// The holder's program family (owner request 2026-11-16: stop "mother and child processes" too).
// Walks up while the parent lives in the same install folder or above it within one program folder
// (SignalRgbLauncher.exe in ...\app-2.5.86\ starts ...\app-2.5.86\Signal-x64\SignalRgb.exe), is older
// than its child (PID reuse) and is not excluded; then adds every descendant inside that folder.
// The topmost member comes first, so a launcher is stopped before it can restart what follows.
struct ProcessEntry { quint32 pid = 0, parent = 0; quint64 started = 0; QString path; };
QVector<quint32> processFamily(const QVector<ProcessEntry>& processes, quint32 holder,
    const std::function<bool(const QString&)>& excluded);

// True while another handle to the device exists. Opens the device exclusively for an instant.
bool endpointBusy(const QString& endpoint);

// Stops a detected holder. Known lighting programs keep their dedicated paths (SignalRGB service and
// Mystic_Light_Service via the service manager); any other holder is stopped through the service
// manager when it hosts its own service, otherwise terminated. force=false only asks windows to close.
QString stopHolder(const ConflictProcess& process, bool force);
// Polite close request from the user's session (the service in session 0 cannot reach its windows).
QString requestClose(const ConflictProcess& process);
// Body of `lighting_service_host.exe --stop-process <pid> <started>`, run elevated after the user
// approved UAC for exactly this process. Re-reads the image from the live process, refuses Windows
// images and Lighting Studio itself, then stops it like stopHolder(force=true).
QString stopApprovedProcess(quint32 pid, quint64 started);

// Thread-safe; shared by the periodic output guard and the editor's conflict dialog.
// What the user can do about this program, or empty. Vendor suites are never stopped (owner decision 2026-11-16).
QString conflictAdvice(const QString& executable);

class DeviceConflictMonitor {
public:
    // Tests replace the exclusive-open probe and the USB trace; the defaults touch real devices.
    using Busy = std::function<bool(const QString& endpoint)>;
    using Writers = std::function<QVector<EndpointCheck>(const QStringList& endpoints)>;
    explicit DeviceConflictMonitor(Busy busy = {}, Writers writers = {}) : busyCheck_(std::move(busy)), trace_(std::move(writers)) {}
    // Periodic guard: probes every endpoint; a busy one gets a 5 s USB capture at most once a minute.
    // Returns the endpoints another process writes to, each with "device: programs"; error reports a failed capture.
    QMap<QString, QString> blocked(const QStringList& endpoints, QString& error);
    // On demand for the dialog: capture for every probeable endpoint (no busy gate); writers plus their
    // program family. A result is reused for 3 s for the same endpoint set, with its error.
    QVector<ConflictProcess> conflicts(const QStringList& endpoints, QString* error = nullptr);
    // The last conflicts() result; the service stops only processes listed here.
    QVector<ConflictProcess> last() const;
private:
    // The guard and the dialog can ask at the same time; only one USB trace can run. The second caller
    // waits and reuses verdicts younger than 10 s instead of failing (a failed verdict never blocks,
    // so a lost race would let the service connect to a device another program writes to).
    QVector<EndpointCheck> writersFor(const QStringList& endpoints);
    Busy busyCheck_;
    Writers trace_;
    QMutex capture_;
    mutable QMutex mutex_;
    QHash<QString, EndpointCheck> busy_; // Verdict per endpoint, kept while it stays busy.
    QVector<ConflictProcess> last_;
    QStringList lastBusy_;
    QString lastError_; // Capture error of last_, returned again on reuse.
    QElapsedTimer lastTime_;
};

// True when the process runs as ownerSid without elevation. Stopping it grants the requester nothing
// they could not do themselves.
bool runsAsPlainUser(const ConflictProcess& process, const QString& ownerSid);
// False once this instance has exited (or its PID belongs to a newer process).
bool conflictProcessRunning(const ConflictProcess& process);
// Privilege boundary of the LocalSystem service (security review 2026-11-16): any process of the
// owner's account can send stop requests. Suspected holders and family members may therefore be
// stopped only when they run as the owner without elevation; anything more privileged needs proof
// (it was seen holding our device) or must be a known lighting program with its verified stop path.
QString stopAllowed(const ConflictProcess& process, bool plainUser);

// Adapter so stopListedConflict() validates stop requests against the monitor's last result.
class DetectedConflicts final : public IConflictProcesses {
public:
    DetectedConflicts(QVector<ConflictProcess> list, QString ownerSid) : list_(std::move(list)), owner_(std::move(ownerSid)) {}
    QVector<ConflictProcess> scan() override { return list_; }
    QString stop(const ConflictProcess& process, bool force) override {
        // A child that ended with its parent (QtWebEngineProcess under SignalRgb.exe) cannot be opened
        // any more, which runsAsPlainUser reads as "higher rights"; it is simply gone (owner report 2026-11-17).
        if (!conflictProcessRunning(process)) return {};
        const auto refusal = stopAllowed(process, runsAsPlainUser(process, owner_));
        return refusal.isEmpty() ? stopHolder(process, force) : refusal;
    }
    bool stopsServices() const override { return true; }
private:
    QVector<ConflictProcess> list_;
    QString owner_;
};
