#include "DeviceConflicts.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <tuple>
#include <thread>
#include <vector>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
#include <tlhelp32.h>
#include <sddl.h>
#include <cfgmgr32.h>
#endif

bool isExcludedImage(const QString& path, const QString& systemRoot, const QStringList& ownExecutables)
{
    if (path.isEmpty()) return false; // Unknown image: shown to the user rather than silently trusted.
    // Windows paths by definition: QDir::fromNativeSeparators keeps '\\' on Linux, where these checks are tested too.
    const auto clean = QDir::cleanPath(QString(path).replace('\\', '/'));
    for (const auto& own : ownExecutables)
        if (clean.compare(QDir::cleanPath(QString(own).replace('\\', '/')), Qt::CaseInsensitive) == 0) return true;
    const auto root = QDir::cleanPath(QString(systemRoot).replace('\\', '/'));
    return !root.isEmpty() && clean.startsWith(root + "/", Qt::CaseInsensitive);
}

QString endpointLabel(const QString& endpoint)
{
    const auto match = QRegularExpression("VID_[0-9A-F]{4}&PID_[0-9A-F]{4}(&MI_[0-9A-F]{2})?",
        QRegularExpression::CaseInsensitiveOption).match(endpoint);
    return match.hasMatch() ? match.captured(0).toUpper() : endpoint;
}

bool hidSetReport(const unsigned char* setup, int* interfaceNumber)
{
    // bmRequestType 0x21 (class request to an interface), bRequest 0x09 (SET_REPORT); wIndex names the interface.
    if (setup[0] != 0x21 || setup[1] != 0x09) return false;
    if (interfaceNumber) *interfaceNumber = setup[4] | (setup[5] << 8);
    return true;
}

QString usbDeviceId(const QString& path)
{
    const auto match = QRegularExpression("VID_[0-9A-F]{4}&PID_[0-9A-F]{4}", QRegularExpression::CaseInsensitiveOption).match(path);
    return match.hasMatch() ? match.captured(0).toUpper() : QString{};
}

bool writeTargets(const QString& endpoint, const QString& device, int interfaceNumber)
{
    const auto label = endpointLabel(endpoint);
    if (device.isEmpty() || !label.startsWith(device, Qt::CaseInsensitive)) return false;
    // A composite device's endpoint names its interface (MI_03); a single-interface device has none.
    const auto mi = QRegularExpression("&MI_([0-9A-F]{2})").match(label);
    return !mi.hasMatch() || mi.captured(1).toInt(nullptr, 16) == interfaceNumber;
}

QString deviceInstanceFromPath(const QString& interfacePath)
{
    auto id = interfacePath;
    if (id.startsWith("\\\\?\\")) id = id.mid(4);
    const int guid = id.lastIndexOf("#{");
    if (guid > 0) id = id.left(guid);
    return id.replace('#', '\\').toUpper();
}

bool sustainedWriter(int writes, int activeSeconds, int milliseconds, int silentMs)
{
    return milliseconds > 0 && silentMs <= 1000 && qint64(writes) * 1000 >= qint64(milliseconds) * 2 &&
        qint64(activeSeconds) * 1000 >= qint64(milliseconds) - 1000;
}

QStringList probeableEndpoints(const QStringList& endpoints)
{
    // Endpoints come from the editor's project, and the LocalSystem service opens them. Only HID device
    // interfaces qualify: a UNC or pipe path would make the service authenticate to a foreign server
    // (security review 2026-11-16). pawnio:// and nvapi:// endpoints cannot be probed anyway.
    QStringList result;
    for (const auto& endpoint : endpoints)
        if (endpoint.startsWith("\\\\?\\HID#", Qt::CaseInsensitive) && !endpoint.contains('/') && !result.contains(endpoint)) result.append(endpoint);
    return result;
}

namespace {
QString folderOf(const QString& path) { return QFileInfo(QDir::cleanPath(QString(path).replace('\\', '/'))).absolutePath(); }
bool within(const QString& folder, const QString& root)
{
    return folder.compare(root, Qt::CaseInsensitive) == 0 || folder.startsWith(root + "/", Qt::CaseInsensitive);
}
}

QString stopAllowed(const ConflictProcess& process, bool plainUser)
{
    if (plainUser || process.provenHolder || !conflictReason(process.executable).isEmpty()) return {};
    return "Runs with higher rights and was not seen holding a lighting device; stop it manually";
}

