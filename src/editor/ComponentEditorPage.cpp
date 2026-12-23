#include "ComponentEditorPage.h"
#include "HardwareArtwork.h"
#include "ComponentCanvas.h"
#include "StudioWidgets.h"
#include "StudioTheme.h"
#include <QAbstractButton>
#include <QFileInfo>
#include <QCheckBox>
#include <QPainter>
#include <QSettings>
#include <QButtonGroup>
#include <QGraphicsEllipseItem>
#include <QGridLayout>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QKeyEvent>
#include <QSlider>
#include <QSpinBox>
#include "ParameterSpinBox.h"
#include "HardwareIdentity.h"
#include "LightingDocument.h"
#include "components/ComponentLibrary.h"
#include <QDesktopServices>
#include <QProcess>
#include <QUrl>
#include <QComboBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QGraphicsScene>
#include <QSignalBlocker>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUndoCommand>
#include <QVBoxLayout>
#include <cmath>
#include <stdexcept>

namespace {
// Owner-verified list 2026-11-28 added cases, cables, shrouds and more (see components/).
const QStringList categories{"Fans", "Strips", "Strimers", "Mice", "Keyboards", "AiO", "Pumps", "RAM", "Graphics cards", "Motherboards",
    "Cables", "Case lighting", "Cases", "Chairs", "CPU coolers", "Fan frames", "GPU holders", "Light panels", "Light towers",
    "Monitors", "Power adapters", "PSU shrouds", "RAM accessories", "Reservoirs", "SSD heatsinks", "Water blocks", "Other"};

// One undo step = the whole draft before and after a finished gesture.
class DraftCommand : public QUndoCommand {
public:
    // Commands with the same mergeId (one slider drag) become one undo step; -1 never merges.
    DraftCommand(const QString& label, ComponentDraft before, ComponentDraft after, std::function<void(const ComponentDraft&)> apply, int mergeId)
        : QUndoCommand(label), before_(std::move(before)), after_(std::move(after)), apply_(std::move(apply)), mergeId_(mergeId) {}
    int id() const override { return mergeId_; }
    bool mergeWith(const QUndoCommand* other) override
    {
        after_ = static_cast<const DraftCommand*>(other)->after_;
        setObsolete(after_ == before_); // dragged back to where it started
        return true;
    }
    void redo() override { apply_(after_); }
    void undo() override { apply_(before_); }
private:
    ComponentDraft before_, after_;
    std::function<void(const ComponentDraft&)> apply_;
    int mergeId_;
};

bool deviceCopy(const QString& id) { return id.startsWith("instance.") || id.startsWith("restored."); }

QPushButton* barButton(QHBoxLayout* bar, const QString& text, const QString& name)
{
    auto* button = new QPushButton(text);
    button->setObjectName(name);
    bar->addWidget(button);
    return button;
}
}

