#include "ComponentDraft.h"
#include "HardwareIdentity.h"
#include <QMap>
#include <QRectF>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>

namespace {
constexpr double circle = 6.283185307179586;

void requireUnlocked(const ComponentDraft& draft)
{
    if (draftLocksCount(draft)) throw std::invalid_argument("This device has a fixed LED count");
}
// Renumbers addresses to 0..n-1 in ascending order of their current value.
void compress(ComponentDraft& draft)
{
    auto order = QSet<int>(draft.mapping.cbegin(), draft.mapping.cend()).values();
    std::sort(order.begin(), order.end());
    for (auto& address : draft.mapping) address = int(std::lower_bound(order.cbegin(), order.cend(), address) - order.cbegin());
}
QVector<int> targetRows(const ComponentDraft& draft, const QSet<int>& rows)
{
    QVector<int> result;
    for (int row = 0; row < draft.positions.size(); ++row)
        if (rows.isEmpty() ? !draft.nonPhysicalSlots.contains(draft.mapping[row]) : rows.contains(row)) result.append(row);
    return result;
}
}

ComponentDraft ComponentDraft::fromDefinition(const ComponentDefinition& definition)
{
    return {definition.id, definition.name, definition.manufacturer, definition.category,
            definition.positions, definition.mapping, definition.nonPhysicalSlots, definition.layers, definition.housing};
}

ComponentDefinition ComponentDraft::toDefinitionUnchecked() const
{
    ComponentDefinition definition;
    definition.id = id; definition.name = name; definition.manufacturer = manufacturer; definition.category = category;
    definition.positions = positions; definition.mapping = mapping; definition.nonPhysicalSlots = nonPhysicalSlots;
    definition.housing = housing;
    // Saved definitions carry no empty layers: renumber the used ones in their order.
    auto used = QSet<int>(layers.cbegin(), layers.cend()).values();
    std::sort(used.begin(), used.end());
    for (const int layer : layers) definition.layers.append(int(used.indexOf(layer)));
    return definition;
}

ComponentDefinition ComponentDraft::toDefinition() const
{
    auto definition = toDefinitionUnchecked();
    const int distinct = int(QSet<int>(mapping.cbegin(), mapping.cend()).size());
    if (distinct < mapping.size()) definition.addressCount = distinct;
    return ComponentDefinition::fromJson(definition.toJson());
}

bool ComponentDraft::operator==(const ComponentDraft& other) const
{
    return id == other.id && name == other.name && manufacturer == other.manufacturer && category == other.category
        && positions == other.positions && mapping == other.mapping && nonPhysicalSlots == other.nonPhysicalSlots
        && layers == other.layers && housing == other.housing;
}

int ComponentDraft::layerCount() const
{
    return layers.isEmpty() ? 1 : *std::max_element(layers.cbegin(), layers.cend()) + 1;
}

ComponentDraft withLayer(ComponentDraft draft, const QSet<int>& rows, int layer)
{
    if (layer < 0 || layer > draft.layerCount() || layer > 15) throw std::invalid_argument("Invalid LED layer");
    draft.layers.resize(draft.positions.size());
    for (const int row : rows) if (row >= 0 && row < draft.layers.size()) draft.layers[row] = layer;
    if (std::all_of(draft.layers.cbegin(), draft.layers.cend(), [](int value) { return value == 0; })) draft.layers.clear();
    return draft;
}

bool draftLocksCount(const ComponentDraft& draft) { return !draft.nonPhysicalSlots.isEmpty(); }