QVector<quint32> processFamily(const QVector<ProcessEntry>& processes, quint32 holder,
    const std::function<bool(const QString&)>& excluded)
{
    QHash<quint32, ProcessEntry> byPid;
    for (const auto& process : processes) byPid.insert(process.pid, process);
    if (!byPid.contains(holder) || byPid[holder].path.isEmpty()) return {holder};
    auto top = byPid[holder]; auto root = folderOf(top.path);
    for (int depth = 0; depth < 16; ++depth) {
        const auto parent = byPid.value(top.parent);
        if (!parent.pid || parent.pid == top.pid || parent.path.isEmpty() || excluded(parent.path)) break;
        if (!parent.started || parent.started > top.started) break; // Reused PID: not the real parent.
        const auto folder = folderOf(parent.path);
        // A drive or a shared folder such as "C:/Program Files" is never one program's install root.
        if (folder.count('/') < 2 || !within(root, folder)) break;
        top = parent; root = folder;
    }
    QVector<quint32> family{top.pid};
    for (int i = 0; i < family.size(); ++i) for (const auto& child : processes) {
        const auto parent = byPid.value(family[i]);
        if (child.parent != parent.pid || family.contains(child.pid) || child.path.isEmpty() || excluded(child.path)) continue;
        if (child.started < parent.started || !within(folderOf(child.path), root)) continue;
        family.append(child.pid);
    }
    if (!family.contains(holder)) family.append(holder);
    return family;
}

#ifdef Q_OS_WIN
namespace {
struct HandleCloser { void operator()(HANDLE h) const { if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h); } };
using Handle = std::unique_ptr<std::remove_pointer_t<HANDLE>, HandleCloser>;
struct ScCloser { void operator()(SC_HANDLE h) const { if (h) CloseServiceHandle(h); } };
using ScHandle = std::unique_ptr<std::remove_pointer_t<SC_HANDLE>, ScCloser>;

QString winError(const QString& action) { return action + " (Windows error " + QString::number(GetLastError()) + ")"; }
quint64 creationTime(HANDLE process)
{
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(process, &created, &exited, &kernel, &user)) return 0;
    return (quint64(created.dwHighDateTime) << 32) | created.dwLowDateTime;
}
QString imagePath(HANDLE process)
{
    wchar_t buffer[32768]; DWORD length = 32768;
    return QueryFullProcessImageNameW(process, 0, buffer, &length) ? QString::fromWCharArray(buffer, int(length)) : QString{};
}
QString systemRoot()
{
    wchar_t buffer[MAX_PATH]; const auto size = GetWindowsDirectoryW(buffer, MAX_PATH);
    return size && size < MAX_PATH ? QString::fromWCharArray(buffer, int(size)) : QString{};
}
QStringList ownExecutables()
{
    const auto folder = QCoreApplication::applicationDirPath();
    return {folder + "/msi_mystic_light.exe", folder + "/lighting_service_host.exe"};
}
ConflictProcess processInfo(quint32 pid, HANDLE process)
{
    ConflictProcess result; result.pid = pid; result.started = creationTime(process); result.path = imagePath(process);
    result.executable = result.path.isEmpty() ? QString("PID %1").arg(pid) : QFileInfo(result.path).fileName();
    return result;
}

