#pragma once
class QTimer;

#include "LightingCanvas.h"
#include "discovery/HardwareDiscovery.h"
#include "MissingDeviceAssistant.h"
#include <QMainWindow>
#include <QUndoGroup>
#include <QElapsedTimer>
#include <QVariantMap>

class QTreeWidget;
class QFileSystemWatcher;
class QTreeWidgetItem;
class QComboBox;
class QSlider;
class QCheckBox;
class QPushButton;
class QTabWidget;
class QDoubleSpinBox;
class QSpinBox;
class QLineEdit;
class QListWidget;
class QLabel;
class QStackedWidget;
class QVBoxLayout;
class QMenu;
class ColorEditor;
class ColorListEditor;

class ComponentEditorPage;
class LightingWindow : public QMainWindow {
    Q_OBJECT
public:
    // A USB device arrived or left (WM_DEVICECHANGE). Rescans once 1.5 s after the last call, and only once a
    // scan has run, so offline planning stays as it is (owner report 2026-11-28: an unplugged keyboard stayed
    // on the canvas until "Scan hardware").
    void hardwareChanged();
    LightingWindow(ComponentCatalog catalog,
        std::function<QVector<ProfileCandidate>()> scan, QWidget* parent = nullptr, QVector<DeviceProfile> profiles = {}, bool automaticDiscovery = true, QString libraryPath = {});
    ~LightingWindow() override;
    LightingDocument& document() { return document_; }
    QVariantMap workspacePanelPreferences() const;
    void restoreWorkspacePanelPreferences(const QVariantMap& panels);
    double previewSeconds() const;
    QVector<ComponentPlacement> previewPlacements() const { return layoutCanvas_->previewPlacements(); }
    const QVector<ProfileCandidate>& discoveredHardware() const { return discovered_; }
    void setOutputState(const QString& state);
    // Output state per connector (Running, Paused, Stopped, ...), shown in the Devices list where the user chooses the
    // device (owner report 2026-11-30). Key: endpoint, profile and channel, separated by line breaks. details: optional
    // error or hint per key, shown as the state's tooltip (the output lists beside it were removed 2026-12-08).
    void setOutputStates(const QMap<QString,QString>& states, const QMap<QString,QString>& details = {});
    const QMap<QString,QString>& outputStates() const { return outputStates_; }
    // Shows "Connecting" at once on the given outputs (all stopped ones when empty) instead of waiting 1-3 s for the first
    // state report, which looked like nothing happened (owner 2026-12-08). Ends with the first report that differs from the
    // state at the click, or after 10 s with a status bar note.
    void markConnecting(const QStringList& keys = {});
    // The one name a device carries everywhere: the user's own name, else the profile name with " #n" among identical
    // devices (ordered by endpoint).
    QString deviceName(const QString& profileId, const QString& endpoint) const;
    // More > Rename device... asks through this; tests answer without a dialog. nullopt: cancelled, empty: profile name.
    std::function<std::optional<QString>(const QString& current)> askDeviceName;
    void installOutputPanel(QWidget* panel);
    void restoreLegacyHardware(const QString& path);
    QString projectFile() const { return fileName_; }
    void loadProject(const QString& path, bool recovered = false, const QString& original = {}, const QJsonArray& playbackDefinitions = {});
    void saveProject(const QString& path);
    const QImage& previewFrame() const { return previewFrame_; }
    // False when nobody reads previewFrame() (the service owns output): then it is only rendered for a visible canvas.
    // On Devices that leaves the LED colors, 2 ms instead of 25 ms per frame (measured 2026-11-30).
    void setPreviewFrameNeeded(bool needed) { previewFrameNeeded_=needed; }
    // False beside the installed service: it renders the lights itself, so a minimized editor only keeps
    // its clock and repaints once on restore. Portable output needs the frames, so the default is true.
    void setRenderWhenMinimized(bool render) { renderWhenMinimized_ = render; }
    // User component folder (plan 2026-11-27 Task 5). Empty until the first save of an own component asks
    // for it (or at startup when an old custom-components.json has to be migrated).
    QString componentFolder() const;
    static QString defaultComponentFolder();
    // Documents/Lighting Studio, created on first use: where Open and Save As start (owner 2026-11-29).
    static QString defaultProjectFolder();
    // Moves existing component files when confirmMoveComponents agrees, stores the path in QSettings
    // (components/userFolder), watches the folder and reports unreadable files in the status bar.
    bool setComponentFolder(const QString& folder);
    // Asks for the folder when none is set; false when the user cancels.
    bool ensureComponentFolder();
    void setLegacyComponentLibrary(const QString& file) { legacyLibrary_ = file; }
    // Dialog hooks; tests replace them to answer without modal dialogs.
    std::function<QString(const QString& suggested)> chooseComponentFolder;
    std::function<bool(const QString& text)> confirmMoveComponents;
    // Missing-hardware assistant (Devices > Missing a device?). main.cpp supplies what Windows reports and a
    // descriptor reader; the editor itself never opens HID devices. optInProfiles: profiles that load only after
    // a Settings opt-in (AJAZZ AK35I V4), so the assistant can point there instead of saying "unknown".
    std::function<HardwareSurvey()> hardwareSurvey;
    // The same without HID interfaces, for the notice after every scan: only system lists, no HID device is asked for its name.
    std::function<HardwareSurvey()> hardwareInventory;
    std::function<QByteArray(const QString& path)> readReportDescriptor;
    QVector<DeviceProfile> optInProfiles;
    // Whether Devices shows a device of this profile: untested ones only after opt-in or project use.
    bool profileDetectable(const DeviceProfile& profile) const;
signals:
    void previewFrameChanged(const QImage& frame);
    void identifyRequested(const QUuid& placement); // ServicePanel forwards it to the installed service.
    void hardwareDiscovered();
    void closing();
    void projectLoading();
    void outputRequested();
    // The Devices action bar (one list, one bar, owner 2026-12-07); the installed output panel carries them out.
    // keys use the setOutputStates() format.
    void pauseRequested(const QStringList& keys, bool paused);
    void retryRequested(const QString& endpoint);
protected:
    void closeEvent(QCloseEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void changeEvent(QEvent*) override;
    bool eventFilter(QObject*,QEvent*) override;
private:
    void refresh();
    void scanHeaders();
    // Scan results the editor may show: drops untested devices the user has not enabled (owner 2026-12-03).
    QVector<ProfileCandidate> detectable(QVector<ProfileCandidate> candidates) const;
    void openMissingDeviceAssistant(const QString& preselect = {});
    // Shows or hides the Devices notice about hardware without a usable profile; true when it names something new.
    bool updateUnknownHardware();
    QSet<QString> discoveredProfiles() const;
    QStringList unknownHardware_; // SurveyDevice::key() of the devices the notice names
    void refreshHeader();
    QString offlineProfile_;
    void addHeaderComponents(const QString& preselect = {});
    ComponentEditorPage* componentPage();
    // False when the user cancels leaving a Component Editor page with unsaved edits.
    bool leaveComponentPage();
    ChannelAssignment selectedHeaderAssignment() const;
    ChannelAssignment connectorAssignment(const QVariantMap& connector) const;
    void moveComponentToConnector(const QUuid& id, ChannelAssignment connector);
    std::function<QVector<ProfileCandidate>()> scan_;
    QTimer* rescan_ = nullptr;
    bool scanned_ = false;
    QFileSystemWatcher* componentWatcher_ = nullptr;
    void watchComponentFolder();
    QString legacyLibrary_;
    void reportComponentIssues();
    // First folder: migrates the old custom-components.json, then switches (setting stays empty on failure).
    bool adoptComponentFolder(const QString& folder);
    // Stores the setting first (false if it cannot be saved), then points the library and watcher at folder.
    bool switchComponentFolder(const QString& folder);
    QVector<ProfileCandidate> discovered_;
    QVariantMap selectedHeader_;
    QLabel *headerTitle_, *headerSummary_;
    void refreshProperties();
    void refreshToolOptions();
    void updatePreview();
    void flashComponent(const QUuid& placement);
    quint64 identifyGeneration_ = 0; // Newest identify flash; older expiry timers do nothing.
    void refreshPlacement();
    void showConnectorState(QTreeWidgetItem* connector);
    QMap<QString,QString> outputStates_, outputDetails_;
    QHash<QString,QPair<qint64,QString>> connecting_; // output key -> {deadline in ms since epoch, state at the click}
    QTimer* pulse_ = nullptr;
    int pulsePhase_ = 0;
    bool notConnectedExpanded_ = false; // the "Not connected" branch stays closed unless the user opened it
    void pulseConnecting();
    void updateDeviceBar();
    QStringList selectedOutputKeys() const;
    void fillDeviceMenu(QMenu* menu);
    bool previewFrameNeeded_=true,frameStale_=false;
    void syncSelectionTrees();
    void updateWorkspacePanels();
    // Current tab, or 2 (no canvas, like Devices) while a full-window page such as the Component Editor is open.
    int workspaceIndex() const;
    void cyclePanelFocus(bool backwards);
    void moveSelectedLayer(int direction);
    void setLabelsHeld(bool held);
    void removeSelectedComponents();
    void updateMotion(const QString& label,const std::function<void(EffectLayer&)>& operation);
    void updateLayer(const QString& label, const std::function<void(EffectLayer&)>& operation);
    bool saveDocument();
    void refreshProjectName();
    bool confirmDiscard();
    LightingDocument document_;
    QImage previewFrame_;
    LightingCanvas *layoutCanvas_, *effectsCanvas_, *hardwarePreview_;
    QTabWidget* tabs_;
    QStackedWidget* applicationPages_=nullptr;
    // Edit > Undo/Redo and the toolbar act on the visible page: the project, or the Component Editor's
    // draft (owner review 2026-11-26: Undo after a shape did nothing there and undid the project instead).
    QUndoGroup* undoGroup_=nullptr;
    QVBoxLayout* deviceOutput_;
    QVBoxLayout* deviceColumn_; // Devices list column; the output panel (Resume all / Stop all) is its footer
    QTreeWidget* layers_=nullptr;
    QTreeWidget* components_=nullptr;
    QTabWidget* inspectorTabs_;
    QLabel* inspectorTitle_;
    QComboBox *blend_;
    ComponentEditorPage* componentPage_ = nullptr;
    QComboBox* previewChannel_;
    QCheckBox* allChannels_;
    QListWidget* channelTargets_;
    ColorEditor *secondaryColor_, *sourceColor_;
    ColorListEditor* gradientColors_;
    QWidget* geometryControls_;
    QVector<QDoubleSpinBox*> geometry_;
    QVector<QDoubleSpinBox*> placementControls_;
    QDoubleSpinBox* repetitions_;
    QSlider* transparency_;
    ColorEditor* color_;
    QColor foreground_=Qt::white;
    QPushButton *effectTarget_;
    QCheckBox* maskEnabled_;
    QComboBox* imageFit_;
    QWidget* animationControls_;
    QVector<QDoubleSpinBox*> animation_;
    QPushButton* playing_;
    QDoubleSpinBox* previewTime_;
    QVector<QDoubleSpinBox*> advanced_, crop_;
    QWidget* cropControls_;
    ColorListEditor* colorCycle_;
    QCheckBox* maskLinked_;
    QElapsedTimer previewClock_;
    qint64 previewNanoseconds_=0; // time spent in updatePreview(), for the performance readout
    double playbackStart_ = 0;
    bool renderWhenMinimized_ = true, previewStale_ = false;
    QUuid selectedLayer_, activeLayer_;
    bool editingMask_ = false;
    bool labelsHeld_=false;
    bool compactWorkspace_=false, navigatorShown_=true, inspectorShown_=true, inspectorBeforeCompact_=true, adjustingPanels_=false;
    QString fileName_;
};

// Project files always end in ".lighting.json" (owner decision 2026-11-19): the open dialog filters on it
// and the uninstaller backs up only *.json. A trailing ".json" is replaced; any other name gets the suffix.
QString withProjectSuffix(const QString& path);