ComponentDraft withShape(ComponentDraft draft, DraftShape shape, int count, int columns)
{
    requireUnlocked(draft);
    count = std::max(1, count);
    draft.positions.clear(); draft.mapping.clear(); draft.layers.clear();
    // Matrix, Frame, L and U use one component unit between neighbours; the ring keeps the hardware picker
    // template (radius 1.3); a strip grows by one fixed tile per LED (plan 2026-11-27 Task 8).
    columns = columns > 0 ? std::min(columns, count) : int(std::ceil(std::sqrt(double(count))));
    const int length = count - 1;
    const int legL = length / 2, legU = length / 3;
    for (int i = 0; i < count; ++i) {
        QPointF point;
        switch (shape) {
        case DraftShape::Ring: {
            const double angle = circle * i / count;
            point = {1.3 + 1.3 * std::cos(angle), 1.3 + 1.3 * std::sin(angle)};
            break;
        }
        case DraftShape::Strip: point = {i * kStripTile, 0}; break;
        case DraftShape::Matrix: {
            // Zigzag: odd rows run back, so consecutive addresses stay neighbours (owner 2026-11-29).
            const int row = i / columns, column = i % columns;
            point = {double(row % 2 ? columns - 1 - column : column), double(row)};
            break;
        }
        case DraftShape::Frame: {
            // Around a square, clockwise from the top left; a count not divisible by four leaves corners between LEDs.
            const double side = count / 4.0;
            const double along = i - 4 * i / count * side;
            const QPointF sides[]{{along, 0}, {side, along}, {side - along, side}, {0, side - along}};
            point = sides[4 * i / count];
            break;
        }
        case DraftShape::LShape:
            point = i <= legL ? QPointF(0, i) : QPointF(i - legL, legL);
            break;
        case DraftShape::UShape:
            if (i <= legU) point = {0, double(i)};
            else if (i <= length - legU) point = {double(i - legU), double(legU)};
            else point = {double(length - 2 * legU), double(length - i)};
            break;
        }
        draft.positions.append(point); draft.mapping.append(i);
    }
    if (shape == DraftShape::Strip) draft.category = "Strips";
    return draft;
}

static QVector<int> rowsByAddress(const ComponentDraft& draft)
{
    QVector<int> rows(draft.positions.size());
    for (int i = 0; i < rows.size(); ++i) rows[i] = i;
    std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) { return draft.mapping.value(a) < draft.mapping.value(b); });
    return rows;
}

ComponentDraft draftOfRows(const ComponentDraft& draft, const QSet<int>& rows)
{
    auto sorted = rows.values();
    std::sort(sorted.begin(), sorted.end());
    ComponentDraft part;
    for (const int row : sorted) { part.positions.append(draft.positions[row]); part.mapping.append(draft.mapping.value(row)); }
    return part;
}

ComponentDraft withReshaped(ComponentDraft draft, DraftShape shape, int columns, const QSet<int>& selected)
{
    if (!selected.isEmpty()) {
        const auto part = withReshaped(draftOfRows(draft, selected), shape, columns);
        auto sorted = selected.values();
        std::sort(sorted.begin(), sorted.end());
        for (int i = 0; i < sorted.size(); ++i) draft.positions[sorted[i]] = part.positions[i];
        return draft;
    }
    const int count = int(draft.positions.size());
    if (count == 0) return draft;
    // Positions come from the unlocked template generator; nothing but positions is taken over.
    const auto templatePoints = withShape(ComponentDraft{}, shape, count, columns).positions;
    const auto rows = rowsByAddress(draft);
    // Keep the part where it was: the template is scaled uniformly to the current LEDs' larger extent and
    // centred on them, so a reshaped RAM stick or fan stays on its artwork instead of the template origin.
    // Min/max by hand: QRectF::united ignores zero-size rects, so point rects cannot build the box.
    const auto bounds = [](const QVector<QPointF>& points) {
        double left = points.first().x(), right = left, top = points.first().y(), bottom = top;
        for (const auto& point : points) {
            left = std::min(left, point.x()); right = std::max(right, point.x());
            top = std::min(top, point.y()); bottom = std::max(bottom, point.y());
        }
        return QRectF(QPointF(left, top), QPointF(right, bottom));
    };
    const auto current = bounds(draft.positions), shapeBox = bounds(templatePoints);
    const double currentExtent = std::max(current.width(), current.height());
    const double shapeExtent = std::max(shapeBox.width(), shapeBox.height());
    const double scale = currentExtent > 1e-9 && shapeExtent > 1e-9 ? currentExtent / shapeExtent : 1.0;
    for (int i = 0; i < count; ++i) draft.positions[rows[i]] = current.center() + (templatePoints[i] - shapeBox.center()) * scale;
    return draft;
}

