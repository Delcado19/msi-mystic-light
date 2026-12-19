#include "MissingDeviceAssistant.h"
#include "StudioWidgets.h"
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace {
constexpr int lampArrayUsagePage=0x59;
QString hex4(quint16 value) { return QString("%1").arg(value,4,16,QChar('0')).toUpper(); }
// Windows writes placeholders such as "(Standardsystemgeräte)" or "(Standard system devices)" when the device
// names no manufacturer; they are always in parentheses, in every language (owner report 2026-12-06).
QString manufacturerName(const QString& text)
{
    const auto trimmed=text.trimmed();
    return trimmed.startsWith('(') && trimmed.endsWith(')') ? QString() : trimmed;
}
DeviceIdentity identity(const SurveyInterface& item, const HardwareSurvey& survey)
{
    DeviceIdentity result; result.path=item.path; result.vendorId=item.vendorId; result.productId=item.productId;
    result.usagePage=item.usagePage; result.usage=item.usage; result.interfaceNumber=item.interfaceNumber;
    result.boardManufacturer=survey.boardManufacturer; result.boardModel=survey.boardModel;
    return result;
}
bool sameText(const QJsonValue& value, const QString& text)
{
    return value.toString().trimmed().compare(text.trimmed(),Qt::CaseInsensitive)==0;
}
// Board profiles name the model, or the manufacturer plus a USB ID of the board itself (msi.mystic185);
// USB-only profiles cannot belong to "My motherboard lighting".
bool boardProfile(const DeviceProfile& profile, const HardwareSurvey& survey)
{
    if(!profile.match.contains("boardModel") && profile.match.contains("boardManufacturer"))
        return std::any_of(survey.interfaces.cbegin(),survey.interfaces.cend(),[&](const SurveyInterface& item) { return profile.matches(identity(item,survey)); });
    return !survey.boardModel.isEmpty() && profile.match.contains("boardModel") && sameText(profile.match.value("boardModel"),survey.boardModel)
        && (!profile.match.contains("boardManufacturer") || sameText(profile.match.value("boardManufacturer"),survey.boardManufacturer));
}
enum Page { Intro, Pick, Result };
}

QVector<SurveyDevice> surveyDevices(const HardwareSurvey& survey)
{
    QVector<SurveyDevice> result;
    for(const auto& item:survey.interfaces) {
        auto device=std::find_if(result.begin(),result.end(),[&](const SurveyDevice& d) { return d.vendorId==item.vendorId && d.productId==item.productId; });
        if(device==result.end()) { result.append({item.vendorId,item.productId,{},{}}); device=result.end()-1; }
        device->interfaces.append(item);
        if(device->name.isEmpty() && !item.product.trimmed().isEmpty())
            device->name=(manufacturerName(item.manufacturer).isEmpty() ? QString() : manufacturerName(item.manufacturer)+" ")+item.product.trimmed();
    }
    for(auto& device:result) if(device.name.isEmpty()) device.name="Unnamed USB device";
    std::stable_sort(result.begin(),result.end(),[](const SurveyDevice& a,const SurveyDevice& b) { return a.name.compare(b.name,Qt::CaseInsensitive)<0; });
    return result;
}

AssistantClassification classifyMissingDevice(const SurveyDevice* device, const HardwareSurvey& survey,
    const QVector<DeviceProfile>& loaded, const std::function<bool(const DeviceProfile&)>& detectable,
    const QVector<DeviceProfile>& optIn)
{
    const auto fits=[&](const DeviceProfile& profile) {
        if(!device) return boardProfile(profile,survey);
        // Non-HID profiles (AOC AGON Light FX on WinUSB) are reached over another interface of the same USB device,
        // so the vendor and product ID decide; the HID list still shows the device by its HID interface.
        if(profile.match.value("transport").toString("hid")!="hid")
            return profile.match.value("vendorId").toInt()==device->vendorId && profile.match.value("productId").toInt()==device->productId;
        return std::any_of(device->interfaces.cbegin(),device->interfaces.cend(),[&](const SurveyInterface& item) { return profile.matches(identity(item,survey)); });
    };
    // A detected profile wins over an untested one; the same device can match several profiles.
    for(const auto& profile:loaded) if(fits(profile) && detectable(profile)) return {AssistantFinding::Supported,profile.name};
    for(const auto& profile:loaded) if(fits(profile) && profile.untested) return {AssistantFinding::Untested,profile.name};
    for(const auto& profile:optIn) if(fits(profile)) return {AssistantFinding::SettingOptIn,profile.name};
    if(device && std::any_of(device->interfaces.cbegin(),device->interfaces.cend(),[](const SurveyInterface& i) { return i.usagePage==lampArrayUsagePage; }))
        return {AssistantFinding::DynamicLighting,{}};
    return {};
}

