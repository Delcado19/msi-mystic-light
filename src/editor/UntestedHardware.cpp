#include "UntestedHardware.h"
#include "HardwareIdentity.h"
#include "StudioWidgets.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

QString profileManufacturer(const DeviceProfile& profile)
{
    // Same brand list as the Attach dialog, read from the profile name.
    ComponentDefinition named; named.name=profile.name; return hardwareManufacturer(named);
}
QString profileModel(const DeviceProfile& profile)
{
    const auto brand=profileManufacturer(profile);
    return profile.name.startsWith(brand+" ",Qt::CaseInsensitive) ? profile.name.mid(brand.size()+1) : profile.name;
}
QString profileCategory(const DeviceProfile& profile)
{
    return profile.match.contains("boardModel") || profile.match.contains("boardManufacturer") ? QString("Motherboards") : QString("Controllers");
}

namespace {
constexpr int sectionRole=Qt::UserRole+1;
}

UntestedHardwareDialog::UntestedHardwareDialog(const QVector<DeviceProfile>& profiles, const QSet<QString>& enabled, QWidget* parent)
    : QDialog(parent), initial_(enabled)
{
    setObjectName("untestedHardware"); setWindowTitle("Untested hardware"); resize(720,680);
    for(const auto& profile:profiles) if(profile.untested) profiles_.append(profile);
    std::stable_sort(profiles_.begin(),profiles_.end(),[](const DeviceProfile& a,const DeviceProfile& b) {
        const int maker=QString::compare(profileManufacturer(a),profileManufacturer(b),Qt::CaseInsensitive);
        return maker!=0 ? maker<0 : QString::compare(profileModel(a),profileModel(b),Qt::CaseInsensitive)<0;
    });
    // Same layout as the Attach dialog (owner request 2026-12-03): type and manufacturer filters, search, list.
    auto* root=new QVBoxLayout(this); root->setContentsMargins(20,20,20,20); root->setSpacing(12);
    auto* notice=new QLabel("These profiles come from other projects and were never checked on real hardware. "
        "Lighting Studio detects a device listed here only after you enable it. Wrong data can disturb the lighting "
        "or, in the worst case, damage the lighting controller. Use at your own risk.");
    notice->setObjectName("untestedNotice"); notice->setWordWrap(true); root->addWidget(notice);
    auto* searchBar=new QFrame; searchBar->setObjectName("untestedSearchBar"); searchBar->setFrameShape(QFrame::StyledPanel);
    auto* searchLayout=new QHBoxLayout(searchBar); searchLayout->setContentsMargins(4,4,4,4); searchLayout->setSpacing(4);
    category_=new QComboBox; category_->setObjectName("untestedCategory"); category_->setAccessibleName("Category");
    manufacturer_=new QComboBox; manufacturer_->setObjectName("untestedManufacturer"); manufacturer_->setAccessibleName("Manufacturer");
    QStringList categories, brands;
    for(const auto& profile:profiles_) {
        if(!categories.contains(profileCategory(profile))) categories.append(profileCategory(profile));
        if(!brands.contains(profileManufacturer(profile))) brands.append(profileManufacturer(profile));
    }
    categories.sort(Qt::CaseInsensitive); brands.sort(Qt::CaseInsensitive);
    category_->addItem("All types"); category_->addItems(categories);
    manufacturer_->addItem("All manufacturers"); manufacturer_->addItems(brands);
    search_=new QLineEdit; search_->setObjectName("untestedSearch"); search_->setPlaceholderText("Search models"); search_->setClearButtonEnabled(true);
    search_->addAction(studioToolIcon("search"),QLineEdit::LeadingPosition);
    searchLayout->addWidget(category_); searchLayout->addWidget(manufacturer_); searchLayout->addWidget(search_,1);
    root->addWidget(searchBar);
    list_=new QListWidget; list_->setObjectName("untestedProfiles"); list_->setSpacing(2); root->addWidget(list_,1);
    QString section;
    for(const auto& profile:profiles_) {
        if(profileManufacturer(profile)!=section) {
            section=profileManufacturer(profile);
            auto* heading=new QListWidgetItem(section,list_); heading->setFlags(Qt::NoItemFlags); heading->setData(sectionRole,true);
            auto font=heading->font(); font.setBold(true); heading->setFont(font);
        }
        auto* item=new QListWidgetItem(profileModel(profile)+QString::fromUtf8("  ·  ")+profileCategory(profile),list_);
        item->setData(Qt::UserRole,profile.id); item->setToolTip(profile.name);
        item->setFlags(Qt::ItemIsEnabled|Qt::ItemIsUserCheckable|Qt::ItemIsSelectable);
        item->setCheckState(initial_.contains(profile.id) ? Qt::Checked : Qt::Unchecked);
    }
    if(profiles_.isEmpty()) new QListWidgetItem("No untested hardware is installed.",list_);
    auto* restart=new QLabel("Takes effect at the next hardware scan. A device that a project already uses stays detected, even when it is turned off here.");
    restart->setObjectName("untestedRestartNote"); restart->setWordWrap(true); root->addWidget(restart);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto* save=buttons->addButton("Save",QDialogButtonBox::AcceptRole); save->setObjectName("untestedSave"); save->setProperty("primary",true);
    root->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept); connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(search_,&QLineEdit::textChanged,this,[this] { filter(); });
    connect(category_,&QComboBox::currentIndexChanged,this,[this] { filter(); });
    connect(manufacturer_,&QComboBox::currentIndexChanged,this,[this] { filter(); });
    confirm=[this](const QStringList& names) {
        QMessageBox box(QMessageBox::Warning,QString::fromUtf8("⚠️ WARNING"),
            "Enable hardware that was never tested?",QMessageBox::Yes|QMessageBox::No|QMessageBox::Cancel,this);
        box.setInformativeText("You are enabling:\n  "+names.join("\n  ")+"\n\n"
            "These profiles were never checked on real hardware. A board receives lighting data once you attach parts "
            "to it; a standalone device (mouse, keyboard, monitor) as soon as it is detected. Wrong data can disturb the lighting or damage the lighting controller.\n\n"
            "You use this at your own risk. The authors accept no liability for any damage.");
        box.setDefaultButton(QMessageBox::No); box.setEscapeButton(QMessageBox::Cancel);
        return box.exec()==QMessageBox::Yes;
    };
    // Second question (owner 2026-12-19): permanent damage, kept apart from the general text so it is not overlooked.
    confirmAgain=[this](const QStringList& names) {
        QMessageBox box(QMessageBox::Critical,QString::fromUtf8("⚠️ SECOND WARNING"),
            "This can permanently damage your hardware. Enable it anyway?",QMessageBox::Yes|QMessageBox::No|QMessageBox::Cancel,this);
        box.setInformativeText("You are enabling:\n  "+names.join("\n  ")+"\n\n"
            "Wrong data can leave a lighting controller broken for good. Other projects report that this has happened, "
            "for example on MSI motherboards. Lighting Studio cannot repair it, and a restart or reinstall may not help.\n\n"
            "Choose Yes only if you accept that risk for your own hardware.");
        box.setDefaultButton(QMessageBox::No); box.setEscapeButton(QMessageBox::Cancel);
        return box.exec()==QMessageBox::Yes;
    };
}