int matrixColumns(const ComponentDraft& draft)
{
    const auto rows = rowsByAddress(draft);
    int columns = 0;
    while (columns < rows.size() && std::abs(draft.positions[rows[columns]].y() - draft.positions[rows[0]].y()) < 1e-6) ++columns;
    return std::max(1, columns);
}

bool hasShape(const ComponentDraft& draft, DraftShape shape)
{
    if (draft.positions.isEmpty()) return false;
    // Reshaping keeps place and size, so a part that already has the shape does not move.
    const auto points = withReshaped(draft, shape, matrixColumns(draft)).positions;
    for (int i = 0; i < points.size(); ++i) {
        const auto distance = points[i] - draft.positions[i];
        if (std::abs(distance.x()) > 1e-6 || std::abs(distance.y()) > 1e-6) return false;
    }
    return true;
}

std::optional<DraftShape> detectedShape(const ComponentDraft& draft)
{
    for (const auto shape : {DraftShape::Strip, DraftShape::Matrix, DraftShape::Ring, DraftShape::Frame, DraftShape::LShape, DraftShape::UShape})
        if (hasShape(draft, shape)) return shape;
    return std::nullopt;
}

int columnsForRows(int count, int rows, int current)
{
    const int columns = (count + rows - 1) / rows;
    const int possible = (count + columns - 1) / columns;
    return rows > current && possible <= current ? std::max(1, columns - 1) : columns;
}

ComponentDraft withWireOrder(ComponentDraft draft, const QVector<int>& addressOrder)
{
    QHash<int, int> addresses;
    for (int i = 0; i < addressOrder.size(); ++i) addresses.insert(addressOrder[i], i);
    for (auto& address : draft.mapping) address = addresses.value(address, address);
    return draft;
}

ComponentDraft withPreset(ComponentDraft draft, WiringPreset preset)
{
    if (draft.positions.isEmpty()) return draft;
    // Ported from the former ComponentEditor: one reference point per address.
    QMap<int, QPointF> positions;
    for (int row = 0; row < draft.positions.size(); ++row)
        if (!positions.contains(draft.mapping[row])) positions.insert(draft.mapping[row], draft.positions[row]);
    auto order = positions.keys();
    QPointF center;
    for (const auto& point : positions) center += point;
    center /= positions.size();
    const auto key = [&](int id) {
        const auto point = positions.value(id);
        if (preset == WiringPreset::Clockwise) {
            const auto delta = point - center;
            return std::tuple{std::fmod(std::atan2(delta.x(), -delta.y()) + circle, circle), 0.0, id};
        }
        if (preset == WiringPreset::ColumnsTopToBottom) return std::tuple{double(qRound(point.x() * 10)), point.y(), id};
        return std::tuple{double(qRound(point.y() * 10)), point.x(), id};
    };
    std::sort(order.begin(), order.end(), [&](int a, int b) { return key(a) < key(b); });
    if (preset == WiringPreset::RowsSerpentine) {
        // Alternate the traversal of successive occupied rows, including across gaps.
        bool reverse = false;
        for (auto first = order.begin(); first != order.end();) {
            auto last = std::find_if(first, order.end(), [&](int id) { return std::get<0>(key(id)) != std::get<0>(key(*first)); });
            if (reverse) std::reverse(first, last);
            reverse = !reverse;
            first = last;
        }
    }
    return withWireOrder(draft, order);
}

ComponentDraft withSharedAddress(ComponentDraft draft, const QSet<int>& rows, int address)
{
    requireUnlocked(draft);
    for (const int row : rows) if (row >= 0 && row < draft.mapping.size()) draft.mapping[row] = address;
    compress(draft);
    return draft;
}

