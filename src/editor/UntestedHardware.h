#pragma once
#include "modules/DeviceProfile.h"
#include <QDialog>
#include <QSet>
#include <functional>
class QComboBox;
class QLineEdit;
class QListWidget;

// File > Untested hardware (owner decision 2026-12-03): profiles marked "untested" were never checked on real
// hardware. The editor detects such a device only after the user enables it here and confirms a warning.
// The dialog only stores the choice; it never opens, discovers or writes hardware.
inline constexpr auto untestedHardwareSetting = "devices/untestedEnabled";

// Manufacturer, model and category shown for a profile. Works without a board model too: controller
// profiles that match on manufacturer and USB ID alone (the approved ASUS path) show as "Controllers".
QString profileManufacturer(const DeviceProfile& profile);
QString profileModel(const DeviceProfile& profile);
QString profileCategory(const DeviceProfile& profile);

class UntestedHardwareDialog : public QDialog {
public:
    UntestedHardwareDialog(const QVector<DeviceProfile>& profiles, const QSet<QString>& enabled, QWidget* parent = nullptr);
    QSet<QString> enabled() const;
    // Asked with the newly enabled profile names before the dialog accepts; false keeps it open.
    // Tests replace it; the default is the warning message box.
    std::function<bool(const QStringList&)> confirm;
    void accept() override;
private:
    void filter();
    QVector<DeviceProfile> profiles_;
    QSet<QString> initial_;
    QComboBox *category_, *manufacturer_;
    QLineEdit* search_;
    QListWidget* list_;
};
