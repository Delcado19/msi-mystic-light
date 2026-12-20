#include "ComponentCanvas.h"
#include "HardwareArtwork.h"
#include "SnapGrid.h"
#include "StudioTheme.h"
#include <QApplication>
#include <QGraphicsEllipseItem>
#include <QGraphicsSimpleTextItem>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScrollBar>
#include <QStyleOptionGraphicsItem>
#include <QWheelEvent>
#include <QGraphicsPolygonItem>
#include <algorithm>
#include <utility>
#include <cmath>
#include <stdexcept>

namespace {
constexpr double ledRadius = 12;  // screen pixels; markers ignore zoom so they stay clickable
constexpr double minZoom = 0.05, maxZoom = 20;

constexpr int housingMoveHandle = -1, housingScaleHandle = -2; // item data(0) of the frame handles

// Selection is shown by the accent ring instead of Qt's dashed bounding box.
class LedItem : public QGraphicsEllipseItem {
public:
    using QGraphicsEllipseItem::QGraphicsEllipseItem;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override {
        QStyleOptionGraphicsItem plain(*option);
        plain.state &= ~QStyle::State_Selected;
        if (isSelected()) setPen(QPen(studioThemeColor("@accent"), 3));
        else setPen(QPen(studioThemeColor("@border"), 1.5));
        QGraphicsEllipseItem::paint(painter, &plain, widget);
    }
};
}

QVector<int> pathRuns(const QVector<QPointF>& points, const QVector<int>& layers)
{
    QVector<double> lengths;
    for (int i = 1; i < points.size(); ++i) lengths.append(QLineF(points[i - 1], points[i]).length());
    auto sorted = lengths; std::sort(sorted.begin(), sorted.end());
    const double limit = sorted.size() >= 3 ? 2.5 * sorted[sorted.size() / 2] : -1;
    QVector<int> runs; int run = 0;
    for (int i = 0; i < lengths.size(); ++i) {
        const bool jump = layers.value(i, 0) != layers.value(i + 1, 0) || (limit > 0 && lengths[i] > limit);
        if (jump) { runs.append(-1); if (i > 0 && runs[i - 1] != -1) ++run; }
        else runs.append(run);
    }
    return runs;
}

QVector<QVector<int>> wiringRings(const ComponentDraft& draft)
{
    QVector<int> rows; QHash<int, int> uses;
    for (int row = 0; row < draft.positions.size(); ++row) {
        const int address = draft.mapping.value(row);
        if (draft.nonPhysicalSlots.contains(address)) continue;
        rows.append(row); ++uses[address];
    }
    const bool shared = std::any_of(uses.cbegin(), uses.cend(), [](int count) { return count > 1; });
    if (!shared) {
        std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) { return draft.mapping.value(a) < draft.mapping.value(b); });
        return rows.isEmpty() ? QVector<QVector<int>>{} : QVector<QVector<int>>{rows};
    }
    QVector<QVector<int>> rings;
    for (const int row : rows) {
        if (rings.isEmpty() || draft.mapping.value(row) != draft.mapping.value(rings.last().last()) + 1) rings.append(QVector<int>{});
        rings.last().append(row);
    }
    return rings;
}

ComponentCanvas::ComponentCanvas(QWidget* parent) : QGraphicsView(parent)
{
    setObjectName("componentCanvas");
    setScene(new QGraphicsScene(this));
    setRenderHint(QPainter::Antialiasing);
    setTransformationAnchor(QGraphicsView::NoAnchor);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setFrameShape(QFrame::NoFrame);
    connect(scene(), &QGraphicsScene::selectionChanged, this, &ComponentCanvas::updateHighlight);
    connect(scene(), &QGraphicsScene::selectionChanged, this, [this] { if (!rebuilding_) emit ledSelectionChanged(); });
}

ComponentCanvas::~ComponentCanvas()
{
    // ~QWidget deletes the scene (a child) before ~QObject drops connections; its teardown emits
    // selectionChanged, which must not reach this half-destroyed view.
    disconnect(scene(), nullptr, this, nullptr);
}

void ComponentCanvas::setDraft(const ComponentDraft& draft)
{
    const bool sameCount = draft.positions.size() == draft_.positions.size();
    const auto selection = sameCount ? selectedRows() : QSet<int>{};
    draft_ = draft;
    wireOrder_.clear();
    rebuild();
    selectRows(selection);
}

void ComponentCanvas::setTool(Tool tool)
{
    if (locked_ && tool == Tool::Wire) tool = Tool::Select;
    tool_ = tool;
    wireOrder_.clear();
    rebuild();
}

