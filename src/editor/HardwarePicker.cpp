#include "HardwarePicker.h"
#include "HardwareIdentity.h"
#include "HardwareArtwork.h"
#include "StudioWidgets.h"
#include "ComponentDraft.h"
#include <QButtonGroup>
#include <QToolButton>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QStyle>
#include <QStandardItemModel>
#include <QHBoxLayout>
#include <QFrame>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSet>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
QIcon productIcon(const ComponentDefinition& c)
{
    QPixmap pixmap(112,88);pixmap.fill(Qt::transparent);QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto category=hardwareArtworkCategory(c);
    const auto photo=hardwarePreviewPhoto(c);
    if (!photo.isNull()) {
        // ~700 products share about 20 photos; a smooth rescale per row made the Attach dialog take ~1 s
        // (deferred item 2026-11-28). Keep one thumbnail per photo.
        static QHash<qint64,QIcon> thumbnails;
        if (const auto hit=thumbnails.constFind(photo.cacheKey()); hit!=thumbnails.cend()) return *hit;
        const auto thumbnail=photo.scaled(104,80,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        painter.drawPixmap((112-thumbnail.width())/2,(88-thumbnail.height())/2,thumbnail);
        return thumbnails.insert(photo.cacheKey(),QIcon(pixmap)).value();
    }
    static const QMap<QString,QSizeF> sizes{{"Fans",{72,72}},{"Pumps",{72,72}},
        {"Strips",{100,14}},{"RAM",{100,30}},{"Graphics cards",{100,46}},
        {"Keyboards",{100,43}},{"Mice",{44,72}},{"AiO",{100,57}},{"Motherboards",{58,72}},{"Cables",{100,24}}};
    const auto size=sizes.value(category,{88,66});
    const QRectF bounds(QPointF((112-size.width())/2,(88-size.height())/2),size);
    if(category=="Strips") {
        const auto body=hardwareBodyBounds(c);
        const double scale=std::min(bounds.width()/body.width(),bounds.height()/body.height());
        painter.translate(bounds.center());painter.scale(scale,scale);painter.translate(-body.center());
        drawHardwareComponentArtwork(painter,c);
    } else drawHardwareArtwork(painter,category,bounds);
    return QIcon(pixmap);
}
}
namespace {
// Shipped parts whose LED count is documented but whose wiring order and positions nobody checked say so.
QString addressText(const ComponentDefinition& c)
{
    return QString("%1 addresses").arg(c.addresses())+(c.verification=="unverified" ? QString::fromUtf8(" · LED layout not verified") : QString());
}
constexpr int sectionRole = Qt::UserRole + 1; // "section" header rows, "create" row
QListWidgetItem* sectionRow(QListWidget* list, const QString& text) // list may be null: insert it yourself
{
    auto* item = new QListWidgetItem(text, list);
    item->setFlags(Qt::NoItemFlags); item->setData(sectionRole, "section");
    auto font = item->font(); font.setBold(true); item->setFont(font);
    return item;
}
}
HardwarePicker::HardwarePicker(const ComponentCatalog& builtIn,const ComponentCatalog& user,const QVector<HeaderChoice>& headers,const QVariantMap& selected,QWidget* parent)
    :QDialog(parent),headers_(headers)
{
    setObjectName("hardwarePicker"); setWindowTitle("Attach component"); resize(720,680);
    // Vendor profiles are shipped files since 2026-11-28 (owner decision); no local SignalRGB install is read.
    products_=builtIn;
    for(const auto& definition:user) { products_.insert(definition.id,definition); user_.insert(definition.id); }
    // Per-placement copies (instance.*, restored.*) are variants of placed parts, not products to add;
    // they showed one AiO twice in Add hardware (owner finding 2026-11-26). They stay in the Component Editor.
    for(auto it=products_.begin();it!=products_.end();) {
        if(it.key().startsWith("instance.") || it.key().startsWith("restored.")) it=products_.erase(it); else ++it;
    }
    auto* root=new QVBoxLayout(this); root->setContentsMargins(20,20,20,20); root->setSpacing(12);
    // Header row: which header, left; what is left on it, right (owner design 2026-11-27).
    auto* headerRow=new QHBoxLayout; root->addLayout(headerRow);
    header_=new QComboBox; header_->setObjectName("hardwareHeader"); header_->setAccessibleName("Header");
    header_->setPlaceholderText("No supported header detected - connect your controller and refresh headers");
    remaining_=new QLabel; remaining_->setObjectName("attachRemaining"); remaining_->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    headerRow->addWidget(header_,1); headerRow->addWidget(remaining_);
    for(const auto& choice:headers_) {
        header_->addItem(choice.kind.isEmpty() ? choice.name : choice.name+"  ·  "+choice.kind,choice.identity);
        if(auto* model=qobject_cast<QStandardItemModel*>(header_->model()); model && !choice.supported) {
            auto* item=model->item(header_->count()-1); item->setFlags(item->flags() & ~Qt::ItemIsEnabled); item->setToolTip(choice.reason);
        }
        if(choice.identity==selected && choice.supported) header_->setCurrentIndex(header_->count()-1);
    }
    if(header_->currentIndex()<0) for(int i=0;i<headers_.size();++i) if(headers_[i].supported) { header_->setCurrentIndex(i); break; }
    // Segmented search: type and manufacturer are their own criteria, combined with the text.
    auto* searchBar=new QFrame; searchBar->setObjectName("attachSearchBar"); searchBar->setFrameShape(QFrame::StyledPanel);
    auto* searchLayout=new QHBoxLayout(searchBar); searchLayout->setContentsMargins(4,4,4,4); searchLayout->setSpacing(4);
    category_=new QComboBox; category_->setObjectName("hardwareCategory"); category_->setAccessibleName("Component type");
    // The categories present, alphabetical with "Other" last (owner-verified list 2026-11-28 added many).
    QStringList present; for(const auto& c:products_) if(!present.contains(hardwareCategory(c))) present.append(hardwareCategory(c));
    present.sort(Qt::CaseInsensitive); if(present.removeAll("Other")) present.append("Other");
    category_->addItem("All types"); category_->addItems(present);
    manufacturer_=new QComboBox; manufacturer_->setObjectName("hardwareManufacturer"); manufacturer_->setAccessibleName("Manufacturer"); manufacturer_->addItem("All manufacturers");
    QStringList brands; for(const auto& c:products_) if(!brands.contains(hardwareManufacturer(c))) brands.append(hardwareManufacturer(c));
    brands.sort(Qt::CaseInsensitive); manufacturer_->addItems(brands);
    search_=new QLineEdit; search_->setObjectName("hardwareSearch"); search_->setPlaceholderText("Search components"); search_->setClearButtonEnabled(true);
    search_->addAction(studioToolIcon("search"),QLineEdit::LeadingPosition);
    searchLayout->addWidget(category_); searchLayout->addWidget(manufacturer_); searchLayout->addWidget(search_,1);
    root->addWidget(searchBar);
    productsList_=new QListWidget; productsList_->setObjectName("hardwareProducts"); productsList_->setIconSize({64,48});
    productsList_->setUniformItemSizes(false); productsList_->setSpacing(2); root->addWidget(productsList_,1);
    // My components first, then Built-in; each sorted by manufacturer, then name.
    QStringList mine, shipped;
    for(const auto& id:products_.keys()) (user_.contains(id) ? mine : shipped).append(id);
    const auto byMaker=[this](const QString& a,const QString& b) {
        const auto& x=products_[a]; const auto& y=products_[b];
        const int maker=QString::compare(hardwareManufacturer(x),hardwareManufacturer(y),Qt::CaseInsensitive);
        return maker!=0 ? maker<0 : QString::compare(hardwareName(x),hardwareName(y),Qt::CaseInsensitive)<0;
    };
    std::stable_sort(mine.begin(),mine.end(),byMaker); std::stable_sort(shipped.begin(),shipped.end(),byMaker);
    QSet<QByteArray> models;
    const auto addSection=[&](const QString& title,const QStringList& ids) {
        if(ids.isEmpty()) return;
        sectionRow(productsList_,title);
        for(const auto& id:ids) { const auto& c=products_[id];
            auto identity=c.toJson();identity.remove("id");identity.insert("name",hardwareName(c).toCaseFolded());
            const auto key=QJsonDocument(identity).toJson(QJsonDocument::Compact);
            // Merge cosmetic variants only when LED geometry and wire mapping also match; saved IDs remain valid.
            if(models.contains(key)) continue;
            models.insert(key);
            auto* item=new QListWidgetItem(productIcon(c),hardwareName(c),productsList_); item->setData(Qt::UserRole,c.id);
            item->setToolTip(c.name+QString::fromUtf8(" · ")+addressText(c));
        }
    };
    // While searching, the first row offers to create the searched name (Task 7 opens the form). It heads
    // the results instead of trailing them (owner critique 2026-11-28).
    create_=new QListWidgetItem(productsList_); create_->setData(sectionRole,"create"); create_->setHidden(true);
    addSection("My components",mine); addSection("Built-in",shipped);
    // Quick-create form (Option A, owner 2026-11-27): type, manufacturer, name, addresses; the editor is
    // one click away for anything more complex.
    quickForm_=new QFrame; quickForm_->setObjectName("quickForm"); static_cast<QFrame*>(quickForm_)->setFrameShape(QFrame::StyledPanel);
    auto* quickLayout=new QFormLayout(quickForm_);
    auto* types=new QWidget; types->setObjectName("quickType"); auto* typeRow=new QHBoxLayout(types); typeRow->setContentsMargins(0,0,0,0);
    auto* typeGroup=new QButtonGroup(types);
    for(const auto* type:{"Fans","Strips","Ring","RAM","Other"}) {
        auto* tile=new QToolButton; tile->setText(type); tile->setObjectName(QString("quickType_%1").arg(type)); tile->setCheckable(true);
        tile->setChecked(quickType_==type); typeGroup->addButton(tile); typeRow->addWidget(tile);
        connect(tile,&QToolButton::clicked,this,[this,type] { quickType_=type; });
    }
    typeRow->addStretch(1); quickLayout->addRow("Type",types);
    quickManufacturer_=new QComboBox; quickManufacturer_->setObjectName("quickManufacturer"); quickManufacturer_->setEditable(true);
    quickManufacturer_->addItems(brands); quickManufacturer_->setCurrentText(QString()); quickLayout->addRow("Manufacturer",quickManufacturer_);
    quickName_=new QLineEdit; quickName_->setObjectName("quickName"); quickLayout->addRow("Name",quickName_);
    quickAddresses_=new QSpinBox; quickAddresses_->setObjectName("quickAddresses"); quickAddresses_->setRange(1,1024); quickAddresses_->setValue(12);
    quickLayout->addRow("Addresses",quickAddresses_);
    quickError_=new QLabel; quickError_->setObjectName("quickError"); quickError_->setWordWrap(true); quickLayout->addRow(quickError_);
    auto* quickButtons=new QHBoxLayout;
    auto* editor=new QPushButton("Open in editor…"); editor->setObjectName("quickOpenEditor");
    auto* createAttach=new QPushButton("Create && attach"); createAttach->setObjectName("quickCreateAttach"); createAttach->setProperty("primary",true);
    quickButtons->addWidget(editor); quickButtons->addStretch(1); quickButtons->addWidget(createAttach); quickLayout->addRow(quickButtons);
    root->addWidget(quickForm_); quickForm_->hide();
    connect(createAttach,&QPushButton::clicked,this,[this] { quickCreate(); });
    connect(editor,&QPushButton::clicked,this,[this] { done(OpenEditor); });
    // Selected component: name left, its addresses right.
    auto* selectionRow=new QHBoxLayout; root->addLayout(selectionRow);
    selectionName_=new QLabel; selectionName_->setObjectName("attachSelectionName");
    selectionAddresses_=new QLabel; selectionAddresses_->setObjectName("attachSelectionAddresses"); selectionAddresses_->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    selectionRow->addWidget(selectionName_,1); selectionRow->addWidget(selectionAddresses_);
    auto* form=new QFormLayout; root->addLayout(form);
    quantity_=new QSpinBox; quantity_->setObjectName("hardwareQuantity"); quantity_->setRange(1,64); form->addRow("Quantity",quantity_);
    // "New component…" is a fixed button beside the dialog buttons, not the list's last row (owner critique 2026-11-28).
    auto* buttonRow=new QHBoxLayout; root->addLayout(buttonRow);
    auto* newComponent=new QPushButton("New component…"); newComponent->setObjectName("attachNewComponent");
    buttonRow->addWidget(newComponent); buttonRow->addStretch(1);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
    attach_=buttons->addButton("Attach",QDialogButtonBox::AcceptRole); attach_->setObjectName("confirmAddHardware"); buttonRow->addWidget(buttons);
    connect(newComponent,&QPushButton::clicked,this,[this] { showQuickForm(QString()); });
    connect(productsList_,&QListWidget::currentItemChanged,this,[this](QListWidgetItem* item) {
        if(item==create_) showQuickForm(search_->text().trimmed());
        else if(item) quickForm_->hide();
        update();
    });
    connect(header_,&QComboBox::currentIndexChanged,this,[this] { update(); });
    connect(quantity_,&QSpinBox::valueChanged,this,[this] { update(); });
    connect(search_,&QLineEdit::textChanged,this,[this] { filter(); });
    connect(category_,&QComboBox::currentIndexChanged,this,[this] { filter(); });
    connect(manufacturer_,&QComboBox::currentIndexChanged,this,[this] { filter(); });
    connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept); connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    update();
}
void HardwarePicker::update()
{
    const auto* item=productsList_->currentItem();
    const bool selected=item && !item->isHidden() && !item->data(Qt::UserRole).toString().isEmpty();
    const auto c=selected ? products_[item->data(Qt::UserRole).toString()] : ComponentDefinition{};
    const int index=header_->currentIndex();
    const int remaining=index>=0 ? headers_[index].remaining : 0, needed=selected ? c.addresses()*quantity_->value() : 0;
    const int required=index>=0 ? headers_[index].required : 0;
    selectionName_->setText(selected ? hardwareName(c) : QString("Choose a component"));
    selectionAddresses_->setText(selected ? addressText(c) : QString());
    if(index<0) remaining_->clear();
    else if(!selected) remaining_->setText(QString("%1 addresses remaining").arg(remaining));
    else if(needed>remaining) remaining_->setText(QString("%1 addresses remaining · exceeds by %2").arg(remaining).arg(needed-remaining));
    else if(required>0 && needed!=required) remaining_->setText(QString("needs exactly %1 addresses").arg(required));
    else remaining_->setText(QString("%1 → %2 addresses remaining").arg(remaining).arg(remaining-needed));
    attach_->setEnabled(selected && index>=0 && headers_[index].supported && needed<=remaining && (required==0 || needed==required));
}
void HardwarePicker::filter()
{
    QListWidgetItem* first=nullptr; QListWidgetItem* section=nullptr; bool sectionUsed=false;
    for(int i=0;i<productsList_->count();++i) { auto* item=productsList_->item(i);
        const auto role=item->data(sectionRole).toString();
        if(role=="create") continue;
        if(role=="section") { if(section) section->setHidden(!sectionUsed); section=item; sectionUsed=false; continue; }
        const auto c=products_[item->data(Qt::UserRole).toString()];
        const bool visible=(hardwareName(c).contains(search_->text(),Qt::CaseInsensitive) || c.name.contains(search_->text(),Qt::CaseInsensitive))
            && (category_->currentIndex()==0 || category_->currentText()==hardwareCategory(c))
            && (manufacturer_->currentIndex()==0 || manufacturer_->currentText()==hardwareManufacturer(c));
        item->setHidden(!visible); if(visible && !first) first=item; sectionUsed=sectionUsed || visible;
    }
    if(section) section->setHidden(!sectionUsed);
    const auto text=search_->text().trimmed();
    create_->setText(QString("+ Create \"%1\"").arg(text)); create_->setHidden(text.isEmpty());
    if(!productsList_->currentItem() || productsList_->currentItem()->isHidden() || productsList_->currentItem()->data(Qt::UserRole).toString().isEmpty()) productsList_->setCurrentItem(first);
    update();
}
void HardwarePicker::showQuickForm(const QString& name)
{
    quickName_->setText(name); quickError_->clear(); quickForm_->show(); quickName_->setFocus();
}
void HardwarePicker::quickCreate()
{
    try {
        if(quickName_->text().trimmed().isEmpty()) throw std::invalid_argument("Enter a name.");
        if(!saveComponent) throw std::invalid_argument("Saving components is not available here.");
        // Same shapes the Component Editor's shape buttons use: fans and rings as a circle, the rest as a line.
        ComponentDraft draft; draft.name=quickName_->text().trimmed(); draft.manufacturer=quickManufacturer_->currentText().trimmed();
        const auto shape=quickType_=="Fans" ? DraftShape::Fan : quickType_=="Ring" ? DraftShape::Ring : DraftShape::Strip;
        draft=withShape(draft,shape,quickAddresses_->value());
        draft.category=quickType_=="Ring" ? QString("Other") : quickType_;
        draft.id="custom.new"; // saveComponent assigns the real ID
        auto definition=draft.toDefinition();
        definition.id=saveComponent(definition);
        products_.insert(definition.id,definition); user_.insert(definition.id);
        // Into "My components", right after its heading. The create row comes first, so the heading is looked
        // up, and a missing one goes after the create row (CodeRabbit PR #10: a second heading appeared).
        int heading=-1;
        for(int i=0;i<productsList_->count() && heading<0;++i)
            if(productsList_->item(i)->data(sectionRole).toString()=="section" && productsList_->item(i)->text()=="My components") heading=i;
        if(heading<0) { heading=productsList_->row(create_)+1; productsList_->insertItem(heading,sectionRow(nullptr,"My components")); }
        const int row=heading+1;
        auto* item=new QListWidgetItem(productIcon(definition),hardwareName(definition)); item->setData(Qt::UserRole,definition.id);
        item->setToolTip(QString("%1 · %2 addresses").arg(definition.name).arg(definition.addresses()));
        productsList_->insertItem(row,item);
        // Show it under the filters the list uses: reset type and maker, search its name (CodeRabbit PR #10).
        category_->setCurrentIndex(0); manufacturer_->setCurrentIndex(0); search_->setText(definition.name); filter();
        quickForm_->hide(); quantity_->setValue(1); productsList_->setCurrentItem(item);
        if(attach_->isEnabled()) accept();
        // quickForm_ (and quickError_ in it) is hidden now: report on the visible selection line (CodeRabbit PR #10).
        else selectionAddresses_->setText(selectionAddresses_->text()+" · Saved to your components, but it does not fit this header.");
    } catch(const std::exception& error) { quickError_->setText(QString::fromUtf8(error.what())); quickForm_->show(); }
}
QString HardwarePicker::editorName() const { return quickName_->text().trimmed(); }
void HardwarePicker::selectComponent(const QString& id)
{
    for(int i=0;i<productsList_->count();++i) if(productsList_->item(i)->data(Qt::UserRole).toString()==id) { productsList_->setCurrentRow(i); return; }
}
ComponentDefinition HardwarePicker::component() const
{
    const auto* item=productsList_->currentItem(); if(!item) throw std::invalid_argument("Choose hardware first");
    if(item->data(Qt::UserRole).toString().isEmpty()) throw std::invalid_argument("Choose hardware first");
    return ComponentDefinition::fromJson(products_[item->data(Qt::UserRole).toString()].toJson());
}
int HardwarePicker::quantity() const { return quantity_->value(); }
QVariantMap HardwarePicker::header() const { return header_->currentData().toMap(); }