void UntestedHardwareDialog::filter()
{
    QListWidgetItem* section=nullptr; bool used=false;
    for(int i=0;i<list_->count();++i) { auto* item=list_->item(i);
        if(item->data(sectionRole).toBool()) { if(section) section->setHidden(!used); section=item; used=false; continue; }
        const auto id=item->data(Qt::UserRole).toString(); if(id.isEmpty()) continue;
        const auto& profile=*std::find_if(profiles_.cbegin(),profiles_.cend(),[&](const DeviceProfile& p) { return p.id==id; });
        const bool visible=profile.name.contains(search_->text().trimmed(),Qt::CaseInsensitive)
            && (category_->currentIndex()==0 || category_->currentText()==profileCategory(profile))
            && (manufacturer_->currentIndex()==0 || manufacturer_->currentText()==profileManufacturer(profile));
        item->setHidden(!visible); used=used || visible;
    }
    if(section) section->setHidden(!used);
}

QSet<QString> UntestedHardwareDialog::enabled() const
{
    QSet<QString> result;
    for(int i=0;i<list_->count();++i)
        if(list_->item(i)->checkState()==Qt::Checked && !list_->item(i)->data(Qt::UserRole).toString().isEmpty())
            result.insert(list_->item(i)->data(Qt::UserRole).toString());
    return result;
}

void UntestedHardwareDialog::accept()
{
    // Warn only about newly enabled devices; turning one off needs no confirmation.
    QStringList added;
    for(const auto& profile:profiles_) if(enabled().contains(profile.id) && !initial_.contains(profile.id)) added.append(profile.name);
    if(!added.isEmpty() && !(confirm && confirm(added) && confirmAgain && confirmAgain(added))) return;
    QDialog::accept();
}
