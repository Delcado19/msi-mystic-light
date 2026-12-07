#pragma once

#include "GpuComposer.h"
#include "LightingDocument.h"
#include <QWidget>
#include <optional>
#include <QElapsedTimer>
#include <QSet>

class QPushButton;
class QToolButton;
class QAction;
class QPainter;
class QScrollBar;
class QTimer;
class QMenu;
class GpuSurface;
class LightingCanvas : public QWidget {
    Q_OBJECT
public:
    enum class Context { Layout, Effects };
    enum class Tool { Move, Pencil, Line, Rectangle, Ellipse, Gradient, Fill, Eraser, Pan };
    Tool tool() const { return drawingTool_; }
    void setTool(Tool tool) { cancelGesture(); drawingTool_=tool; updateCursor(); update(); }
    void setGradientStops(QVector<QColor> colors,QVector<double> positions) { gradientColors_=std::move(colors); gradientPositions_=std::move(positions); }
    void setDrawing(QColor color,double width,bool filled) { drawColor_=color; drawWidth_=width; filled_=filled; }
    void setPreviewOnly();
    void setShowLabels(bool show) { showLabels_=show; update(); }
    bool showLabels() const { return showLabels_; }
    void setLabelsAction(QAction* action);
    enum class MaskTool { Brush, Gradient };
    LightingCanvas(LightingDocument& document, Context context, QWidget* parent = nullptr);
    Context context() const { return context_; }
    void setEditorView(bool effects, bool components);
    void copyCamera(const LightingCanvas& source, std::optional<QPoint> globalAnchor = {});
    QUuid selection() const { return selected_; }
    void select(const QUuid& id);
    void selectMany(const QSet<QUuid>& ids, const QUuid& primary = {});
    QSet<QUuid> selections() const;
    // selections() skips locked objects; Unlock still needs to know a locked one is selected.
    bool selectionHasLocked() const;
    void alignSelection(const QString& alignment);
    void duplicateSelection();
    void deleteSelection();
    void lockSelection(bool locked);
    void setSmartGuides(bool enabled) { smartGuides_=enabled;guides_.clear();update(); }
    void setActiveLayer(const QUuid& id) { activeLayer_=id; }
    QVector<ComponentPlacement> previewPlacements() const;
    // Placements whose controller the last scan did not find: hidden (or dimmed) and not selectable.
    // Display only; the document, previews and output keep them (owner request 2026-11-24).
    void setDisconnectedPlacements(QSet<QUuid> ids, bool dim);
    // False for locked or disconnected objects; the window uses it for its precision fields too.
    bool editable(const QUuid& id) const;
    void setMaskTarget(bool enabled);
    void setMaskTool(MaskTool tool) { cancelGesture(); tool_ = tool; }
    void setBrush(double radius, double hardness, double opacity, int gray);
    void setShowMask(bool show) { showMask_ = show; update(); }
    void setCropTool(bool enabled) { cancelGesture(); cropTool_ = enabled; updateCursor(); update(); }
    // componentSeconds: global time for component colors when seconds is a channel-local time (< 0 = seconds).
    void setPreviewFrame(const QImage& frame, double seconds, const QUuid& channel = {}, double componentSeconds = -1);
    // Draws effects and LEDs with the graphics card (File > Settings).
    void enableGpu();
    // True when the graphics card can show this time without a picture. Otherwise setPreviewFrame(), which still lets it
    // draw picture and LEDs.
    bool showGpuFrame(double seconds);
    bool gpuActive() const { return gpuActive_; }
    qint64 framesDrawn() const;
    qint64 drawingNanoseconds() const;
    void fitToView();
    // Non-finite/non-positive factors leave the view unchanged; valid zoom clamps to .001..4.
    void zoomBy(double factor);
    void gridChanged() { cancelGesture(); update(); }
    // Pixels per second at the outer edge; bounded to keep malformed settings harmless.
    void setAutoScrollSpeed(double pixelsPerSecond);
    QRectF contentRect() const;
    QPointF viewportPoint(QPointF canvas) const;
    QPointF canvasPoint(QPointF viewport) const;
    // The uncommitted gesture result (drag, transform, stroke), which reaches the document only on
    // release; the service streams it so the lights follow a drag (owner review 2026-11-18).
    std::optional<LightingState> workingState() const;
signals:
    void workingStateChanged();
    void selectionChanged();
    void layoutPreviewChanged();
    void effectGestureStarted();
    void gestureEnded();
    void maskEditingRequested();
    void editingError(const QString& message);
    void addRequested();
    void fullscreenRequested();
    void contextMenuRequested(QMenu* menu, bool onObject);
protected:
    void resizeEvent(QResizeEvent*) override;
    void paintEvent(QPaintEvent*) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void keyReleaseEvent(QKeyEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void hideEvent(QHideEvent*) override;
    void focusOutEvent(QFocusEvent*) override;
private:
    // With the GPU the picture lies between two painted parts: background below, everything else on a transparent overlay.
    enum class Part { Everything, Background, Foreground };
    void paintCanvas(QPainter& painter, Part part);
    bool gpuUsable() const;
    void presentGpu(QVector<GpuEffect> layers, const QImage& picture);
    void placeGpuMinimap();
    void updateGpuLeds();
    void paintGpuForeground();
    QRectF gpuWorld() const;
    void placeGpuSurface();
    GpuComposer::View gpuView() const;
    GpuSurface* gpu_=nullptr;
    GpuSurface* gpuMinimap_=nullptr; // the same layers once more, in the overview
    QWidget* gpuOverlay_=nullptr;
    bool gpuActive_=false, renderedStale_=false;
    QPixmap gpuForeground_;
    // Filled while the foreground is painted: which LED each GPU shape shows. Null while the processor draws the LEDs.
    struct LedSource { QUuid placement; int address; bool dimmed; };
    struct LedCollector { QVector<GpuLed> leds; QVector<LedSource> sources; QPainter* numbers=nullptr; };
    LedCollector* collector_=nullptr;
    QVector<LedSource> ledSources_;
    qint64 paintFrames_=0, paintNanoseconds_=0, gpuBase_=0;
    bool selectedPlacement(const QUuid& id) const;
    bool visibleChain(const ChannelAssignment& assignment) const;
    QRectF groupBounds(const ChannelAssignment& assignment) const;
    QRectF groupLabel(const ChannelAssignment& assignment) const;
    QRectF selectionBounds() const;
    // Housing plus pad canvas units, turned with the placement: top-left, top-right, bottom-right, bottom-left.
    QPolygonF housingFrame(const ComponentPlacement& placement, double pad) const;
    QPolygonF selectionFrame() const;
    // Corner grips in selectionFrame() order, then the rotation grip; empty without an editable selection.
    QVector<QPointF> gripPoints() const;
    int gripAt(QPointF point) const;
    int gripAt(QPointF point,const QVector<QPointF>& points) const;
    QRectF sharedChip(const ComponentPlacement& placement, const QString& text) const;
    bool rotationBelow() const;
    QPair<QPointF,QPointF> rotationHandle() const;
    QPair<QPointF,QPointF> effectRotationGrip(const QTransform& transform,double height) const;
    QPair<QPointF,QPointF> groupRotationGrip(const QRectF& bounds) const;
    bool gripReachable(QPointF point) const;
    QRectF componentBounds(const ComponentPlacement& placement) const;
    QRectF componentLabel(const ComponentPlacement& placement) const;
    QString componentLabelText(const ComponentPlacement& placement) const;
    QFont componentLabelFont() const;
    ComponentPlacement previewPlacement(ComponentPlacement placement) const;
    void cancelGesture();
    bool selectedHandleAt(QPointF point) const;
    void updateCursor(bool hover = false);
    bool beginCrop(QPointF point);
    void updateCrop(QPointF point);
    void applyCrop();
    void beginDrawing(QPointF point);
    void selectAt(QPointF point);
    QVector<QUuid> hitsAt(QPointF point) const;
    bool disconnectedObject(const QUuid& id) const;
    bool hiddenPlacement(const QUuid& id) const { return !dimDisconnected_ && disconnected_.contains(id); }
    QSet<QUuid> disconnected_;
    bool dimDisconnected_=false;
    QRectF effectBounds(const EffectLayer& layer) const;
    EffectLayer transformedSelection(const EffectLayer& layer) const;
    void updateDrawing(QPointF point);
    QPointF paintPoint(QPointF point) const;
    void updateEffectGesture(QPointF point);
    QPointF offset() const;
    QSizeF displayScale() const;
    QVector<QPointF> componentPoints(const ComponentPlacement& placement) const;
    LightingDocument& document_;
    Context context_;
    QImage rendered_, workingMask_;
    QPushButton* emptyAction_;
    QPushButton* fullscreen_;
    QToolButton* labelsButton_ = nullptr;
    void positionHeaderControls();
    QScrollBar *horizontalScroll_, *verticalScroll_;
    void syncScrollbars();
    QSizeF scrollUnits_{1,1};
    QTimer* autoScroll_;
    QElapsedTimer autoScrollClock_;
    QPointF pointer_, layoutAnchor_;
    Qt::KeyboardModifiers pointerModifiers_{};
    double autoScrollSpeed_=720;
    void scrollAtEdge();
    void paintMinimap(QPainter& painter);
    // working: uncommitted Effects state (drag, mask stroke) whose colors the components must show.
    void paintComponents(QPainter& painter, const QImage& frame, const QRectF& world, const LightingState* working = nullptr);
    QRectF navigationBounds() const;
    QRectF minimapRect() const;
    QRectF minimapImage() const; // the canvas picture inside it
    QPointF minimapPoint(QPointF point, const QRectF& world) const; // world: navigationBounds()
    void navigateMinimap(QPointF position);
    bool navigating_=false;
    bool pendingDrawing_=false, createdObject_=false, spaceHeld_=false;
    bool marquee_=false, additiveMarquee_=false;
    bool deferredHit_=false;
    QSet<QUuid> selectedIds_, marqueeBefore_;
    QVector<QLineF> guides_;
    bool autoFit_ = true, previewOnly_=false, drawing_=false, filled_=true;
    bool showLabels_=false;
    bool showEffects_=true, showComponents_=true;
    bool smartGuides_=false;
    Tool drawingTool_=Tool::Move;
    QVector<QColor> gradientColors_; QVector<double> gradientPositions_;
    QColor drawColor_=Qt::white;
    double drawWidth_=6;
    QImage drawingBase_, fillReference_;
    QRectF previewBounds_{0,0,640,400};
    QUuid selected_, previewChannel_, activeLayer_;
    bool maskTarget_ = false, showMask_ = false, dragging_ = false, panning_ = false;
    MaskTool tool_ = MaskTool::Brush;
    QPointF start_, last_, origin_, pan_;
    double zoom_ = 1, radius_ = 30, hardness_ = 0.3, opacity_ = 1;
    double seconds_ = 0, gestureSeconds_ = 0, componentSeconds_ = -1;
    bool cropTool_ = false, cropDragging_=false;
    std::optional<EffectLayer> cropBase_;
    QRectF cropRect_, cropDragRect_, cropLimit_;
    QPointF cropStart_;
    int cropGrip_=0;
    double cropSeconds_=0;
    int handle_ = 0;
    QPolygonF layoutFrame_;
    bool rotationBelow_=false;
    double layoutScale_=1, layoutRotation_=0;
    std::optional<EffectLayer> originalEffect_, workingEffect_;
    int gray_ = 0;
    bool snapGesture_ = false;
};