void ComponentCanvas::setLocked(bool locked)
{
    locked_ = locked;
    if (locked_ && tool_ == Tool::Wire) setTool(Tool::Select);
}

void ComponentCanvas::setHousingLocked(bool locked)
{
    if (housingLocked_ == locked) return;
    housingLocked_ = locked;
    rebuild();
}

void ComponentCanvas::setReadOnly(bool readOnly)
{
    if (readOnly_ == readOnly) return;
    readOnly_ = readOnly;
    if (readOnly_ && tool_ == Tool::Wire) tool_ = Tool::Select;
    rebuild();
}

QSet<int> ComponentCanvas::selectedRows() const
{
    QSet<int> rows;
    for (auto* item : scene()->selectedItems()) rows.insert(item->data(0).toInt());
    return rows;
}

void ComponentCanvas::selectRows(const QSet<int>& rows)
{
    // Each setSelected() emits selectionChanged; redrawing the partner lines there would delete items that
    // the copied items() list still holds. Select first, redraw once.
    rebuilding_ = true;
    for (auto* item : scene()->items())
        if (item->type() == QGraphicsEllipseItem::Type) item->setSelected(rows.contains(item->data(0).toInt()));
    rebuilding_ = false;
    updateHighlight();
    emit ledSelectionChanged();
}

void ComponentCanvas::setGridVisible(bool visible) { grid_ = visible; viewport()->update(); }
void ComponentCanvas::setSmartGuides(bool enabled) { smartGuides_ = enabled; guides_.clear(); viewport()->update(); }
void ComponentCanvas::setPathVisible(bool visible) { path_ = visible; rebuild(); }
void ComponentCanvas::setSharedLinksVisible(bool visible)
{
    if (sharedLinks_ == visible) return;
    const auto selection = selectedRows();
    sharedLinks_ = visible; rebuild(); selectRows(selection);
}
bool ComponentCanvas::hasSharedAddresses() const
{
    QSet<int> seen;
    for (int row = 0; row < draft_.positions.size(); ++row) {
        const int address = draft_.mapping.value(row);
        if (draft_.nonPhysicalSlots.contains(address)) continue;
        if (seen.contains(address)) return true;
        seen.insert(address);
    }
    return false;
}

void ComponentCanvas::updateHighlight()
{
    if (rebuilding_) return; // scene()->clear() emits selectionChanged while it deletes the items
    for (auto* item : std::as_const(highlight_)) { scene()->removeItem(item); delete item; }
    highlight_.clear();
    if (!path_ || tool_ == Tool::Wire) return;
    auto rows = selectedRows();
    if (hoveredRow_ >= 0) rows.insert(hoveredRow_);
    QSet<QPair<int, int>> drawn;
    for (const int row : std::as_const(rows)) {
        if (!visibleRows_.contains(row)) continue;
        const int address = draft_.mapping.value(row);
        for (auto it = visibleRows_.cbegin(); it != visibleRows_.cend(); ++it) {
            if (it.key() == row || draft_.mapping.value(it.key()) != address) continue;
            const QPair<int, int> pair{std::min(row, it.key()), std::max(row, it.key())};
            if (drawn.contains(pair)) continue;
            drawn.insert(pair);
            QPen pen(studioThemeColor("@text", 220), 1.5, Qt::DotLine); pen.setCosmetic(true);
            auto* line = scene()->addLine(QLineF(visibleRows_.value(row), it.value()), pen);
            line->setZValue(0.7); line->setData(5, "highlight"); line->setAcceptedMouseButtons(Qt::NoButton);
            highlight_.append(line);
        }
    }
}
void ComponentCanvas::setActiveLayer(int layer)
{
    const auto selection = selectedRows();
    activeLayer_ = std::max(0, layer); rebuild(); selectRows(selection);
}
void ComponentCanvas::setAllLayersVisible(bool visible)
{
    const auto selection = selectedRows();
    allLayers_ = visible; rebuild(); selectRows(selection);
}
double ComponentCanvas::zoom() const { return transform().m11(); }

void ComponentCanvas::zoomBy(double factor)
{
    const double target = std::clamp(zoom() * factor, minZoom, maxZoom);
    const auto center = mapToScene(viewport()->rect().center());
    scale(target / zoom(), target / zoom());
    centerOn(center);
    emit zoomChanged(zoom());
}