// Undocumented provider events; layouts observed on Windows 11 build 26300 (experiment 2026-11-16):
// USBHUB3 event 6 maps fid_UsbDevice to the device interface path and is logged for every device when
// the provider is enabled. UCX event 53 is the dispatch of a control transfer, raised in the sending
// process, with the 8-byte setup packet at the end of its payload. Completion events run in whatever
// process is on the CPU and are ignored.
// shortcut: unverified on other Windows builds; a capture without device events reports an error.
const GUID ucxProvider{0x36DA592D, 0xE43A, 0x4E28, {0xAF, 0x6F, 0x4B, 0xC5, 0x7C, 0x5A, 0x11, 0xE8}};
const GUID hubProvider{0xAC52AD17, 0xCC01, 0x4F85, {0x8D, 0xF5, 0x4D, 0xCE, 0x43, 0x33, 0xC9, 0x9B}};
bool eventProperty(PEVENT_RECORD record, const wchar_t* name, std::vector<BYTE>& value)
{
    PROPERTY_DATA_DESCRIPTOR descriptor{}; descriptor.PropertyName = ULONGLONG(name); descriptor.ArrayIndex = ULONG_MAX;
    ULONG size = 0;
    if (TdhGetPropertySize(record, 0, nullptr, 1, &descriptor, &size) != ERROR_SUCCESS || !size) return false;
    value.resize(size);
    return TdhGetProperty(record, 0, nullptr, 1, &descriptor, size, value.data()) == ERROR_SUCCESS;
}
quint64 pointerProperty(PEVENT_RECORD record, const wchar_t* name)
{
    std::vector<BYTE> value;
    if (!eventProperty(record, name, value)) return 0;
    if (value.size() == 8) return *reinterpret_cast<const quint64*>(value.data());
    if (value.size() == 4) return *reinterpret_cast<const quint32*>(value.data());
    return 0;
}
struct Capture {
    QHash<quint64, QString> devices;                       // fid_UsbDevice -> VID_xxxx&PID_yyyy
    QHash<quint64, QString> instances;                     // fid_UsbDevice -> USB device instance ID
    struct Seen { int count = 0; quint64 last = 0; QSet<quint64> seconds; };
    std::map<std::tuple<quint32, quint64, int>, Seen> writes; // (process, fid_UsbDevice, interface)
};
// The USB device (not an interface) that a HID collection belongs to, or empty.
QString usbDeviceInstance(const QString& hidPath)
{
    const auto id = deviceInstanceFromPath(hidPath);
    DEVINST node = 0;
    if (CM_Locate_DevNodeW(&node, const_cast<DEVINSTID_W>(reinterpret_cast<const wchar_t*>(id.utf16())), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) return {};
    for (int depth = 0; depth < 8; ++depth) {
        DEVINST parent = 0; wchar_t buffer[MAX_DEVICE_ID_LEN + 1];
        if (CM_Get_Parent(&parent, node, 0) != CR_SUCCESS || CM_Get_Device_IDW(parent, buffer, MAX_DEVICE_ID_LEN + 1, 0) != CR_SUCCESS) return {};
        const auto parentId = QString::fromWCharArray(buffer).toUpper();
        if (parentId.startsWith("USB\\VID_") && !parentId.contains("&MI_")) return parentId;
        node = parent;
    }
    return {};
}
// Runs on the single ProcessTrace thread.
void WINAPI onUsbEvent(PEVENT_RECORD record)
{
    auto* capture = static_cast<Capture*>(record->UserContext);
    const auto id = record->EventHeader.EventDescriptor.Id;
    if (IsEqualGUID(record->EventHeader.ProviderId, hubProvider) && id == 6) {
        std::vector<BYTE> path;
        const auto device = pointerProperty(record, L"fid_UsbDevice");
        if (device && eventProperty(record, L"fid_DeviceInterfacePath", path) && path.size() >= 2) {
            path.push_back(0); path.push_back(0);
            const auto interfacePath = QString::fromWCharArray(reinterpret_cast<const wchar_t*>(path.data()));
            const auto identity = usbDeviceId(interfacePath);
            if (!identity.isEmpty()) { capture->devices.insert(device, identity); capture->instances.insert(device, deviceInstanceFromPath(interfacePath)); }
        }
    } else if (IsEqualGUID(record->EventHeader.ProviderId, ucxProvider) && id == 53 && record->UserDataLength >= 48) {
        const auto* setup = static_cast<const unsigned char*>(record->UserData) + record->UserDataLength - 8;
        int interfaceNumber = -1;
        if (!hidSetReport(setup, &interfaceNumber)) return;
        if (const auto device = pointerProperty(record, L"fid_UsbDevice")) {
            auto& seen = capture->writes[{quint32(record->EventHeader.ProcessId), device, interfaceNumber}];
            const auto time = quint64(record->EventHeader.TimeStamp.QuadPart); // FILETIME, 100 ns
            ++seen.count; seen.last = std::max(seen.last, time); seen.seconds.insert(time / 10000000);
        }
    }
}

// One real-time session for `milliseconds` (LocalSystem or administrator only).
QVector<UsbWrite> captureUsbWrites(int milliseconds, QString& error)
{
    static std::atomic_bool running{false};
    if (running.exchange(true)) { error = "A USB capture is already running"; return {}; }
    struct Reset { ~Reset() { running.store(false); } } reset;
    static const wchar_t name[] = L"LightingStudioUsbWrites";
    std::vector<BYTE> buffer(sizeof(EVENT_TRACE_PROPERTIES) + sizeof(name));
    const auto properties = [&buffer] {
        std::fill(buffer.begin(), buffer.end(), BYTE(0));
        auto* p = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(buffer.data());
        p->Wnode.BufferSize = ULONG(buffer.size()); p->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
        // 2 = system time: event timestamps are FILETIMEs, comparable with process creation times.
        p->Wnode.ClientContext = 2;
        p->LogFileMode = EVENT_TRACE_REAL_TIME_MODE; p->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
        return p;
    };
    ControlTraceW(0, name, properties(), EVENT_TRACE_CONTROL_STOP); // A session left behind by a crashed service.
    TRACEHANDLE session = 0;
    if (const auto status = StartTraceW(&session, name, properties()); status != ERROR_SUCCESS) {
        error = QString("Cannot start USB trace (Windows error %1)").arg(status); return {};
    }
    Capture capture;
    EVENT_TRACE_LOGFILEW log{};
    log.LoggerName = const_cast<LPWSTR>(name);
    log.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    log.EventRecordCallback = onUsbEvent; log.Context = &capture;
    TRACEHANDLE consumer = OpenTraceW(&log);
    if (consumer == INVALID_PROCESSTRACE_HANDLE) {
        error = winError("Cannot open USB trace");
        ControlTraceW(session, nullptr, properties(), EVENT_TRACE_CONTROL_STOP); return {};
    }
    std::thread reader([&consumer] { ProcessTrace(&consumer, 1, nullptr, nullptr); });
    // Enabled after the consumer runs, so the device events logged on enable are not lost.
    // A provider that fails to enable (e.g. session limits) would yield device events but no writes,
    // which looks like "no conflict" (CodeRabbit review 2026-11-16).
    ULONG enableStatus = ERROR_SUCCESS;
    for (const auto& provider : {hubProvider, ucxProvider})
        if (enableStatus == ERROR_SUCCESS)
            enableStatus = EnableTraceEx2(session, &provider, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_VERBOSE, ~0ULL, 0, 0, nullptr);
    if (enableStatus != ERROR_SUCCESS) {
        ControlTraceW(session, nullptr, properties(), EVENT_TRACE_CONTROL_STOP);
        CloseTrace(consumer); reader.join();
        error = QString("Cannot enable USB trace providers (Windows error %1)").arg(enableStatus); return {};
    }
    Sleep(DWORD(milliseconds));
    FILETIME ended{}; GetSystemTimeAsFileTime(&ended); // The clock the event timestamps use.
    const auto end = (quint64(ended.dwHighDateTime) << 32) | ended.dwLowDateTime;
    ControlTraceW(session, nullptr, properties(), EVENT_TRACE_CONTROL_STOP);
    CloseTrace(consumer);
    reader.join();
    if (capture.devices.isEmpty()) { error = "USB trace delivered no device events; write detection is unavailable on this Windows build"; return {}; }
    QVector<UsbWrite> result;
    for (const auto& [key, seen] : capture.writes) {
        const auto device = capture.devices.value(std::get<1>(key));
        if (!device.isEmpty()) result.append({std::get<0>(key), device, std::get<2>(key), seen.count,
            capture.instances.value(std::get<1>(key)), seen.last,
            seen.last < end ? int((end - seen.last) / 10000) : 0, seen.seconds});
    }
    return result;
}

// Processes that sent lighting commands to these endpoints during one capture.
QVector<EndpointCheck> findWriters(const QStringList& endpoints)
{
    QVector<EndpointCheck> checks;
    const auto now = QDateTime::currentMSecsSinceEpoch();
    for (const auto& endpoint : endpoints) { EndpointCheck check; check.endpoint = endpoint; check.checkedAt = now; checks.append(check); }
    QString error;
    constexpr int captureMs = 5000;
    const auto writes = captureUsbWrites(captureMs, error);
    if (!error.isEmpty()) { for (auto& check : checks) check.error = error; return checks; }
    QHash<QString, QHash<quint32, int>> counts; // endpoint -> writer pid -> reports in this capture
    QHash<QString, QHash<quint32, QSet<quint64>>> seconds; // endpoint -> writer pid -> seconds with reports
    QHash<QString, QHash<quint32, int>> silent; // endpoint -> writer pid -> ms from its last report to the end
    const auto self = GetCurrentProcessId(); const auto root = systemRoot(); const auto ours = ownExecutables();
    QHash<quint32, ConflictProcess> processes;
    QHash<QString, QString> parents; // endpoint -> USB device instance
    for (const auto& check : checks) parents.insert(check.endpoint, usbDeviceInstance(check.endpoint));
    for (const auto& write : writes) {
        if (write.pid == self || write.pid <= 4) continue;
        for (auto& check : checks) {
            if (!writeTargets(check.endpoint, write.device, write.interfaceNumber)) continue;
            // Same VID/PID is not the same controller. Compare physical devices when both sides are
            // known; otherwise fall back to VID/PID. shortcut: event instance format unverified on HW.
            const auto parent = parents.value(check.endpoint);
            if (!parent.isEmpty() && write.instance.startsWith("USB\\VID_") && parent != write.instance) continue;
            if (!processes.contains(write.pid)) {
                Handle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, write.pid));
                ConflictProcess unknown; unknown.pid = write.pid; unknown.executable = QString("PID %1").arg(write.pid);
                processes.insert(write.pid, handle ? processInfo(write.pid, handle.get()) : unknown);
            }
            auto writer = processes.value(write.pid);
            // A process created after the last write is a reused PID, not the writer (CodeRabbit 2026-11-16,
            // CWE-367); it gets no proof. The real writer has exited and needs no stop.
            if (writer.started && write.lastSeen && writer.started > write.lastSeen) continue;
            if (isExcludedImage(writer.path, root, ours)) continue;
            auto& quiet = silent[check.endpoint];
            quiet[writer.pid] = quiet.contains(writer.pid) ? std::min(quiet[writer.pid], write.silentMs) : write.silentMs;
            counts[check.endpoint][writer.pid] += write.count; seconds[check.endpoint][writer.pid].unite(write.seconds);
            if (std::any_of(check.holders.cbegin(), check.holders.cend(), [&](const auto& h) { return h.pid == writer.pid; })) continue;
            writer.provenHolder = true; check.holders.append(writer);
        }
    }
    // Sporadic writers are not conflicts: our next frame overwrites them (see sustainedWriter).
    for (auto& check : checks)
        check.holders.erase(std::remove_if(check.holders.begin(), check.holders.end(), [&](const ConflictProcess& holder) {
            return !sustainedWriter(counts.value(check.endpoint).value(holder.pid),
                int(seconds.value(check.endpoint).value(holder.pid).size()), captureMs,
                silent.value(check.endpoint).value(holder.pid));
        }), check.holders.end());
    return checks;
}

