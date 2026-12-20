#pragma once
#include "components/ComponentCatalog.h"
#include <QSet>
#include <optional>

// Editable value form of a ComponentDefinition for the Component Editor. Plain value semantics make
// whole-draft snapshots a complete undo record; ComponentDefinition::fromJson stays the validator.
struct ComponentDraft {
    QString id, name, manufacturer, category;
    QVector<QPointF> positions;   // component units
    QVector<int> mapping;         // zero-based address per position
    QVector<int> nonPhysicalSlots;
    // Display-only depth layer per position; empty = all layer 0 (see ComponentDefinition::layers).
    // May contain empty layers while editing; toDefinition() removes them.
    QVector<int> layers;
    QRectF housing; // see ComponentDefinition::housing
    int layerCount() const;
    static ComponentDraft fromDefinition(const ComponentDefinition& definition);
    ComponentDefinition toDefinition() const;
    // Field copy without validation, for presentation (names, artwork) of drafts that may be incomplete.
    ComponentDefinition toDefinitionUnchecked() const;
    bool operator==(const ComponentDraft& other) const;
};

enum class DraftShape { Matrix, Strip, Ring, Frame, LShape, UShape };
// One LED tile of a strip in component units (owner idea 2026-11-27: a strip is a connector plus one fixed
// square tile per LED). 0.4 units is about 18 mm next to a 120 mm fan (2.6 units), a 60 LEDs/m strip.
constexpr double kStripTile = 0.4;
// Where "add LED" puts the next LED of a strip: one tile beyond the last LED (highest address) along the
// last segment's direction; nullopt for anything that is not a strip.
std::optional<QPointF> stripNextPosition(const ComponentDraft& draft);
enum class WiringPreset { RowsLeftToRight, RowsSerpentine, ColumnsTopToBottom, Clockwise };

// Replaces every LED; addresses become 0..count-1. Strip also sets the category. Matrix takes
// `columns` (0: a square, about sqrt(count)); rows follow, the last one may be shorter, wired zigzag
// (owner request 2026-11-29: Strimers are several LED rows side by side).
ComponentDraft withShape(ComponentDraft draft, DraftShape shape, int count, int columns = 0);
// Keeps every LED, its address, layer and slot and moves the existing LEDs onto `shape`, in address
// order (ties by row), so the wire order follows the shape. Allowed for count-locked drafts: fixed
// connectors may be rearranged but not resized (owner request 2026-11-26).
// Non-empty `rows` moves only those LEDs, within the place and size they have (owner request 2026-12-20).
ComponentDraft withReshaped(ComponentDraft draft, DraftShape shape, int columns = 0, const QSet<int>& rows = {});
// Only `rows` (valid row indexes), with their addresses: what a shape applied to a selection sees.
ComponentDraft draftOfRows(const ComponentDraft& draft, const QSet<int>& rows);
// Whether the LEDs, in address order, already lie on `shape` (any size and place).
bool hasShape(const ComponentDraft& draft, DraftShape shape);
// The shape a part has, if any; one row counts as a strip.
std::optional<DraftShape> detectedShape(const ComponentDraft& draft);
int matrixColumns(const ComponentDraft& draft); // LEDs in the first row, by address
// Columns of the matrix closest to `rows`. Not every row count exists (120 LEDs never make 13 rows): the next lower
// one is taken, or the next higher one when that would not leave `current`, so stepping up never sticks.
int columnsForRows(int count, int rows, int current);
ComponentDraft withPreset(ComponentDraft draft, WiringPreset preset);
// Rows share `address` (zero-based); unused addresses are compressed afterwards.
ComponentDraft withSharedAddress(ComponentDraft draft, const QSet<int>& rows, int address);
// addressOrder[i] becomes address i; addresses missing from the order keep their value.
ComponentDraft withWireOrder(ComponentDraft draft, const QVector<int>& addressOrder);
// Empty rows means every physical LED.
ComponentDraft withMirror(ComponentDraft draft, const QSet<int>& rows, Qt::Orientation orientation);
ComponentDraft withRotation90(ComponentDraft draft, const QSet<int>& rows);
// Count-changing edits throw std::invalid_argument for protocol-locked drafts (nonPhysicalSlots).
ComponentDraft withAdded(ComponentDraft draft, QPointF point, int layer = 0);
ComponentDraft withRemoved(ComponentDraft draft, const QSet<int>& rows);
ComponentDraft withDuplicated(ComponentDraft draft, const QSet<int>& rows, QPointF offset);
// Moves rows to `layer`; layerCount() creates a new layer. Throws std::invalid_argument for
// negative layers, gaps beyond layerCount() or more than 16 layers. Allowed for locked drafts.
ComponentDraft withLayer(ComponentDraft draft, const QSet<int>& rows, int layer);
bool draftLocksCount(const ComponentDraft& draft);