ComponentEditorPage::ComponentEditorPage(LightingDocument& document, const ComponentCatalog& builtIn, QWidget* parent)
    : QWidget(parent), document_(document), builtIn_(builtIn)
{
    setObjectName("componentEditorPage");
    confirm = [this](const QString& text) {
        return QMessageBox::question(this, "Component Editor", text) == QMessageBox::Yes;
    };
    askUnsaved = [this](const QString& text) {
        return QMessageBox::question(this, "Component Editor", text,
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    };
    ensureLibrary = [] { return true; };
    pickImportFile = [this] { return QFileDialog::getOpenFileName(this, "Add component from file", QDir::homePath(), "Component definitions (*.json)"); };
    askDuplicate = [this](const QString& name) {
        QMessageBox box(QMessageBox::Question, "Component Editor", QString("\"%1\" is already in your components.").arg(name), QMessageBox::Cancel, this);
        auto* replace = box.addButton("Replace", QMessageBox::AcceptRole);
        auto* copy = box.addButton("Save as copy", QMessageBox::ActionRole);
        box.exec();
        return box.clickedButton() == replace ? DuplicateChoice::Replace : box.clickedButton() == copy ? DuplicateChoice::Copy : DuplicateChoice::Cancel;
    };
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 10, 12, 8); root->setSpacing(8);

    auto* bar = new QHBoxLayout; root->addLayout(bar);
    auto* back = barButton(bar, "Back", "componentBack");
    back->setToolTip("Return to the workspace");
    title_ = new QLabel; title_->setObjectName("componentTitle"); title_->setProperty("heading", true);
    bar->addSpacing(12); bar->addWidget(title_, 1);
    new_ = barButton(bar, "New", "componentNew");
    // Components are files in the user's folder (plan 2026-11-27 Task 5): no Import/Export round trip.
    import_ = barButton(bar, "Add from file…", "componentAddFromFile");
    import_->setToolTip("Check a component file and copy it into your component folder");
    export_ = barButton(bar, "Show in folder", "componentShowInFolder");
    export_->setToolTip("Open the folder that holds this component's file");
    delete_ = barButton(bar, "Delete", "componentDelete");
    auto* removeCopies = barButton(bar, "Remove copies…", "componentRemoveCopies");
    removeCopies->setToolTip("Delete placement copies that earlier builds wrote to the component folder");
    connect(removeCopies, &QPushButton::clicked, this, [this] {
        // Plan 2026-11-28 Task 3: placement arrangements live in the project now; earlier builds left copies
        // (instance.*, restored.*) as files. The open project keeps its own copy.
        try {
            const auto ids = document_.placementCopiesInLibrary();
            if (ids.isEmpty()) { setMessage("No placement copies in the component folder."); return; }
            QStringList names;
            for (const auto& id : ids) names.append(QFileInfo(componentFilePath(document_.componentLibrary(), id)).fileName());
            if (!confirm(QString("Delete %1 placement %2 from the component folder?\n\n%3\n\nProjects saved by this version keep "
                                 "their own copy. Projects saved by an earlier version that you have not opened and saved "
                                 "since will miss them.").arg(ids.size()).arg(ids.size() == 1 ? "copy" : "copies", names.join("\n"))))
                return;
            const int removed = document_.removePlacementCopies(ids);
            // A removed copy that is open here must close, or Save would write its file back (CodeRabbit PR #10).
            if (entry_ == Entry::Copy && ids.contains(entryId_) && componentFilePath(document_.componentLibrary(), entryId_).isEmpty())
                openLibrary();
            else refreshList(QString());
            setMessage(QString("Removed %1 placement %2 from the component folder.").arg(removed).arg(removed == 1 ? "copy" : "copies"));
        } catch (const std::exception& error) { setMessage(QString::fromUtf8(error.what())); }
    });
    save_ = barButton(bar, "Save", "componentSave");
    save_->setProperty("primary", true);

    attachBanner_ = new QLabel; attachBanner_->setObjectName("componentAttachBanner"); attachBanner_->setWordWrap(true);
    attachBanner_->setProperty("notice", true); attachBanner_->hide(); root->addWidget(attachBanner_);
    auto* body = new QHBoxLayout; root->addLayout(body, 1); body->setSpacing(8);
    listColumn_ = new QWidget; listColumn_->setFixedWidth(260);
    auto* listLayout = new QVBoxLayout(listColumn_); listLayout->setContentsMargins(0, 0, 0, 0);
    auto* listTitle = new QLabel("COMPONENTS"); listTitle->setProperty("section", true); listLayout->addWidget(listTitle);
    search_ = new QLineEdit; search_->setObjectName("componentSearch"); search_->setPlaceholderText("Search components");
    search_->setClearButtonEnabled(true); listLayout->addWidget(search_);
    list_ = new QTreeWidget; list_->setObjectName("componentList"); list_->setHeaderHidden(true);
    list_->setAccessibleName("Components"); listLayout->addWidget(list_, 1);
    body->addWidget(listColumn_);

    canvas_ = new ComponentCanvas;
    auto* rail = new QWidget; rail->setObjectName("componentToolRail"); rail->setFixedWidth(44);
    body->addWidget(rail);
    auto* canvasColumn = new QVBoxLayout; canvasColumn->setSpacing(6);
    canvasColumn->addWidget(canvas_, 1); canvasColumn->addWidget(buildLegend());
    body->addLayout(canvasColumn, 1);

    auto* properties = new QScrollArea; properties->setObjectName("componentProperties");
    // Wide enough for three shape buttons per row; never scroll sideways (owner review 2026-11-26).
    properties->setWidgetResizable(true); properties->setFixedWidth(400);
    properties->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* panel = new QWidget; auto* column = new QVBoxLayout(panel);
    column->setContentsMargins(0, 0, 8, 0); column->setSpacing(6);
    auto* device = section(column, "DEVICE", true);
    auto* form = new QFormLayout(device);
    name_ = new QLineEdit; name_->setObjectName("componentName"); form->addRow("Name", name_);
    manufacturer_ = new QLineEdit; manufacturer_->setObjectName("componentManufacturer");
    manufacturer_->setPlaceholderText("Generic"); form->addRow("Manufacturer", manufacturer_);
    category_ = new QComboBox; category_->setObjectName("componentCategory");
    category_->addItem("Automatic", QString());
    for (const auto& category : categories) category_->addItem(category, category);
    form->addRow("Category", category_);
    // Read-only field: the long unbreakable ID stays copyable without forcing the column wider (2026-11-26).
    identity_ = new QLineEdit; identity_->setObjectName("componentIdentity"); identity_->setReadOnly(true);
    form->addRow("ID", identity_);
    buildShapesAndWiring(column);
    column->addStretch();
    properties->setWidget(panel);
    body->addWidget(properties);

    auto* status = new QHBoxLayout; root->addLayout(status);
    message_ = new QLabel; message_->setObjectName("componentMessage"); message_->setWordWrap(true);
    counts_ = new QLabel; counts_->setObjectName("componentStatusLeds");
    cursor_ = new QLabel("grid --, --"); cursor_->setObjectName("componentStatusGrid");
    zoom_ = new QLabel; zoom_->setObjectName("componentStatusZoom");
    hint_ = new QLabel; hint_->setObjectName("componentStatusHint"); hint_->setProperty("secondary", true);
    for (auto* label : {counts_, cursor_, zoom_}) { status->addWidget(label); status->addSpacing(16); }
    // Reserve the widest text: a label growing on mouse move squeezed the word-wrapped message
    // onto two lines, and the taller status row made the whole canvas jump.
    for (auto [label, widest] : {std::pair{cursor_, "grid -0000.0, -0000.0"}, std::pair{zoom_, "zoom 9999%"}}) {
        label->ensurePolished();
        // Fixed, not minimum: on the Linux CI "zoom 1250%" came out 1 px wider than this reserve (2026-12-23). The spare
        // pixels keep such a text from being cut off.
        label->setFixedWidth(label->fontMetrics().horizontalAdvance(QString::fromLatin1(widest)) + 4);
    }
    status->addWidget(message_, 1);
    status->addWidget(hint_);
    buildToolRail(rail);
    buildShortcuts();
    connect(canvas_, &ComponentCanvas::cursorMoved, this, [this](std::optional<QPointF> point) {
        cursor_->setText(point ? QString("grid %1, %2").arg(point->x(), 0, 'f', 1).arg(point->y(), 0, 'f', 1) : QString("grid --, --"));
    });
    connect(canvas_, &ComponentCanvas::zoomChanged, this, [this](double zoom) { zoom_->setText(QString("zoom %1%").arg(qRound(zoom * 100))); });
    connect(canvas_, &ComponentCanvas::wireOrderFinished, this, [this](const QVector<int>& order) {
        applyEdit(withWireOrder(draft_, order), "Set wire order");
        tools_->button(0)->setChecked(true);
        setMessage("Wire order applied.");
    });

    connect(back, &QPushButton::clicked, this, [this] {
        if (!confirmLeave()) return;
        attachHeader_.clear(); attachBanner_->hide();
        emit closeRequested();
    });
    connect(new_, &QPushButton::clicked, this, [this] {
        if (!confirmLeave()) return;
        ComponentDraft fresh; fresh.name = "New component"; fresh.category = "Other";
        draft_ = saved_ = fresh; entry_ = Entry::New; entryId_.clear(); undo_.clear(); shape_.reset();
        { const QSignalBlocker block(list_); list_->setCurrentItem(nullptr); }
        showDraft(); canvas_->fit();
        setMessage("Add LEDs with a shape or by clicking the canvas, then Save.");
    });
    connect(import_, &QPushButton::clicked, this, [this] { addFromFile(); });
    connect(export_, &QPushButton::clicked, this, [this] {
        const auto folder = document_.componentLibrary();
        const auto path = componentFilePath(folder, entryId_);
        if (path.isEmpty()) { setMessage("This component has no file in your component folder yet."); return; }
#ifdef Q_OS_WIN
        QProcess::startDetached("explorer.exe", {"/select,", QDir::toNativeSeparators(path)});
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
#endif
    });
    connect(delete_, &QPushButton::clicked, this, [this] { removeCurrent(); });
    connect(save_, &QPushButton::clicked, this, [this] { save(); });
    connect(search_, &QLineEdit::textChanged, this, [this](const QString& text) {
        for (int group = 0; group < list_->topLevelItemCount(); ++group)
            for (int i = 0; i < list_->topLevelItem(group)->childCount(); ++i) {
                auto* item = list_->topLevelItem(group)->child(i);
                item->setHidden(!item->text(0).contains(text, Qt::CaseInsensitive));
            }
    });
    connect(list_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* current, QTreeWidgetItem* previous) {
        if (switching_ || !current || current->data(0, Qt::UserRole).toString().isEmpty()) return;
        const auto revert = [&] { switching_ = true; list_->setCurrentItem(previous); switching_ = false; };
        // Saving in confirmLeave() rebuilds the list and deletes `current` (CodeRabbit PR #10): keep its ID,
        // then let refreshList select and load it in the new list.
        const auto id = current->data(0, Qt::UserRole).toString();
        if (!confirmLeave()) { revert(); return; }
        entry_ = Entry::None;
        refreshList(id);
    });
    connect(name_, &QLineEdit::editingFinished, this, [this] {
        if (name_->text() == draft_.name) return;
        auto after = draft_; after.name = name_->text(); applyEdit(after, "Rename");
    });
    connect(manufacturer_, &QLineEdit::editingFinished, this, [this] {
        if (manufacturer_->text() == draft_.manufacturer) return;
        auto after = draft_; after.manufacturer = manufacturer_->text(); applyEdit(after, "Change manufacturer");
    });
    connect(category_, &QComboBox::currentIndexChanged, this, [this] {
        const auto value = category_->currentData().toString();
        if (value == draft_.category) return;
        auto after = draft_; after.category = value; applyEdit(after, "Change category");
    });
    connect(canvas_, &ComponentCanvas::draftEdited, this, [this](const ComponentDraft& after, const QString& label) { applyEdit(after, label); });
    showDraft();
}

QWidget* ComponentEditorPage::section(QVBoxLayout* column, const QString& title, bool open)
{
    auto* header = new QToolButton; header->setText(title); header->setCheckable(true); header->setChecked(open);
    header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); header->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); header->setProperty("section", true);
    auto* body = new QWidget; body->setVisible(open);
    connect(header, &QToolButton::toggled, body, [header, body](bool on) {
        body->setVisible(on); header->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    });
    column->addWidget(header); column->addWidget(body);
    return body;
}

void ComponentEditorPage::openLibrary(const QString& selectId)
{
    entry_ = Entry::None; entryId_.clear(); instance_ = {}; arrangementOnly_ = false;
    countRequested_ = false; // a typed count belongs to the part it was typed for (CodeRabbit PR #10)
    shape_.reset();
    listColumn_->show(); canvas_->setLocked(false);
    draft_ = saved_ = {}; undo_.clear();
    refreshList(selectId);
    if (selectId.isEmpty()) showDraft();
}

void ComponentEditorPage::openNewFor(const QVariantMap& header, const QString& name)
{
    openLibrary();
    ComponentDraft fresh; fresh.name = name.isEmpty() ? QString("New component") : name; fresh.category = "Other";
    draft_ = saved_ = fresh; entry_ = Entry::New; entryId_.clear(); undo_.clear();
    // The name is the only change so far; keep it unsaved so leaving asks before it is lost.
    saved_.name = "New component";
    attachHeader_ = header;
    attachBanner_->setText(QString("New component for %1. \"Save & attach\" saves it to your components and returns to Attach component.")
        .arg(header.value("label", header.value("channelId")).toString()));
    attachBanner_->show();
    showDraft(); canvas_->fit();
    setMessage("Add LEDs with a shape or by clicking the canvas, then Save & attach.");
}