QVector<ProcessEntry> runningProcesses()
{
    QVector<ProcessEntry> result;
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (snapshot.get() == INVALID_HANDLE_VALUE) { snapshot.release(); return result; }
    PROCESSENTRY32W entry{}; entry.dwSize = sizeof(entry);
    for (BOOL next = Process32FirstW(snapshot.get(), &entry); next; next = Process32NextW(snapshot.get(), &entry)) {
        ProcessEntry process; process.pid = entry.th32ProcessID; process.parent = entry.th32ParentProcessID;
        Handle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process.pid));
        if (handle) { process.started = creationTime(handle.get()); process.path = imagePath(handle.get()); }
        result.append(process);
    }
    return result;
}

// Still the same running instance (not exited, PID not reused).
bool alive(const ConflictProcess& process)
{
    Handle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, process.pid));
    return handle && WaitForSingleObject(handle.get(), 0) == WAIT_TIMEOUT && creationTime(handle.get()) == process.started;
}

BOOL CALLBACK closeWindow(HWND window, LPARAM pid)
{
    DWORD owner = 0; GetWindowThreadProcessId(window, &owner);
    if (owner == DWORD(pid) && !GetWindow(window, GW_OWNER)) PostMessageW(window, WM_CLOSE, 0, 0);
    return TRUE;
}
// Opens the process only if it is still the detected instance (PID reuse, replaced image).
QString openVerified(const ConflictProcess& process, DWORD rights, Handle& handle, bool& exited)
{
    exited = false;
    if (!process.pid || !process.started || process.path.isEmpty()) return "Cannot verify process identity; stop it manually";
    handle.reset(OpenProcess(rights | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, process.pid));
    if (!handle) { if (GetLastError() == ERROR_INVALID_PARAMETER) exited = true; return exited ? QString{} : winError("Cannot access process"); }
    if (WaitForSingleObject(handle.get(), 0) == WAIT_OBJECT_0) { exited = true; return {}; }
    if (creationTime(handle.get()) != process.started || imagePath(handle.get()).compare(process.path, Qt::CaseInsensitive) != 0)
        return "Process identity changed; rescan before trying again";
    return {};
}
// The own-process service hosted by pid, if any. A killed service would be restarted by its recovery
// actions, so it is stopped through the service manager instead.
QString hostedService(quint32 pid, QString& name)
{
    ScHandle manager(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE | SC_MANAGER_CONNECT));
    if (!manager) return winError("Cannot access service manager");
    DWORD needed = 0, count = 0, resume = 0;
    EnumServicesStatusExW(manager.get(), SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, nullptr, 0, &needed, &count, &resume, nullptr);
    if (GetLastError() != ERROR_MORE_DATA) return winError("Cannot enumerate services");
    std::vector<BYTE> data(needed); resume = 0;
    if (!EnumServicesStatusExW(manager.get(), SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, data.data(), DWORD(data.size()), &needed, &count, &resume, nullptr))
        return winError("Cannot enumerate services");
    const auto* entries = reinterpret_cast<const ENUM_SERVICE_STATUS_PROCESSW*>(data.data());
    for (DWORD i = 0; i < count; ++i) if (entries[i].ServiceStatusProcess.dwProcessId == pid) {
        if (entries[i].ServiceStatusProcess.dwServiceType != SERVICE_WIN32_OWN_PROCESS || !name.isEmpty())
            return "The process hosts shared services; stop it manually";
        name = QString::fromWCharArray(entries[i].lpServiceName);
    }
    return {};
}
QString stopService(const QString& name)
{
    ScHandle manager(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!manager) return winError("Cannot access service manager");
    ScHandle service(OpenServiceW(manager.get(), reinterpret_cast<LPCWSTR>(name.utf16()), SERVICE_STOP | SERVICE_QUERY_STATUS));
    if (!service) return winError("Cannot open service " + name);
    SERVICE_STATUS status{};
    // Stop only; the start type stays unchanged, so the service returns after a reboot (owner decision 2026-11-16).
    if (!ControlService(service.get(), SERVICE_CONTROL_STOP, &status) && GetLastError() != ERROR_SERVICE_NOT_ACTIVE)
        return winError("Cannot stop service " + name);
    return {};
}
}
#endif

