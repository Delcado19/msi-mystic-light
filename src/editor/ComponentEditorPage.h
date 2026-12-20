#pragma once
class QCheckBox;
#include "ComponentDraft.h"
#include <QMessageBox>
#include <QUndoStack>
#include <QUuid>
#include <QWidget>
#include <functional>

class LightingDocument;
class ComponentCanvas;
class QButtonGroup;
class QComboBox;
class QKeyEvent;
class QDoubleSpinBox;
class QSpinBox;
class QToolButton;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;

// Full-window Component Editor (replaces the former "Custom components" dialog and Component Lab).
// Library mode edits definitions in the user's component library; instance mode edits one placed
// component and applies the result to it.
class ComponentEditorPage : public QWidget {
    Q_OBJECT
public:
    ComponentEditorPage(LightingDocument& document, const ComponentCatalog& builtIn, QWidget* parent = nullptr);
    void openLibrary(const QString& selectId = {});
    void openInstance(const QUuid& placement, bool arrangementOnly);
    // From "Attach component" > "Open in editor…" (plan 2026-11-27 Task 7): a new draft named `name`;
    // Save becomes "Save & attach" and emits savedForAttach. header["label"] names the header.
    void openNewFor(const QVariantMap& header, const QString& name);
    // Save/Discard/Cancel when there are unsaved edits; true when leaving the current draft is allowed.
    bool confirmLeave();
    bool isDirty() const { return !(draft_ == saved_); }
    const ComponentDraft& draft() const { return draft_; }
    QUndoStack* undoStack() { return &undo_; } // joins the window's undo group while the page is shown
    // Dialog hooks; tests replace them to answer without modal message boxes.
    std::function<bool(const QString&)> confirm;
    std::function<QMessageBox::StandardButton(const QString&)> askUnsaved;
    // User component folder (plan 2026-11-27 Task 5): the window asks for it before the first save.
    std::function<bool()> ensureLibrary;
    enum class DuplicateChoice { Cancel, Replace, Copy };
    std::function<DuplicateChoice(const QString& name)> askDuplicate;
    std::function<QString()> pickImportFile;
    void reloadLibrary() { refreshList(entryId_); }
    // Align / Snap menu of the window, while this page is open.
    void alignSelection(const QString& alignment);
    void setSmartGuides(bool enabled); // the Align / Snap menu switch, shared with the other canvases
signals:
    void closeRequested();
    void savedForAttach(const QString& id);
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    struct KeyBinding { std::function<bool(const QKeyEvent*)> matches; std::function<void()> action; };
    enum class Entry { None, New, Library, Copy, BuiltIn, Instance };
    QWidget* section(QVBoxLayout* column, const QString& title, bool open);
    void refreshList(const QString& selectId);
    void load(const QString& id, Entry kind);
    void applyEdit(const ComponentDraft& after, const QString& label);
    void showDraft();
    QWidget* buildLegend(); // wiring legend under the canvas with the "Shared links" switch
    bool save();
    void removeCurrent();
    void setMessage(const QString& text);
    void buildToolRail(QWidget* rail);
    void buildShapesAndWiring(QVBoxLayout* column);
    void buildShortcuts();
    void editSelection(const std::function<ComponentDraft(const ComponentDraft&, const QSet<int>&)>& operation, const QString& label);
    QSet<int> rowsForDelete() const;
    void updateHint();
    // Display-only depth layers (owner request 2026-11-25): view state, not undo state.
    void setActiveLayer(int layer);
    void moveSelectionToLayer(int layer);
    void updateLayerBox();
    LightingDocument& document_;
    ComponentCatalog builtIn_;
    ComponentDraft draft_, saved_;
    Entry entry_ = Entry::None;
    QString entryId_;
    QUuid instance_;
    bool arrangementOnly_ = false, switching_ = false;
    bool countRequested_ = false; // the user typed an LED count for the next shape
    QUndoStack undo_;
    ComponentCanvas* canvas_ = nullptr;
    QCheckBox* sharedLinks_ = nullptr; QWidget* sharedLegend_ = nullptr;
    QTreeWidget* list_ = nullptr;
    QWidget* listColumn_ = nullptr;
    QLineEdit *search_ = nullptr, *name_ = nullptr, *manufacturer_ = nullptr;
    QComboBox* category_ = nullptr;
    QLabel *title_ = nullptr, *message_ = nullptr, *counts_ = nullptr, *attachBanner_ = nullptr;
    QVariantMap attachHeader_; // non-empty while a "Save & attach" round trip is open
    QLineEdit* identity_ = nullptr;
    void addFromFile();
    QPushButton *new_ = nullptr, *import_ = nullptr, *export_ = nullptr, *delete_ = nullptr, *save_ = nullptr, *dangerDelete_ = nullptr;
    QButtonGroup* tools_ = nullptr;
    QToolButton *wireTool_ = nullptr, *grid_ = nullptr, *path_ = nullptr, *help_ = nullptr;
    QToolButton *layerView_ = nullptr, *layerBack_ = nullptr, *layerFront_ = nullptr;
    QLabel* layerLabel_ = nullptr;
    QSpinBox* moveLayer_ = nullptr;
    QSpinBox *shapeCount_ = nullptr, *address_ = nullptr;
    // Matrix rows and columns follow each other from the LED count (owner request 2026-11-29). They show only for
    // the Matrix shape, so they never turn a ring or strip into a matrix (owner decision 2026-11-30).
    QDoubleSpinBox *matrixRows_ = nullptr, *matrixColumns_ = nullptr;
    QWidget* matrixBox_ = nullptr;
    std::optional<DraftShape> shape_; // the checked shape button: the clicked one while the LEDs keep it, else detected
    int dragId_ = 0; bool dragging_ = false; // one Rows/Columns drag is one undo step
    int shapeTargetCount() const; // LEDs the next shape has: the existing ones unless a new count was typed
    void syncMatrixFields(bool fromRows = false, bool edited = false);
    // The LEDs a shape applies to: two or more selected ones, otherwise the whole part (empty). A single LED
    // stays selected after every drag and must not narrow the shapes (owner request 2026-12-20).
    QSet<int> selectedForShape() const;
    ComponentDraft shapeDraft() const { return shapeRows_.isEmpty() ? draft_ : draftOfRows(draft_, shapeRows_); }
    void syncShapeFields();
    QSet<int> shapeRows_; // selectedForShape() as the SHAPE section shows it
    QLabel* shapeCountLabel_ = nullptr;
    void applyShape(DraftShape shape, const QString& label);
    QLabel *cursor_ = nullptr, *zoom_ = nullptr, *hint_ = nullptr;
    QWidget* helpOverlay_ = nullptr;
    QVector<KeyBinding> bindings_;
    QList<QWidget*> countEditing_, wiringEditing_; // disabled for protocol-locked or fixed instances
    bool countLocked() const { return draftLocksCount(draft_) || arrangementOnly_; }
    // Built-in catalog parts are view-only; "Make a copy" creates an editable one (owner review 2026-11-26).
    bool readOnly() const { return entry_ == Entry::BuiltIn; }
    QList<QWidget*> arrangeEditing_; // mirror, rotate, layer moves: allowed on fixed counts, not on built-ins
    QList<QPushButton*> shapeButtons_; // add a shape, or rearrange the existing LEDs when the count is locked
    QLabel* wiringInfo_ = nullptr;
    QPushButton* assign_ = nullptr;
    void syncAddressField();
};
