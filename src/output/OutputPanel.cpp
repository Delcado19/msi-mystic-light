#include "OutputPanel.h"
#include "backends/PawnIoRam.h"
#include <QLabel>
#include <QTimer>
#include <QPushButton>
#include <QTreeWidget>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <stdexcept>
#include <QSignalBlocker>
#include <algorithm>

namespace {
QString channelKey(const QString& endpoint, const QString& profile, const QString& channel)
{
    return endpoint+"\n"+profile+"\n"+channel;
}
QString stateName(OutputScheduler::State state)
{
    switch(state) {
    case OutputScheduler::State::Stopped: return "Stopped";
    case OutputScheduler::State::Starting: return "Connecting";
    case OutputScheduler::State::Running: return "Running";
    case OutputScheduler::State::Stopping: return "Stopping";
    case OutputScheduler::State::Faulted: return "Faulted";
    }
    return {};
}
}
OutputPanel::OutputPanel(LightingWindow& window, Authorize authorize, QWidget* parent)
    : QWidget(parent), window_(window), authorize_(std::move(authorize))
{
    setObjectName("outputPanel");
    auto* layout=new QVBoxLayout(this);
    auto* note=new QLabel("Output follows preview time. Use Play preview for animation. "
        "Canvas output starts automatically for configured, detected hardware. Changes update live.");
    note->setWordWrap(true); layout->addWidget(note);
    auto* actions=new QHBoxLayout; layout->addLayout(actions);
    start_=new QPushButton("Resume output"); start_->setObjectName("startOutput"); actions->addWidget(start_);
    stop_=new QPushButton("Stop output"); stop_->setObjectName("stopOutput"); actions->addWidget(stop_); actions->addStretch();
    status_=new QLabel; status_->setWordWrap(true); status_->setObjectName("outputStatus"); layout->addWidget(status_);
    endpoints_=new QTreeWidget; endpoints_->setObjectName("outputEndpoints");
    endpoints_->setMinimumHeight(220);
    endpoints_->setHeaderLabels({"Endpoint", "Profile", "State"});
    endpoints_->setTextElideMode(Qt::ElideMiddle);
    endpoints_->header()->setStretchLastSection(false);
    endpoints_->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    endpoints_->header()->setSectionResizeMode(1,QHeaderView::ResizeToContents);
    endpoints_->header()->setSectionResizeMode(2,QHeaderView::ResizeToContents); layout->addWidget(endpoints_,1);
    channelDetails_=new QLabel;channelDetails_->setObjectName("outputChannelDetails");channelDetails_->setWordWrap(true);channelDetails_->setTextFormat(Qt::PlainText);layout->addWidget(channelDetails_);
    automatic_=new QTimer(this); automatic_->setInterval(2000);
    connect(automatic_,&QTimer::timeout,this,[this] {
        if(window_.document().state().assignments.isEmpty()) return;
        // Unplugged devices need no attempt: the window rescans when one is plugged in, and that starts output again.
        const auto& assignments=window_.document().state().assignments;
        if(!active()) { if(std::any_of(assignments.cbegin(),assignments.cend(),[](const auto& a) { return !OutputScheduler::knownAbsent(a.endpoint); })) start(); }
        else if(std::any_of(connections_.begin(),connections_.end(),[this](const auto& connection) {
            const auto state=connection.scheduler->status().state;
            return (state==OutputScheduler::State::Faulted || state==OutputScheduler::State::Stopped) &&
                !enabledFrame(connection.approved).channels.isEmpty() && !OutputScheduler::knownAbsent(connection.approved.endpoint);
        })) start(true,true); // A failed RAM endpoint must not stay stopped merely because a peer is healthy.
    });
    auto* inventory=window_.findChild<QTreeWidget*>("layoutComponents");
    connect(endpoints_,&QTreeWidget::currentItemChanged,this,[this] { updateControls(); });
    connect(endpoints_,&QTreeWidget::itemClicked,this,[this](QTreeWidgetItem* row) {
        row->setData(0,Qt::UserRole+2,QString{}); updateControls();
    });
    const auto followInventory=[this,inventory] {
        // Walk up to the connector row; a board row (Devices grouped by board, plan 2026-11-27) has none.
        const auto* current=inventory->currentItem();
        while(current && current->data(0,Qt::UserRole+1).toMap().isEmpty()) current=current->parent();
        if(!current) return;
        const auto data=current->data(0,Qt::UserRole+1).toMap();
        for(int i=0;i<endpoints_->topLevelItemCount();++i) {
            auto* row=endpoints_->topLevelItem(i);
            if(data.value("path")==row->data(0,Qt::UserRole) && data.value("profileId")==row->data(0,Qt::UserRole+1)) {
                row->setData(0,Qt::UserRole+2,data.value("channelId")); endpoints_->setCurrentItem(row); updateControls();
            }
        }
    };
    connect(inventory,&QTreeWidget::currentItemChanged,this,followInventory);
    connect(window_.findChild<LightingCanvas*>("layoutCanvas"),&LightingCanvas::selectionChanged,this,followInventory);
    connect(start_,&QPushButton::clicked,this,[this] {
        for(const auto& key:selectedChannels()) pausedChannels_.remove(key);
        const bool connected=active();
        automatic_->start(); start(true);
        // New connections already receive their initial frame; existing paused channels need a fresh submission.
        if(connected) dispatch(window_.previewFrame());
        refresh();
    });
    connect(stop_,&QPushButton::clicked,this,[this] {
        for(const auto& key:selectedChannels()) pausedChannels_.insert(key);
        // Keep the shared controller open; pausing one header must not stop its peers.
        message_="Selected output paused. Other outputs keep running; devices retain their last applied state.";
        dispatch(window_.previewFrame()); refresh();
    });
    connect(&window_,&LightingWindow::hardwareDiscovered,this,[this] {
        refresh();
        // Startup RAM probing finishes after HID output starts; include newly detected saved endpoints too.
        if(automatic_->isActive())start(true);
    });
    connect(&window_,&LightingWindow::previewFrameChanged,this,&OutputPanel::dispatch);
    connect(&window_.document(),&LightingDocument::changed,this,[this] {
        refresh();
        if(automatic_->isActive()) QTimer::singleShot(0,this,[this] { if(automatic_->isActive() && !window_.document().state().assignments.isEmpty()) start(); });
    });
    connect(&window_,&LightingWindow::closing,this,&OutputPanel::stopOutput);
    connect(&window_,&LightingWindow::projectLoading,this,[this] { stop("Loading project..."); });
    refresh();
}
void OutputPanel::enableAutomaticOutput()
{
    pausedChannels_.clear(); automatic_->start();
    if(!window_.document().state().assignments.isEmpty()) start();
}
void OutputPanel::reconnectAfterResume()
{
    if(!automatic_->isActive()) return;
    stop("Reconnecting after Windows resumed.");
    start(true);
}
void OutputPanel::stopOutput() { automatic_->stop(); stop("Output stopped. Devices retain their last applied state."); }
bool OutputPanel::active() const
{
    for(const auto& connection:connections_) {
        const auto state=connection.scheduler->status().state;
        if(state==OutputScheduler::State::Starting || state==OutputScheduler::State::Running || state==OutputScheduler::State::Stopping) return true;
    }
    return false;
}
void OutputPanel::stop(const QString& reason)
{
    if(stopping_) return;
    stopping_=true; message_=reason;
    for(auto& connection:connections_) connection.scheduler->stop();
    stopping_=false; refresh();
}
void OutputPanel::start(bool includeMissing, bool retryApprovedOnly)
{
    if(authorizing_ || (!includeMissing && active()) || !authorize_) return;
    authorizing_=true; refresh();
    try {
        const auto revision=window_.document().revision();
        const auto placements=window_.previewPlacements();
        const auto frames=prepareOutput(window_.document(),window_.previewFrame(),window_.previewSeconds(),&placements);
        if(frames.isEmpty()) throw std::invalid_argument("Configure at least one channel assignment first");
        auto pending=frames;
        pending.removeIf([this,retryApprovedOnly](const auto& frame) {
            // Background recovery only reauthorizes unchanged scopes that have already connected.
            if(retryApprovedOnly && std::none_of(connections_.begin(),connections_.end(),[&](const auto& connection) {
                return sameOutputScope(connection.approved,frame);
            })) return true;
            for(const auto& connection:connections_) if(connection.approved.endpoint==frame.endpoint &&
                connection.approved.profileId==frame.profileId) {
                const auto state=connection.scheduler->status().state;
                if(state==OutputScheduler::State::Starting || state==OutputScheduler::State::Running || state==OutputScheduler::State::Stopping) return true;
            }
            return enabledFrame(frame).channels.isEmpty();
        });
        if(pending.isEmpty()) { message_="Output state updated. Running channels follow the canvas."; authorizing_=false; refresh(); return; }
        auto requests=authorize_(this,pending);
        if(window_.document().revision()!=revision) throw std::invalid_argument("Document changed during connection preparation; retrying");
        if(requests.isEmpty()) message_="No configured hardware available. Waiting for a connection.";
        else {
            configured_=frames;
            for(auto& request:requests) {
                connections_.erase(std::remove_if(connections_.begin(),connections_.end(),[&](const auto& old) {
                    return old.approved.endpoint==request.initial.endpoint && old.approved.profileId==request.initial.profileId;
                }),connections_.end());
                connections_.push_back({request.initial,std::make_unique<OutputScheduler>(),0});
                auto& connection=connections_.back();
                connect(connection.scheduler.get(),&OutputScheduler::statusChanged,this,[this] {
                    for(const auto& item:connections_) if(item.scheduler->status().state==OutputScheduler::State::Faulted) {
                        message_=item.scheduler->status().error; break;
                    }
                    refresh();
                });
                connection.generation=connection.scheduler->start(std::move(request.factory),std::move(request.present));
                if(!connection.generation || !connection.scheduler->submit(connection.generation,enabledFrame(std::move(request.initial)))) {
                    connection.scheduler->stop();
                    throw std::runtime_error(connection.scheduler->status().error.isEmpty() ? "Output connection could not be started" : connection.scheduler->status().error.toStdString());
                }
            }
            // Starting an animated output from a paused editor must not freeze the device at its initial frame.
            // Chase, patterns and vertical distortion move on their own too (found 2026-11-30).
            for(const auto& layer:window_.document().state().layers) if(layer.visible &&
                (layer.spin!=0 || layer.pulse!=0 || layer.hueShift!=0 || layer.driftX!=0 || layer.driftY!=0 ||
                 layer.zoom!=0 || layer.warp!=0 || layer.warpY!=0 || layer.breathe!=0 || layer.cycleRate!=0 || isParticle(layer.effect) ||
                 (isPattern(layer.effect) && layer.patternSpeed!=0) || (layer.effect==EffectKind::Chase && layer.chaseSpeed!=0))) {
                window_.findChild<QPushButton*>("playPreview")->setChecked(true); break;
            }
            message_="Output active. Effect edits and preview time update software channels live.";
        }
    } catch(const std::exception& error) { message_=QString::fromUtf8(error.what()); }
    authorizing_=false; refresh();
}
void OutputPanel::dispatch(const QImage& frame)
{
    if(!active()) return;
    try {
        const auto placements=window_.previewPlacements();
        const auto frames=prepareOutput(window_.document(),frame,window_.previewSeconds(),&placements);
        QVector<const OutputFrame*> checked;
        bool changed=frames.size()!=configured_.size();
        for(int i=0;!changed && i<frames.size();++i) changed=!sameOutputScope(configured_[i],frames[i]);
        if(changed) {
            // Rebuild channel capacities/native commands atomically; live edits need no approval dialog.
            stop("Updating hardware configuration...");
            if(automatic_->isActive()) QTimer::singleShot(0,this,[this] { if(automatic_->isActive() && !window_.document().state().assignments.isEmpty()) start(); });
            return;
        }
        // Validate the complete live scope before submitting any endpoint.
        for(const auto& connection:connections_) {
            const OutputFrame* found=nullptr;
            for(const auto& candidate:frames) if(sameOutputScope(connection.approved,candidate)) { found=&candidate; break; }
            if(!found) { stop("Output endpoint configuration changed."); return; }
            checked.append(found);
        }
        for(int i=0;i<int(connections_.size());++i) {
            auto& connection=connections_[i]; const auto state=connection.scheduler->status().state;
            if(state!=OutputScheduler::State::Starting && state!=OutputScheduler::State::Running) continue;
            if(!connection.scheduler->submit(connection.generation,enabledFrame(*checked[i]))) {
                connection.scheduler->stop(); message_="Output connection stopped."; refresh();
            }
        }
    } catch(const std::exception& error) { stop(QString::fromUtf8(error.what())); }
}
OutputFrame OutputPanel::enabledFrame(OutputFrame frame) const
{
    frame.channels.removeIf([&](const auto& channel) {
        return pausedChannels_.contains(channelKey(frame.endpoint,frame.profileId,channel.channelId));
    });
    return frame;
}
QStringList OutputPanel::selectedChannels() const
{
    QStringList result;
    const auto* item=endpoints_->currentItem(); if(!item) return result;
    for(const auto& assignment:window_.document().state().assignments)
        if(assignment.endpoint==item->data(0,Qt::UserRole).toString() && assignment.profileId==item->data(0,Qt::UserRole+1).toString() &&
            (item->data(0,Qt::UserRole+2).toString().isEmpty() || assignment.channelId==item->data(0,Qt::UserRole+2).toString()))
            result.append(channelKey(assignment.endpoint,assignment.profileId,assignment.channelId));
    return result;
}
void OutputPanel::updateControls()
{
    const auto* row=endpoints_->currentItem();channelDetails_->setText(row ? row->toolTip(2) : QString{});
    bool resume=false, pause=false;
    for(const auto& key:selectedChannels()) {
        bool running=false;
        for(const auto& connection:connections_) for(const auto& channel:connection.approved.channels)
            if(channelKey(connection.approved.endpoint,connection.approved.profileId,channel.channelId)==key) {
                const auto state=connection.scheduler->status().state;
                running=state==OutputScheduler::State::Running || state==OutputScheduler::State::Starting;
            }
        if(pausedChannels_.contains(key) || !running) resume=true;
        if(running && !pausedChannels_.contains(key)) pause=true;
    }
    start_->setEnabled(!authorizing_ && bool(authorize_) && resume);
    stop_->setEnabled(!authorizing_ && pause);
    const auto* current=endpoints_->currentItem();
    const auto target=current ? current->data(0,Qt::UserRole+2).toString() : QString{};
    start_->setText(target.isEmpty() ? "Resume endpoint" : "Resume "+target);
    stop_->setText(target.isEmpty() ? "Stop endpoint" : "Stop "+target);
    start_->setToolTip("Select a component/header on the left to resume only that channel, or select an endpoint for all its configured channels");
    stop_->setToolTip("Pause the selected output; devices retain their last color. Other headers keep running");
}
void OutputPanel::refresh()
{
    status_->setText(authorizing_ ? "Connecting output..." : message_);
    const auto* selected=endpoints_->currentItem();
    const QString selectedEndpoint=selected ? selected->data(0,Qt::UserRole).toString() : QString{};
    const QString selectedProfile=selected ? selected->data(0,Qt::UserRole+1).toString() : QString{};
    const QString selectedChannel=selected ? selected->data(0,Qt::UserRole+2).toString() : QString{};
    const QSignalBlocker block(endpoints_); endpoints_->clear();
    QVector<QPair<QString,QString>> devices;
    const auto append=[&](const QString& endpoint,const QString& profile) {
        const QPair<QString,QString> key{endpoint,profile}; if(!devices.contains(key)) devices.append(key);
    };
    for(const auto& candidate:window_.discoveredHardware()) append(candidate.device.path,candidate.profileId);
    for(const auto& assignment:window_.document().state().assignments) append(assignment.endpoint,assignment.profileId);
    for(const auto& profile:window_.document().profiles()) if(profile.match.contains("endpoint")) append(profile.match.value("endpoint").toString(),profile.id);
    int activeCount=0,pausedCount=0,errorCount=0,connectingCount=0,stoppedCount=0;
    QTreeWidgetItem* restore=nullptr; QMap<QString,QString> channelStates;
    for(const auto& device:devices) {
        const auto& profile=assignmentProfile(window_.document().profiles(),device.second);
        bool detected=false;
        for(const auto& candidate:window_.discoveredHardware()) if(candidate.device.path==device.first && candidate.profileId==device.second) detected=true;
        QString connectionState="Stopped", error;
        for(const auto& connection:connections_) if(connection.approved.endpoint==device.first && connection.approved.profileId==device.second) {
            const auto status=connection.scheduler->status(); connectionState=stateName(status.state); error=status.error;
        }
        bool running=false, stopped=false, configured=false;
        int deviceActive=0,devicePaused=0,deviceErrors=0,deviceStopped=0;QStringList channelDetails;
        for(const auto& assignment:window_.document().state().assignments) if(assignment.endpoint==device.first && assignment.profileId==device.second) {
            configured=true;
            const auto state=pausedChannels_.contains(channelKey(device.first,device.second,assignment.channelId)) ? QString("Stopped") : connectionState;
            running|=state=="Running"; stopped|=state=="Stopped";
            const bool paused=pausedChannels_.contains(channelKey(device.first,device.second,assignment.channelId));
            if(state=="Running"){++activeCount;++deviceActive;}
            else if(paused){++pausedCount;++devicePaused;}
            else if(state=="Faulted"){++errorCount;++deviceErrors;}
            else if(state=="Connecting")++connectingCount;
            else {++stoppedCount;++deviceStopped;}
            // Same per-channel states as the service publishes, so the one Devices list shows them in both modes (2026-12-08).
            channelStates.insert(channelKey(device.first,device.second,assignment.channelId),paused ? QString("Paused") : detected || state!="Stopped" ? state : QString("Not connected"));
            channelDetails.append(assignment.channelId+": "+(paused ? "Paused" : state)+(state=="Faulted" && !error.isEmpty() ? " - "+error : QString{}));
        }
        const bool ram=profile.match.value("transport")=="pawnio";
        const auto ramError=ram && !detected ? pawnIoRamDiscoveryError() : QString{};
        auto state=!configured ? (detected ? QString("Not configured") : QString("Not detected")) : running && stopped ? QString("Partly running") : stopped ? QString("Stopped") : connectionState;
        if(running && (devicePaused || deviceErrors || deviceStopped)) {
            QStringList parts{QString::number(deviceActive)+" active"};
            if(devicePaused)parts.append(QString::number(devicePaused)+" paused");
            if(deviceErrors)parts.append(QString::number(deviceErrors)+" errors");
            if(deviceStopped)parts.append(QString::number(deviceStopped)+" stopped");
            state=parts.join(" / ");
        }
        if(!detected && ramError.contains("0x80070005"))state="Run as administrator";
        auto* row=new QTreeWidgetItem(endpoints_,{device.first,device.second,state});
        row->setData(0,Qt::UserRole,device.first); row->setData(0,Qt::UserRole+1,device.second);
        row->setToolTip(0,device.first); row->setToolTip(1,profile.name);
        if(error.isEmpty() && !detected && ram)
            error=ramError+"\nRAM requires the official PawnIO 2.x driver (https://pawnio.eu) and a supported AMD/ENE module. Install PawnIO if missing, run Lighting Studio as administrator, then use Hardware > Refresh. No OpenRGB installation is needed.";
        row->setToolTip(2,channelDetails.join("\n")+(error.isEmpty() ? QString{} : "\n"+error));
        if(device.first==selectedEndpoint && device.second==selectedProfile) { row->setData(0,Qt::UserRole+2,selectedChannel); restore=row; }
    }
    window_.setOutputStates(channelStates);
    if(restore) endpoints_->setCurrentItem(restore);
    else if(endpoints_->topLevelItemCount()) endpoints_->setCurrentItem(endpoints_->topLevelItem(0));
    updateControls();
    // A mixed summary must distinguish an intentional pause from a hardware failure.
    QStringList parts{QString::number(activeCount)+" active"};
    for(const auto& value:QVector<QPair<int,QString>>{{pausedCount,"paused"},{errorCount,"errors"},{connectingCount,"connecting"},{stoppedCount,"stopped"}})if(value.first)parts.append(QString::number(value.first)+" "+value.second);
    const auto summary=parts.join(" / ");
    emit outputStateChanged(summary);
}