bool endpointBusy(const QString& endpoint)
{
#ifdef Q_OS_WIN
    // Share mode 0 fails with ERROR_SHARING_VIOLATION while another handle is open. Read/write access
    // makes keyboard/mouse collections that Windows opens exclusively fail with access denied instead,
    // so they do not count as busy. The handle is closed at once.
    if (probeableEndpoints({endpoint}).isEmpty()) return false;
    HANDLE handle = CreateFileW(reinterpret_cast<LPCWSTR>(endpoint.utf16()), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
        SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
    if (handle != INVALID_HANDLE_VALUE) { CloseHandle(handle); return false; }
    return GetLastError() == ERROR_SHARING_VIOLATION;
#else
    Q_UNUSED(endpoint); return false;
#endif
}

bool conflictProcessRunning(const ConflictProcess& process)
{
#ifdef Q_OS_WIN
    Handle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, process.pid));
    // Access denied means it exists; only "no such process" or a finished/replaced one counts as gone.
    if (!handle) return GetLastError() != ERROR_INVALID_PARAMETER;
    return WaitForSingleObject(handle.get(), 0) == WAIT_TIMEOUT && (!process.started || creationTime(handle.get()) == process.started);
#else
    Q_UNUSED(process); return true;
#endif
}

bool runsAsPlainUser(const ConflictProcess& process, const QString& ownerSid)
{
#ifdef Q_OS_WIN
    Handle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process.pid));
    if (!handle || creationTime(handle.get()) != process.started) return false;
    HANDLE raw = nullptr;
    if (!OpenProcessToken(handle.get(), TOKEN_QUERY, &raw)) return false;
    Handle token(raw);
    TOKEN_ELEVATION elevation{}; DWORD size = 0;
    if (!GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation), &size) || elevation.TokenIsElevated) return false;
    alignas(8) unsigned char buffer[256];
    if (!GetTokenInformation(token.get(), TokenUser, buffer, sizeof(buffer), &size)) return false;
    LPWSTR sid = nullptr;
    if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer)->User.Sid, &sid)) return false;
    const bool owner = QString::fromWCharArray(sid).compare(ownerSid, Qt::CaseInsensitive) == 0;
    LocalFree(sid);
    return owner;