void ComponentCanvas::fit()
{
    // Minima and maxima, not QRectF::united(): a zero-size rect is null, so uniting them never grew the
    // bounds and Fit only centered on (0,0) at 100% (CodeRabbit PR #10).
    QRectF bounds; bool any = false;
    for (auto* item : scene()->items()) if (item->type() == QGraphicsEllipseItem::Type) {
        const auto point = item->pos();
        if (!any) bounds = QRectF(point, point);
        else bounds = QRectF(QPointF(std::min(bounds.left(), point.x()), std::min(bounds.top(), point.y())),
                             QPointF(std::max(bounds.right(), point.x()), std::max(bounds.bottom(), point.y())));
        any = true;
    }
    // The housing frame and its handles belong in view too (Option A); otherwise the scale handle
    // could sit off-screen after Fit. Not for keyboards: their 0.25-unit key pitch needs the tighter
    // LED-only zoom or the markers overlap; their frame is reached by zooming out.
    const auto definition = draft_.toDefinitionUnchecked();
    if (any && hardwareHousingFixed(definition) && hardwareArtworkCategory(definition) != "Keyboards") {
        const auto frame = hardwareBodyBounds(definition);
        bounds = bounds.united(QRectF(frame.topLeft() * unit, frame.size() * unit));
    }
    resetTransform();
    if (any) {
        const auto padded = bounds.adjusted(-3 * ledRadius, -3 * ledRadius, 3 * ledRadius, 3 * ledRadius);
        fitInView(padded, Qt::KeepAspectRatio);
        // Do not magnify a single LED until it fills the canvas. Dense layouts (keyboards: 0.25 units
        // between keys) need the full fit zoom so markers stay apart.
        if (bounds.width() == 0 && bounds.height() == 0 && zoom() > 2) {
            const auto center = padded.center(); resetTransform(); scale(2, 2); centerOn(center);
        }
    } else centerOn(0, 0);
    emit zoomChanged(zoom());
}