QString assistantFindingText(const AssistantClassification& classification, bool board)
{
    switch(classification.finding) {
    case AssistantFinding::Supported:
        return QString("Lighting Studio already supports this (%1). Choose Scan hardware in Devices. If it still does not appear, "
            "another app may be using it; save the report and send it to us.").arg(classification.profileName);
    case AssistantFinding::Untested:
        return QString("There is a profile for this (%1), but it was never tested on real hardware, so it is turned off. "
            "You can turn it on in Untested hardware.").arg(classification.profileName);
    case AssistantFinding::SettingOptIn:
        return QString("There is a profile for this (%1). It shares its USB identity with other devices, so it is turned on "
            "only in Settings. After turning it on, restart Lighting Studio.").arg(classification.profileName);
    case AssistantFinding::DynamicLighting:
        return "This device supports Windows Dynamic Lighting. That standard can be supported without a recording. "
            "Save the report and send it to us.";
    case AssistantFinding::Unknown: break;
    }
    return board ? QString("Lighting Studio does not know the lighting of this motherboard yet. Save the report and send it to us. "
                           "Some boards control their lighting without USB; the report says so if we cannot see it.")
                 : QString("Lighting Studio does not know this device yet. Save the report and send it to us.");
}

QJsonObject assistantReport(const HardwareSurvey& survey, const SurveyDevice* device,
    const AssistantClassification& classification, const QMap<int, QByteArray>& descriptors)
{
    QJsonObject report{{"tool","Lighting Studio missing-hardware assistant"},{"stage","check"},
        {"created",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
    report["board"]=QJsonObject{{"manufacturer",survey.boardManufacturer},{"model",survey.boardModel},
        {"biosVendor",survey.biosVendor},{"biosVersion",survey.biosVersion}};
    if(device) {
        QJsonArray interfaces;
        for(int i=0;i<device->interfaces.size();++i) {
            const auto& item=device->interfaces[i];
            QJsonObject entry{{"interface",item.interfaceNumber},{"usagePage","0x"+hex4(quint16(item.usagePage))},
                {"usage","0x"+hex4(quint16(item.usage))},{"product",item.product}};
            if(descriptors.contains(i)) entry["reportDescriptor"]=QString::fromLatin1(descriptors.value(i).toHex(' '));
            interfaces.append(entry);
        }
        report["device"]=QJsonObject{{"vendorId","0x"+hex4(device->vendorId)},{"productId","0x"+hex4(device->productId)},
            {"name",device->name},{"interfaces",interfaces}};
    } else report["device"]="My motherboard lighting";
    report["finding"]=assistantFindingText(classification,!device);
    QJsonArray others;
    for(const auto& other:surveyDevices(survey)) others.append(QString("%1:%2 %3").arg(hex4(other.vendorId),hex4(other.productId),other.name));
    report["otherDevices"]=others;
    return report;
}

MissingDeviceAssistant::MissingDeviceAssistant(HardwareSurvey survey, QVector<DeviceProfile> loaded,
    std::function<bool(const DeviceProfile&)> detectable, QVector<DeviceProfile> optIn, QWidget* parent)
    : QDialog(parent), survey_(std::move(survey)), loaded_(std::move(loaded)), optIn_(std::move(optIn)), detectable_(std::move(detectable))
{
    setObjectName("missingDeviceAssistant"); setWindowTitle("Missing a device?"); resize(820,600);
    candidates_=surveyDevices(survey_);
    auto* root=new QVBoxLayout(this); root->setContentsMargins(20,20,20,20); root->setSpacing(12);
    auto* body=new QHBoxLayout; body->setSpacing(20); root->addLayout(body,1);
    // Stage rail from the approved plan; the later stages are named but honestly marked as not built yet.
    rail_=new QListWidget; rail_->setObjectName("assistantStages"); rail_->setFixedWidth(190); rail_->setFocusPolicy(Qt::NoFocus);
    rail_->setSelectionMode(QAbstractItemView::NoSelection);
    for(const auto& stage:{"1  Check","2  Tools  (coming later)","3  Recording  (coming later)","4  Report"}) {
        auto* item=new QListWidgetItem(stage,rail_);
        if(QString(stage).contains("later")) item->setFlags(Qt::NoItemFlags);
    }
    body->addWidget(rail_);
    auto* column=new QVBoxLayout; body->addLayout(column,1);
    step_=new QLabel; step_->setObjectName("assistantStep"); column->addWidget(step_);
    pages_=new QStackedWidget; column->addWidget(pages_,1);

    auto* intro=new QWidget; auto* introLayout=new QVBoxLayout(intro); introLayout->setContentsMargins(0,0,0,0);
    auto* introTitle=new QLabel("Make Lighting Studio see your hardware"); introTitle->setProperty("heading",true); introLayout->addWidget(introTitle);
    auto* introText=new QLabel("This assistant checks what Windows already knows about your board and your USB devices. "
        "It takes about a minute and needs no restart.\n\n"
        "Nothing is sent to your hardware, and nothing leaves your PC unless you send the report yourself. "
        "You can stop at any time.");
    introText->setWordWrap(true); introLayout->addWidget(introText); introLayout->addStretch(); pages_->addWidget(intro);

    auto* pick=new QWidget; auto* pickLayout=new QVBoxLayout(pick); pickLayout->setContentsMargins(0,0,0,0);
    auto* pickTitle=new QLabel("Which hardware is missing?"); pickTitle->setProperty("heading",true); pickLayout->addWidget(pickTitle);
    auto* pickText=new QLabel("All USB input devices Windows reports, with the names it reports. Windows does not tell which of them have lighting.");
    pickText->setWordWrap(true); pickLayout->addWidget(pickText);
    devices_=new QListWidget; devices_->setObjectName("assistantDevices"); pickLayout->addWidget(devices_,1);
    auto* board=new QListWidgetItem("My motherboard lighting"+(survey_.boardModel.isEmpty() ? QString() : "  ·  "+survey_.boardManufacturer+" "+survey_.boardModel),devices_);
    board->setData(Qt::UserRole,-1);
    for(int i=0;i<candidates_.size();++i) {
        auto* item=new QListWidgetItem(candidates_[i].name+"  ·  "+hex4(candidates_[i].vendorId)+":"+hex4(candidates_[i].productId),devices_);
        item->setData(Qt::UserRole,i);
    }
    pages_->addWidget(pick);

    auto* result=new QWidget; auto* resultLayout=new QVBoxLayout(result); resultLayout->setContentsMargins(0,0,0,0);
    auto* resultTitle=new QLabel("What we found"); resultTitle->setProperty("heading",true); resultLayout->addWidget(resultTitle);
    finding_=new QLabel; finding_->setObjectName("assistantFinding"); finding_->setWordWrap(true); resultLayout->addWidget(finding_);
    shortcut_=new QPushButton; shortcut_->setObjectName("assistantShortcut"); shortcut_->setProperty("primary",true);
    auto* shortcutRow=new QHBoxLayout; shortcutRow->addWidget(shortcut_); shortcutRow->addStretch(); resultLayout->addLayout(shortcutRow);
    auto* itemsTitle=new QLabel("The report contains:"); resultLayout->addWidget(itemsTitle);
    items_=new QListWidget; items_->setObjectName("assistantReportItems"); items_->setMaximumHeight(130); resultLayout->addWidget(items_);
    preview_=new QPlainTextEdit; preview_->setObjectName("assistantReportPreview"); preview_->setReadOnly(true);
    auto* details=new QWidget; auto* detailsLayout=new QVBoxLayout(details); detailsLayout->setContentsMargins(0,0,0,0); detailsLayout->addWidget(preview_);
    disclosure(resultLayout,"Details",details);
    resultLayout->addStretch(); pages_->addWidget(result);

    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
    back_=buttons->addButton("Back",QDialogButtonBox::ActionRole); back_->setObjectName("assistantBack");
    next_=buttons->addButton("Next",QDialogButtonBox::ActionRole); next_->setObjectName("assistantNext"); next_->setProperty("primary",true);
    root->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(back_,&QPushButton::clicked,this,[this] { showPage(pages_->currentIndex()-1); });
    connect(next_,&QPushButton::clicked,this,[this] {
        if(pages_->currentIndex()==Result) { save(); return; }
        if(pages_->currentIndex()==Pick) evaluate();
        showPage(pages_->currentIndex()+1);
    });
    connect(devices_,&QListWidget::currentRowChanged,this,[this] { showPage(pages_->currentIndex()); });
    connect(items_,&QListWidget::itemChanged,this,[this] { preview_->setPlainText(QString::fromUtf8(QJsonDocument(report()).toJson())); });
    connect(shortcut_,&QPushButton::clicked,this,[this] {
        const auto open=classification_.finding==AssistantFinding::Untested ? openUntestedHardware : openSettings;
        accept(); if(open) open();
    });
    showPage(Intro);
}

void MissingDeviceAssistant::showPage(int page)
{
    page=std::clamp(page,0,int(Result)); pages_->setCurrentIndex(page);
    step_->setText(QString("Step %1 of 3").arg(page+1));
    for(int i=0;i<rail_->count();++i) { auto font=rail_->item(i)->font(); font.setBold((page<Result && i==0) || (page==Result && i==3)); rail_->item(i)->setFont(font); }
    back_->setEnabled(page>Intro);
    next_->setText(page==Result ? "Save report…" : "Next");
    next_->setEnabled(page!=Pick || devices_->currentRow()>=0);
}

void MissingDeviceAssistant::evaluate()
{
    const int index=devices_->currentItem() ? devices_->currentItem()->data(Qt::UserRole).toInt() : -1;
    const SurveyDevice* device=index>=0 ? &candidates_[index] : nullptr;
    classification_=classifyMissingDevice(device,survey_,loaded_,detectable_,optIn_);
    QMap<int,QByteArray> descriptors;
    // Read only now, for the chosen device: opening other devices is not needed for the report.
    // Every collection: lighting can sit on a standard one (Razer Basilisk V3: consumer page 0x0C, owner 2026-12-06).
    if(device && readDescriptor) for(int i=0;i<device->interfaces.size();++i)
        if(const auto data=readDescriptor(device->interfaces[i].path);!data.isEmpty()) descriptors.insert(i,data);
    full_=assistantReport(survey_,device,classification_,descriptors);
    finding_->setText(assistantFindingText(classification_,!device));
    const bool shortcut=classification_.finding==AssistantFinding::Untested || classification_.finding==AssistantFinding::SettingOptIn;
    shortcut_->setVisible(shortcut);
    shortcut_->setText(classification_.finding==AssistantFinding::Untested ? "Open Untested hardware…" : "Open Settings…");
    const QSignalBlocker block(items_); items_->clear();
    const QMap<QString,QString> captions{{"board","Motherboard and BIOS version"},{"device","Chosen device and its USB data"},
        {"finding","What the assistant found"},{"otherDevices","All other USB input devices (names and IDs)"}};
    for(auto caption=captions.cbegin();caption!=captions.cend();++caption) {
        auto* item=new QListWidgetItem(caption.value(),items_); item->setData(Qt::UserRole,caption.key());
        item->setFlags(Qt::ItemIsEnabled|Qt::ItemIsUserCheckable); item->setCheckState(Qt::Checked);
    }
    preview_->setPlainText(QString::fromUtf8(QJsonDocument(report()).toJson()));
}

QJsonObject MissingDeviceAssistant::report() const
{
    auto result=full_;
    for(int i=0;i<items_->count();++i)
        if(items_->item(i)->checkState()!=Qt::Checked) result.remove(items_->item(i)->data(Qt::UserRole).toString());
    return result;
}

void MissingDeviceAssistant::save()
{
    const auto suggested="lighting-studio-report-"+QDate::currentDate().toString(Qt::ISODate)+".json";
    const auto path=chooseReportFile ? chooseReportFile(suggested)
        : QFileDialog::getSaveFileName(this,"Save report",suggested,"Report (*.json)");
    if(path.isEmpty()) return;
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate) || file.write(QJsonDocument(report()).toJson())<0) {
        QMessageBox::warning(this,"Save report","The report could not be saved:\n"+file.errorString()); return;
    }
    accept();
}