#else
    Q_UNUSED(process); Q_UNUSED(ownerSid); return false;
#endif
}

QString requestClose(const ConflictProcess& process)
{
#ifdef Q_OS_WIN
    Handle handle; bool exited = false;
    const auto error = openVerified(process, 0, handle, exited);
    if (!error.isEmpty() || exited) return error;
    EnumWindows(closeWindow, LPARAM(process.pid));
    return {};
#else
    Q_UNUSED(process); return "Process control is supported on Windows only";
#endif
}

QString stopHolder(const ConflictProcess& process, bool force)
{
    // Keep the verified paths for known programs: Mystic_Light_Service restarts LEDKeeper2 through Task
    // Scheduler (not a parent process), and the SignalRGB service has its own identity checks.
    if (!conflictReason(process.executable).isEmpty()) { SystemConflictProcesses known; return known.stop(process, force); }
#ifdef Q_OS_WIN
    if (!force) return requestClose(process);
    Handle handle; bool exited = false;
    if (const auto error = openVerified(process, PROCESS_TERMINATE, handle, exited); !error.isEmpty() || exited) return error;
    QString service;
    if (const auto error = hostedService(process.pid, service); !error.isEmpty()) return error;
    if (!service.isEmpty()) return stopService(service);
    if (!TerminateProcess(handle.get(), 1)) return winError("Cannot terminate process");
    return {};
#else
    return "Process control is supported on Windows only";
#endif
}