void ComponentCanvas::rebuild()
{
    const auto selection = selectedRows();
    // clear() deletes a handle that may still be held (Ctrl+Z while dragging): forget it, and let the
    // release end that gesture without an edit (CodeRabbit PR #10, use after free).
    if (pressHandle_ || pressOnLed_) { pressHandle_ = nullptr; pressOnLed_ = false; handleCancelled_ = true; }
    guides_.clear();
    highlight_.clear(); visibleRows_.clear(); // clear() deletes them
    rebuilding_ = true; scene()->clear(); rebuilding_ = false;
    const bool wiring = tool_ == Tool::Wire;
    // The wire path is computed over every layer, so a hidden layer never joins two visible LEDs with a
    // false edge (owner report 2026-11-25: SWAFAN 12 -> 25). Only edges with both ends visible are drawn.
    QMap<int, QPointF> firstOfAddress, visibleFirst;
    QMap<int, int> layerOfAddress;
    for (int row = 0; row < draft_.positions.size(); ++row) {
        const int address = draft_.mapping.value(row);
        if (draft_.nonPhysicalSlots.contains(address) || firstOfAddress.contains(address)) continue;
        firstOfAddress.insert(address, draft_.positions[row] * unit); layerOfAddress.insert(address, draft_.layers.value(row, 0));
    }
    const bool layered = draft_.layerCount() > 1;
    for (int row = 0; row < draft_.positions.size(); ++row) {
        const int address = draft_.mapping.value(row);
        if (draft_.nonPhysicalSlots.contains(address)) continue;
        const int layer = draft_.layers.value(row, 0);
        const bool active = layer == activeLayer_;
        if (!active && !allLayers_) continue;
        const auto point = draft_.positions[row] * unit;
        visibleRows_.insert(row, point);
        const int pending = wiring ? int(wireOrder_.indexOf(address)) : -1;
        auto* led = new LedItem(-ledRadius, -ledRadius, 2 * ledRadius, 2 * ledRadius);
        led->setBrush(pending >= 0 ? studioThemeColor("@accent", 150) : studioThemeColor("@selected"));
        led->setData(0, row); led->setData(1, address); led->setData(2, active);
        led->setPos(point);
        led->setFlags(active ? QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemIgnoresTransformations : QGraphicsItem::ItemIgnoresTransformations);
        led->setFlag(QGraphicsItem::ItemIsMovable, active && !wiring && !readOnly_);
        // No coordinates (owner review 2026-11-27: they told nothing); the status bar shows the cursor grid.
        led->setToolTip(QString("LED %1").arg(address + 1) + (layered ? QString(" · layer %1").arg(layer + 1) : QString()));
        led->setZValue(active ? 2 : 1);
        if (!active) led->setOpacity(0.35);
        scene()->addItem(led);
        const auto label = wiring ? (pending >= 0 ? QString::number(pending + 1) : QString()) : QString::number(address + 1);
        auto* text = new QGraphicsSimpleTextItem(label, led);
        text->setBrush(studioThemeColor("@text"));
        QFont font = text->font(); font.setPixelSize(11); font.setWeight(QFont::DemiBold); text->setFont(font);
        text->setScale(qMin(1.0, 20.0 / qMax(1.0, text->boundingRect().width())));
        const auto size = text->boundingRect().size() * text->scale();
        text->setPos(-size.width() / 2, -size.height() / 2);
        text->setAcceptedMouseButtons(Qt::NoButton);
        if (path_ && wiring) {
            if (visibleFirst.contains(address)) {
                QPen shared(studioThemeColor("@secondary", 170), 1.5, Qt::DotLine); shared.setCosmetic(true);
                scene()->addLine(QLineF(visibleFirst.value(address), point), shared)->setZValue(0);
            } else visibleFirst.insert(address, point);
        }
    }
    if (path_ && !wiring) {
        // Owner critique 2026-11-28: each ring is one chain in the accent colour with a dark halo and an
        // arrow after its first LED; no lines or arrows join rings. Jumps inside a ring (layer change,
        // long edge, see pathRuns) end the chain as well.
        const auto rings = wiringRings(draft_);
        const auto accent = studioThemeColor("@accent");
        for (const auto& ring : rings) {
            QVector<QPointF> points; QVector<int> layers;
            for (const int row : ring) { points.append(draft_.positions[row] * unit); layers.append(draft_.layers.value(row, 0)); }
            const auto runs = pathRuns(points, layers);
            bool arrowPending = true;
            for (int i = 0; i < runs.size(); ++i) {
                if (runs[i] < 0) { arrowPending = true; continue; }
                if (!visibleRows_.contains(ring[i]) || !visibleRows_.contains(ring[i + 1])) continue;
                const QLineF edge(points[i], points[i + 1]);
                QPen halo(studioThemeColor("@surround", 230), 5, Qt::SolidLine, Qt::RoundCap); halo.setCosmetic(true);
                auto* under = scene()->addLine(edge, halo); under->setZValue(0.4); under->setData(5, "halo");
                QPen pen(accent, 2.5, Qt::SolidLine, Qt::RoundCap); pen.setCosmetic(true);
                auto* line = scene()->addLine(edge, pen); line->setZValue(0.5); line->setData(5, "chain");
                if (arrowPending && edge.length() > 0) {
                    // Direction cue in screen pixels at the middle of the chain's first edge.
                    auto* head = scene()->addPolygon(QPolygonF{QPointF(5, 0), QPointF(-4, -4.5), QPointF(-4, 4.5)},
                                                     QPen(studioThemeColor("@surround", 230), 1), accent);
                    head->setFlag(QGraphicsItem::ItemIgnoresTransformations);
                    head->setPos(edge.pointAt(0.5)); head->setRotation(-edge.angle());
                    head->setZValue(0.6); head->setData(5, "arrow");
                }
                arrowPending = false;
            }
        }
        if (sharedLinks_ && rings.size() > 1) {
            // First and last LED of each ring, linked to the same address on the nearest other ring.
            QSet<QPair<int, int>> pairs;
            for (int r = 0; r < rings.size(); ++r) for (const int row : {rings[r].first(), rings[r].last()}) {
                int partner = -1; double best = 0;
                for (int other = 0; other < rings.size(); ++other) {
                    if (other == r) continue;
                    for (const int candidate : rings[other]) {
                        if (draft_.mapping.value(candidate) != draft_.mapping.value(row)) continue;
                        const double distance = QLineF(draft_.positions[row], draft_.positions[candidate]).length();
                        if (partner < 0 || distance < best) { partner = candidate; best = distance; }
                    }
                }
                if (partner >= 0) pairs.insert({std::min(row, partner), std::max(row, partner)});
            }
            for (const auto& pair : std::as_const(pairs)) {
                if (!visibleRows_.contains(pair.first) || !visibleRows_.contains(pair.second)) continue;
                QPen pen(studioThemeColor("@secondary", 110), 1, Qt::DotLine); pen.setCosmetic(true);
                auto* line = scene()->addLine(QLineF(visibleRows_.value(pair.first), visibleRows_.value(pair.second)), pen);
                line->setZValue(0.1); line->setData(5, "shared");
            }
        }
    }
    if (path_ && wiring) {
        // Wire tool: one color per run, dashed arrows for jumps between runs (owner request 2026-11-25). The
        // theme has a single hue, so the run palette is local.
        static const QColor palette[] = {QColor("#45DDF5"), QColor("#F5B945"), QColor("#E56BF0"), QColor("#7EE06A")};
        auto order = wiring ? wireOrder_ : firstOfAddress.keys().toVector();
        order.erase(std::remove_if(order.begin(), order.end(), [&](int address) { return !firstOfAddress.contains(address); }), order.end());
        QVector<QPointF> points; QVector<int> layers;
        for (const int address : order) { points.append(firstOfAddress.value(address)); layers.append(layerOfAddress.value(address)); }
        const auto runs = pathRuns(points, layers);
        for (int i = 0; i < runs.size(); ++i) {
            if (visibleFirst.value(order[i]) != points[i] || visibleFirst.value(order[i + 1]) != points[i + 1]
                || !visibleFirst.contains(order[i]) || !visibleFirst.contains(order[i + 1])) continue;
            const QLineF edge(points[i], points[i + 1]);
            QColor color = runs[i] < 0 ? studioThemeColor("@text", 150) : palette[runs[i] % 4];
            if (runs[i] >= 0) color.setAlpha(200);
            QPen pen(color, runs[i] < 0 ? 1.5 : 2, runs[i] < 0 ? Qt::DashLine : Qt::SolidLine); pen.setCosmetic(true);
            scene()->addLine(edge, pen)->setZValue(0);
            if (runs[i] < 0 && edge.length() > 0) {
                // Arrowhead in screen pixels, just outside the target LED marker.
                auto* head = scene()->addPolygon(QPolygonF{QPointF(-ledRadius, 0), QPointF(-ledRadius - 9, -4.5), QPointF(-ledRadius - 9, 4.5)}, Qt::NoPen, color);
                head->setFlag(QGraphicsItem::ItemIgnoresTransformations);
                head->setPos(edge.p2()); head->setRotation(-edge.angle());
                head->setZValue(0);
            }
        }
    }
    // Housing frame handles (Option A, 2026-11-26): top-left moves the frame, bottom-right scales it
    // proportionally. Not offered for strips/cables (they grow with their LEDs) or read-only parts.
    if (housingEditable()) {
        const auto frame = hardwareBodyBounds(draft_.toDefinitionUnchecked());
        for (const int kind : {housingMoveHandle, housingScaleHandle}) {
            auto* handle = scene()->addRect(QRectF(-6, -6, 12, 12), QPen(studioThemeColor("@accent"), 1.5), studioThemeColor("@panel"));
            handle->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIgnoresTransformations);
            handle->setData(0, kind); handle->setZValue(3);
            handle->setPos((kind == housingMoveHandle ? frame.topLeft() : frame.bottomRight()) * unit);
            handle->setToolTip(kind == housingMoveHandle ? "Move the housing" : "Scale the housing (keeps its proportions)");
            handle->setCursor(kind == housingMoveHandle ? Qt::SizeAllCursor : Qt::SizeFDiagCursor);
        }
    }
    // A generous margin keeps panning possible in every direction, like an endless canvas.
    const auto bounds = scene()->itemsBoundingRect();
    scene()->setSceneRect(bounds.adjusted(-2000, -2000, 2000, 2000));
    selectRows(selection);
    viewport()->update();
}