void ComponentEditorPage::openInstance(const QUuid& placement, bool arrangementOnly)
{
    attachHeader_.clear(); attachBanner_->hide();
    for (const auto& item : document_.state().placements) if (item.id == placement) {
        instance_ = placement; arrangementOnly_ = arrangementOnly;
        entry_ = Entry::Instance; entryId_ = item.componentId;
        draft_ = saved_ = ComponentDraft::fromDefinition(document_.catalog().value(item.componentId));
        {const auto definition = document_.catalog().value(item.componentId);
         if (draft_.housing.isNull() && hardwareHousingFixed(definition)) draft_.housing = saved_.housing = hardwareBodyBounds(definition);}
        undo_.clear(); countRequested_ = false; shape_.reset();
        { const QSignalBlocker block(shapeCount_); shapeCount_->setValue(qMax(1, int(draft_.positions.size()))); }
        listColumn_->hide();
        showDraft(); canvas_->fit();
        setMessage(arrangementOnly
            ? "This connector has a fixed LED count: you can move, mirror and rotate its LEDs."
            : "Apply changes only this component in the layout. Use Back to return without changes.");
        return;
    }
    setMessage("Select a component first.");
}

void ComponentEditorPage::refreshList(const QString& selectId)
{
    switching_ = true;
    list_->clear();
    const auto custom = document_.customComponents();
    QSet<QString> used;
    for (const auto& placement : document_.state().placements) used.insert(placement.componentId);
    auto* mine = new QTreeWidgetItem(list_, {"My components"});
    auto* copies = new QTreeWidgetItem(list_);
    auto* builtIn = new QTreeWidgetItem(list_, {"Built-in"});
    QTreeWidgetItem* selected = nullptr;
    const auto add = [&](QTreeWidgetItem* group, const ComponentDefinition& definition, Entry kind) {
        auto text = hardwareName(definition);
        if (kind == Entry::Copy) {
            QStringList users;
            for (const auto& placement : document_.state().placements)
                if (placement.componentId == definition.id) users.append(document_.componentName(placement));
            text += users.isEmpty() ? "  · unused" : "  · used by " + users.join(", ");
        } else if (used.contains(definition.id)) text += "  ●";
        auto* item = new QTreeWidgetItem(group, {text});
        item->setData(0, Qt::UserRole, definition.id);
        item->setData(0, Qt::UserRole + 1, int(kind));
        item->setToolTip(0, definition.id + (used.contains(definition.id) ? "\nUsed in the open layout" : ""));
        if (definition.id == selectId) selected = item;
    };
    for (const auto& definition : custom) add(deviceCopy(definition.id) ? copies : mine, definition, deviceCopy(definition.id) ? Entry::Copy : Entry::Library);
    for (const auto& definition : builtIn_) if (!custom.contains(definition.id)) add(builtIn, definition, Entry::BuiltIn);
    copies->setText(0, QString("Device copies (%1)").arg(copies->childCount()));
    for (auto* group : {mine, copies, builtIn}) {
        group->setFlags(Qt::ItemIsEnabled);
        group->sortChildren(0, Qt::AscendingOrder);
    }
    mine->setExpanded(true); builtIn->setExpanded(true); copies->setExpanded(false);
    if (selected) { selected->parent()->setExpanded(true); list_->setCurrentItem(selected); }
    switching_ = false;
    if (!search_->text().isEmpty()) emit search_->textChanged(search_->text());
    if (selected && (entryId_ != selectId || entry_ == Entry::None)) load(selectId, Entry(selected->data(0, Qt::UserRole + 1).toInt()));
}

void ComponentEditorPage::load(const QString& id, Entry kind)
{
    const auto definition = kind == Entry::BuiltIn ? builtIn_.value(id) : document_.customComponents().value(id);
    draft_ = saved_ = ComponentDraft::fromDefinition(definition);
    entry_ = kind; entryId_ = id;
    undo_.clear();
    // Option A (2026-11-26): an existing part gets its housing from today's LED-derived frame on first
    // open; it is stored with the next save. Not a draft change, so opening never marks the part dirty.
    if (draft_.housing.isNull() && hardwareHousingFixed(definition)) draft_.housing = saved_.housing = hardwareBodyBounds(definition);
    // The LEDs field starts at the part's own count; it kept the last part's value (owner review 2026-11-26).
    // A count typed for the previous part no longer holds it there (CodeRabbit PR #10).
    countRequested_ = false; shape_.reset();
    { const QSignalBlocker block(shapeCount_); shapeCount_->setValue(qMax(1, int(draft_.positions.size()))); }
    showDraft(); canvas_->fit();
    setMessage(kind == Entry::BuiltIn ? "Built-in components are read-only. Make a copy to change it." : QString());
}

void ComponentEditorPage::applyEdit(const ComponentDraft& after, const QString& label)
{
    if (after == draft_ || entry_ == Entry::None || readOnly()) { showDraft(); return; }
    undo_.push(new DraftCommand(label, draft_, after, [this](const ComponentDraft& draft) {
        draft_ = draft;
        // Undo/redo restore name and LEDs, not which library entry Save updates (CodeRabbit PR #10).
        if (entry_ == Entry::Library || entry_ == Entry::Copy) draft_.id = entryId_;
        showDraft();
    }, dragging_ ? dragId_ : -1));
}

QWidget* ComponentEditorPage::buildLegend()
{
    // Drawn swatches matching the canvas pens; a text glyph would not match their weight (2026-11-28).
    const auto swatch = [this](bool chain) {
        auto* label = new QLabel;
        const qreal ratio = devicePixelRatioF();
        QPixmap pixmap(QSize(26, 12) * ratio); pixmap.setDevicePixelRatio(ratio); pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap); painter.setRenderHint(QPainter::Antialiasing);
        if (chain) {
            painter.setPen(QPen(studioThemeColor("@surround", 230), 5, Qt::SolidLine, Qt::RoundCap)); painter.drawLine(QPointF(3, 6), QPointF(23, 6));
            painter.setPen(QPen(studioThemeColor("@accent"), 2.5, Qt::SolidLine, Qt::RoundCap)); painter.drawLine(QPointF(3, 6), QPointF(23, 6));
        } else {
            painter.setPen(QPen(studioThemeColor("@secondary", 200), 1.5, Qt::DotLine)); painter.drawLine(QPointF(2, 6), QPointF(24, 6));
        }
        painter.end(); label->setPixmap(pixmap);
        return label;
    };
    auto* legend = new QWidget; legend->setObjectName("componentWiringLegend");
    auto* row = new QHBoxLayout(legend); row->setContentsMargins(4, 0, 4, 0); row->setSpacing(6);
    auto* chain = swatch(true); chain->setObjectName("componentLegendChain");
    row->addWidget(chain); row->addWidget(new QLabel("LED chain"));
    sharedLegend_ = new QWidget; auto* shared = new QHBoxLayout(sharedLegend_);
    shared->setContentsMargins(16, 0, 0, 0); shared->setSpacing(6);
    shared->addWidget(swatch(false));
    sharedLinks_ = new QCheckBox("Shared links (same address)"); sharedLinks_->setObjectName("componentSharedLinks");
    sharedLinks_->setToolTip("LEDs that light up together. Hover or select an LED to see all of its partners.");
    sharedLinks_->setChecked(QSettings().value("editor/componentSharedLinks", true).toBool());
    canvas_->setSharedLinksVisible(sharedLinks_->isChecked());
    connect(sharedLinks_, &QCheckBox::toggled, this, [this](bool visible) {
        QSettings().setValue("editor/componentSharedLinks", visible);
        canvas_->setSharedLinksVisible(visible);
    });
    shared->addWidget(sharedLinks_);
    row->addWidget(sharedLegend_); row->addStretch();
    return legend;
}