QString stopApprovedProcess(quint32 pid, quint64 started)
{
#ifdef Q_OS_WIN
    if (pid <= 4 || !started) return "Invalid process";
    Handle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    if (!handle) return GetLastError() == ERROR_INVALID_PARAMETER ? QString{} : winError("Cannot access process");
    const auto process = processInfo(pid, handle.get());
    if (process.started != started) return "Process identity changed; rescan before trying again";
    // The approval names a PID; never let it end Windows itself or Lighting Studio.
    if (process.path.isEmpty() || isExcludedImage(process.path, systemRoot(), ownExecutables()))
        return "Refusing to stop a Windows or Lighting Studio process";
    return stopHolder(process, true);
#else
    Q_UNUSED(pid); Q_UNUSED(started); return "Process control is supported on Windows only";
#endif
}

QVector<EndpointCheck> DeviceConflictMonitor::writersFor(const QStringList& endpoints)
{
#ifdef Q_OS_WIN
    QMutexLocker capture(&capture_);
    QVector<EndpointCheck> result; QStringList missing;
    {
        QMutexLocker lock(&mutex_);
        const auto now = QDateTime::currentMSecsSinceEpoch();
        for (const auto& endpoint : endpoints) {
            const auto found = busy_.constFind(endpoint);
            if (found != busy_.constEnd() && found->error.isEmpty() && now - found->checkedAt < 10000) result.append(*found);
            else missing.append(endpoint);
        }
    }
    if (!missing.isEmpty()) result += findWriters(missing);
    return result;
#else
    Q_UNUSED(endpoints); return {};
#endif
}

QString conflictAdvice(const QString& executable)
{
    return executable.compare("LEDKeeper2.exe", Qt::CaseInsensitive) == 0 ? QString(" (switch Mystic Light off in MSI Center)") : QString();
}

QMap<QString, QString> DeviceConflictMonitor::blocked(const QStringList& endpoints, QString& error)
{
    QStringList busy;
    for (const auto& endpoint : probeableEndpoints(endpoints)) if (busyCheck_ ? busyCheck_(endpoint) : endpointBusy(endpoint)) busy.append(endpoint);
    QStringList stale;
    {
        QMutexLocker lock(&mutex_);
        for (auto it = busy_.begin(); it != busy_.end();) if (endpoints.contains(it.key()) && !busy.contains(it.key())) it = busy_.erase(it); else ++it;
        // One capture per busy endpoint and minute, not on every five-second retry: a writer that starts
        // later, or one that stopped writing but keeps the device open, is noticed within a minute.
        const auto now = QDateTime::currentMSecsSinceEpoch();
        for (const auto& endpoint : busy)
            if (!busy_.contains(endpoint) || now - busy_.value(endpoint).checkedAt >= 60000) stale.append(endpoint);
    }
    if (!stale.isEmpty()) {
        const auto checks = trace_ ? trace_(stale) : writersFor(stale);
        QMutexLocker lock(&mutex_);
        for (const auto& check : checks) busy_.insert(check.endpoint, check);
    }
    QMap<QString, QString> result; QStringList errors;
    QMutexLocker lock(&mutex_);
    for (const auto& endpoint : busy) {
        const auto check = busy_.value(endpoint);
        // Detection that cannot run must not switch the lighting off; it is reported instead.
        if (!check.error.isEmpty() && !errors.contains(check.error)) errors.append(check.error);
        if (!check.blocks()) continue;
        QStringList names; for (const auto& holder : check.holders) names.append(holder.executable + conflictAdvice(holder.executable));
        result.insert(endpoint, endpointLabel(endpoint) + ": " + names.join(", "));
    }
    if (!errors.isEmpty()) error = "Conflict detection unavailable: " + errors.join("; ");
    return result;
}