QGraphicsItem* ComponentCanvas::ledAt(QPoint position, bool includeInactive) const
{
    for (auto* item : items(position)) {
        auto* led = item->parentItem() ? item->parentItem() : item;
        if (led->type() == QGraphicsEllipseItem::Type && (includeInactive || led->data(2).toBool())) return led;
    }
    return nullptr;
}

bool ComponentCanvas::housingEditable() const
{
    return !readOnly_ && !housingLocked_ && tool_ == Tool::Select && !draft_.positions.isEmpty() && hardwareHousingFixed(draft_.toDefinitionUnchecked());
}

QPointF ComponentCanvas::insideHousing(QPointF point, Qt::KeyboardModifiers modifiers) const
{
    // Strict by default: LEDs stop at the housing edge; Alt places them freely, as it ignores the grid.
    if ((modifiers & Qt::AltModifier) || !draft_.housing.isValid() || !hardwareHousingFixed(draft_.toDefinitionUnchecked())) return point;
    const auto frame = draft_.housing;
    return {std::clamp(point.x(), frame.left(), frame.right()), std::clamp(point.y(), frame.top(), frame.bottom())};
}

QString ComponentCanvas::alignSelection(const QString& alignment)
{
    const auto rows = selectedRows().values();
    const bool distribute = alignment.startsWith("distribute");
    // Same messages as the Layout canvas.
    if (rows.size() < (distribute ? 3 : 2)) return distribute ? "Select at least three objects to distribute." : "Select at least two objects to align.";
    if (readOnly_) return "Built-in components cannot be changed; make a copy first.";
    const bool horizontal = alignment == "left" || alignment == "center" || alignment == "right" || alignment == "distribute-horizontal";
    auto after = draft_;
    const auto coordinate = [&](int row) { return horizontal ? after.positions[row].x() : after.positions[row].y(); };
    const auto set = [&](int row, double value) { if (horizontal) after.positions[row].setX(value); else after.positions[row].setY(value); };
    double low = coordinate(rows.first()), high = low;
    for (const int row : rows) { low = std::min(low, coordinate(row)); high = std::max(high, coordinate(row)); }
    if (distribute) {
        auto ordered = rows;
        std::stable_sort(ordered.begin(), ordered.end(), [&](int a, int b) { return coordinate(a) < coordinate(b); });
        for (int i = 0; i < ordered.size(); ++i) set(ordered[i], low + (high - low) * i / (ordered.size() - 1));
    } else {
        const double target = alignment == "left" || alignment == "top" ? low : alignment == "right" || alignment == "bottom" ? high : (low + high) / 2;
        for (const int row : rows) set(row, target);
    }
    emit draftEdited(after, "Align LEDs");
    return {};
}