void ComponentEditorPage::showDraft()
{
    canvas_->setDraft(draft_);
    sharedLegend_->setVisible(canvas_->hasSharedAddresses());
    const bool open = entry_ != Entry::None;
    {
        const QSignalBlocker a(name_), b(manufacturer_), c(category_);
        name_->setText(draft_.name);
        manufacturer_->setText(draft_.manufacturer);
        const int index = category_->findData(draft_.category);
        category_->setCurrentIndex(index >= 0 ? index : 0);
    }
    for (auto* field : std::initializer_list<QWidget*>{name_, manufacturer_, category_}) field->setEnabled(open && entry_ != Entry::Instance && !readOnly());
    const int addresses = int(QSet<int>(draft_.mapping.cbegin(), draft_.mapping.cend()).size());
    counts_->setText(QString("%1 LEDs · %2 addresses").arg(draft_.positions.size()).arg(addresses));
    identity_->setText(draft_.id.isEmpty() ? "(assigned on save)" : draft_.id);
    const auto name = draft_.name.isEmpty() ? QString("Untitled component") : hardwareName(draft_.toDefinitionUnchecked());
    title_->setText(!open ? "Component Editor" : (entry_ == Entry::Instance ? "Editing " : QString()) + name + (isDirty() ? "  •" : ""));
    save_->setText(entry_ == Entry::BuiltIn ? "Make a copy" : entry_ == Entry::Instance ? "Apply" : !attachHeader_.isEmpty() ? "Save & attach" : "Save");
    save_->setEnabled(entry_ == Entry::BuiltIn || entry_ == Entry::New || (open && isDirty()));
    delete_->setEnabled(entry_ == Entry::Library || entry_ == Entry::Copy);
    if (dangerDelete_) dangerDelete_->setEnabled(delete_->isEnabled());
    // Protocol slots (e.g. keyboards) and fixed connectors keep LED count and wire order.
    const bool readOnly = this->readOnly();
    const bool countLocked = !open || this->countLocked() || readOnly;
    for (auto* widget : countEditing_) widget->setEnabled(!countLocked);
    for (auto* widget : arrangeEditing_) widget->setEnabled(open && !readOnly);
    syncShapeFields();
    wiringInfo_->setText(readOnly ? "Built-in component: make a copy to change its LEDs or wiring."
        : open && countLocked ? "This device's LED order is fixed by its controller, so it cannot be rewired here."
        : "The LED order must match the device's data line. Use the Wire tool (W) to click LEDs in order, or apply a preset.");
    for (auto* widget : wiringEditing_) widget->setEnabled(!countLocked && !draft_.positions.isEmpty());
    canvas_->setLocked(countLocked);
    canvas_->setReadOnly(readOnly);
    // Apply sends only positions and layers for these, so a housing edit would be dropped (CodeRabbit PR #10).
    canvas_->setHousingLocked(entry_ == Entry::Instance && arrangementOnly_);
    if (countLocked && tools_->checkedId() == 1) tools_->button(0)->setChecked(true);
    address_->setMaximum(qMax(1, addresses));
    syncAddressField();
    updateLayerBox();
    zoom_->setText(QString("zoom %1%").arg(qRound(canvas_->zoom() * 100)));
    updateHint();
    export_->setEnabled((entry_ == Entry::Library || entry_ == Entry::Copy) && document_.hasComponentLibrary());
}

bool ComponentEditorPage::save()
{
    const bool toLibrary = entry_ != Entry::Instance;
    if (toLibrary && !ensureLibrary()) { setMessage("Choose a folder for your components to save them."); return false; }
    try {
        // A new draft has no ID until saveComponentCopy() assigns one; validation needs a placeholder
        // (found 2026-11-27: saving a part made with "New" failed with "Missing component string: id").
        auto source = draft_;
        if (source.id.isEmpty()) source.id = "custom.new";
        auto definition = source.toDefinition();
        if (entry_ == Entry::BuiltIn || entry_ == Entry::New) {
            entryId_ = document_.saveComponentCopy(definition);
            draft_.id = entryId_; entry_ = Entry::Library;
        } else if (entry_ == Entry::Library || entry_ == Entry::Copy) document_.updateCustomComponent(definition);
        // Keep the open draft as saved: empty layers are gone after a save (owner request 2026-11-25).
        if (entry_ != Entry::Instance) draft_.layers = ComponentDraft::fromDefinition(definition).layers;
        else if (entry_ == Entry::Instance) {
            // Same rules as the former per-instance dialog: fixed connectors keep their definition and
            // only move LEDs; other placements get a variant without touching sibling placements.
            if (arrangementOnly_) document_.setComponentGeometry(instance_, definition.positions, definition.layers);
            else if (definition.toJson() != document_.catalog().value(entryId_).toJson()) document_.applyComponentVariant(instance_, definition);
            for (const auto& placement : document_.state().placements) if (placement.id == instance_) entryId_ = placement.componentId;
            draft_ = ComponentDraft::fromDefinition(document_.catalog().value(entryId_));
        } else return false;
        saved_ = draft_;
        if (entry_ != Entry::Instance) refreshList(entryId_);
        showDraft();
        if (entry_ == Entry::Instance) setMessage("Applied " + hardwareName(definition) + ".");
        else if (document_.hasComponentLibrary())
            setMessage(QString("\"%1\" saved to %2").arg(definition.name, QDir::toNativeSeparators(document_.componentLibrary())));
        else setMessage("Saved " + hardwareName(definition) + ".");
        if (!attachHeader_.isEmpty() && entry_ == Entry::Library) {
            attachHeader_.clear(); attachBanner_->hide(); showDraft();
            emit savedForAttach(entryId_);
        }
        return true;
    } catch (const std::exception& error) {
        // The draft stays as it is (still unsaved), so nothing is lost when the folder is unavailable.
        setMessage(toLibrary ? QString("Could not save \"%1\": %2").arg(draft_.name, QString::fromUtf8(error.what())) : QString::fromUtf8(error.what()));
        return false;
    }
}

void ComponentEditorPage::removeCurrent()
{
    if (entry_ != Entry::Library && entry_ != Entry::Copy) return;
    try {
        // removeCustomComponent explains which placements block the deletion.
        if (!document_.componentUsers(entryId_).isEmpty()) { document_.removeCustomComponent(entryId_); return; }
        if (!confirm(QString("Delete \"%1\"? This cannot be undone. Layouts that still use it will report it as missing.").arg(draft_.name))) return;
        document_.removeCustomComponent(entryId_);
        const auto name = draft_.name;
        entry_ = Entry::None; entryId_.clear(); draft_ = saved_ = {}; undo_.clear();
        refreshList({});
        showDraft();
        setMessage("Deleted " + name + ".");
    } catch (const std::exception& error) { setMessage(QString::fromUtf8(error.what())); }
}

void ComponentEditorPage::alignSelection(const QString& alignment)
{
    if (const auto reason = canvas_->alignSelection(alignment); !reason.isEmpty()) setMessage(reason);
}

void ComponentEditorPage::setSmartGuides(bool enabled) { canvas_->setSmartGuides(enabled); }

void ComponentEditorPage::addFromFile()
{
    const auto file = pickImportFile();
    // The open draft is settled first; Cancel keeps it and imports nothing (CodeRabbit PR #10).
    if (file.isEmpty() || !confirmLeave() || !ensureLibrary()) return;
    const auto fileName = QFileInfo(file).fileName();
    try {
        ComponentDefinition definition;
        try { definition = loadComponentDefinition(file); }
        catch (const std::exception& error) { throw std::invalid_argument(QString("Could not add %1: %2").arg(fileName, QString::fromUtf8(error.what())).toStdString()); }
        QString id;
        const bool builtIn = document_.installedCatalog().contains(definition.id);
        if (builtIn || document_.customComponents().contains(definition.id)) {
            const auto choice = askDuplicate(definition.name);
            if (choice == DuplicateChoice::Cancel) return;
            // A built-in cannot be replaced; it always becomes a copy.
            if (choice == DuplicateChoice::Replace && !builtIn) { document_.updateCustomComponent(definition); id = definition.id; }
            else id = document_.saveComponentCopy(definition);
        } else id = document_.registerComponent(definition);
        // Load it even when it is the open entry: after Replace the editor must show the imported version.
        entry_ = Entry::None;
        refreshList(id);
        setMessage(QString("\"%1\" added to %2").arg(definition.name, QDir::toNativeSeparators(document_.componentLibrary())));
    } catch (const std::exception& error) {
        const auto text = QString::fromUtf8(error.what());
        setMessage(text.startsWith("Could not add") ? text : QString("Could not add %1: %2").arg(fileName, text));
    }
}

