#pragma once
#include "modules/DeviceProfile.h"
#include "platform/DeviceInventory.h"
#include <QDialog>
#include <QJsonObject>
#include <QSet>
#include <functional>
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;

// Missing-hardware assistant, stage 0 "Check" (docs/ANALYSIS_ASSISTANT_PLAN.md, owner GO 2026-12-06).
// It receives plain data through std::function members and holds no IHidDevice, so it cannot send anything to
// hardware. Tools (USBPcap) and recording are later stages and not built.

// SurveyDevice::key() of the devices whose notice on the Devices page the user hid.
inline constexpr auto hiddenHardwareNotices = "devices/hiddenUnknownHardware";

// What the operating system reports; read in main.cpp without opening any device.
struct SurveyInterface {
    quint16 vendorId = 0, productId = 0;
    int usagePage = -1, usage = -1, interfaceNumber = -1;
    QString manufacturer, product, path;
};
struct HardwareSurvey {
    QString boardManufacturer, boardModel, biosVendor, biosVersion;
    QVector<SurveyInterface> interfaces;
    QVector<InventoryDevice> inventory; // USB devices without a HID interface, graphics cards and memory as well
};
// One row per device (bus and IDs; memory by name). Every HID device the system lists, without a usage-page filter:
// lighting can sit on a standard collection (Razer Basilisk V3 on consumer page 0x0C was missing, owner report 2026-12-06).
// interfaces is empty for a device without HID.
struct SurveyDevice {
    quint16 vendorId = 0, productId = 0;
    QString name;
    QVector<SurveyInterface> interfaces;
    InventoryDevice::Bus bus = InventoryDevice::Bus::Usb;
    quint16 subVendorId = 0, subProductId = 0;
    QString ids() const; // "1B1C:0C10", "10DE:2C02/1458:4179", empty for memory
    QString key() const; // identifies the row across scans (dismissed notices)
};
QVector<SurveyDevice> surveyDevices(const HardwareSurvey& survey);

// Models OpenRGB lists under the same ID (assets/reference/known-hardware.json, scripts/known_hardware.py). An ID never
// proves the model: several products can share one.
QStringList knownModels(const SurveyDevice& device);

// NotReached: a profile exists for a device without HID, but the last scan did not find it (driver missing, other
// operating system). KnownElsewhere: no profile, but the ID is in the reference list.
enum class AssistantFinding { Supported, NotReached, Untested, SettingOptIn, DynamicLighting, KnownElsewhere, Unknown };
struct AssistantClassification {
    AssistantFinding finding = AssistantFinding::Unknown;
    QString profileName;
    QStringList models; // KnownElsewhere only
};
// device == nullptr means "My motherboard lighting". detectable says whether the editor shows a loaded profile
// (LightingWindow::profileDetectable); optIn holds profiles that load only after a Settings opt-in; found holds the
// profile IDs of the last scan, the only proof for devices without HID (their IDs name a chip, not the lighting).
AssistantClassification classifyMissingDevice(const SurveyDevice* device, const HardwareSurvey& survey,
    const QVector<DeviceProfile>& loaded, const std::function<bool(const DeviceProfile&)>& detectable,
    const QVector<DeviceProfile>& optIn, const QSet<QString>& found = {});
// Devices worth an unasked notice: no usable profile covers their IDs, and an untested or opt-in profile or the reference
// list names them. Everything else (webcams, drives) stays silent. survey.interfaces is not needed.
QVector<SurveyDevice> noticeableDevices(const HardwareSurvey& survey, const QVector<DeviceProfile>& loaded,
    const std::function<bool(const DeviceProfile&)>& detectable, const QVector<DeviceProfile>& optIn, const QSet<QString>& found);
QString assistantFindingText(const AssistantClassification& classification, bool board);
// The report holds no device path, serial number, user or computer name. descriptors maps an interface
// index in device->interfaces (one per HID collection) to the report descriptor it returned.
QJsonObject assistantReport(const HardwareSurvey& survey, const SurveyDevice* device,
    const AssistantClassification& classification, const QMap<int, QByteArray>& descriptors);

class MissingDeviceAssistant : public QDialog {
public:
    MissingDeviceAssistant(HardwareSurvey survey, QVector<DeviceProfile> loaded,
        std::function<bool(const DeviceProfile&)> detectable, QVector<DeviceProfile> optIn, QWidget* parent = nullptr,
        QSet<QString> found = {});
    // Opens the choice page with this device selected (SurveyDevice::key()).
    void selectDevice(const QString& key);
    // Called only for the device the user picked, once per interface.
    std::function<QByteArray(const QString& path)> readDescriptor;
    // Shortcuts that end the assistant; set by the window.
    std::function<void()> openUntestedHardware, openSettings;
    // Tests replace it; the default asks with a save dialog. Empty = cancelled.
    std::function<QString(const QString& suggested)> chooseReportFile;
    QJsonObject report() const; // what Save writes: only the items still checked
private:
    void showPage(int page);
    void evaluate();
    void save();
    HardwareSurvey survey_;
    QVector<DeviceProfile> loaded_, optIn_;
    std::function<bool(const DeviceProfile&)> detectable_;
    QSet<QString> found_;
    QVector<SurveyDevice> candidates_;
    AssistantClassification classification_;
    QJsonObject full_;
    QStackedWidget* pages_;
    QListWidget *rail_, *devices_, *items_;
    QLabel *step_, *finding_;
    QPushButton *back_, *next_, *shortcut_;
    QPlainTextEdit* preview_;
};