QPointF ComponentCanvas::snapped(QPointF point, Qt::KeyboardModifiers modifiers, const QHash<int, QPointF>& moving)
{
    guides_.clear();
    if (modifiers & Qt::AltModifier) return point;
    // The Layout's snap switch applies, but not its spacing: 10 Layout px (half a unit) was coarser than
    // the LED pitch of real strips (owner review 2026-11-26: "grid is really coarse").
    auto grid = SnapGrid::load();
    grid.spacing = gridStep * unit;
    auto result = grid.snap(point);
    if (!smartGuides_) return result;
    // LEDs win over the grid: shapes and strips rarely lie on it, so the grid alone pulled an LED out of line
    // with its neighbours.
    std::optional<QPointF> column, row; // the LED lined up with, per axis
    double bestX = 6 / zoom(), bestY = bestX;
    for (auto it = visibleRows_.cbegin(); it != visibleRows_.cend(); ++it) {
        if (moving.contains(it.key())) continue;
        const double dx = std::abs(it->x() - point.x()), dy = std::abs(it->y() - point.y());
        // Among LEDs in one line the nearest one carries the guide.
        if (dx < bestX - 1e-6 || (column && dx < bestX + 1e-6 && dy < std::abs(column->y() - point.y()))) { bestX = dx; column = *it; }
        if (dy < bestY - 1e-6 || (row && dy < bestY + 1e-6 && dx < std::abs(row->x() - point.x()))) { bestY = dy; row = *it; }
    }
    if (column) result.setX(column->x());
    if (row) result.setY(row->y());
    if (column) guides_.append(QLineF(*column, result));
    if (row) guides_.append(QLineF(*row, result));
    return result;
}

void ComponentCanvas::dragLeds(QPoint position, Qt::KeyboardModifiers modifiers)
{
    // A click that slips by a pixel selects; it must not snap the LED to another place.
    if (!draggingLeds_ && (position - pressPosition_).manhattanLength() < QApplication::startDragDistance()) return;
    if (readOnly_ || pressItemPositions_.isEmpty()) return;
    draggingLeds_ = true;
    // The grabbed LED snaps and the others keep their distance to it, so a shape keeps its form.
    const auto anchor = pressItemPositions_.contains(pressRow_) ? pressItemPositions_.value(pressRow_) : *pressItemPositions_.cbegin();
    const auto delta = snapped(anchor + mapToScene(position) - pressScene_, modifiers, pressItemPositions_) - anchor;
    for (auto* item : scene()->selectedItems()) {
        const auto start = pressItemPositions_.constFind(item->data(0).toInt());
        if (start != pressItemPositions_.cend()) item->setPos(insideHousing((*start + delta) / unit, modifiers) * unit);
    }
    viewport()->update();
}