bool ComponentEditorPage::confirmLeave()
{
    if (!isDirty()) return true;
    switch (askUnsaved(QString("Save changes to \"%1\"?").arg(draft_.name))) {
    case QMessageBox::Save: return save();
    case QMessageBox::Discard: draft_ = saved_; undo_.clear(); showDraft(); return true;
    default: return false;
    }
}

void ComponentEditorPage::setMessage(const QString& text) { message_->setText(text); }

void ComponentEditorPage::buildToolRail(QWidget* rail)
{
    auto* layout = new QVBoxLayout(rail); layout->setContentsMargins(4, 0, 4, 0); layout->setSpacing(4);
    tools_ = new QButtonGroup(this); tools_->setExclusive(true);
    const auto tool = [&](const QString& name, const QString& icon, const QString& tip, bool checkable = false) {
        auto* button = new QToolButton; button->setObjectName(name);
        button->setIcon(studioToolIcon(icon)); button->setIconSize({20, 20}); button->setFixedSize(36, 36);
        button->setToolTip(tip); button->setAccessibleName(tip.section(" (", 0, 0)); button->setCheckable(checkable);
        layout->addWidget(button, 0, Qt::AlignHCenter);
        return button;
    };
    const auto separator = [&] { auto* line = new QFrame; line->setFrameShape(QFrame::HLine); layout->addWidget(line); };
    auto* select = tool("componentToolSelect", "select", "Edit LEDs (V): click to add, drag to move, right-click to delete", true);
    wireTool_ = tool("componentToolWire", "wire", "Wire order (W): click LEDs in data order", true);
    tools_->addButton(select, 0); tools_->addButton(wireTool_, 1); select->setChecked(true);
    connect(tools_, &QButtonGroup::idToggled, this, [this](int id, bool on) {
        if (!on) return;
        canvas_->setTool(id == 1 ? ComponentCanvas::Tool::Wire : ComponentCanvas::Tool::Select);
        updateHint();
    });
    separator();
    auto* duplicate = tool("componentDuplicate", "duplicate", "Duplicate selection (D)");
    auto* mirrorH = tool("componentMirrorH", "mirror-h", "Mirror horizontally (M)");
    auto* mirrorV = tool("componentMirrorV", "mirror-v", "Mirror vertically (Shift+M)");
    auto* rotate = tool("componentRotate", "rotate", "Rotate 90 degrees clockwise (R)");
    auto* remove = tool("componentDeleteLeds", "delete", "Delete selected LEDs (Del)");
    separator();
    grid_ = tool("componentGridToggle", "grid", "Show grid (G)", true); grid_->setChecked(true);
    path_ = tool("componentPathToggle", "path", "Show wire path (P)", true); path_->setChecked(true);
    separator();
    auto* zoomIn = tool("componentZoomIn", "zoom-in", "Zoom in (+)");
    auto* zoomOut = tool("componentZoomOut", "zoom-out", "Zoom out (-)");
    auto* fit = tool("componentFit", "fit", "Fit LEDs (0)");
    separator();
    // Layer box below the tools (owner sketch 2026-11-25): view toggle, next layer back, active/count, front.
    layerView_ = tool("componentLayerView", "layers", "Show all layers (inactive layers are dimmed and locked)", true);
    layerBack_ = tool("componentLayerBack", "layer-back", "Next layer back (PgUp)");
    layerLabel_ = new QLabel("1/1"); layerLabel_->setObjectName("componentLayerLabel"); layerLabel_->setAlignment(Qt::AlignCenter);
    layerLabel_->setToolTip("Active layer / layers. Layer 1 is the front."); layout->addWidget(layerLabel_);
    layerFront_ = tool("componentLayerFront", "layer-front", "Next layer to the front (PgDn)");
    connect(layerView_, &QToolButton::toggled, canvas_, &ComponentCanvas::setAllLayersVisible);
    connect(layerBack_, &QToolButton::clicked, this, [this] { setActiveLayer(canvas_->activeLayer() + 1); });
    connect(layerFront_, &QToolButton::clicked, this, [this] { setActiveLayer(canvas_->activeLayer() - 1); });
    layout->addStretch();
    help_ = tool("componentHelp", "help", "Help and shortcuts (?)");
    countEditing_ << duplicate << remove << wireTool_;
    arrangeEditing_ << mirrorH << mirrorV << rotate;
    connect(duplicate, &QToolButton::clicked, this, [this] {
        editSelection([](const ComponentDraft& d, const QSet<int>& rows) { return rows.isEmpty() ? d : withDuplicated(d, rows, {1, 1}); }, "Duplicate LEDs");
    });
    connect(mirrorH, &QToolButton::clicked, this, [this] {
        editSelection([](const ComponentDraft& d, const QSet<int>& rows) { return withMirror(d, rows, Qt::Horizontal); }, "Mirror horizontally");
    });
    connect(mirrorV, &QToolButton::clicked, this, [this] {
        editSelection([](const ComponentDraft& d, const QSet<int>& rows) { return withMirror(d, rows, Qt::Vertical); }, "Mirror vertically");
    });
    connect(rotate, &QToolButton::clicked, this, [this] {
        editSelection([](const ComponentDraft& d, const QSet<int>& rows) { return withRotation90(d, rows); }, "Rotate");
    });
    connect(remove, &QToolButton::clicked, this, [this] {
        const auto rows = rowsForDelete();
        if (rows.isEmpty()) return;
        editSelection([rows](const ComponentDraft& d, const QSet<int>&) { return withRemoved(d, rows); }, "Delete LEDs");
    });
    connect(grid_, &QToolButton::toggled, canvas_, &ComponentCanvas::setGridVisible);
    connect(path_, &QToolButton::toggled, canvas_, &ComponentCanvas::setPathVisible);
    connect(zoomIn, &QToolButton::clicked, canvas_, [this] { canvas_->zoomBy(1.25); });
    connect(zoomOut, &QToolButton::clicked, canvas_, [this] { canvas_->zoomBy(0.8); });
    connect(fit, &QToolButton::clicked, canvas_, &ComponentCanvas::fit);

    auto* overlay = new QFrame(this); overlay->setObjectName("componentHelpOverlay");
    overlay->setProperty("popup", true); overlay->setAutoFillBackground(true); overlay->setFrameShape(QFrame::StyledPanel);
    helpOverlay_ = overlay;
    auto* helpLayout = new QVBoxLayout(overlay); helpLayout->setContentsMargins(20, 16, 20, 16);
    auto* text = new QLabel(
        "<h3>Help &amp; shortcuts</h3>"
        "<p>A component is a set of LEDs with positions and a data (wire) order. Add LEDs with a shape or by "
        "clicking the canvas, set the order with the Wire tool or a preset, then Save.</p>"
        "<table cellspacing=\"6\">"
        "<tr><td><b>Click</b> empty grid</td><td>add LED</td><td><b>Right-click</b> LED</td><td>delete it</td></tr>"
        "<tr><td><b>Drag</b> LED</td><td>move selection</td><td><b>Drag</b> empty grid</td><td>box select</td></tr>"
        "<tr><td><b>Shift+click/drag</b></td><td>add to selection</td><td><b>Middle-drag</b> / Space+drag</td><td>pan</td></tr>"
        "<tr><td><b>Scroll</b></td><td>zoom at cursor</td><td><b>Alt</b> while dragging</td><td>ignore grid and guides</td></tr>"
        "<tr><td><b>V</b></td><td>edit tool</td><td><b>W</b></td><td>wire order tool</td></tr>"
        "<tr><td><b>R</b></td><td>rotate 90 degrees clockwise</td><td><b>D</b></td><td>duplicate selection</td></tr>"
        "<tr><td><b>M</b> / <b>Shift+M</b></td><td>mirror H / V</td><td><b>Del</b> / Backspace</td><td>delete selection or LED under cursor</td></tr>"
        "<tr><td><b>Ctrl+Z</b></td><td>undo</td><td><b>Ctrl+Y</b> / Ctrl+Shift+Z</td><td>redo</td></tr>"
        "<tr><td><b>Ctrl+A</b></td><td>select all</td><td><b>Esc</b></td><td>leave wire mode / clear selection</td></tr>"
        "<tr><td><b>G</b> / <b>P</b></td><td>grid / wire path</td><td><b>+</b> / <b>-</b> / <b>0</b></td><td>zoom in / out / fit</td></tr>"
        "<tr><td><b>PgUp</b> / <b>PgDn</b></td><td>next layer back / front</td><td><b>Ctrl+PgUp</b> / <b>Ctrl+PgDn</b></td><td>move selection one layer back / front</td></tr>"
        "</table>"
        "<p>Shapes arrange the whole part; with two or more LEDs selected, only those.</p>"
        "<p>Layers separate LEDs that sit behind each other (e.g. front and back ring of a fan). They only "
        "affect this editor; effects use the LED positions.</p>");
    text->setWordWrap(true); text->setTextFormat(Qt::RichText); helpLayout->addWidget(text);
    auto* close = new QPushButton("Got it"); close->setProperty("primary", true);
    helpLayout->addWidget(close, 0, Qt::AlignRight);
    overlay->hide();
    connect(close, &QPushButton::clicked, overlay, &QWidget::hide);
    connect(help_, &QToolButton::clicked, this, [this] {
        helpOverlay_->setVisible(!helpOverlay_->isVisible());
        helpOverlay_->resize(qMin(720, width() - 80), helpOverlay_->sizeHint().height());
        helpOverlay_->move((width() - helpOverlay_->width()) / 2, (height() - helpOverlay_->height()) / 2);
        helpOverlay_->raise();
    });
}