QVector<ConflictProcess> DeviceConflictMonitor::conflicts(const QStringList& endpoints, QString* error)
{
    // Every endpoint is traced, not only the ones busy right now: a writer that opens the device only
    // for each write can pass the instant probe unnoticed (CodeRabbit review 2026-11-17). The trace
    // covers all devices at once, so this costs no extra time. The periodic guard keeps its busy gate.
    const auto busy = probeableEndpoints(endpoints);
    {
        // The dialog rescans every 100 ms while waiting for a stop; reuse a fresh capture for the same
        // endpoint set. Stopped processes are dropped from the reused list below.
        QMutexLocker lock(&mutex_);
        if (busy == lastBusy_ && lastTime_.isValid() && lastTime_.elapsed() < 3000) {
#ifdef Q_OS_WIN
            // A process stopped since the capture must not stay listed, or the dialog reports it as running.
            last_.removeIf([](const ConflictProcess& process) { return !alive(process); });
#endif
            // A failed capture must stay visible on reuse (CodeRabbit review 2026-11-16).
            if (error) *error = lastError_;
            return last_;
        }
    }
    QVector<ConflictProcess> result;
    const auto add = [&result](ConflictProcess process, const QString& reason) {
        for (auto& existing : result) if (existing.pid == process.pid && existing.started == process.started) {
            if (!existing.reason.contains(reason)) existing.reason += "; " + reason;
            // A writer that is also another writer's family member keeps its proof (CodeRabbit 2026-11-16);
            // otherwise it would needlessly require an administrator stop.
            existing.provenHolder = existing.provenHolder || process.provenHolder;
            return;
        }
        process.reason = reason; result.append(process);
    };
    QString captureError;
#ifdef Q_OS_WIN
    const auto checks = busy.isEmpty() ? QVector<EndpointCheck>{} : writersFor(busy);
    for (const auto& check : checks) {
        if (!check.error.isEmpty()) { captureError = check.error; if (error) *error = check.error; }
        // A verdict can be up to 10 s old; a writer stopped since then must not be listed again
        // (CodeRabbit review 2026-11-17). Unknown creation time: alive() cannot tell, so keep it.
        for (const auto& writer : check.holders) if (!writer.started || alive(writer))
            add(writer, "Sends lighting commands to " + endpointLabel(check.endpoint) + conflictAdvice(writer.executable));
    }
    if (!result.isEmpty()) {
        // Add each writer's program family, topmost first, so a launcher is listed and stopped before
        // the program it would restart.
        const auto running = runningProcesses(); const auto root = systemRoot(); const auto ours = ownExecutables();
        const auto excluded = [&](const QString& path) { return isExcludedImage(path, root, ours); };
        const auto direct = result; result.clear();
        for (const auto& writer : direct) for (const auto pid : processFamily(running, writer.pid, excluded)) {
            if (pid == writer.pid) { add(writer, writer.reason); continue; }
            for (const auto& member : running) if (member.pid == pid) {
                ConflictProcess process; process.pid = pid; process.started = member.started; process.path = member.path;
                process.executable = QFileInfo(member.path).fileName();
                add(process, "Same program as " + writer.executable + "; may start it again");
            }
        }
    }
    QMutexLocker lock(&mutex_);
    for (const auto& check : checks) busy_.insert(check.endpoint, check);
#else
    Q_UNUSED(error);
    QMutexLocker lock(&mutex_);
#endif
    last_ = result; lastBusy_ = busy; lastError_ = captureError; lastTime_.start();
    return result;
}
QVector<ConflictProcess> DeviceConflictMonitor::last() const
{
    QMutexLocker lock(&mutex_);
    return last_;
}