void ComponentCanvas::mousePressEvent(QMouseEvent* event)
{
    const auto position = event->position().toPoint();
    if (event->button() == Qt::MiddleButton || (event->button() == Qt::LeftButton && spaceHeld_)) {
        panning_ = true; lastPan_ = position; viewport()->setCursor(Qt::ClosedHandCursor); event->accept(); return;
    }
    if (event->button() == Qt::RightButton) {
        if (auto* led = ledAt(position); led && !locked_ && !readOnly_) {
            try { emit draftEdited(withRemoved(draft_, {led->data(0).toInt()}), "Delete LED"); }
            catch (const std::invalid_argument&) {}
        }
        event->accept(); return;
    }
    if (event->button() != Qt::LeftButton) { QGraphicsView::mousePressEvent(event); return; }
    if (tool_ == Tool::Wire) {
        if (auto* led = ledAt(position, true)) {
            const int address = led->data(1).toInt();
            // A repeated click on a point in a shared zone counts only once.
            if (!wireOrder_.contains(address)) wireOrder_.append(address);
            const auto addresses = QSet<int>(draft_.mapping.cbegin(), draft_.mapping.cend()).size();
            if (wireOrder_.size() == addresses) {
                const auto order = wireOrder_;
                wireOrder_.clear();
                emit wireOrderFinished(order);
            }
            rebuild();
        }
        event->accept(); return;
    }
    pressPosition_ = position; pressScene_ = mapToScene(position); draggingLeds_ = false;
    pressHandle_ = nullptr; handleCancelled_ = false;
    for (auto* item : items(position)) if (item->data(0).toInt() == housingMoveHandle || item->data(0).toInt() == housingScaleHandle) {
        pressHandle_ = item; pressHandlePosition_ = item->pos(); break;
    }
    const auto* pressed = pressHandle_ ? nullptr : ledAt(position);
    pressOnLed_ = pressed != nullptr; pressRow_ = pressed ? pressed->data(0).toInt() : -1;
    setDragMode(pressOnLed_ ? QGraphicsView::NoDrag : QGraphicsView::RubberBandDrag);
    QGraphicsView::mousePressEvent(event);
    pressItemPositions_.clear();
    for (auto* item : scene()->selectedItems()) pressItemPositions_.insert(item->data(0).toInt(), item->pos());
}

void ComponentCanvas::mouseMoveEvent(QMouseEvent* event)
{
    const auto position = event->position().toPoint();
    if (panning_) {
        const auto delta = position - lastPan_; lastPan_ = position;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        event->accept(); return;
    }
    emit cursorMoved(mapToScene(position) / unit);
    const auto* hovered = ledAt(position);
    const int row = hovered ? hovered->data(0).toInt() : -1;
    if (row != hoveredRow_) { hoveredRow_ = row; updateHighlight(); }
    if (pressOnLed_ && (event->buttons() & Qt::LeftButton)) { dragLeds(position, event->modifiers()); event->accept(); return; }
    QGraphicsView::mouseMoveEvent(event);
}

void ComponentCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    const auto position = event->position().toPoint();
    if (panning_ && (event->button() == Qt::MiddleButton || event->button() == Qt::LeftButton)) {
        panning_ = false; viewport()->setCursor(spaceHeld_ ? Qt::OpenHandCursor : Qt::ArrowCursor); event->accept(); return;
    }
    if (event->button() != Qt::LeftButton || tool_ == Tool::Wire) { QGraphicsView::mouseReleaseEvent(event); return; }
    QGraphicsView::mouseReleaseEvent(event);
    setDragMode(QGraphicsView::NoDrag);
    if (std::exchange(handleCancelled_, false)) return;
    if (pressHandle_) {
        auto* handle = std::exchange(pressHandle_, nullptr);
        const auto delta = (handle->pos() - pressHandlePosition_) / unit;
        if (delta.isNull()) return;
        auto after = draft_; auto frame = hardwareBodyBounds(draft_.toDefinitionUnchecked());
        if (handle->data(0).toInt() == housingMoveHandle) frame.translate(delta);
        else {
            // Proportional: the larger relative change wins, so the artwork never stretches.
            const double factor = std::max({(frame.width() + delta.x()) / frame.width(), (frame.height() + delta.y()) / frame.height(), .1});
            frame.setSize(frame.size() * factor);
        }
        after.housing = frame;
        emit draftEdited(after, handle->data(0).toInt() == housingMoveHandle ? "Move housing" : "Scale housing");
        return;
    }
    if (pressOnLed_) {
        dragLeds(position, event->modifiers());
        pressOnLed_ = false; guides_.clear(); viewport()->update();
        if (!draggingLeds_) return;
        auto after = draft_;
        for (auto* item : scene()->selectedItems()) {
            const int row = item->data(0).toInt();
            if (pressItemPositions_.contains(row) && pressItemPositions_.value(row) != item->pos()) after.positions[row] = item->pos() / unit;
        }
        if (after.positions != draft_.positions) emit draftEdited(after, "Move LEDs");
        return;
    }
    if (!locked_ && !readOnly_ && (position - pressPosition_).manhattanLength() < QApplication::startDragDistance()) {
        // A strip continues by one tile, wherever the click was (owner report 2026-11-27: a new LED made an
        // oversized segment).
        const auto next = stripNextPosition(draft_);
        try { emit draftEdited(withAdded(draft_, next ? *next : insideHousing(snapped(mapToScene(position), event->modifiers()) / unit, event->modifiers()), activeLayer_), "Add LED"); }
        catch (const std::invalid_argument&) {}
    }
}