// The address field mirrors the selection (owner review 2026-11-26: it always showed 1).
void ComponentEditorPage::syncAddressField()
{
    if (!address_ || !assign_) return;
    const auto rows = canvas_->selectedRows();
    QSet<int> addresses;
    for (const int row : rows) if (row >= 0 && row < draft_.mapping.size()) addresses.insert(draft_.mapping[row]);
    const bool editable = !countLocked() && !readOnly() && !draft_.positions.isEmpty() && entry_ != Entry::None;
    const QSignalBlocker block(address_);
    address_->setSpecialValueText(addresses.size() > 1 ? "mixed" : " ");
    address_->setValue(addresses.size() == 1 ? *addresses.cbegin() + 1 : 0);
    address_->setEnabled(editable && !addresses.isEmpty());
    assign_->setEnabled(address_->isEnabled() && address_->value() > 0);
}

QSet<int> ComponentEditorPage::selectedForShape() const
{
    auto rows = canvas_->selectedRows();
    rows.removeIf([this](int row) { return row < 0 || row >= draft_.positions.size(); });
    return rows.size() < 2 || rows.size() == draft_.positions.size() ? QSet<int>{} : rows;
}

void ComponentEditorPage::syncShapeFields()
{
    if (const auto rows = selectedForShape(); rows != shapeRows_) { shapeRows_ = rows; shape_.reset(); countRequested_ = false; }
    const bool open = entry_ != Entry::None, selection = !shapeRows_.isEmpty();
    const bool countLocked = !open || this->countLocked() || readOnly();
    const auto part = shapeDraft();
    const int existing = int(part.positions.size());
    if ((!countRequested_ && existing > 0) || (open && countLocked)) { const QSignalBlocker block(shapeCount_); shapeCount_->setValue(qMax(1, existing)); }
    shapeCount_->setEnabled(!countLocked && !selection);
    shapeCountLabel_->setText(selection ? "Selected LEDs" : "LEDs");
    if (!open || existing == 0) shape_.reset();
    else if (!shape_ || !hasShape(part, *shape_)) shape_ = detectedShape(part);
    syncMatrixFields();
    // Shapes stay usable on fixed parts: they rearrange the existing LEDs, whose count the field shows.
    for (auto* button : shapeButtons_) {
        button->setEnabled(open && !readOnly() && (!countLocked || existing > 0));
        const auto shape = button->text().toLower();
        button->setToolTip(selection ? QString("Arrange the %1 selected LEDs as a %2; the others stay where they are").arg(existing).arg(shape)
            : countLocked ? QString("Arrange the %1 existing LEDs as a %2").arg(existing).arg(shape)
            : "Arrange the LEDs as a " + shape + ". The same LED count keeps their wiring; another count replaces them. With two or more LEDs selected, only those are arranged.");
    }
}

int ComponentEditorPage::shapeTargetCount() const
{
    if (!shapeRows_.isEmpty()) return int(shapeRows_.size());
    const int existing = int(draft_.positions.size());
    return countLocked() || (existing > 0 && (!countRequested_ || shapeCount_->value() == existing)) ? existing : shapeCount_->value();
}

void ComponentEditorPage::syncMatrixFields(bool fromRows, bool edited)
{
    if (!matrixRows_ || !matrixColumns_) return;
    const int count = std::max(1, shapeTargetCount());
    const QSignalBlocker a(matrixRows_), b(matrixColumns_);
    const bool matrix = shape_ == DraftShape::Matrix;
    const auto rowsFor = [count](double columns) { return int(std::ceil(count / columns)); };
    const int square = int(std::ceil(std::sqrt(double(count))));
    if (fromRows) matrixColumns_->setValue(columnsForRows(count, int(matrixRows_->value()), rowsFor(matrixColumns_->value())));
    matrixRows_->setMaximum(count); matrixColumns_->setMaximum(count);
    // Another shape becomes a square matrix first; a typed but not yet applied LED count keeps the chosen columns.
    if (!matrix) matrixColumns_->setValue(square);
    else if (const auto part = shapeDraft(); !edited && count == int(part.positions.size())) matrixColumns_->setValue(matrixColumns(part));
    // Any count is allowed; the last row is shorter when it does not divide (owner 2026-11-29).
    matrixRows_->setValue(rowsFor(matrixColumns_->value()));
    matrixColumns_->setProperty("defaultValue", square); matrixRows_->setProperty("defaultValue", rowsFor(square));
    matrixBox_->setVisible(matrix);
    for (int i = 0; i < shapeButtons_.size(); ++i) shapeButtons_[i]->setChecked(shape_ && int(*shape_) == i); // DraftShape order
    syncSliderFields(matrixBox_);
}

void ComponentEditorPage::applyShape(DraftShape shape, const QString& label)
{
    try {
        // A fixed LED count, or an unchanged one, reshapes the existing LEDs and keeps their wiring;
        // only a different count replaces them (owner review 2026-11-26: L-Shape turned a 16-LED
        // strip into one LED because the field still held another part's count).
        // The field follows the part until the user types a count (CodeRabbit PR #10: it went stale
        // after LEDs were added on the canvas, and a shape click then replaced all of them).
        shape_ = shape;
        const int existing = int(draft_.positions.size());
        const int columns = shape == DraftShape::Matrix && matrixColumns_ ? int(matrixColumns_->value()) : 0;
        if (!shapeRows_.isEmpty()) applyEdit(withReshaped(draft_, shape, columns, shapeRows_), "Arrange selected LEDs as " + label);
        else if (countLocked() || (existing > 0 && (!countRequested_ || shapeCount_->value() == existing))) applyEdit(withReshaped(draft_, shape, columns), "Arrange as " + label);
        else applyEdit(withShape(draft_, shape, shapeCount_->value(), columns), "Replace with " + label);
        countRequested_ = false;
        showDraft(); // the count is applied now, and a click on the current shape must not uncheck it
        if (!dragging_ && shapeRows_.isEmpty()) canvas_->fit(); // owner report 2026-11-27: a new 16-LED strip appeared as a tiny clump
    } catch (const std::exception& error) { showDraft(); setMessage(QString::fromUtf8(error.what())); }
}

