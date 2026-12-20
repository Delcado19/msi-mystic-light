#pragma once
#include "ComponentDraft.h"
#include <QGraphicsView>
#include <optional>

// Wiring path runs (owner request 2026-11-25): one entry per edge between consecutive points, the run
// index (>= 0) or -1 for a jump. A jump changes layer or is longer than 2.5x the median edge
// (length jumps need at least 3 edges).
QVector<int> pathRuns(const QVector<QPointF>& points, const QVector<int>& layers);
// Rings of a draft for the wiring overlay (owner critique 2026-11-28), as rows. Without shared addresses
// there is one ring in address order; with them, the stored order starts a new ring wherever the address
// does not continue (Glacier: three fans 1-6 and the pump 1-8). Non-physical slots are left out.
QVector<QVector<int>> wiringRings(const ComponentDraft& draft);

// Component Editor drawing surface. It never owns undo state: every finished gesture is reported once
// through draftEdited(), and the page decides whether to accept it (setDraft) and record it.
class ComponentCanvas : public QGraphicsView {
    Q_OBJECT
public:
    enum class Tool { Select, Wire };
    static constexpr double unit = 24; // scene pixels per component unit at 100 % zoom
    explicit ComponentCanvas(QWidget* parent = nullptr);
    ~ComponentCanvas() override;
    void setDraft(const ComponentDraft& draft); // redraw only, no signal
    const ComponentDraft& draft() const { return draft_; }
    void setTool(Tool tool);
    Tool tool() const { return tool_; }
    void setLocked(bool countAndWiringLocked); // instance mode: no add/delete, no Wire tool
    void setReadOnly(bool readOnly); // built-in components: view only, LEDs cannot be added, moved or deleted
    // Arrangement-only placements apply LED positions and layers only, so the housing has no handles there.
    void setHousingLocked(bool locked);
    // Snap and dot spacing in component units, shared by snapping and the dot grid (owner review 2026-11-26).
    static constexpr double gridStep = 0.25;
    QSet<int> selectedRows() const;
    void selectRows(const QSet<int>& rows);
    // Align / distribute the selected LEDs (keys as LightingCanvas::alignSelection: left, center, right,
    // top, middle, bottom, distribute-horizontal, distribute-vertical); one "Align LEDs" edit. Returns the
    // reason when nothing happened, empty on success (owner request 2026-11-27).
    QString alignSelection(const QString& alignment);
    void setGridVisible(bool visible);
    // Placed LEDs line up with other visible LEDs, shown by guide lines, as in Layout (owner report 2026-12-20).
    void setSmartGuides(bool enabled);
    bool smartGuides() const { return smartGuides_; }
    void setPathVisible(bool visible);
    // Links between LEDs that share an address (first and last LED of each ring). Hidden, the hovered or
    // selected LED still shows all its partners (owner decision 2026-11-28).
    void setSharedLinksVisible(bool visible);
    bool hasSharedAddresses() const;
    // Display-only depth layers: other layers are hidden, or dimmed and locked when all are visible.
    void setActiveLayer(int layer);
    int activeLayer() const { return activeLayer_; }
    void setAllLayersVisible(bool visible);
    bool allLayersVisible() const { return allLayers_; }
    void zoomBy(double factor);
    void fit();
    double zoom() const;
signals:
    void ledSelectionChanged(); // once per change; not for the items a redraw deletes and selects again
    void draftEdited(const ComponentDraft& after, const QString& label);
    void wireOrderFinished(const QVector<int>& addressOrder);
    void cursorMoved(std::optional<QPointF> componentPosition);
    void zoomChanged(double zoom);
protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;
    void drawForeground(QPainter* painter, const QRectF& rect) override;
private:
    void rebuild();
    void updateHighlight(); // partner lines of the hovered and selected LEDs
    // Inactive-layer LEDs are only found for wiring, so deletes never reach a dimmed LED.
    QGraphicsItem* ledAt(QPoint viewportPosition, bool includeInactive = false) const;
    // Per axis: the nearest LED within 6 screen pixels (smart guides), otherwise the grid. Rows in `moving`
    // are no targets. Replaces guides_.
    QPointF snapped(QPointF scenePoint, Qt::KeyboardModifiers modifiers, const QHash<int, QPointF>& moving = {});
    void dragLeds(QPoint viewportPosition, Qt::KeyboardModifiers modifiers);
    ComponentDraft draft_;
    Tool tool_ = Tool::Select;
    bool locked_ = false, readOnly_ = false, housingLocked_ = false, grid_ = true, path_ = true, allLayers_ = false;
    bool sharedLinks_ = true, rebuilding_ = false;
    int hoveredRow_ = -1;
    QHash<int, QPointF> visibleRows_; // row -> scene point of the LEDs drawn by the last rebuild
    QList<QGraphicsItem*> highlight_;
    int activeLayer_ = 0;
    QVector<int> wireOrder_;
    QPoint pressPosition_, lastPan_;
    QPointF pressScene_;
    int pressRow_ = -1; // the grabbed LED; it snaps and the rest of the selection follows
    bool smartGuides_ = false, draggingLeds_ = false;
    QVector<QLineF> guides_; // scene coordinates
    bool pressOnLed_ = false, panning_ = false, spaceHeld_ = false;
    QGraphicsItem* pressHandle_ = nullptr; QPointF pressHandlePosition_; // housing move/scale handle
    bool handleCancelled_ = false; // the held handle or LED was deleted by a rebuild (undo while dragging)
    bool housingEditable() const;
    QPointF insideHousing(QPointF point, Qt::KeyboardModifiers modifiers) const; // component units
    QHash<int, QPointF> pressItemPositions_;
};