void ComponentCanvas::wheelEvent(QWheelEvent* event)
{
    // Zoom at the cursor: the scene point under the pointer stays in place.
    const auto cursor = event->position().toPoint();
    const auto before = mapToScene(cursor);
    const double target = std::clamp(zoom() * std::pow(1.15, event->angleDelta().y() / 120.0), minZoom, maxZoom);
    scale(target / zoom(), target / zoom());
    const auto drift = mapFromScene(before) - cursor;
    horizontalScrollBar()->setValue(horizontalScrollBar()->value() + drift.x());
    verticalScrollBar()->setValue(verticalScrollBar()->value() + drift.y());
    emit zoomChanged(zoom());
    event->accept();
}

void ComponentCanvas::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        spaceHeld_ = true; viewport()->setCursor(Qt::OpenHandCursor); event->accept(); return;
    }
    QGraphicsView::keyPressEvent(event);
}

void ComponentCanvas::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        spaceHeld_ = false; viewport()->setCursor(Qt::ArrowCursor); event->accept(); return;
    }
    QGraphicsView::keyReleaseEvent(event);
}

void ComponentCanvas::leaveEvent(QEvent* event)
{
    emit cursorMoved(std::nullopt);
    if (hoveredRow_ >= 0) { hoveredRow_ = -1; updateHighlight(); }
    QGraphicsView::leaveEvent(event);
}

void ComponentCanvas::drawForeground(QPainter* painter, const QRectF&)
{
    if (guides_.isEmpty()) return;
    QPen pen(studioThemeColor("@accent"), 1.5, Qt::DashLine); pen.setCosmetic(true);
    painter->save(); painter->setPen(pen);
    for (const auto& line : guides_) painter->drawLine(line);
    painter->restore();
}

void ComponentCanvas::drawBackground(QPainter* painter, const QRectF& rect)
{
    painter->fillRect(rect, studioThemeColor("@surround"));
    if (tool_ == Tool::Select && !draft_.positions.isEmpty()) {
        // Housing artwork as a placement reference; wiring gets a clean workplane.
        const auto definition = draft_.toDefinitionUnchecked();
        painter->save(); painter->scale(unit, unit); drawHardwareEditorArtwork(*painter, definition); painter->restore();
        if (hardwareHousingFixed(definition)) {
            const auto frame = hardwareBodyBounds(definition);
            QPen pen(studioThemeColor("@accent", 140), 1.5, Qt::DashLine); pen.setCosmetic(true);
            painter->save(); painter->setPen(pen); painter->setBrush(Qt::NoBrush);
            painter->drawRect(QRectF(frame.topLeft() * unit, frame.size() * unit)); painter->restore();
        }
    }
    if (!grid_) return;
    // Dots on the snap spacing; when zoomed out, every 2nd/4th/... dot until they are 16 screen pixels apart.
    double step = gridStep * unit;
    while (step * zoom() < 16) step *= 2;
    painter->save();
    painter->setPen(QPen(studioThemeColor("@separator"), 2.5 / zoom(), Qt::SolidLine, Qt::RoundCap));
    int dots = 0;
    for (double x = std::floor(rect.left() / step) * step; x <= rect.right(); x += step)
        for (double y = std::floor(rect.top() / step) * step; y <= rect.bottom() && dots < 40000; y += step, ++dots)
            painter->drawPoint(QPointF(x, y));
    painter->restore();
}