void ComponentEditorPage::buildShapesAndWiring(QVBoxLayout* column)
{
    auto* shapes = section(column, "SHAPE", true);
    auto* shapeLayout = new QGridLayout(shapes); shapeLayout->setContentsMargins(0, 0, 0, 0);
    const QList<QPair<QString, DraftShape>> shapeButtons{{"Matrix", DraftShape::Matrix}, {"Strip", DraftShape::Strip},
        {"Ring", DraftShape::Ring}, {"Frame", DraftShape::Frame}, {"L-Shape", DraftShape::LShape}, {"U-Shape", DraftShape::UShape}};
    for (int i = 0; i < shapeButtons.size(); ++i) {
        const auto label = shapeButtons[i].first;
        const auto shape = shapeButtons[i].second;
        auto* button = new QPushButton(label); button->setObjectName("componentShape" + QString(label).remove('-'));
        button->setCheckable(true); // checked: the part has this shape
        button->setIcon(studioToolIcon("shape-" + QString(label).remove('-').toLower()));
        shapeLayout->addWidget(button, i / 3, i % 3);
        shapeButtons_ << button;
        connect(button, &QPushButton::clicked, this, [this, shape, label] { applyShape(shape, label); });
    }
    shapeCount_ = new QSpinBox; shapeCount_->setObjectName("componentShapeCount"); shapeCount_->setRange(1, 1024);
    shapeCount_->setValue(12); shapeCount_->setAccessibleName("LEDs in the new shape");
    auto* countRow = new QHBoxLayout; shapeCountLabel_ = new QLabel("LEDs"); countRow->addWidget(shapeCountLabel_); countRow->addWidget(shapeCount_, 1);
    shapeLayout->addLayout(countRow, 2, 0, 1, 3);
    connect(shapeCount_, &QSpinBox::valueChanged, this, [this] { countRequested_ = true; syncMatrixFields(); });
    matrixBox_ = new QWidget; matrixBox_->setObjectName("componentMatrixBox");
    auto* matrixForm = new QFormLayout(matrixBox_); matrixForm->setContentsMargins(0, 0, 0, 0);
    const auto matrixField = [&](const QString& label, const QString& name, const QString& tip) {
        auto* field = new ParameterSpinBox; field->setObjectName(name); field->setRange(1, 1024);
        field->setAccessibleName("Matrix " + label.toLower()); field->setToolTip(tip);
        auto* row = sliderField(field); matrixForm->addRow(label, row);
        auto* slider = row->findChild<QSlider*>();
        connect(slider, &QSlider::sliderPressed, this, [this] { dragging_ = true; ++dragId_; });
        connect(slider, &QSlider::sliderReleased, this, [this] { dragging_ = false; if (shapeRows_.isEmpty()) canvas_->fit(); });
        return field;
    };
    matrixRows_ = matrixField("Rows", "componentMatrixRows", "Rows of the matrix; the columns follow, the last row may be shorter");
    matrixColumns_ = matrixField("Columns", "componentMatrixColumns", "LEDs per matrix row; the rows follow");
    shapeLayout->addWidget(matrixBox_, 3, 0, 1, 3);
    arrangeEditing_ << matrixRows_ << matrixColumns_;
    for (auto* field : {matrixRows_, matrixColumns_})
        connect(field, &QDoubleSpinBox::valueChanged, this, [this, field] {
            syncMatrixFields(field == matrixRows_, true); applyShape(DraftShape::Matrix, "Matrix");
        });
    syncMatrixFields();

    auto* wiring = section(column, "WIRING", true);
    auto* wiringLayout = new QVBoxLayout(wiring); wiringLayout->setContentsMargins(0, 0, 0, 0);
    auto* info = new QLabel; wiringInfo_ = info;
    info->setWordWrap(true); info->setProperty("secondary", true); wiringLayout->addWidget(info);
    const QList<QPair<QString, WiringPreset>> presets{{"Rows: left to right", WiringPreset::RowsLeftToRight},
        {"Rows: serpentine", WiringPreset::RowsSerpentine}, {"Columns: top to bottom", WiringPreset::ColumnsTopToBottom},
        {"Clockwise around center", WiringPreset::Clockwise}};
    const QStringList presetNames{"RowsLeftToRight", "RowsSerpentine", "ColumnsTopToBottom", "Clockwise"};
    for (int i = 0; i < presets.size(); ++i) {
        auto* button = new QPushButton(presets[i].first); button->setObjectName("componentPreset" + presetNames[i]);
        wiringLayout->addWidget(button); wiringEditing_ << button;
        const auto preset = presets[i].second;
        const auto label = presets[i].first;
        connect(button, &QPushButton::clicked, this, [this, preset, label] { applyEdit(withPreset(draft_, preset), "Wiring: " + label); });
    }
    auto* shareRow = new QHBoxLayout; wiringLayout->addLayout(shareRow);
    {auto* explanation = new QLabel("Address = position on the data line. Select LEDs, enter a number and press Assign; "
                                    "LEDs with the same address always show the same color.");
     explanation->setObjectName("componentAddressHelp"); explanation->setWordWrap(true); explanation->setProperty("secondary", true);
     wiringLayout->addWidget(explanation);}
    shareRow->addWidget(new QLabel("Address"));
    // 0 is the "no single value" state: blank without a selection, "mixed" for differing addresses.
    address_ = new QSpinBox; address_->setObjectName("componentAddress"); address_->setRange(0, 1);
    address_->setAccessibleName("LED address for the selected LEDs"); shareRow->addWidget(address_, 1);
    address_->setToolTip("Position of the selected LEDs on the device's data line. Give several LEDs the same "
        "address to make them always show the same colour, e.g. the front and back ring of a fan.");
    auto* assign = new QPushButton("Assign"); assign->setObjectName("componentAssignAddress"); assign_ = assign;
    assign->setToolTip("Give the selected LEDs this address so they share one color");
    shareRow->addWidget(assign);
    wiringEditing_ << address_ << assign;
    connect(canvas_->scene(), &QGraphicsScene::selectionChanged, this, [this] { syncAddressField(); });
    connect(canvas_, &ComponentCanvas::ledSelectionChanged, this, [this] { if (selectedForShape() != shapeRows_) syncShapeFields(); });
    connect(assign, &QPushButton::clicked, this, [this] {
        editSelection([this](const ComponentDraft& d, const QSet<int>& rows) {
            return rows.isEmpty() ? d : withSharedAddress(d, rows, address_->value() - 1);
        }, "Share address");
    });
    // Typing an address only arms Assign. It used to reselect the LEDs that already had that address,
    // which threw away the user's selection before Assign (owner flow 2026-11-26: double-ring fan).
    connect(address_, &QSpinBox::valueChanged, this, [this](int value) { assign_->setEnabled(address_->isEnabled() && value > 0); });

    auto* layers = section(column, "LAYERS", true);
    auto* layersLayout = new QVBoxLayout(layers); layersLayout->setContentsMargins(0, 0, 0, 0);
    auto* layersInfo = new QLabel("Layers separate LEDs behind each other. They do not change positions or effects.");
    layersInfo->setWordWrap(true); layersInfo->setProperty("secondary", true); layersLayout->addWidget(layersInfo);
    auto* moveRow = new QHBoxLayout; layersLayout->addLayout(moveRow);
    moveRow->addWidget(new QLabel("Layer"));
    moveLayer_ = new QSpinBox; moveLayer_->setObjectName("componentMoveLayer"); moveLayer_->setRange(1, 2);
    moveLayer_->setToolTip("The highest value creates a new layer"); moveLayer_->setAccessibleName("Target layer for the selected LEDs");
    moveRow->addWidget(moveLayer_, 1);
    auto* moveApply = new QPushButton("Move selected"); moveApply->setObjectName("componentMoveLayerApply"); arrangeEditing_ << moveApply;
    moveApply->setToolTip("Move the selected LEDs to this layer"); moveRow->addWidget(moveApply);
    connect(moveApply, &QPushButton::clicked, this, [this] { moveSelectionToLayer(moveLayer_->value() - 1); });

    auto* danger = section(column, "DANGER ZONE", false);
    auto* dangerLayout = new QVBoxLayout(danger); dangerLayout->setContentsMargins(0, 0, 0, 0);
    auto* clear = new QPushButton("Clear all LEDs"); clear->setObjectName("componentClearAll"); clear->setProperty("danger", true);
    dangerLayout->addWidget(clear); countEditing_ << clear;
    connect(clear, &QPushButton::clicked, this, [this] {
        if (draft_.positions.isEmpty()) return;
        editSelection([](const ComponentDraft& d, const QSet<int>&) {
            QSet<int> all; for (int row = 0; row < d.positions.size(); ++row) all.insert(row);
            return withRemoved(d, all);
        }, "Clear all LEDs");
    });
    // Same enablement as the top-bar Delete (owner report 2026-11-27: it did nothing on an unsaved new part).
    auto* removeDefinition = dangerDelete_ = new QPushButton("Delete component"); removeDefinition->setObjectName("componentDangerDelete");
    removeDefinition->setProperty("danger", true); dangerLayout->addWidget(removeDefinition);
    connect(removeDefinition, &QPushButton::clicked, this, [this] { removeCurrent(); });
}

