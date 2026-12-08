#pragma once

#include "components/ComponentCatalog.h"
#include <optional>
#include "EffectRenderer.h"
#include "ChannelAssignment.h"
#include <QColor>
#include <QImage>
#include <QJsonArray>
#include <QObject>
#include <QUndoStack>
#include <QUuid>
#include <functional>
#include <optional>
#include <limits>
#include <stdexcept>

enum class LayerBlend { Normal, Multiply, Screen, Overlay };
struct EffectLayer {
    QUuid id = QUuid::createUuid();
    QUuid parentId; // Null is a root source/group; children remain independently editable.
    bool container = false; // Explicit groups have no visual source of their own.
    QString name = "Static Color";
    QColor color = Qt::white;
    EffectKind effect = EffectKind::StaticColor;
    QColor secondaryColor = Qt::black;
    QVector<QColor> gradientColors; // Empty preserves legacy primary/secondary colors; source palettes support 2..16 stops.
    bool gradientFill = false;
    QPointF gradientStart{0,.5}, gradientEnd{1,.5}; // Normalized shape-local fill endpoints; geometry stays editable.
    QVector<double> gradientPositions; // Empty means evenly spaced, preserving schemas 1..10.
    QPointF center{320, 200};
    QSizeF extent{240, 240};
    double rotation = 0;
    int repetitions = 4;
    QImage image;
    bool imageFill = false; // Fit preserves the whole image; fill crops to the effect rectangle.
    double spin = 0, pulse = 0, hueShift = 0; // Degrees/second, cycles/second, degrees/second.
    double driftX = 0, driftY = 0, zoom = 0, warp = 0, breathe = 0, trails = 0, cycleRate = 0;
    double warpY = 0; // Vertical displacement; zero disables this axis independently.
    double particleCount = 80, particleSeed = 1, particleSpeed = 60, particleSize = 3;
    double particleGlow = 0; // Schema 27: soft light around each particle, canvas pixels; zero keeps the hard dots of older projects.
    double particleSpiral = 0; // Schema 28, Starfield: degrees a star turns between its start and the frame side (owner 2026-12-02).
    QVector<QColor> colorCycle{Qt::red, Qt::green, Qt::blue};
    QVector<double> colorCyclePositions; // Empty preserves evenly spaced timing from schemas 1..14.
    double patternSpeed=.25, patternWidth=.08, patternAmplitude=.25;
    double patternCells=12, fillOrder=0; // Integral grid size and Rows/Snake/Spiral order, validated before rendering.
    double patternSeed=1, patternSites=12, patternDistance=0;
    double patternDetail=4, patternHeight=.8; // Schema 17: seeded sites, distance metric and flame shaping.
    // Schema 22: independent spatial controls; defaults preserve the earlier procedural formulas.
    double patternFrequency=1, patternContrast=1, patternWarp=0, patternWavelength=1;
    double chaseSpeed=12, chaseLength=4, chaseReverse=0; // Addresses per second, lit addresses, and 0/1 direction.
    QRectF crop{0, 0, 1, 1}; // Normalized, non-destructive source-image selection.
    bool maskLinked = false;
    // Opt-in: procedural sources normally fill the whole canvas so rotation never shows edges.
    bool clipToFrame = false;
    bool allChannels = true;
    QVector<QUuid> channelTargets; // Empty with allChannels=false means no hardware target, not all.
    bool visible = true;
    bool locked = false; // Editing lock; rendering and hardware output remain active.
    int transparency = 0;
    LayerBlend blend = LayerBlend::Normal;
    // Unlinked masks stay in canvas coordinates; linked masks follow geometry/motion.
    QImage mask;
    bool maskEnabled = true;
};
struct ComponentPlacement {
    QUuid id = QUuid::createUuid();
    QString componentId;
    QPointF origin{80, 80};
    QSizeF scale{1, 1};
    double rotation = 0; // Degrees around the component origin, after scaling catalog coordinates.
    bool locked = false;
};
struct LightingState {
    QVector<ChannelAssignment> assignments;
    ComponentCatalog components; // Document-owned geometry participates in undo and portable saves.
    QVector<ComponentPlacement> placements;
    QVector<EffectLayer> layers; // Roots and their objects compose bottom to top; parentId defines ownership.
    // The user's own device names (owner 2026-12-07), key endpoint + '\n' + profileId. Saved as the optional root key
    // "deviceNames" without a schema bump: older hosts ignore it, and only the editor shows names.
    QMap<QString, QString> deviceNames;
};

class MissingComponents : public std::invalid_argument {
public:
    explicit MissingComponents(QStringList ids);
    const QStringList ids;
};

