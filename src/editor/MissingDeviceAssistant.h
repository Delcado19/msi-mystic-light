#pragma once
#include "modules/DeviceProfile.h"
#include <QDialog>
#include <QJsonObject>
#include <functional>
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;

// Missing-hardware assistant, stage 0 "Check" (docs/ANALYSIS_ASSISTANT_PLAN.md, owner GO 2026-12-06).
// It receives plain data through std::function members and holds no IHidDevice, so it cannot send anything to
// hardware. Tools (USBPcap) and recording are later stages and not built.

// What Windows reports; read in main.cpp without opening any device.
struct SurveyInterface {
    quint16 vendorId = 0, productId = 0;
    int usagePage = -1, usage = -1, interfaceNumber = -1;
    QString manufacturer, product, path;
};
struct HardwareSurvey {
    QString boardManufacturer, boardModel, biosVendor, biosVersion;
    QVector<SurveyInterface> interfaces;
};
// One row per USB device (vendor and product ID), every HID device Windows lists. No usage-page filter: lighting
// can sit on a standard collection (Razer Basilisk V3 on consumer page 0x0C was missing, owner report 2026-12-06).
struct SurveyDevice {
    quint16 vendorId = 0, productId = 0;
    QString name;
    QVector<SurveyInterface> interfaces;
};
QVector<SurveyDevice> surveyDevices(const HardwareSurvey& survey);

enum class AssistantFinding { Supported, Untested, SettingOptIn, DynamicLighting, Unknown };
struct AssistantClassification {
    AssistantFinding finding = AssistantFinding::Unknown;
    QString profileName;
};
// device == nullptr means "My motherboard lighting". detectable says whether the editor shows a loaded profile
// (LightingWindow::profileDetectable); optIn holds profiles that load only after a Settings opt-in.
AssistantClassification classifyMissingDevice(const SurveyDevice* device, const HardwareSurvey& survey,
    const QVector<DeviceProfile>& loaded, const std::function<bool(const DeviceProfile&)>& detectable,
    const QVector<DeviceProfile>& optIn);
QString assistantFindingText(const AssistantClassification& classification, bool board);
// The report holds no device path, serial number, user or computer name. descriptors maps an interface
// index in device->interfaces (one per HID collection) to the report descriptor it returned.
QJsonObject assistantReport(const HardwareSurvey& survey, const SurveyDevice* device,
    const AssistantClassification& classification, const QMap<int, QByteArray>& descriptors);

class MissingDeviceAssistant : public QDialog {
public:
    MissingDeviceAssistant(HardwareSurvey survey, QVector<DeviceProfile> loaded,
        std::function<bool(const DeviceProfile&)> detectable, QVector<DeviceProfile> optIn, QWidget* parent = nullptr);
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
    QVector<SurveyDevice> candidates_;
    AssistantClassification classification_;
    QJsonObject full_;
    QStackedWidget* pages_;
    QListWidget *rail_, *devices_, *items_;
    QLabel *step_, *finding_;
    QPushButton *back_, *next_, *shortcut_;
    QPlainTextEdit* preview_;
};
