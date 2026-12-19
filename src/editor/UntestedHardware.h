#pragma once
#include "modules/DeviceProfile.h"
#include <QDialog>
#include <QSet>
#include <functional>
class QComboBox;
class QLineEdit;
class QListWidget;

// File > Untested hardware (owner decision 2026-12-03): profiles marked "untested" were never checked on real
// hardware. The editor detects such a device only after the user enables it here and confirms two warnings.
// The dialog only stores the choice; it never opens, discovers or writes hardware.
inline constexpr auto untestedHardwareSetting = "devices/untestedEnabled";

// Manufacturer, model and category shown for a profile. A board profile names the
// board model or at least the board manufacturer (msi.mystic185: the USB product ID is the board's MS number).
QString profileManufacturer(const DeviceProfile& profile);
QString profileModel(const DeviceProfile& profile);
QString profileCategory(const DeviceProfile& profile);

class UntestedHardwareDialog : public QDialog {
public:
    UntestedHardwareDialog(const QVector<DeviceProfile>& profiles, const QSet<QString>& enabled, QWidget* parent = nullptr);
    QSet<QString> enabled() const;
    // Asked with the newly enabled profile names before the dialog accepts; false keeps it open.
    // Both must agree, confirmAgain second. Tests replace them; the defaults are the two warning message boxes.
    std::function<bool(const QStringList&)> confirm, confirmAgain;
    void accept() override;
private:
    void filter();
    QVector<DeviceProfile> profiles_;
    QSet<QString> initial_;
    QComboBox *category_, *manufacturer_;
    QLineEdit* search_;
    QListWidget* list_;
};