void ComponentEditorPage::buildShortcuts()
{
    // Keys are matched in eventFilter() instead of QShortcut: identical menu shortcuts of the main
    // window (Undo, Redo, ...) would otherwise make both ambiguous and neither would fire.
    const auto bind = [this](const QKeySequence& keys, std::function<void()> action) {
        bindings_.append({[keys](const QKeyEvent* event) {
            if (keys == QKeySequence(QKeySequence::Undo)) return event->matches(QKeySequence::Undo);
            const auto modifiers = event->modifiers() & ~Qt::KeypadModifier;
            if (keys == QKeySequence(QKeyCombination(modifiers, Qt::Key(event->key())))) return true;
            // Punctuation such as "?" or "+" may need Shift depending on the keyboard layout.
            return (modifiers & Qt::ShiftModifier) && (event->key() < Qt::Key_A || event->key() > Qt::Key_Z)
                && keys == QKeySequence(QKeyCombination(modifiers & ~Qt::ShiftModifier, Qt::Key(event->key())));
        }, std::move(action)});
    };
    qApp->installEventFilter(this);
    const auto click = [this](const char* name) {
        return [this, name] { if (auto* b = findChild<QAbstractButton*>(name); b && b->isEnabled()) b->click(); };
    };
    bind(QKeySequence(Qt::Key_V), [this] { tools_->button(0)->setChecked(true); });
    bind(QKeySequence(Qt::Key_W), [this] { if (wireTool_->isEnabled()) wireTool_->setChecked(true); });
    bind(QKeySequence(Qt::Key_R), click("componentRotate"));
    bind(QKeySequence(Qt::Key_D), click("componentDuplicate"));
    bind(QKeySequence(Qt::Key_M), click("componentMirrorH"));
    bind(QKeySequence(Qt::SHIFT | Qt::Key_M), click("componentMirrorV"));
    bind(QKeySequence(Qt::Key_Delete), click("componentDeleteLeds"));
    bind(QKeySequence(Qt::Key_Backspace), click("componentDeleteLeds"));
    // The shape is read from the restored LEDs: one row is a strip again, not the matrix it was made from.
    bind(QKeySequence::Undo, [this] { shape_.reset(); undo_.undo(); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_Y), [this] { shape_.reset(); undo_.redo(); });
    bind(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), [this] { shape_.reset(); undo_.redo(); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_A), [this] {
        QSet<int> all; for (int row = 0; row < draft_.positions.size(); ++row) all.insert(row);
        canvas_->selectRows(all);
    });
    bind(QKeySequence(Qt::Key_Escape), [this] {
        if (helpOverlay_->isVisible()) helpOverlay_->hide();
        else if (tools_->checkedId() == 1) tools_->button(0)->setChecked(true);
        else canvas_->selectRows({});
    });
    bind(QKeySequence(Qt::Key_G), [this] { grid_->toggle(); });
    bind(QKeySequence(Qt::Key_P), [this] { path_->toggle(); });
    bind(QKeySequence(Qt::Key_Plus), [this] { canvas_->zoomBy(1.25); });
    bind(QKeySequence(Qt::Key_Equal), [this] { canvas_->zoomBy(1.25); });
    bind(QKeySequence(Qt::Key_Minus), [this] { canvas_->zoomBy(0.8); });
    bind(QKeySequence(Qt::Key_0), [this] { canvas_->fit(); });
    bind(QKeySequence(Qt::Key_Question), [this] { help_->click(); });
    bind(QKeySequence(Qt::Key_PageUp), [this] { setActiveLayer(canvas_->activeLayer() + 1); });
    bind(QKeySequence(Qt::Key_PageDown), [this] { setActiveLayer(canvas_->activeLayer() - 1); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_PageUp), [this] { moveSelectionToLayer(canvas_->activeLayer() + 1); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_PageDown), [this] { if (canvas_->activeLayer() > 0) moveSelectionToLayer(canvas_->activeLayer() - 1); });
}

bool ComponentEditorPage::eventFilter(QObject* watched, QEvent* event)
{
    if ((event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) && isVisible()) {
        auto* widget = qobject_cast<QWidget*>(watched);
        // Text fields keep their own editing keys (Ctrl+Z in a name field undoes typing).
        if (widget && (widget == this || isAncestorOf(widget)) && !qobject_cast<QLineEdit*>(widget) && !qobject_cast<QAbstractSpinBox*>(widget)) {
            const auto* key = static_cast<QKeyEvent*>(event);
            for (const auto& binding : bindings_) if (binding.matches(key)) {
                event->accept(); // ShortcutOverride: deliver as a key press instead of a window shortcut
                if (event->type() == QEvent::KeyPress) binding.action();
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ComponentEditorPage::editSelection(const std::function<ComponentDraft(const ComponentDraft&, const QSet<int>&)>& operation, const QString& label)
{
    try { applyEdit(operation(draft_, canvas_->selectedRows()), label); }
    catch (const std::exception& error) { setMessage(QString::fromUtf8(error.what())); }
}

QSet<int> ComponentEditorPage::rowsForDelete() const
{
    auto rows = canvas_->selectedRows();
    if (!rows.isEmpty()) return rows;
    // Without a selection, Delete removes the LED under the mouse pointer.
    for (auto* item : canvas_->items(canvas_->viewport()->mapFromGlobal(QCursor::pos()))) {
        auto* led = item->parentItem() ? item->parentItem() : item;
        if (led->type() == QGraphicsEllipseItem::Type && led->data(2).toBool()) return {led->data(0).toInt()};
    }
    return {};
}

void ComponentEditorPage::setActiveLayer(int layer)
{
    // PgUp/PgDn and the arrows only step through existing layers.
    canvas_->setActiveLayer(std::clamp(layer, 0, draft_.layerCount() - 1));
    updateLayerBox();
}

void ComponentEditorPage::moveSelectionToLayer(int layer)
{
    const auto rows = canvas_->selectedRows();
    if (rows.isEmpty() || entry_ == Entry::None) return;
    try {
        applyEdit(withLayer(draft_, rows, layer), QString("Move to layer %1").arg(layer + 1));
        // The moved LEDs stay selected on the layer they now belong to.
        setActiveLayer(layer); canvas_->selectRows(rows);
    } catch (const std::exception& error) { setMessage(QString::fromUtf8(error.what())); }
}

void ComponentEditorPage::updateLayerBox()
{
    const int count = draft_.layerCount();
    if (canvas_->activeLayer() > count - 1) canvas_->setActiveLayer(count - 1);
    const int active = canvas_->activeLayer();
    layerLabel_->setText(QString("%1/%2").arg(active + 1).arg(count));
    layerBack_->setEnabled(active < count - 1);
    layerFront_->setEnabled(active > 0);
    layerView_->setEnabled(count > 1);
    if (count == 1 && layerView_->isChecked()) layerView_->setChecked(false);
    moveLayer_->setRange(1, qMin(16, count + 1));
    moveLayer_->setEnabled(entry_ != Entry::None && !readOnly());
}

void ComponentEditorPage::updateHint()
{
    // LEDs behind the active layer are reached by switching layers; the pending wire order is kept.
    const QString layers = draft_.layerCount() > 1 ? " · PgUp/PgDn = other layer" : "";
    hint_->setText(tools_->checkedId() == 1
        ? "click LEDs in data order" + layers + " · Esc = cancel · M-drag = pan · scroll = zoom"
        : "click = add · drag LED = move · drag empty = box select · R-click = delete · M-drag = pan · scroll = zoom" + layers);
}