ComponentDraft withMirror(ComponentDraft draft, const QSet<int>& rows, Qt::Orientation orientation)
{
    const auto targets = targetRows(draft, rows);
    if (targets.isEmpty()) return draft;
    const auto coordinate = [&](int row) -> qreal& {
        return orientation == Qt::Horizontal ? draft.positions[row].rx() : draft.positions[row].ry();
    };
    double low = coordinate(targets.first()), high = low;
    for (const int row : targets) { low = std::min(low, double(coordinate(row))); high = std::max(high, double(coordinate(row))); }
    for (const int row : targets) coordinate(row) = low + high - coordinate(row);
    return draft;
}

ComponentDraft withRotation90(ComponentDraft draft, const QSet<int>& rows)
{
    const auto targets = targetRows(draft, rows);
    if (targets.isEmpty()) return draft;
    QRectF bounds(draft.positions[targets.first()], QSizeF());
    for (const int row : targets) {
        const auto point = draft.positions[row];
        bounds = QRectF(QPointF(std::min(bounds.left(), point.x()), std::min(bounds.top(), point.y())),
                        QPointF(std::max(bounds.right(), point.x()), std::max(bounds.bottom(), point.y())));
    }
    const auto center = bounds.center();
    // Clockwise on screen (y points down).
    for (const int row : targets) {
        const auto delta = draft.positions[row] - center;
        draft.positions[row] = {center.x() - delta.y(), center.y() + delta.x()};
    }
    return draft;
}

std::optional<QPointF> stripNextPosition(const ComponentDraft& draft)
{
    // Strimers are rows of LEDs too and continue the same way (owner decision 2026-11-29).
    const auto category = draft.positions.isEmpty() ? QString() : hardwareCategory(draft.toDefinitionUnchecked());
    if (category != "Strips" && category != "Strimers") return std::nullopt;
    // Rows by address: the strip continues after its highest address.
    QVector<int> rows(draft.positions.size());
    for (int i = 0; i < rows.size(); ++i) rows[i] = i;
    std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) { return draft.mapping.value(a) < draft.mapping.value(b); });
    const auto last = draft.positions[rows.last()];
    if (rows.size() < 2) return last + QPointF(kStripTile, 0);
    const auto direction = last - draft.positions[rows[rows.size() - 2]];
    const double length = std::hypot(direction.x(), direction.y());
    if (length < 1e-9) return last + QPointF(kStripTile, 0);
    return last + direction * (kStripTile / length);
}

ComponentDraft withAdded(ComponentDraft draft, QPointF point, int layer)
{
    requireUnlocked(draft);
    const int next = draft.mapping.isEmpty() ? 0 : *std::max_element(draft.mapping.cbegin(), draft.mapping.cend()) + 1;
    if (layer > 0 || !draft.layers.isEmpty()) { draft.layers.resize(draft.positions.size()); draft.layers.append(layer); }
    draft.positions.append(point); draft.mapping.append(next);
    return draft;
}

ComponentDraft withRemoved(ComponentDraft draft, const QSet<int>& rows)
{
    requireUnlocked(draft);
    auto sorted = rows.values();
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());
    for (const int row : sorted)
        if (row >= 0 && row < draft.positions.size()) {
            draft.positions.removeAt(row); draft.mapping.removeAt(row);
            if (!draft.layers.isEmpty()) draft.layers.removeAt(row);
        }
    compress(draft);
    return draft;
}

ComponentDraft withDuplicated(ComponentDraft draft, const QSet<int>& rows, QPointF offset)
{
    requireUnlocked(draft);
    auto sorted = rows.values();
    std::sort(sorted.begin(), sorted.end());
    for (const int row : sorted)
        if (row >= 0 && row < draft.positions.size())
            draft = withAdded(draft, draft.positions[row] + offset, draft.layers.value(row, 0));
    return draft;
}