// Offline document only. Catalog geometry is never inferred as attached hardware.
class LightingDocument : public QObject {
    Q_OBJECT
public:
    explicit LightingDocument(ComponentCatalog catalog, QObject* parent = nullptr, QVector<DeviceProfile> profiles = {}, QString libraryPath = {});
    static QSize canvasSize() { return {640, 400}; }
    const ComponentCatalog& catalog() const { return state_.components; }
    const ComponentCatalog& installedCatalog() const { return initialCatalog_; }
    const LightingState& state() const { return state_; }
    const QVector<DeviceProfile>& profiles() const { return profiles_; }
    quint64 revision() const { return revision_; }
    QUndoStack* history() { return &history_; }
    void edit(const QString& label, const std::function<void(LightingState&)>& operation);
    // Live color sessions render immediately but enter history only on acceptance.
    void beginColorPreview();
    void finishColorPreview(bool accept);
    QUuid addLayer(EffectKind effect = EffectKind::StaticColor, const QUuid& parent = {});
    QUuid addPaintLayer(const QUuid& parent = {});
    QUuid addEmptyLayer(); // Creates a group; API name retained for existing integrations.
    QUuid addMultizoneLayer(); // One undoable group with four independently editable, masked sources.
    QUuid layerRoot(const QUuid& object) const;
    // Creation targets explicit groups; selecting a source never silently turns it into a group.
    QUuid creationParent(const QUuid& selection) const;
    QUuid importImage(const QString& fileName, const QUuid& parent = {});
    void defineComponent(const ComponentDefinition& component, bool replace = false);
    // True when state holds 256 definitions besides the shipped built-ins. The cap guards what projects and the
    // user's folder bring in (schema 7, "256 definitions per document"); built-ins are trusted files (2026-11-28).
    bool definitionLimitReached(const LightingState& state) const;
    // Isolates geometry for one placement; physical LED count and wire order stay unchanged.
    // Display layers (Component Editor) are replaced when given, otherwise kept.
    void setComponentGeometry(const QUuid& placement, const QVector<QPointF>& positions,
                              const std::optional<QVector<int>>& layers = std::nullopt);
    void importComponent(const QString& fileName);
    ComponentCatalog customComponents() const;
    bool hasComponentLibrary() const { return !libraryPath_.isEmpty(); }
    // The user component folder (plan 2026-11-27 Task 5); chosen at the first save, changed in Settings.
    QString componentLibrary() const { return libraryPath_; }
    void setComponentLibrary(const QString& folder) { libraryPath_ = folder; }
    QString registerComponent(const ComponentDefinition& definition);
    void applyComponentVariant(const QUuid& placement, const ComponentDefinition& definition);
    // Placements of the open document that reference the definition, in placement order.
    QVector<QUuid> componentUsers(const QString& id) const;
    // Removes a library entry; throws std::invalid_argument for built-ins or definitions the open document uses.
    void removeCustomComponent(const QString& id);
    // Library files that are placement copies (instance.* / restored.* of earlier builds, or a variant with a
    // baseId), sorted. A copy the open document uses is left out while the document is unsaved: until it is
    // saved, the project still needs the file (plan 2026-11-28 Task 3).
    QStringList placementCopiesInLibrary() const;
    QStringList placementCopies(const ComponentCatalog& library) const; // the same rule for any reading of the folder
    // Deletes the files of those copies (only IDs placementCopiesInLibrary() lists); the document keeps its own
    // definitions. Returns the number of files deleted.
    int removePlacementCopies(const QStringList& ids);
    // Overwrites the library entry with the same ID (no variant fork). The open document's copy changes in
    // one undoable edit; nothing is written when channel validation fails.
    void updateCustomComponent(const ComponentDefinition& definition);
    // Registers a copy under "custom.<slug>.<8 hex>" and returns the new ID.
    QString saveComponentCopy(const ComponentDefinition& definition);
    QUuid duplicateComponent(const QUuid& placement);
    // A device that is gone for good: its assignments and everything attached to them, as one undo step.
    void removeDevice(const QString& endpoint, const QString& profileId);
    // Same product at another endpoint (other USB port, replaced unit): layout, order and clocks move over, whatever
    // discovery had set up at the new endpoint is replaced (owner concept 2026-11-30). False: no such setup, nothing changed.
    bool reassignDevice(const QString& endpoint, const QString& target, const QString& profileId);
    // Own name for a device, one undo step; an empty name restores the profile name. At most 64 characters.
    void renameDevice(const QString& endpoint, const QString& profileId, const QString& name);
    void removeComponents(const QSet<QUuid>& placements);
    void moveComponent(const QUuid& placement, ChannelAssignment destination);
    int availableAddresses(const ChannelAssignment& assignment) const;
    QUuid addComponent(const QString& componentId);
    QString componentName(const ComponentPlacement& placement) const;
    QVector<QPointF> componentPoints(const ComponentPlacement& placement) const;
    // Layout grows around physical LEDs; the effect raster is mapped over these same bounds for output.
    QRectF layoutBounds(const QVector<ComponentPlacement>* placements = nullptr) const;
    // Per-instance wire order, opaque RGB over black; optional placement previews never mutate undo history.
    QMap<QUuid, QVector<QColor>> sampleComponents(const QImage& frame, const QVector<ComponentPlacement>* placements = nullptr) const;
    void assignChannel(const ChannelAssignment& assignment);
    // Output without a canvas raster; shares address mapping and channel rules with frame sampling.
    QMap<QUuid, QVector<QColor>> sampleChannels(double seconds, const QVector<ComponentPlacement>* placements = nullptr) const;
    QMap<QUuid, QVector<QColor>> sampleChannels(const QImage& frame, double seconds = 0, const QVector<ComponentPlacement>* placements = nullptr) const;
    // Colors each component shows in Layout, derived from the channel output: components sharing
    // output positions show the shared colors, native channels their first firmware color.
    // channelFrame: global composition for default-clock channels when frame shows one selected channel.
    // Without a frame: connected parts only, a loose one stays black.
    QMap<QUuid, QVector<QColor>> previewComponentColors(double seconds) const;
    // Colors of a state that is not committed (a canvas gesture); no history entry, no changed().
    QMap<QUuid, QVector<QColor>> previewComponentColors(double seconds, const LightingState& state) const;
    QMap<QUuid, QVector<QColor>> previewComponentColors(const QImage& frame, double seconds = 0, const QVector<ComponentPlacement>* placements = nullptr, const QImage* channelFrame = nullptr) const;
    // Zero-based output position of each software-assigned component's first LED in its chain.
    QMap<QUuid, int> componentLedOffsets() const;
    // Identify overlays only the selected addresses, including every component sharing them.
    // Transient: not in undo history, revision or saved files.
    void setIdentifyPlacement(const QUuid& placement);
    QUuid identifyPlacement() const { return identify_; }
    bool hasSoftwareChannel(const QUuid& placement) const;
    // Output positions a channel occupies: shared outputs count once, serial chains add up.
    int outputLedsUsed(const ChannelAssignment& assignment) const;
    // Placement -> short Layout badge: "Same as #2" / "LEDs 1-6 same as ..." for components repeating
    // another component's colors, "Color source" for the component they repeat.
    QMap<QUuid, QString> sharedColorNotes(bool chips = false) const;
    double channelTime(const QUuid& assignment, double seconds) const;
    QImage renderForChannel(const QUuid& assignment, double seconds) const;
    QImage render(double seconds = 0) const;
    static QImage render(const LightingState& state, double seconds = 0, const QUuid& channel = {});
    static QImage whiteMask();
    // state: write this state instead of the document's (the service streams an uncommitted drag);
    // such a save never marks the document clean.
    void save(const QString& fileName, bool markClean = true, const LightingState* state = nullptr, QJsonArray* playbackDefinitions = nullptr);
    void load(const QString& fileName, const QJsonArray& playbackDefinitions = {});
    void saveCustomEffect(const QUuid& selection, const QString& fileName);
    QUuid insertCustomEffect(const QString& fileName);
    static EffectLayer effectDefaults(EffectKind effect);
    static void paintMask(QImage& mask, QPointF from, QPointF to,
        double radius, double hardness, double opacity, int gray);
    static void gradientMask(QImage& mask, QPointF from, QPointF to);
signals:
    void changed();
private:
    QMap<QUuid, QVector<QColor>> componentColors(QMap<QUuid, QVector<QColor>> sampled, const QMap<QUuid, QVector<QColor>>& channels) const;
    QMap<QUuid, QVector<QColor>> sampleChannelsImpl(const QImage& frame, double seconds, const QVector<ComponentPlacement>* placements, bool pointPath) const;
    QImage cachedRender(double seconds, const QUuid& channel) const;
    mutable QMap<QString,QImage> frameCache_;
    mutable quint64 frameRevision_ = std::numeric_limits<quint64>::max();
    mutable double frameSeconds_ = -1;
    QVector<QColor> sampleComponent(const ComponentPlacement& placement, const QImage& premultiplied, const QRectF& bounds) const;
    const QVector<DeviceProfile> profiles_;
    const ComponentCatalog initialCatalog_;
    QString libraryPath_;
    LightingState state_;
    std::optional<LightingState> colorPreviewBefore_;
    QUuid identify_;
    QUndoStack history_;
    quint64 revision_ = 0; // Session-only monotonic invalidation for confirmed output snapshots.
    mutable quint64 nameRevision_ = std::numeric_limits<quint64>::max();
    mutable QMap<QUuid,QString> componentNames_;
};
