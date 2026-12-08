#include "LightingCanvas.h"
#include "GpuSurface.h"
#include "SnapGrid.h"
#include "HardwareIdentity.h"
#include "HardwareArtwork.h"
#include <QTimer>
#include <QApplication>
#include "StudioWidgets.h"
#include "StudioTheme.h"
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QCursor>
#include <QPixmap>
#include <QPainter>
#include <QPushButton>
#include <QToolButton>
#include <QAction>
#include <QResizeEvent>
#include <QLineEdit>
#include <QTextEdit>
#include <QAbstractSpinBox>
#include <QEnterEvent>
#include <QLineF>
#include <QPolygonF>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <QSet>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QMenu>

namespace {
const QColor minimapColor("#10151f");
// Static Color covers the canvas and Chase follows LED addresses: neither can be moved, resized or rotated.
bool hasGeometry(const EffectLayer& layer) { return layer.effect!=EffectKind::StaticColor && layer.effect!=EffectKind::Chase; }
bool centeredGradient(EffectKind kind) { return kind==EffectKind::RadialGradient || kind==EffectKind::ConicalGradient || kind==EffectKind::Pinwheel || kind==EffectKind::Spiral; }
QPair<QPointF,QPointF> gradientEndpoints(const EffectLayer& layer, double seconds) {
    const auto transform=effectTransform(layer,seconds);
    if(layer.gradientFill) return {transform.map(layer.gradientStart-QPointF(.5,.5)),transform.map(layer.gradientEnd-QPointF(.5,.5))};
    return {transform.map(QPointF(centeredGradient(layer.effect) ? 0 : -.5,0)),transform.map(QPointF(.5,0))};
}
}

LightingCanvas::LightingCanvas(LightingDocument& document, Context context, QWidget* parent)
    : QWidget(parent), document_(document), context_(context)
{
    showComponents_=context==Context::Layout;
    setMinimumSize(360, 280);
    autoScroll_=new QTimer(this); autoScroll_->setInterval(16); autoScroll_->setTimerType(Qt::PreciseTimer);
    connect(autoScroll_,&QTimer::timeout,this,&LightingCanvas::scrollAtEdge);
    fullscreen_=new QPushButton(this);fullscreen_->setIcon(studioToolIcon("fullscreen"));fullscreen_->setObjectName("canvasFullscreenButton");
    fullscreen_->setFixedSize(36,32);fullscreen_->setToolTip("Toggle canvas fullscreen (Escape to return)");
    fullscreen_->setAccessibleName("Canvas fullscreen");
    fullscreen_->setVisible(context==Context::Layout);
    connect(fullscreen_,&QPushButton::clicked,this,&LightingCanvas::fullscreenRequested);
    horizontalScroll_=new QScrollBar(Qt::Horizontal,this);horizontalScroll_->setObjectName("canvasHorizontalScroll");
    verticalScroll_=new QScrollBar(Qt::Vertical,this);verticalScroll_->setObjectName("canvasVerticalScroll");
    horizontalScroll_->setAccessibleName("Canvas horizontal scroll");verticalScroll_->setAccessibleName("Canvas vertical scroll");
    horizontalScroll_->hide();verticalScroll_->hide();
    for(auto* bar : {horizontalScroll_,verticalScroll_}) connect(bar,&QScrollBar::sliderPressed,this,&LightingCanvas::cancelGesture);
    connect(horizontalScroll_,&QScrollBar::valueChanged,this,[this](int value) {
        const auto bounds=navigationBounds();autoFit_=false;
        pan_.rx()+=contentRect().left()-value*scrollUnits_.width()-viewportPoint(bounds.topLeft()).x();update();
    });
    connect(verticalScroll_,&QScrollBar::valueChanged,this,[this](int value) {
        const auto bounds=navigationBounds();autoFit_=false;
        pan_.ry()+=contentRect().top()-value*scrollUnits_.height()-viewportPoint(bounds.topLeft()).y();update();
    });
    emptyAction_=new QPushButton(context==Context::Layout ? "Add a component" : "Add an effect layer",this);
    emptyAction_->setVisible(context==Context::Effects ? document_.state().layers.isEmpty() : document_.state().placements.isEmpty());
    emptyAction_->setObjectName("canvasAdd"); emptyAction_->setProperty("primary",true); emptyAction_->setFixedSize(190,38);
    connect(emptyAction_,&QPushButton::clicked,this,&LightingCanvas::addRequested);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAccessibleName(context == Context::Layout ? "Component layout canvas" : "Effect and layer mask canvas");
    connect(&document_, &LightingDocument::changed, this, [this] {
        cancelGesture();
        // Automatic fit must follow content changes in Layout too, otherwise moved, added or grown
        // components end up outside the visible area (owner report 2026-11-14). Manual zoom/pan clears autoFit_.
        if(previewOnly_ || autoFit_) fitToView();
        rendered_ = previewChannel_.isNull() ? document_.render(seconds_) : LightingDocument::render(document_.state(),seconds_,previewChannel_);
        gpuActive_=false; renderedStale_=false; // until the window asks for the next frame
        emptyAction_->setVisible(!previewOnly_ && (context_==Context::Effects ? document_.state().layers.isEmpty() : document_.state().placements.isEmpty()));
        update();
    });
    rendered_ = previewChannel_.isNull() ? document_.render(seconds_) : LightingDocument::render(document_.state(),seconds_,previewChannel_);
}

void LightingCanvas::setEditorView(bool effects,bool components)
{
    cancelGesture();showEffects_=effects;showComponents_=components;if(labelsButton_)labelsButton_->setVisible(!previewOnly_ && components);update();
}
void LightingCanvas::copyCamera(const LightingCanvas& source,std::optional<QPoint> globalAnchor)
{
    if(&source==this)return;
    cancelGesture();autoFit_=false;zoom_=source.zoom_;
    const auto bounds=document_.layoutBounds();
    const auto anchor=context_==Context::Layout ? bounds.topLeft() : QPointF();
    const auto sourceAnchor=source.context_==Context::Layout ? bounds.topLeft() : QPointF();
    // Use screen coordinates: inspector width changes can move the canvas during a mode switch.
    const auto screen=globalAnchor.value_or(source.mapToGlobal(source.viewportPoint(sourceAnchor).toPoint()));
    pan_+=mapFromGlobal(screen)-viewportPoint(anchor);update();
}

void LightingCanvas::setLabelsAction(QAction* action)
{
    if(!labelsButton_) {
        labelsButton_=new QToolButton(this);labelsButton_->setObjectName("canvasLabelsButton");
        labelsButton_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);labelsButton_->setFixedSize(106,32);
        labelsButton_->setAccessibleName("Toggle component labels");
    }
    labelsButton_->setDefaultAction(action);labelsButton_->setVisible(!previewOnly_ && showComponents_);positionHeaderControls();
}
void LightingCanvas::positionHeaderControls()
{
    // Header controls never follow scrollbar gutters; reserve the fullscreen slot only in Components mode.
    fullscreen_->move(width()-48,10);
    if(labelsButton_)labelsButton_->move(width()-12-labelsButton_->width()-(context_==Context::Layout?44:0),10);
}

void LightingCanvas::setPreviewOnly() {previewOnly_=true;fullscreen_->hide();if(labelsButton_)labelsButton_->hide();setMinimumHeight(160);setFocusPolicy(Qt::NoFocus);}

void LightingCanvas::fitToView()
{
    cancelGesture(); autoFit_=true; pan_={};
    if(previewOnly_) {
        previewBounds_=document_.layoutBounds();
        zoom_=std::clamp(std::min((width()-60)/previewBounds_.width(),(height()-64)/previewBounds_.height()),.001,2.0);
    } else {
        auto bounds=QRectF(QPointF(),document_.layoutBounds().size());
        // Labels keep their screen size, so their canvas extent depends on the zoom being searched; starting at 1 keeps
        // the result independent of the current view.
        zoom_=1;
        for(int pass=0;pass<(context_==Context::Layout ? 8 : 1);++pass) {
            if(context_==Context::Layout)bounds=navigationBounds();
            // Effects leaves 85 px above the canvas: a full-height source keeps its rotation grip below the header band.
            zoom_=std::clamp(std::min((width()-80)/bounds.width(),(height()-(context_==Context::Effects ? 170 : 100))/bounds.height()),0.001,4.0);
        }
        if(context_==Context::Layout)bounds=navigationBounds();
        pan_=context_==Context::Layout ? (QPointF(320,200)-bounds.center())*zoom_ : QPointF();
    }
    update();
}
void LightingCanvas::resizeEvent(QResizeEvent*)
{
    positionHeaderControls();fullscreen_->setVisible(!previewOnly_ && context_==Context::Layout);
    if(autoFit_) fitToView();
    if(previewOnly_) emptyAction_->hide();
    emptyAction_->move((width()-emptyAction_->width())/2,height()/2+32);
}

void LightingCanvas::setPreviewFrame(const QImage& frame, double seconds, const QUuid& channel, double componentSeconds)
{
    seconds_ = seconds; componentSeconds_ = componentSeconds; previewChannel_=channel; rendered_ = frame; renderedStale_=false;
    if(isVisible() && channel.isNull() && gpuUsable()) { presentGpu({},showEffects_ ? frame : QImage{}); return; }
    gpuActive_=false; update();
}

void LightingCanvas::enableGpu()
{
    if(gpu_) return;
    gpu_=new GpuSurface(this); gpuOverlay_=new QWidget(this); gpuOverlay_->setObjectName("gpuOverlay");
    gpuOverlay_->setAttribute(Qt::WA_TransparentForMouseEvents); gpuOverlay_->setAttribute(Qt::WA_NoSystemBackground);
    gpuOverlay_->installEventFilter(this);
    gpuMinimap_=new GpuSurface(this); gpuMinimap_->setBackground(minimapColor);
    gpuOverlay_->lower(); gpuMinimap_->lower(); gpu_->lower(); // scrollbars and buttons stay on top
    gpu_->hide(); gpuMinimap_->hide(); gpuOverlay_->hide();
    // No usable graphics device: back to the CPU picture for good. The signal may repeat.
    connect(gpu_,&QRhiWidget::renderFailed,this,[this] {
        if(!gpu_) return;
        qWarning("GPU preview is not available, the processor draws the preview");
        gpuBase_+=gpu_->frames(); paintNanoseconds_+=gpu_->nanoseconds();
        gpu_->hide(); gpu_->deleteLater(); gpu_=nullptr; gpuOverlay_->hide();
        gpuMinimap_->hide(); gpuMinimap_->deleteLater(); gpuMinimap_=nullptr;
        gpuActive_=false; update();
    },Qt::QueuedConnection);
}

qint64 LightingCanvas::framesDrawn() const { return paintFrames_+gpuBase_+(gpu_ ? gpu_->frames() : 0); }
qint64 LightingCanvas::drawingNanoseconds() const { return paintNanoseconds_+(gpu_ ? gpu_->nanoseconds() : 0); }

// Mask editing is drawn by the processor. Gestures (move, rotate, resize) stay on the GPU with their uncommitted
// state: on the processor dragging an 830x1200 image over Lava Lamp cost ~2 cores instead of 0.1 (owner 2026-12-07).
bool LightingCanvas::gpuUsable() const
{
    return gpu_ && !gpu_->failed() && !previewOnly_ && !maskTarget_ &&
        !(context_==Context::Effects ? document_.state().layers.isEmpty() : document_.state().placements.isEmpty());
}

bool LightingCanvas::showGpuFrame(double seconds)
{
    if(!gpuUsable()) return false;
    const SharedSources shared; // picture and LED colors
    QVector<GpuEffect> layers;
    if(showEffects_ || !minimapRect().isEmpty()) { // the overview shows the effects even when the canvas hides them
        const auto working=workingState(); // a running gesture, not the committed position
        auto all=gpuLayers(working ? *working : document_.state(),seconds);
        if(!all) return false;
        layers=std::move(*all);
    }
    seconds_=seconds; componentSeconds_=-1; previewChannel_={}; renderedStale_=true;
    presentGpu(std::move(layers),{});
    return true;
}

void LightingCanvas::presentGpu(QVector<GpuEffect> layers, const QImage& picture)
{
    // Repainting everything above the picture costs more than the picture (2.1 against 26.8 % of a core, measured
    // 2026-12-01), so only when something there moves: the frame of a moving selection.
    bool moving=!gpuActive_ || gpu_->isHidden();
    gpuActive_=true;
    if(context_==Context::Effects) for(const auto& layer:document_.state().layers) if(selectedIds_.contains(layer.id) || selected_==layer.id)
        moving|=layer.spin!=0 || layer.zoom!=0 || (!isGradient(layer.effect) && (layer.driftX!=0 || layer.driftY!=0));
    // Every frame like the canvas: once a second looked like a slide show (owner, 2026-12-01).
    if(!minimapRect().isEmpty()) gpuMinimap_->setFrame(layers,renderedStale_ ? QImage{} : rendered_);
    if(!showEffects_) layers.clear();
    gpu_->setFrame(std::move(layers),picture);
    if(moving) update(); // paintEvent() collects the LEDs again
    else updateGpuLeds();
}

void LightingCanvas::updateGpuLeds()
{
    if(ledSources_.isEmpty()) return;
    const auto at=componentSeconds_<0 ? seconds_ : componentSeconds_; const auto working=workingState();
    const auto colors=working ? document_.previewComponentColors(at,*working) : document_.previewComponentColors(at);
    auto& leds=gpu_->leds();
    for(int i=0;i<leds.size() && i<ledSources_.size();++i) {
        const auto& source=ledSources_[i];
        auto light=colors.value(source.placement).value(source.address,Qt::black);
        if(source.dimmed) { light=light.darker(550); light.setAlpha(255); } // display only
        leds[i].color=light;
    }
}

QRectF LightingCanvas::gpuWorld() const
{
    if(context_==Context::Effects) return {0,0,640,400};
    return document_.layoutBounds();
}

GpuComposer::View LightingCanvas::gpuView() const
{
    const auto world=gpuWorld(); const auto scale=displayScale()*zoom_;
    GpuComposer::View view;
    view.origin=viewportPoint(world.topLeft())-QPointF(gpu_->pos());
    view.scale={scale.width()*world.width()/640,scale.height()*world.height()/400};
    view.tile=16/std::min(1.0,zoom_)*640/world.width();
    return view;
}

void LightingCanvas::placeGpuSurface()
{
    const auto world=gpuWorld();
    const auto area=QRectF(viewportPoint(world.topLeft()),viewportPoint(world.bottomRight())).intersected(contentRect()).toAlignedRect();
    if(gpu_->geometry()!=area) gpu_->setGeometry(area);
    if(gpuOverlay_->geometry()!=rect()) gpuOverlay_->setGeometry(rect());
    gpu_->setVisible(!area.isEmpty()); gpuOverlay_->show();
}

void LightingCanvas::placeGpuMinimap()
{
    const auto box=minimapRect();
    if(box.isEmpty()) { gpuMinimap_->hide(); return; }
    if(gpuMinimap_->geometry()!=box.toAlignedRect()) gpuMinimap_->setGeometry(box.toAlignedRect());
    const auto image=minimapImage();
    GpuComposer::View view; view.checkerboard=false;
    view.origin=image.topLeft()-QPointF(gpuMinimap_->pos()); view.scale={image.width()/640,image.height()/400};
    gpuMinimap_->setView(view); gpuMinimap_->show(); gpuMinimap_->update();
}

// Everything above the GPU picture, with holes where its LEDs shine through. Part order is kept: later artwork closes the
// holes of parts below it.
void LightingCanvas::paintGpuForeground()
{
    const double ratio=devicePixelRatioF(); const auto size=this->size()*ratio;
    if(gpuForeground_.size()!=size) gpuForeground_=QPixmap(size);
    gpuForeground_.setDevicePixelRatio(ratio); gpuForeground_.fill(Qt::transparent);
    QImage numbers(gpu_->size()*ratio,QImage::Format_Alpha8); numbers.setDevicePixelRatio(ratio); numbers.fill(0);
    LedCollector collected;
    {
        QPainter painter(&gpuForeground_),numberPainter(&numbers);
        painter.setFont(font()); painter.setPen(palette().color(foregroundRole()));
        numberPainter.translate(-gpu_->pos()); numberPainter.setPen(Qt::white); collected.numbers=&numberPainter;
        collector_=&collected; paintCanvas(painter,Part::Foreground); collector_=nullptr;
    }
    ledSources_=std::move(collected.sources);
    gpu_->setLeds(std::move(collected.leds),numbers);
    updateGpuLeds();
}

bool LightingCanvas::eventFilter(QObject* watched, QEvent* event)
{
    if(watched!=gpuOverlay_ || event->type()!=QEvent::Paint) return QWidget::eventFilter(watched,event);
    QPainter(gpuOverlay_).drawPixmap(0,0,gpuForeground_);
    return true;
}

QSizeF LightingCanvas::displayScale() const
{
    // Keep stored effects/masks in their canonical raster, but display them over the same world as hardware sampling.
    const auto bounds=document_.layoutBounds();
    return context_==Context::Effects ? QSizeF(bounds.width()/640.0,bounds.height()/400.0) : QSizeF(1,1);
}
QPointF LightingCanvas::offset() const
{
    if(previewOnly_) return QPointF(width()/2.0,height()/2.0+18)-previewBounds_.center()*zoom_;
    const auto scale=displayScale();
    return QPointF((width()-640*scale.width()*zoom_)/2,(height()-400*scale.height()*zoom_)/2)+pan_;
}
QPointF LightingCanvas::canvasPoint(QPointF viewport) const { const auto p=(viewport-offset())/zoom_;const auto scale=displayScale();return {p.x()/scale.width(),p.y()/scale.height()}; }
QPointF LightingCanvas::viewportPoint(QPointF canvas) const { const auto scale=displayScale();return offset()+QPointF(canvas.x()*scale.width(),canvas.y()*scale.height())*zoom_; }
void LightingCanvas::select(const QUuid& id)
{
    if(selected_==id)return;
    cancelGesture();selectedIds_.clear();if(!id.isNull())selectedIds_.insert(id);
    selected_ = id;
    emit selectionChanged();
    update();
}
void LightingCanvas::setMaskTarget(bool enabled) { if(maskTarget_==enabled)return;cancelGesture(); maskTarget_ = enabled; updateCursor(); update(); }
void LightingCanvas::setBrush(double radius, double hardness, double opacity, int gray)
{
    radius_ = radius; hardness_ = hardness; opacity_ = opacity; gray_ = gray; update();
}
void LightingCanvas::cancelGesture()
{
    const bool ending=context_==Context::Effects && dragging_;
    cropBase_.reset();cropDragging_=false;cropRect_={};
    pendingDrawing_=false;createdObject_=false;marquee_=false;deferredHit_=false;guides_.clear();
    autoScroll_->stop();
    const bool restore=context_==Context::Layout && dragging_;
    drawing_=false; drawingBase_={}; fillReference_={};
    dragging_ = false;
    panning_ = false; navigating_=false;
    workingMask_ = {}; originalEffect_.reset(); workingEffect_.reset(); handle_ = 0; layoutScale_=1; layoutRotation_=0;
    if(restore) emit layoutPreviewChanged();
    if(ending) emit gestureEnded();
    updateCursor();update();
}

QVector<QPointF> LightingCanvas::componentPoints(const ComponentPlacement& placement) const
{
    return document_.componentPoints(placement);
}

namespace {
// Canvas chrome (owner review 2026-11-30): a colourful effect lies under every line, so each one is light on dark.
const QColor selectionLine("#f4f8ff");
template<class Draw> void twoTone(QPainter& painter,double zoom,const QColor& light,double width,Draw draw)
{
    painter.setPen(QPen(QColor(8,14,26,255),(width+3)/zoom));draw();
    painter.setPen(QPen(light,width/zoom));draw();
}
// One grip everywhere: 8 px white with a dark edge, accent under the pointer. The hit area stays 24 px.
void drawGrip(QPainter& painter,QPointF at,bool round,bool hot,double zoom)
{
    painter.setPen(QPen(QColor(8,14,26),1.5/zoom));painter.setBrush(hot ? studioThemeColor("@accent") : QColor(Qt::white));
    const double half=(round ? 5 : 4)/zoom;
    if(round)painter.drawEllipse(at,half,half);else painter.drawRect(QRectF(at-QPointF(half,half),QSizeF(2*half,2*half)));
    painter.setBrush(Qt::NoBrush);
}
enum class TagMark { None, Grip, Link };
// Header tab, shared-colour chip and component name: one shape, drawn in screen pixels.
void paintTag(QPainter& painter,const QRectF& area,const QString& text,const QFont& font,TagMark mark,bool active)
{
    painter.save();
    const auto box=painter.transform().mapRect(area);painter.resetTransform();painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(active ? studioThemeColor("@accent") : QColor(255,255,255,46),1));painter.setBrush(QColor("#1a2130"));
    painter.drawRoundedRect(box.adjusted(.5,.5,-.5,-.5),5,5);
    const QColor ink("#dce7ff");double left=box.left()+6;
    if(mark==TagMark::Grip) {
        painter.setPen(Qt::NoPen);painter.setBrush(QColor(220,231,255,150));
        for(int row=-1;row<=1;++row)for(int column=0;column<2;++column)painter.drawEllipse(QPointF(left+2+column*4,box.center().y()+row*4),1.2,1.2);
        left+=14;
    } else if(mark==TagMark::Link) {
        painter.setBrush(Qt::NoBrush);painter.setPen(QPen(ink,1.4));const double y=box.center().y();
        painter.drawRoundedRect(QRectF(left,y-2.5,7,5),2.5,2.5);painter.drawRoundedRect(QRectF(left+5,y-2.5,7,5),2.5,2.5);
        left+=16;
    }
    painter.setPen(ink);painter.setFont(font);
    painter.drawText(QRectF(left,box.top(),box.right()-left-2,box.height()),Qt::AlignLeft|Qt::AlignVCenter,text);
    painter.restore();
}
const QCursor& rotateCursor()
{
    // Never freed: a static QCursor would outlive QGuiApplication.
    static const auto* cursor=[] {
        QPixmap pixmap(24,24);pixmap.fill(Qt::transparent);QPainter painter(&pixmap);painter.setRenderHint(QPainter::Antialiasing);
        for(const auto& pen:{QPen(QColor(8,14,26),4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin),QPen(Qt::white,2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin)}) {
            painter.setPen(pen);painter.drawArc(QRectF(5,5,14,14),-30*16,240*16);
        }
        // Filled head at the arc's end (210 degrees, point (5.9,15.5)), pointing along the turn: the former thin hook at
        // the bottom was hard to see (owner, 2026-11-30).
        painter.setPen(QPen(QColor(8,14,26),1,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));painter.setBrush(Qt::white);
        painter.drawPolygon(QPolygonF{QPointF(8.5,14.0),QPointF(3.3,17.0),QPointF(9.4,21.6)});
        painter.end();return new QCursor(pixmap,12,12);
    }();
    return *cursor;
}
}

void LightingCanvas::paintEvent(QPaintEvent*)
{
    QElapsedTimer timer; timer.start();
    syncScrollbars();
    bool gpu=gpuActive_ && gpuUsable();
    // A gesture repaints on every mouse move, also while playback is stopped: hand its state to the GPU here.
    if(const auto working=gpu ? workingState() : std::nullopt) {
        auto layers=gpuLayers(*working,seconds_);
        if(!layers) gpu=false; // a source the GPU cannot draw: the processor picture, as before
        else {
            if(!minimapRect().isEmpty()) gpuMinimap_->setFrame(*layers,{});
            if(!showEffects_) layers->clear();
            gpu_->setFrame(std::move(*layers),{}); renderedStale_=true;
        }
    }
    if(gpu) { placeGpuSurface(); gpu_->setView(gpuView()); placeGpuMinimap(); paintGpuForeground(); } // zoom, pan, hover: not only new frames
    else {
        if(renderedStale_) { rendered_=document_.render(seconds_); renderedStale_=false; } // a gesture began on the GPU picture
        ledSources_.clear();
        if(gpu_) { gpu_->hide(); gpuMinimap_->hide(); }
        if(gpuOverlay_) gpuOverlay_->hide();
        ++paintFrames_;
    }
    QPainter painter(this);
    paintCanvas(painter,gpu ? Part::Background : Part::Everything);
    paintNanoseconds_+=timer.nsecsElapsed();
}

void LightingCanvas::paintCanvas(QPainter& painter, Part part)
{
    const bool below=part!=Part::Foreground;
    // Only the outer workplane reveals scenery; the document checkerboard below stays opaque.
    const bool scenery=window()->property("studioBackground").toBool();
    if(below) painter.fillRect(rect(),studioThemeColor("@surround",scenery && !previewOnly_ ? 140 : 255));
    // A quiet editor workplane only: this never enters the rendered effect/device frame.
    if(below && !previewOnly_) {painter.setPen(studioThemeColor("@separator"));for(int y=60;y<height();y+=24)for(int x=12;x<width();x+=24)painter.drawPoint(x,y);}
    painter.setPen(studioThemeColor("@secondary"));
    const auto placementsForBounds=previewPlacements();
    const auto world=context_==Context::Layout ? document_.layoutBounds(&placementsForBounds) : QRectF(0,0,640,400);
    const auto displayedWorld=context_==Context::Layout ? world : document_.layoutBounds();
    if(below) painter.drawText(QRect(20,12,std::max(0,width()-70-(labelsButton_ && labelsButton_->isVisible()?labelsButton_->width()+8:0)),24),Qt::AlignLeft|Qt::AlignVCenter,
        QString("%1    /    "+QString::number(std::ceil(displayedWorld.width()))+" x "+QString::number(std::ceil(displayedWorld.height()))+"    /    %2%").arg(previewOnly_ ? QString("LIVE HARDWARE") : context_==Context::Layout ? "LAYOUT" : "EFFECT CANVAS").arg(qRound(zoom_*100)));
    const bool empty=context_==Context::Effects ? document_.state().layers.isEmpty() : document_.state().placements.isEmpty();
    if(empty && previewOnly_) {
        painter.drawText(rect().adjusted(20,42,-20,-12),Qt::AlignCenter,"Attach hardware to see its live lighting here."); return;
    }
    if(empty) {
        painter.setPen(QColor("#e1e7f5")); auto font=painter.font(); font.setPointSize(18); painter.setFont(font);
        painter.drawText(QRect(20,height()/2-62,width()-40,38),Qt::AlignCenter,context_==Context::Layout ? "Place your lighting" : "Create your first effect");
        font.setPointSize(10); painter.setFont(font); painter.setPen(QColor("#acb6cb"));
        painter.drawText(QRect(20,height()/2-18,width()-40,32),Qt::AlignCenter,context_==Context::Layout ? "Arrange components here. Create their lighting in Effects." : "Choose a visual effect, then shape it directly on the canvas.");
        return;
    }
    painter.setClipRect(previewOnly_ ? QRectF(rect().adjusted(12,44,-12,-12)) : contentRect());
    painter.translate(offset());
    const auto scale=displayScale();
    painter.scale(zoom_*scale.width(),zoom_*scale.height());
    painter.setPen(QPen(QColor("#626d85"),1/zoom_)); painter.setBrush(Qt::NoBrush);
    if(!previewOnly_) {
    if(below) painter.drawRect(world.adjusted(-1,-1,1,1));
    if(part==Part::Background) return;
    painter.setClipRect(world,Qt::IntersectClip);
    // Bound checkerboard work to the visible world even when distant hardware expands the layout.
    const auto visible=world.intersected(QRectF(canvasPoint(QPointF()),canvasPoint(QPointF(width(),height()))));
    const double tile=16/std::min(1.0,zoom_);
    if(part==Part::Everything) for(double y=std::floor(visible.top()/tile)*tile;y<visible.bottom();y+=tile)
        for(double x=std::floor(visible.left()/tile)*tile;x<visible.right();x+=tile)
            painter.fillRect(QRectF(x,y,tile,tile),std::fmod(std::floor(x/tile)+std::floor(y/tile),2.0)!=0 ? QColor("#484b50") : QColor("#35383d"));
    }
    auto frame = rendered_;
    std::optional<LightingState> working; // The uncommitted state behind frame, if any.
    if (context_ == Context::Effects) {
        // Mask inspection must not freeze the live composition either. With the GPU (Background/Foreground) the picture
        // comes from there; rendering it here as well cost two processor pictures per gesture frame (2026-12-07).
        working=workingState();
        if ((working || maskTarget_) && part==Part::Everything) frame=LightingDocument::render(working ? *working : document_.state(),seconds_,previewChannel_);
        if (showMask_ && maskTarget_) {
            for (const auto& layer : document_.state().layers)
                if (layer.id == selected_) {
                    auto preview=layer; if (!workingMask_.isNull()) preview.mask=workingMask_;
                    frame=preview.mask;
                }
        }
        if(showEffects_ && part==Part::Everything) painter.drawImage(0, 0, frame);
        if(showComponents_) {
            painter.save();const auto bounds=document_.layoutBounds();
            painter.scale(640/bounds.width(),400/bounds.height());painter.translate(-bounds.topLeft());
            paintComponents(painter,frame,bounds,working ? &*working : nullptr);painter.restore();
        }
        SnapGrid::load().paint(painter,QRectF(0,0,640,400).intersected(QRectF(canvasPoint({0,0}),canvasPoint({double(width()),double(height())}))),zoom_,dragging_ || drawing_);
        if(underMouse() && !panning_ && !spaceHeld_ && !cropTool_ && (drawingTool_==Tool::Pencil || drawingTool_==Tool::Eraser)) {
            const auto cursor=canvasPoint(mapFromGlobal(QCursor::pos()));
            painter.setPen(QPen(QColor("#172337"),3/zoom_)); painter.setBrush(Qt::NoBrush); painter.drawEllipse(cursor,maskTarget_ ? radius_ : drawWidth_/2,maskTarget_ ? radius_ : drawWidth_/2);
            painter.setPen(QPen(QColor("#ebf2ff"),1/zoom_)); painter.drawEllipse(cursor,maskTarget_ ? radius_ : drawWidth_/2,maskTarget_ ? radius_ : drawWidth_/2);
        }
        if (dragging_ && maskTarget_ && tool_ == MaskTool::Gradient) {
            painter.setPen(QPen(QColor("#a9c2ff"), 1 / zoom_));
            painter.drawLine(start_, last_);
        }
        // Frames and handles of an effect larger than the canvas reach beyond it (owner request 2026-12-01).
        painter.setClipRect(QRectF(canvasPoint(contentRect().topLeft()),canvasPoint(contentRect().bottomRight())));
        if(!maskTarget_ && selections().size()<=1 && (drawingTool_==Tool::Gradient || drawingTool_==Tool::Move)) for(const auto& stored:document_.state().layers) if(stored.id==selected_ && ((isGradient(stored.effect) && (drawingTool_==Tool::Gradient || !isPattern(stored.effect))) || stored.gradientFill)) {
            const auto& layer=workingEffect_ ? *workingEffect_ : stored;
            const auto endpoints=gradientEndpoints(layer,seconds_); const auto a=endpoints.first,b=endpoints.second;
            painter.setPen(QPen(QColor("#101722"),2/zoom_)); painter.drawLine(a,b);
            painter.setPen(QPen(QColor("#e8f0ff"),1/zoom_)); painter.drawLine(a,b);
            const auto direction=(b-a)/std::max(1.0,QLineF(a,b).length()); const QPointF side(-direction.y(),direction.x());
            painter.drawLine(b,b-direction*(13/zoom_)+side*(6/zoom_)); painter.drawLine(b,b-direction*(13/zoom_)-side*(6/zoom_));
            painter.setBrush(layer.color); painter.drawEllipse(a,4/zoom_,4/zoom_);
            painter.setBrush(layer.secondaryColor); painter.drawEllipse(b,4/zoom_,4/zoom_);
        }
        if(!maskTarget_ && drawingTool_==Tool::Move && selections().size()>1) {
            QRectF bounds;for(const auto& layer:document_.state().layers)if(selections().contains(layer.id))bounds=bounds.united(effectBounds(transformedSelection(layer)));
            if(!bounds.isEmpty()) {
                painter.setBrush(Qt::NoBrush);twoTone(painter,zoom_,selectionLine,1.5,[&]{painter.drawRect(bounds);});
                const auto [top,rotation]=groupRotationGrip(bounds);
                painter.save(); painter.setClipRect(gripClip());
                twoTone(painter,zoom_,selectionLine,1.5,[&]{painter.drawLine(top,rotation);});
                int grip=0;for(const auto point:{bounds.topLeft(),bounds.topRight(),bounds.bottomRight(),bounds.bottomLeft(),rotation}){drawGrip(painter,point,grip==4,!dragging_ && underMouse() && gripAt(canvasPoint(pointer_))==grip,zoom_);++grip;}
                painter.restore();
            }
        }
        if (!maskTarget_ && selections().size()<=1) for (const auto& stored : document_.state().layers) if (stored.id==selected_ && !stored.container) {
            const auto& layer=workingEffect_ ? *workingEffect_ : stored;
            const auto transform=effectTransform(layer,seconds_);
            const QRectF bounds(-0.5,-0.5,1,1);
            painter.setBrush(Qt::NoBrush);
            twoTone(painter,zoom_,cropTool_ ? QColor(Qt::cyan) : selectionLine,1.5,[&]{
                if(layer.effect==EffectKind::StaticColor)painter.drawRect(QRectF(0,0,640,400));
                else if(hasGeometry(layer)) painter.drawPolygon(transform.map(QPolygonF(bounds)));
            });
            if(cropTool_ && cropBase_) {
                const auto cropTransform=effectTransform(*cropBase_,cropSeconds_);
                painter.drawPolygon(cropTransform.map(QPolygonF(cropRect_)));
                for(const auto corner:{cropRect_.topLeft(),cropRect_.topRight(),cropRect_.bottomRight(),cropRect_.bottomLeft()}) {
                    drawGrip(painter,cropTransform.map(corner),false,false,zoom_);
                }
            } else if (cropTool_ && dragging_) {
                const auto local=transform.inverted();
                painter.drawPolygon(transform.map(QPolygonF(QRectF(local.map(start_),local.map(last_)).normalized())));
            }
            else if (!cropTool_ && drawingTool_==Tool::Move && hasGeometry(layer) && editable(layer.id)) {
                const auto [top,rotation]=effectRotationGrip(transform,layer.extent.height());
                painter.save(); painter.setClipRect(gripClip());
                twoTone(painter,zoom_,selectionLine,1.5,[&]{painter.drawLine(top,rotation);});
                int grip=0; for (auto point : {transform.map(bounds.topLeft()),transform.map(bounds.topRight()),transform.map(bounds.bottomRight()),transform.map(bounds.bottomLeft()),rotation}) {
                    drawGrip(painter,point,grip==4,!dragging_ && underMouse() && gripAt(canvasPoint(pointer_))==grip,zoom_); ++grip;
                }
                painter.restore();
            }
        }
        for(const auto& layer:document_.state().layers)if(layer.id!=selected_ && selections().contains(layer.id) && layer.effect!=EffectKind::Chase) {
            painter.setBrush(Qt::NoBrush);twoTone(painter,zoom_,studioThemeColor("@accent"),1,[&]{painter.drawRect(effectBounds(transformedSelection(layer)));});
        }
        if(marquee_){painter.setPen(QPen(studioThemeColor("@accent"),1/zoom_,Qt::DashLine));painter.setBrush(studioThemeColor("@accent",30));painter.drawRect(QRectF(start_,last_).normalized());}
        for(const auto& line:guides_)twoTone(painter,zoom_,studioThemeColor("@accent"),1,[&]{painter.drawLine(line);});
        paintMinimap(painter);return;
    }
    // The same live raster explains sampling positions; Layout edits placements only.
    if(showEffects_ && part==Part::Everything) painter.drawImage(world,frame);
    if(!previewOnly_) SnapGrid::load().paint(painter,world.intersected(QRectF(canvasPoint({0,0}),canvasPoint({double(width()),double(height())}))),zoom_,dragging_);
    if(!previewOnly_) painter.setClipRect(QRectF(canvasPoint(contentRect().topLeft()),canvasPoint(contentRect().bottomRight())));
    if(showComponents_) paintComponents(painter,frame,world);
    if(marquee_){painter.setPen(QPen(studioThemeColor("@accent"),1/zoom_,Qt::DashLine));painter.setBrush(studioThemeColor("@accent",30));painter.drawRect(QRectF(start_,last_).normalized());}
    for(const auto& line:guides_)twoTone(painter,zoom_,studioThemeColor("@accent"),1,[&]{painter.drawLine(line);});
    paintMinimap(painter);
}

void LightingCanvas::paintComponents(QPainter& painter,const QImage& frame,const QRectF& world,const LightingState* working)
{
    painter.setRenderHint(QPainter::Antialiasing);
    const auto placements=previewPlacements();
    // Layout shows what the hardware shows, including components that share LED outputs.
    // sampleChannels applies each channel clock itself, so it needs the global time; passing the
    // Effects canvas's channel-local time applied the clock twice (CodeRabbit review 2026-11-15).
    const double globalSeconds=componentSeconds_<0?seconds_:componentSeconds_;
    // With a channel selected, frame shows only that channel; the global composition must still include an
    // uncommitted drag or mask stroke, or component colors freeze until release (CodeRabbit review 2026-11-15).
    const auto global=previewChannel_.isNull() ? QImage{} : working ? LightingDocument::render(*working,globalSeconds) : document_.render(globalSeconds);
    // The GPU draws the LEDs, updateGpuLeds() gives them their colors.
    auto sampled=collector_ ? QMap<QUuid,QVector<QColor>>{}
        : document_.previewComponentColors(frame,globalSeconds,&placements,global.isNull()?nullptr:&global);
    // Numbers show the physical output position, so serial and shared chain items number correctly.
    const auto ledOffsets=document_.componentLedOffsets();
    const bool layoutChrome=!previewOnly_ && context_==Context::Layout;
    const auto shared=layoutChrome ? document_.sharedColorNotes() : QMap<QUuid,QString>{};
    const auto chips=layoutChrome ? document_.sharedColorNotes(true) : QMap<QUuid,QString>{};
    const auto pointer=canvasPoint(pointer_);const bool hovering=layoutChrome && underMouse() && !dragging_ && !panning_;
    for (auto placement : document_.state().placements) {
        if(hiddenPlacement(placement.id))continue;
        painter.save();
        bool dimmed=disconnected_.contains(placement.id);
        if(!previewChannel_.isNull()) {
            bool inScope=false;for(const auto& assignment:document_.state().assignments)if(assignment.id==previewChannel_ && assignment.placements.contains(placement.id))inScope=true;
            dimmed|=!inScope;
        }
        if(dimmed)painter.setOpacity(.18);
        placement=previewPlacement(placement);
        const auto points = componentPoints(placement);
        const auto& definition = document_.catalog()[placement.componentId];
        const auto body=componentBounds(placement);
        // Project the housing through the same placement transform as its LEDs, including rotation.
        painter.save();painter.translate(placement.origin);painter.rotate(placement.rotation);
        painter.scale(20*placement.scale.width(),20*placement.scale.height());
        drawHardwareLayoutArtwork(painter,definition);
        painter.restore();
        painter.setOpacity(1); // LED markers must darken even over a same-color effect raster.
        const bool keyboard=hardwareCategory(definition)=="Keyboards" && definition.positions.size()-definition.nonPhysicalSlots.size()>20;
        const double ledRadius=keyboard ? 6. : hardwarePreviewLedRadius(definition,placement.scale);
        QColor outline=selectedPlacement(placement.id) ? QColor("#a9c2ff") : QColor(Qt::white);
        if(dimmed) outline.setAlphaF(.18); // like the artwork: a full white ring kept other outputs visible (owner 2026-12-03)
        painter.setPen(QPen(outline,std::min(1.5/zoom_,ledRadius*.3)));
        const auto keyBody=hardwareBodyBounds(definition);
        const QSizeF keySize(20*placement.scale.width()*keyBody.width()*.2/6.75,
                            20*placement.scale.height()*keyBody.height()*.2/2.25);
        QSet<QPair<int,int>> drawnKeys;
        for (int i = 0; i < points.size(); ++i) {
            if (definition.nonPhysicalSlots.contains(definition.mapping[i])) continue;
            const auto point = points[i];
            if(keyboard) { const auto key=qMakePair(qRound(point.x()*10),qRound(point.y()*10)); if(drawnKeys.contains(key)) continue; drawnKeys.insert(key); }
            if (!world.adjusted(-20, -20, 20, 20).contains(point)) continue;
            auto light=sampled[placement.id].value(definition.mapping[i],Qt::black);
            if(dimmed){light=light.darker(550);light.setAlpha(255);} // Display only; sampled output values stay unchanged.
            painter.setBrush(light);
            if(collector_) {
                // A hole for the GPU's LED, and its outline.
                const double unit=zoom_; // screen pixels per world unit, in both canvases
                const auto center=painter.transform().map(point)-QPointF(gpu_->pos());
                const QSizeF half=keyboard ? keySize/2 : QSizeF(ledRadius,ledRadius);
                collector_->leds.append({center,half*unit,(keyboard ? .8 : ledRadius)*unit,keyboard ? placement.rotation : 0,Qt::black});
                collector_->sources.append({placement.id,definition.mapping[i],dimmed});
                const auto outline=painter.pen();
                painter.save();painter.translate(point);if(keyboard)painter.rotate(placement.rotation);
                const QRectF shape(-half.width(),-half.height(),2*half.width(),2*half.height());
                const double corner=keyboard ? .8 : ledRadius;
                painter.setCompositionMode(QPainter::CompositionMode_Clear);painter.setPen(Qt::NoPen);painter.drawRoundedRect(shape,corner,corner);
                painter.setCompositionMode(QPainter::CompositionMode_SourceOver);painter.setPen(outline);painter.setBrush(Qt::NoBrush);painter.drawRoundedRect(shape,corner,corner);
                painter.restore();
            } else if(keyboard) {
                painter.save();painter.translate(point);painter.rotate(placement.rotation);
                painter.drawRoundedRect(QRectF(-keySize.width()/2,-keySize.height()/2,keySize.width(),keySize.height()),.8,.8);painter.restore();
            } else {
                painter.drawEllipse(point,ledRadius,ledRadius);
                if(ledRadius*zoom_*devicePixelRatioF()<2.) {
                    // Subpixel circles blend with their outline; keep the sampled center color exact when zoomed out.
                    // The painter transform includes the Effects world-to-raster mapping; viewportPoint does not.
                    const double dpr=devicePixelRatioF();const auto pixel=(painter.transform().map(point)*dpr).toPoint();
                    painter.save();painter.resetTransform();painter.setRenderHint(QPainter::Antialiasing,false);
                    painter.fillRect(QRectF(QPointF(pixel)/dpr,QSizeF(1/dpr,1/dpr)),light);painter.restore();
                }
            }
            {
                // Every LED and keyboard key shows its number once it is large enough to read; same number = same output.
                const double screenRadius=keyboard ? std::min(keySize.width(),keySize.height())*zoom_/2 : ledRadius*zoom_;
                if(!previewOnly_ && !dimmed && screenRadius>=6) { // a dimmed LED's bright number stood out (owner 2026-12-03)
                    // Drawn in screen pixels so numbers stay readable at every zoom level.
                    painter.save();const auto center=painter.transform().map(point);painter.resetTransform();
                    auto numberFont=font();numberFont.setPixelSize(int(std::clamp(screenRadius*1.05,8.,14.)));numberFont.setBold(true);painter.setFont(numberFont);
                    painter.setPen(light.lightnessF()>.55 ? QColor("#0b1220") : QColor("#f4f8ff"));
                    auto* text=&painter;
                    if(collector_) { text=collector_->numbers; text->setFont(numberFont); } // its color follows the light (led.frag)
                    text->drawText(QRectF(center-QPointF(screenRadius,screenRadius),QSizeF(2*screenRadius,2*screenRadius)),Qt::AlignCenter,QString::number(ledOffsets.value(placement.id)+definition.mapping[i]+1));
                    painter.restore();
                }
            }

        }
        painter.restore();
    }
    // Paint labels and dashed groups after artwork, so filled housings cannot cover them.
    if(!previewOnly_ && context_==Context::Layout) for(const auto& assignment:document_.state().assignments) {
        if(!visibleChain(assignment))continue;
        const auto bounds=groupBounds(assignment);
        if(bounds.isEmpty()) continue;
        const auto title=groupLabel(assignment);
        const bool active=assignment.id==selected_ || selectedIds_.contains(assignment.id) || (hovering && title.contains(pointer));
        // Corner marks at rest, the whole frame while its header is hovered or selected (owner review 2026-11-30: the
        // dashed frame was barely visible and still restless).
        painter.setBrush(Qt::NoBrush);
        twoTone(painter,zoom_,QColor(220,231,255,active ? 255 : 170),1,[&]{
            if(active){painter.drawRect(bounds);return;}
            const QPointF dx(std::min(14/zoom_,bounds.width()/3),0),dy(0,std::min(14/zoom_,bounds.height()/3));
            painter.drawPolyline(QPolygonF{bounds.topLeft()+dy,bounds.topLeft(),bounds.topLeft()+dx});
            painter.drawPolyline(QPolygonF{bounds.topRight()-dx,bounds.topRight(),bounds.topRight()+dy});
            painter.drawPolyline(QPolygonF{bounds.bottomRight()-dy,bounds.bottomRight(),bounds.bottomRight()-dx});
            painter.drawPolyline(QPolygonF{bounds.bottomLeft()+dx,bounds.bottomLeft(),bounds.bottomLeft()-dy});
        });
        paintTag(painter,title,assignment.channelId,font(),TagMark::Grip,active);
    }
    if(!previewOnly_ && (context_==Context::Layout || showLabels_)) for(const auto& placement:placements) {
        if(hiddenPlacement(placement.id))continue;
        if(placement.locked) {
            // Padlock: explains why a component cannot be dragged.
            painter.save();const auto corner=viewportPoint(componentBounds(placement).topRight());painter.resetTransform();
            const QRectF body(corner.x()-15,corner.y()+4,11,8);painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(QColor("#dce7ff"),1.6));painter.setBrush(Qt::NoBrush);painter.drawArc(QRectF(body.left()+2,body.top()-6,7,9),0,180*16);
            painter.setPen(Qt::NoPen);painter.setBrush(QColor("#dce7ff"));painter.drawRoundedRect(body,1.5,1.5);painter.restore();
        }
        if(shared.contains(placement.id)) {
            // This component cannot have its own colors: a link mark with the source's number, the sentence on hover
            // or selection (owner review 2026-11-30: "Same as #1" named a number shown nowhere).
            const auto chip=sharedChip(placement,chips.value(placement.id));
            const bool open=selectedPlacement(placement.id) || (hovering && (componentBounds(placement).contains(pointer) || chip.contains(pointer)));
            const auto text=open ? shared.value(placement.id) : chips.value(placement.id);
            paintTag(painter,open ? sharedChip(placement,text) : chip,text,componentLabelFont(),TagMark::Link,open);
        }
        if(showLabels_) {
            const auto label=componentLabel(placement);
            painter.save();
            // Composite uses world coordinates too; captions may extend beyond the effect raster, but not the viewport.
            painter.setClipRect(painter.transform().inverted().mapRect(contentRect()));
            paintTag(painter,label,componentLabelText(placement),componentLabelFont(),TagMark::None,false);painter.restore();
        }
    }
    // A disconnected device chosen in the Devices list stays selected for Remove, but gets no canvas handles.
    if(!previewOnly_ && context_==Context::Layout && !selected_.isNull() && !disconnectedObject(selected_)) {
        const auto frame=selectionFrame();
        if(frame.size()>=4) {
            // Once per paint: the handle looks at every part's tag (CodeRabbit PR #10).
            const auto [top,rotation]=rotationHandle();const QVector<QPointF> grips{frame[0],frame[1],frame[2],frame[3],rotation};
            painter.setBrush(Qt::NoBrush);
            twoTone(painter,zoom_,selectionLine,1.5,[&]{painter.drawPolygon(frame);painter.drawLine(top,rotation);});
            const int hot=hovering ? gripAt(pointer,grips) : -1;
            for(int i=0;i<grips.size();++i)drawGrip(painter,grips[i],i==4,i==hot,zoom_);
        }
    }
}

QRectF LightingCanvas::navigationBounds() const
{
    const auto placements=previewPlacements();
    if(context_==Context::Layout) {
        // Fit must not frame the empty spot of an unplugged device: its extent stays out of the base bounds
        // too (CodeRabbit PR #10). Rendering and output sampling still use every placement.
        QVector<ComponentPlacement> visible;
        for(const auto& placement:placements) if(!hiddenPlacement(placement.id)) visible.append(placement);
        auto bounds=document_.layoutBounds(&visible);
        for(const auto& placement:visible) {
            bounds=bounds.united(componentBounds(placement));
            // Reserve caption space even while hidden so holding the reveal key never shifts the camera.
            bounds=bounds.united(componentLabel(placement));
        }
        // Group handles and labels must remain reachable above components at the outermost edge.
        for(const auto& assignment:document_.state().assignments) if(visibleChain(assignment) && !groupBounds(assignment).isEmpty())
            bounds=bounds.united(groupBounds(assignment)).united(groupLabel(assignment));
        return bounds;
    }
    // Effects is a fixed raster; wrapped/animated sources outside it do not enlarge its navigation area.
    return QRectF(0,0,640,400);
}
void LightingCanvas::syncScrollbars()
{
    if(previewOnly_){horizontalScroll_->hide();verticalScroll_->hide();return;}
    const auto world=navigationBounds();
    const auto scale=displayScale();
    const int thickness=style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    // Reserve the header on all zoom levels; scrollbar geometry is independent of content painting.
    bool horizontal=world.width()*scale.width()*zoom_>width()-32;
    bool vertical=world.height()*scale.height()*zoom_>height()-64-(horizontal ? thickness : 0);
    horizontal=world.width()*scale.width()*zoom_>width()-32-(vertical ? thickness : 0);
    vertical=world.height()*scale.height()*zoom_>height()-64-(horizontal ? thickness : 0);
    horizontalScroll_->setVisible(horizontal);verticalScroll_->setVisible(vertical);
    const auto area=contentRect();
    const int visibleWidth=int(area.width()),visibleHeight=int(area.height());
    horizontalScroll_->setGeometry(16,height()-16-thickness,visibleWidth,thickness);
    verticalScroll_->setGeometry(width()-16-thickness,48,thickness,visibleHeight);
    auto origin=viewportPoint(world.topLeft());
    if(!dragging_ && !panning_ && !navigating_) {
        // A clamped thumb must describe the actual camera; an already-maximal value emits no change signal.
        // Defer correction during gestures so growing bounds never move the canvas under the pointer.
        if(horizontal)pan_.rx()+=std::clamp(origin.x(),area.right()-world.width()*scale.width()*zoom_,area.left())-origin.x();
        if(vertical)pan_.ry()+=std::clamp(origin.y(),area.bottom()-world.height()*scale.height()*zoom_,area.top())-origin.y();
        origin=viewportPoint(world.topLeft());
    }
    const auto sync=[](QScrollBar* bar,double extent,int visible,double origin) {
        // Bound the integer scrollbar range even for very large legacy coordinates; preserve double world positions.
        const double unit=std::max(1.0,extent/1000000.0);
        const QSignalBlocker block(bar);
        bar->setRange(0,int(std::clamp(std::ceil((extent-visible)/unit),0.0,1000000.0)));
        bar->setPageStep(std::max(1,int(std::ceil(visible/unit))));
        bar->setValue(int(std::clamp(std::round(-origin/unit),0.0,double(bar->maximum()))));
        return unit;
    };
    scrollUnits_={sync(horizontalScroll_,world.width()*scale.width()*zoom_,visibleWidth,origin.x()-area.left()),
                  sync(verticalScroll_,world.height()*scale.height()*zoom_,visibleHeight,origin.y()-area.top())};
}
QRectF LightingCanvas::minimapRect() const {
    if(previewOnly_ || (horizontalScroll_->isHidden() && verticalScroll_->isHidden())) return {};
    // Reserve both scrollbar gutters even when only one is visible, keeping the overlay stationary.
    const int gutter=style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    return QRectF(width()-16-gutter-188,height()-16-gutter-122,176,110);
}
QPointF LightingCanvas::minimapPoint(QPointF point, const QRectF& world) const
{
    const auto box=minimapRect();
    return box.topLeft()+QPointF((point.x()-world.left())/world.width()*box.width(),(point.y()-world.top())/world.height()*box.height());
}
QRectF LightingCanvas::minimapImage() const
{
    const auto placements=previewPlacements();
    const auto bounds=context_==Context::Layout ? document_.layoutBounds(&placements) : QRectF(0,0,640,400);
    const auto world=navigationBounds();
    return {minimapPoint(bounds.topLeft(),world),minimapPoint(bounds.bottomRight(),world)};
}
void LightingCanvas::paintMinimap(QPainter& painter)
{
    if(minimapRect().isEmpty())return;
    painter.save();painter.resetTransform();painter.setClipping(false);
    const auto box=minimapRect();
    if(collector_) { // a hole: the GPU's picture lies below
        painter.setCompositionMode(QPainter::CompositionMode_Clear); painter.fillRect(box,Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    } else painter.fillRect(box,minimapColor);
    // The raster spans hidden parts too, which can lie outside the visible-only bounds (CodeRabbit PR #10).
    painter.setClipRect(box);
    const auto world=navigationBounds();
    const auto map=[&](QPointF point){return minimapPoint(point,world);};
    if(!collector_) painter.drawImage(minimapImage(),rendered_);
    painter.setPen(QColor("#e6f1ff"));
    if(context_==Context::Layout)for(const auto& placement:previewPlacements())if(!hiddenPlacement(placement.id))for(const auto& point:componentPoints(placement))painter.drawEllipse(map(point),2,2);
    const auto viewport=QRectF(map(canvasPoint(contentRect().topLeft())),map(canvasPoint(contentRect().bottomRight()))).intersected(box);
    painter.setBrush(Qt::NoBrush);painter.setPen(QPen(QColor("#93bfff"),2));painter.drawRect(viewport);
    painter.setClipping(false);    painter.setPen(QColor("#596981"));painter.drawRect(box);painter.restore();
}
void LightingCanvas::navigateMinimap(QPointF position)
{
    const auto box=minimapRect(),world=navigationBounds();
    const QPointF target(world.left()+std::clamp((position.x()-box.left())/box.width(),0.0,1.0)*world.width(),
                         world.top()+std::clamp((position.y()-box.top())/box.height(),0.0,1.0)*world.height());
    autoFit_=false;pan_+=QPointF(width()/2.0,height()/2.0)-viewportPoint(target);update();
}

QRectF LightingCanvas::componentBounds(const ComponentPlacement& placement) const
{
    const auto& definition=document_.catalog()[placement.componentId];
    QTransform transform;transform.translate(placement.origin.x(),placement.origin.y());
    transform.rotate(placement.rotation);transform.scale(20*placement.scale.width(),20*placement.scale.height());
    QRectF leds;const auto points=componentPoints(placement);
    // Reserved protocol slots must not enlarge a device's frame or the focused hardware camera.
    for(int i=0;i<points.size();++i)if(!definition.nonPhysicalSlots.contains(definition.mapping.value(i)))leds=leds.united(QRectF(points[i],QSizeF(.01,.01)));
    return transform.mapRect(hardwareBodyBounds(definition)).united(leds.adjusted(-10,-10,10,10));
}
QFont LightingCanvas::componentLabelFont() const
{
    auto labelFont=font();labelFont.setPointSizeF(std::max(8.,labelFont.pointSizeF()*.85));return labelFont;
}

QRectF LightingCanvas::componentLabel(const ComponentPlacement& placement) const
{
    const auto body=componentBounds(placement);const QFontMetrics metrics(componentLabelFont());
    // A fixed lower-left anchor never moves to avoid other components; tooltips carry the full name.
    // Screen-sized like the LED numbers: canvas units per pixel are 1/zoom.
    return {body.left(),body.bottom()+4/zoom_,(metrics.horizontalAdvance(componentLabelText(placement))+12.)/zoom_,(metrics.height()+4.)/zoom_};
}

QRectF LightingCanvas::sharedChip(const ComponentPlacement& placement,const QString& text) const
{
    const auto body=housingFrame(placement,0).boundingRect();const QFontMetrics metrics(componentLabelFont());
    const double width=(metrics.horizontalAdvance(text)+(text.isEmpty() ? 24. : 30.))/zoom_;
    const double below=4/zoom_+(showLabels_ ? std::max(0.,componentLabel(placement).bottom()-body.bottom()) : 0);
    return {body.center().x()-width/2,body.bottom()+below,width,(metrics.height()+4.)/zoom_};
}

QString LightingCanvas::componentLabelText(const ComponentPlacement& placement) const
{
    return QFontMetrics(componentLabelFont()).elidedText(document_.componentName(placement),Qt::ElideRight,
        int(std::max(100.,componentBounds(placement).width()*zoom_)));
}

// Effects rotation grip {edge, grip}: always 24 px above the top edge, like every other object (owner 2026-12-07: a grip
// that moved below the frame when the top had no room was confusing). The fitted view leaves room for it, and in the
// header band it is drawn and takes clicks (paintCanvas, mousePressEvent).
QPair<QPointF,QPointF> LightingCanvas::effectRotationGrip(const QTransform& transform,double height) const
{
    const double offset=24/(zoom_*std::max(1e-9,std::abs(height)));
    return {transform.map(QPointF(0,-.5)),transform.map(QPointF(0,-.5-offset))};
}
// Grips may reach into the header band above contentRect(); frames and everything else stay clipped to it.
QRectF LightingCanvas::gripClip() const
{
    return QRectF(canvasPoint(contentRect().topLeft()-QPointF(0,contentRect().top())),canvasPoint(contentRect().bottomRight()));
}
QPair<QPointF,QPointF> LightingCanvas::groupRotationGrip(const QRectF& bounds) const
{
    const QPointF edge(bounds.center().x(),bounds.top());
    return {edge,edge-QPointF(0,24/zoom_)};
}

QPair<QPointF,QPointF> LightingCanvas::rotationHandle() const
{
    const auto frame=selectionFrame();if(frame.size()<4)return {};
    const bool below=dragging_ ? rotationBelow_ : rotationBelow();
    const auto edge=below ? (frame[2]+frame[3])/2 : (frame[0]+frame[1])/2;
    const auto up=frame[0]-frame[3];const double length=std::max(1e-9,std::hypot(up.x(),up.y()));
    return {edge,edge+up/length*((below ? -24 : 24)/zoom_)};
}

// The grip moves to the bottom when another part's tag or a header tab lies on it (owner review 2026-11-30).
bool LightingCanvas::rotationBelow() const
{
    const auto frame=selectionFrame();if(frame.size()<4)return false;
    const auto up=frame[0]-frame[3];const double length=std::max(1e-9,std::hypot(up.x(),up.y()));
    const auto grip=(frame[0]+frame[1])/2+up/length*(24/zoom_);
    const QRectF area(grip-QPointF(9/zoom_,9/zoom_),QSizeF(18/zoom_,18/zoom_));
    const auto chips=document_.sharedColorNotes(true);
    for(const auto& placement:document_.state().placements)if(!selectedPlacement(placement.id) && !hiddenPlacement(placement.id)) {
        if(chips.contains(placement.id) && sharedChip(placement,chips.value(placement.id)).intersects(area))return true;
        if(showLabels_ && componentLabel(placement).intersects(area))return true;
    }
    for(const auto& assignment:document_.state().assignments)if(visibleChain(assignment) && groupLabel(assignment).intersects(area))return true;
    return false;
}

QPolygonF LightingCanvas::housingFrame(const ComponentPlacement& placement,double pad) const
{
    const auto& definition=document_.catalog()[placement.componentId];
    auto body=hardwareBodyBounds(definition);
    for(int i=0;i<definition.positions.size();++i)if(!definition.nonPhysicalSlots.contains(definition.mapping.value(i)))body=body.united(QRectF(definition.positions[i],QSizeF(.0005,.0005)));
    QTransform size;size.scale(20*placement.scale.width(),20*placement.scale.height());
    const auto rect=size.mapRect(body).adjusted(-pad,-pad,pad,pad);
    QTransform place;place.translate(placement.origin.x(),placement.origin.y());place.rotate(placement.rotation);
    return place.map(QPolygonF{rect.topLeft(),rect.topRight(),rect.bottomRight(),rect.bottomLeft()});
}

QPolygonF LightingCanvas::selectionFrame() const
{
    // One part: 6 px around its housing, turned with it. Several: their common upright box.
    QVector<ComponentPlacement> selected;
    for(const auto& placement:document_.state().placements)if(selectedPlacement(placement.id))selected.append(previewPlacement(placement));
    if(selected.isEmpty())return {};
    if(selected.size()==1)return housingFrame(selected.first(),6/zoom_);
    QRectF bounds;for(const auto& placement:selected)bounds=bounds.united(housingFrame(placement,6/zoom_).boundingRect());
    return {bounds.topLeft(),bounds.topRight(),bounds.bottomRight(),bounds.bottomLeft()};
}

QVector<QPointF> LightingCanvas::gripPoints() const
{
    if(context_==Context::Layout) {
        const auto frame=selectionFrame();if(frame.size()<4)return {};
        return {frame[0],frame[1],frame[2],frame[3],rotationHandle().second};
    }
    if(maskTarget_ || cropTool_ || drawingTool_!=Tool::Move)return {};
    const auto ids=selections();
    if(ids.size()>1 || (!ids.isEmpty() && !ids.contains(selected_))){
        QRectF bounds;for(const auto& layer:document_.state().layers)if(ids.contains(layer.id))bounds=bounds.united(effectBounds(layer));
        if(!bounds.isEmpty())return {bounds.topLeft(),bounds.topRight(),bounds.bottomRight(),bounds.bottomLeft(),groupRotationGrip(bounds).second};
    }
    for(const auto& layer:document_.state().layers)if(layer.id==selected_ && editable(layer.id) && !layer.container && hasGeometry(layer)){
        const auto transform=effectTransform(layer,seconds_);QVector<QPointF> points;
        for(const auto point:{QPointF(-.5,-.5),QPointF(.5,-.5),QPointF(.5,.5),QPointF(-.5,.5)})points.append(transform.map(point));
        points.append(effectRotationGrip(transform,layer.extent.height()).second);
        return points;
    }
    return {};
}

int LightingCanvas::gripAt(QPointF point) const { return gripAt(point,gripPoints()); }
int LightingCanvas::gripAt(QPointF point,const QVector<QPointF>& points) const
{
    // The housing itself always moves the part: on a small part the corner grips would cover it.
    if(context_==Context::Layout)for(const auto& placement:document_.state().placements)
        if(selectedPlacement(placement.id) && housingFrame(previewPlacement(placement),0).containsPoint(point,Qt::OddEvenFill))return -1;
    for(int i=0;i<points.size();++i)if(QLineF(point,points[i]).length()<12/zoom_)return i;
    return -1;
}

QRectF LightingCanvas::selectionBounds() const
{
    if(context_==Context::Layout)return selectionFrame().boundingRect();
    QRectF bounds;for(const auto& layer:document_.state().layers)if(selections().contains(layer.id))bounds=bounds.united(effectBounds(layer));
    return bounds;
}
std::optional<LightingState> LightingCanvas::workingState() const
{
    if(context_==Context::Layout) {
        if(!dragging_)return {};
        auto state=document_.state();state.placements=previewPlacements();return state;
    }
    if(!workingEffect_ && workingMask_.isNull())return {};
    auto state=document_.state();
    if(workingEffect_) {
        if(createdObject_)state.layers.append(*workingEffect_);
        else for(auto& layer:state.layers) if(selections().contains(layer.id)) layer=transformedSelection(layer);
    }
    // A Pencil stroke on a mask sets both; the stroke must reach the lights before release too
    // (CodeRabbit review 2026-11-18).
    if(!workingMask_.isNull())for(auto& layer:state.layers) if(layer.id==selected_) layer.mask=workingMask_;
    return state;
}

QVector<ComponentPlacement> LightingCanvas::previewPlacements() const
{
    auto placements=document_.state().placements;
    if(context_==Context::Layout) for(auto& placement:placements) placement=previewPlacement(placement);
    return placements;
}

ComponentPlacement LightingCanvas::previewPlacement(ComponentPlacement placement) const
{
    if(!dragging_ || !selectedPlacement(placement.id)) return placement;
    if(handle_==0) placement.origin+=last_-start_;
    else {
        QTransform transform; transform.translate(layoutAnchor_.x(),layoutAnchor_.y());
        transform.rotate(layoutRotation_); transform.scale(layoutScale_,layoutScale_);
        transform.translate(-layoutAnchor_.x(),-layoutAnchor_.y());
        placement.origin=transform.map(placement.origin);
        placement.scale*=layoutScale_;
        placement.rotation=std::remainder(placement.rotation+layoutRotation_,360.0);
    }
    return placement;
}

QPointF LightingCanvas::paintPoint(QPointF point) const
{
    if(maskTarget_) return point;
    const auto local=effectTransform(*originalEffect_,seconds_).inverted().map(point)+QPointF(.5,.5);
    return {local.x()*640,local.y()*400};
}

void LightingCanvas::beginDrawing(QPointF point)
{
    EffectLayer layer; bool found=false;
    for(const auto& candidate:document_.state().layers) if(candidate.id==selected_) { layer=candidate; found=true; }
    if(found && !editable(layer.id)){emit editingError("Selection is locked. Unlock it before editing.");return;}
    if(!found && drawingTool_==Tool::Eraser) return;
    if(found && !maskTarget_ && drawingTool_==Tool::Eraser && layer.effect!=EffectKind::Paint) {
        // Procedural sources stay editable: erasing edits their existing mask instead of flattening pixels.
        emit maskEditingRequested(); maskTarget_=true;
    }
    if(maskTarget_ && !found) return;
    if(found && layer.container && drawingTool_==Tool::Eraser){emit editingError("Select an object to erase its pixels or mask.");return;}
    const bool gradient=drawingTool_==Tool::Gradient;
    const bool solid=layer.effect==EffectKind::StaticColor || (isShape(layer.effect));
    if(found && !maskTarget_ && drawingTool_==Tool::Fill && solid && renderEffect(layer).pixelColor(point.toPoint()).alpha()>0) {
        originalEffect_=workingEffect_=layer; workingEffect_->color=drawColor_; workingEffect_->gradientFill=false; dragging_=true; handle_=9; return;
    }
    // Bucket fills use the selected procedural source as their boundary, while keeping that source editable below the paint result.
    const auto reference=!maskTarget_ && found && drawingTool_==Tool::Fill && layer.effect!=EffectKind::Paint ? renderEffect(layer) : QImage{};
    if(!maskTarget_ && (gradient || !found || layer.container || (!layer.parentId.isNull() && (drawingTool_==Tool::Rectangle || drawingTool_==Tool::Ellipse || drawingTool_==Tool::Line)) || (gradient ? !isGradient(layer.effect) && layer.effect!=EffectKind::Paint && !solid : layer.effect!=EffectKind::Paint))) {
        if(document_.state().layers.size()>=64) { emit editingError("Layer limit reached. Select an existing paint layer or remove a layer first."); return; }
        // An empty canvas click clears object selection, but drawing still belongs to the active group.
        layer=EffectLayer{};layer.parentId=document_.creationParent(selected_.isNull() ? activeLayer_ : selected_);layer.effect=gradient ? EffectKind::LinearGradient : EffectKind::Paint;
        layer.name=gradient ? "Gradient" : "Paint";if(gradient){layer.gradientColors=gradientColors_;layer.gradientPositions=gradientPositions_;layer.color=drawColor_;layer.secondaryColor=Qt::black;}layer.mask=LightingDocument::whiteMask();layer.extent=LightingDocument::canvasSize();createdObject_=true;
    }
    if(createdObject_ && filled_ && (drawingTool_==Tool::Rectangle || drawingTool_==Tool::Ellipse)) {
        layer.effect=drawingTool_==Tool::Rectangle ? EffectKind::Rectangle : EffectKind::Circle;layer.name=effectDefinition(layer.effect).label;layer.color=drawColor_;
    }
    originalEffect_=workingEffect_=layer; fillReference_=reference; drawing_=dragging_=true; start_=last_=point;
    if(maskTarget_) drawingBase_=layer.mask.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    else {
        drawingBase_=layer.image;
        if(drawingBase_.isNull()) { drawingBase_=QImage(LightingDocument::canvasSize(),QImage::Format_ARGB32_Premultiplied); drawingBase_.fill(Qt::transparent); }
    }
    updateDrawing(point); update();
}

void LightingCanvas::updateDrawing(QPointF point)
{
    if(!originalEffect_) return;
    const bool gradient=drawingTool_==Tool::Gradient;
    if(createdObject_ && isShape(originalEffect_->effect) && (drawingTool_==Tool::Rectangle || drawingTool_==Tool::Ellipse)) {
        workingEffect_->center=(start_+point)/2;workingEffect_->extent={std::max(1.0,std::abs(point.x()-start_.x())),std::max(1.0,std::abs(point.y()-start_.y()))};return;
    }
    if(gradient && !maskTarget_ && isShape(originalEffect_->effect)) {
        workingEffect_->gradientFill=true; workingEffect_->gradientStart=QPointF(paintPoint(start_).x()/640,paintPoint(start_).y()/400); workingEffect_->gradientEnd=QPointF(paintPoint(point).x()/640,paintPoint(point).y()/400);
        workingEffect_->gradientColors=gradientColors_.isEmpty() ? QVector<QColor>{drawColor_,Qt::black} : gradientColors_; workingEffect_->gradientPositions=gradientPositions_; return;
    }
    if(gradient && !maskTarget_ && !(originalEffect_->effect==EffectKind::Paint && !originalEffect_->image.isNull())) {
        workingEffect_->effect=isGradient(originalEffect_->effect) ? originalEffect_->effect : EffectKind::LinearGradient;
        const bool centered=centeredGradient(workingEffect_->effect);
        workingEffect_->center=centered ? start_ : (start_+point)/2;
        workingEffect_->center.setX(std::clamp(workingEffect_->center.x(),-10000.0,10000.0)); workingEffect_->center.setY(std::clamp(workingEffect_->center.y(),-10000.0,10000.0));
        workingEffect_->extent={std::clamp(QLineF(start_,point).length()*(centered ? 2 : 1),1.0,10000.0),centered ? std::clamp(QLineF(start_,point).length()*2,1.0,10000.0) : 400};
        workingEffect_->rotation=std::atan2(point.y()-start_.y(),point.x()-start_.x())*180/3.141592653589793;
        if(originalEffect_->effect==EffectKind::Paint) { workingEffect_->color=drawColor_; workingEffect_->secondaryColor=Qt::black; }
        return;
    }
    const bool freehand=drawingTool_==Tool::Pencil || drawingTool_==Tool::Eraser;
    if(freehand && maskTarget_) {
        if(workingMask_.isNull()) workingMask_=originalEffect_->mask;
        LightingDocument::paintMask(workingMask_,last_,point,drawWidth_/2,hardness_,opacity_,drawingTool_==Tool::Eraser ? 0 : gray_); return;
    }
    auto image=freehand && !workingEffect_->image.isNull() && !maskTarget_ ? workingEffect_->image :
        freehand && !workingMask_.isNull() && maskTarget_ ? workingMask_.convertToFormat(QImage::Format_ARGB32_Premultiplied) : drawingBase_;
    const QPointF from=paintPoint(freehand ? last_ : start_), to=paintPoint(point);
    QColor color=maskTarget_ ? QColor(gray_,gray_,gray_) : drawColor_;
    if(maskTarget_ && drawingTool_==Tool::Eraser) color=Qt::black;
    if(gradient && !maskTarget_) {
        QLinearGradient ramp(paintPoint(start_),paintPoint(point));
        const auto colors=gradientColors_.isEmpty() ? QVector<QColor>{drawColor_,Qt::black} : gradientColors_;
        for(int i=0;i<colors.size();++i) ramp.setColorAt(gradientPositions_.value(i,i/double(colors.size()-1)),colors[i]);
        // SourceIn recolors only existing coverage, retaining every antialiased edge pixel.
        QPainter painter(&image); painter.setCompositionMode(QPainter::CompositionMode_SourceIn); painter.fillRect(image.rect(),ramp);
    } else if(drawingTool_==Tool::Fill) {
        const QPoint seed=to.toPoint();
        if(image.rect().contains(seed)) {
            const auto reference=fillReference_.isNull() ? image : fillReference_;
            const QRgb before=reference.pixel(seed), after=qPremultiply(color.rgba());
            if(before!=after || image.pixel(seed)!=after) {
                // Mark on enqueue: a flood fill never retains duplicate pixels or recurses on the UI stack.
                const auto matches=[&](QRgb pixel) {
                    if(qAlpha(before)==0) return qAlpha(pixel)==0;
                    if(qAlpha(pixel)==0) return false;
                    const auto a=qUnpremultiply(pixel), b=qUnpremultiply(before);
                    const int tolerance=24+255/qAlpha(pixel);
                    return std::abs(qRed(a)-qRed(b))<=tolerance && std::abs(qGreen(a)-qGreen(b))<=tolerance && std::abs(qBlue(a)-qBlue(b))<=tolerance;
                };
                QImage visited(image.size(),QImage::Format_Grayscale8); visited.fill(0);
                const auto replacement=[&](QPoint at) {
                    auto value=color; value.setAlpha(fillReference_.isNull() && qAlpha(before)>0 ? qAlpha(reference.pixel(at)) : color.alpha());
                    return qPremultiply(value.rgba());
                };
                QVector<QPoint> pending{seed}; image.setPixel(seed,replacement(seed)); visited.scanLine(seed.y())[seed.x()]=1;
                for(qsizetype i=0;i<pending.size();++i) for(const auto delta:{QPoint(1,0),QPoint(-1,0),QPoint(0,1),QPoint(0,-1)}) {
                    const auto next=pending[i]+delta;
                    if(image.rect().contains(next) && !visited.constScanLine(next.y())[next.x()] && matches(reference.pixel(next))) { visited.scanLine(next.y())[next.x()]=1; image.setPixel(next,replacement(next)); pending.append(next); }
                }
            }
        }
    } else {
        QPainter painter(&image); painter.setRenderHint(QPainter::Antialiasing);
        if(drawingTool_==Tool::Eraser && !maskTarget_) painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.setPen(QPen(color,drawWidth_,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        painter.setBrush(filled_ ? QBrush(color) : Qt::NoBrush);
        const QRectF bounds=QRectF(from,to).normalized();
        if(gradient) { QLinearGradient ramp(from,to); ramp.setColorAt(0,Qt::black); ramp.setColorAt(1,Qt::white); painter.fillRect(image.rect(),ramp); }
        else if(drawingTool_==Tool::Rectangle) painter.drawRect(bounds);
        else if(drawingTool_==Tool::Ellipse) painter.drawEllipse(bounds);
        else if(from==to) painter.drawPoint(to);
        else painter.drawLine(from,to);
    }
    if(maskTarget_) workingMask_=image.convertToFormat(QImage::Format_Grayscale8);
    else workingEffect_->image=image;
}

bool LightingCanvas::visibleChain(const ChannelAssignment& assignment) const
{
    // Dedicated peripherals have output assignments, but no user-facing component chain.
    for(const auto& placement:document_.state().placements)if(assignment.placements.contains(placement.id) && !hiddenPlacement(placement.id)) {
        const auto category=hardwareCategory(document_.catalog()[placement.componentId]);
        if(category!="Mice" && category!="Keyboards" && category!="RAM" && category!="Graphics cards" && category!="Motherboards")return true;
    }
    return false;
}

QRectF LightingCanvas::groupBounds(const ChannelAssignment& assignment) const
{
    QRectF bounds,housings;
    // Hidden members draw nothing, so the frame, Fit and minimap ignore them; dimmed ones stay (CodeRabbit PR #10).
    for(auto placement:document_.state().placements)if(assignment.placements.contains(placement.id) && !hiddenPlacement(placement.id)) {
        placement=previewPlacement(placement);
        for(const auto& point:componentPoints(placement))bounds=bounds.united(QRectF(point,QSizeF(.01,.01)));
        housings=housings.united(componentBounds(placement));
    }
    return bounds.isEmpty() ? QRectF{} : bounds.adjusted(-18,-25,18,18).united(housings.adjusted(-8,-8,8,8));
}
QRectF LightingCanvas::groupLabel(const ChannelAssignment& assignment) const
{
    const auto bounds=groupBounds(assignment); if(bounds.isEmpty()) return {};
    const QFontMetrics metrics(font());
    // A tab on the frame, screen-sized; the dots say that it can be dragged.
    const double height=(metrics.height()+8.)/zoom_;
    return {bounds.left(),bounds.top()-height,(metrics.horizontalAdvance(assignment.channelId)+30.)/zoom_,height};
}

bool LightingCanvas::selectedPlacement(const QUuid& id) const
{
    if(!editable(id))return false;
    if(id==selected_ || selectedIds_.contains(id)) return true;
    for(const auto& assignment:document_.state().assignments)
        if(assignment.id==selected_ || selectedIds_.contains(assignment.id)) return editable(assignment.id) && assignment.placements.contains(id);
    return false;
}

bool LightingCanvas::selectedHandleAt(QPointF point) const
{
    return context_==Context::Effects && gripAt(point)>=0;
}

void LightingCanvas::updateCursor(bool hover)
{
    if(previewOnly_){unsetCursor();return;}
    if(panning_){setCursor(Qt::ClosedHandCursor);return;}
    if(spaceHeld_ || drawingTool_==Tool::Pan){setCursor(Qt::OpenHandCursor);return;}
    if(cropTool_ || maskTarget_ || drawingTool_!=Tool::Move){setCursor(Qt::CrossCursor);return;}
    // Hide/focus-out can run after the owning window has destroyed its document member.
    // Only a live mouse-move needs document-backed handle geometry.
    if(!hover){setCursor(Qt::ArrowCursor);return;}
    const auto point=canvasPoint(pointer_);
    if(const int grip=gripAt(point);grip==4){setCursor(rotateCursor());return;}
    else if(grip>=0) {
        // Along the corner's bisector, so it is diagonal on a wide part too (owner report 2026-11-30) and turns with it.
        const auto points=gripPoints();
        const auto unit=[](QPointF v){const double length=std::hypot(v.x(),v.y());return length>0 ? v/length : v;};
        const auto delta=unit(points[grip]-points[(grip+1)%4])+unit(points[grip]-points[(grip+3)%4]);
        const double angle=std::fmod(std::atan2(delta.y(),delta.x())*180/3.141592653589793+360,180);
        setCursor(angle<22.5 || angle>=157.5 ? Qt::SizeHorCursor : angle<67.5 ? Qt::SizeFDiagCursor : angle<112.5 ? Qt::SizeVerCursor : Qt::SizeBDiagCursor);return;
    }
    setCursor(Qt::ArrowCursor);
}

void LightingCanvas::mousePressEvent(QMouseEvent* event)
{
    if(previewOnly_ || (context_==Context::Layout ? !showComponents_ : !showEffects_)) return;
    setFocus();gestureSeconds_=seconds_;
    if(event->button()==Qt::LeftButton && minimapRect().contains(event->position())){cancelGesture();navigating_=true;navigateMinimap(event->position());return;}
    if (event->button() == Qt::MiddleButton || (event->button()==Qt::LeftButton && (spaceHeld_ || drawingTool_==Tool::Pan))) { cancelGesture(); autoFit_=false; panning_ = true; updateCursor();last_ = event->position(); return; }
    if(event->button()==Qt::RightButton) {
        cancelGesture();const auto hits=hitsAt(canvasPoint(event->position()));
        if(!hits.isEmpty() && !selectedIds_.contains(hits.first()))select(hits.first());
        QMenu menu(this);menu.setObjectName("canvasContextMenu");
        if(hits.size()>1){auto* pick=menu.addMenu("Select object");for(const auto& id:hits){
            QString name;for(const auto& layer:document_.state().layers)if(layer.id==id)name=layer.name;
            for(const auto& item:document_.state().placements)if(item.id==id)name=document_.componentName(item);
            auto* action=pick->addAction(name);connect(action,&QAction::triggered,this,[this,id]{selectMany({id},id);});
        }}
        emit contextMenuRequested(&menu,!hits.isEmpty());
        if(!menu.isEmpty())menu.exec(event->globalPosition().toPoint());return;
    }
    if (event->button() != Qt::LeftButton) return;
    // The header band takes no clicks, except on a grip of the selected effect that reaches into it (owner 2026-12-07).
    if(!contentRect().contains(event->position()) && !selectedHandleAt(canvasPoint(event->position()))) return;
    pointer_=event->position(); pointerModifiers_=event->modifiers();
    start_ = last_ = canvasPoint(event->position());
    if(cropTool_ && context_==Context::Effects && beginCrop(start_))return;
    snapGesture_=SnapGrid::load().enabled && !(event->modifiers() & Qt::AltModifier);
    if (context_==Context::Effects && !QRectF(QPointF(), LightingDocument::canvasSize()).contains(start_) && !selectedHandleAt(start_)) {
        // Dragging the workspace margin moves the camera, never the selected source.
        autoFit_=false;panning_=true;updateCursor();last_=event->position();return;
    }
    // Shift on a selected effect's handle starts a free-aspect resize instead of toggling the selection.
    if((event->modifiers() & Qt::ShiftModifier) && (context_==Context::Layout || (!maskTarget_ && drawingTool_==Tool::Move)) && !selectedHandleAt(start_)) {
        const auto hits=hitsAt(start_);auto ids=selectedIds_;
        if(!hits.isEmpty()){const auto id=hits.first();if(ids.contains(id))ids.remove(id);else ids.insert(id);selectMany(ids,ids.contains(id) ? id : QUuid{});return;}
    }
    if((context_==Context::Layout || (!maskTarget_ && drawingTool_==Tool::Move)) && hitsAt(start_).isEmpty()) {
        // An existing selection's grips remain reachable outside painted pixels.
        bool onGrip=false;
        if(context_==Context::Effects && selections().size()>1){QRectF bounds;for(const auto& layer:document_.state().layers)if(selections().contains(layer.id))bounds=bounds.united(effectBounds(layer));if(!bounds.isEmpty())for(const auto point:{bounds.topLeft(),bounds.topRight(),bounds.bottomLeft(),bounds.bottomRight(),groupRotationGrip(bounds).second})onGrip|=QLineF(start_,point).length()<12/zoom_;}
        if(context_==Context::Layout) onGrip|=gripAt(start_)>=0;
        else for(const auto& layer:document_.state().layers)if(layer.id==selected_ && editable(layer.id) && layer.effect!=EffectKind::Chase) {
            const auto transform=effectTransform(layer,seconds_);for(const auto point:{transform.map(QPointF(-.5,-.5)),transform.map(QPointF(.5,-.5)),transform.map(QPointF(-.5,.5)),transform.map(QPointF(.5,.5)),effectRotationGrip(transform,layer.extent.height()).second})onGrip|=QLineF(start_,point).length()<12/zoom_;
            if(isGradient(layer.effect) || layer.gradientFill){const auto ends=gradientEndpoints(layer,seconds_);onGrip|=QLineF(start_,ends.first).length()<12/zoom_ || QLineF(start_,ends.second).length()<12/zoom_;}
        }
        bool groupLabelHit=false;for(const auto& assignment:document_.state().assignments)if(context_==Context::Layout && visibleChain(assignment) && groupLabel(assignment).contains(start_))groupLabelHit=true;
        if(context_==Context::Layout && !selected_.isNull() && selectionFrame().containsPoint(start_,Qt::OddEvenFill))onGrip=true;
        if(!onGrip && !groupLabelHit){marquee_=true;marqueeBefore_=selectedIds_;additiveMarquee_=event->modifiers() & Qt::ShiftModifier;return;}
    }
    if(context_==Context::Effects && !maskTarget_ && drawingTool_!=Tool::Pencil && drawingTool_!=Tool::Fill && drawingTool_!=Tool::Eraser) {
        if(drawingTool_==Tool::Gradient || drawingTool_==Tool::Move) for(const auto& layer:document_.state().layers)
            if(layer.id==selected_ && editable(layer.id) && ((isGradient(layer.effect) && (drawingTool_==Tool::Gradient || !isPattern(layer.effect))) || layer.gradientFill)) {
                const auto ends=gradientEndpoints(layer,seconds_);
                if(QLineF(start_,ends.first).length()<12/zoom_ || QLineF(start_,ends.second).length()<12/zoom_) {
                    emit effectGestureStarted();handle_=QLineF(start_,ends.first).length()<12/zoom_ ? 7 : 8;
                    originalEffect_=workingEffect_=layer;dragging_=true;return;
                }
            }
        if(drawingTool_!=Tool::Move){pendingDrawing_=true;return;}
        const bool onHandle=selectedHandleAt(start_);
        if(!onHandle) {
            const auto hits=hitsAt(start_);
            // Drag a selection chosen in the tree without allowing a covering source to steal it.
            bool inside=false;for(const auto& layer:document_.state().layers)if(selectedIds_.contains(layer.id) && editable(layer.id) && effectBounds(layer).contains(start_))inside=true;
            deferredHit_=inside && !hits.isEmpty() && hits.first()!=selected_;
            if(!inside)selectAt(start_);
        }
    }
    if(context_==Context::Effects && !editable(selected_) && !selected_.isNull()){emit editingError("Selection is locked.");return;}
    if(context_==Context::Effects) emit effectGestureStarted();
    if(context_==Context::Effects && !maskTarget_ && drawingTool_==Tool::Move && (selections().size()>1 || !selections().contains(selected_))) {
        QRectF bounds;for(const auto& layer:document_.state().layers)if(selections().contains(layer.id))bounds=bounds.united(effectBounds(layer));
        if(!bounds.isEmpty()) {
            int handle=0;const QVector<QPointF> corners{bounds.topLeft(),bounds.topRight(),bounds.bottomRight(),bounds.bottomLeft()};
            for(int i=0;i<corners.size();++i)if(QLineF(start_,corners[i]).length()<12/zoom_)handle=i+1;
            if(QLineF(start_,groupRotationGrip(bounds).second).length()<12/zoom_)handle=5;
            if(!handle && bounds.contains(start_))handle=6;
            if(handle){EffectLayer group;group.center=bounds.center();group.extent=bounds.size();group.effect=EffectKind::Rectangle;originalEffect_=workingEffect_=group;handle_=handle;dragging_=true;return;}
        }
    }
    if(context_==Context::Effects && drawingTool_!=Tool::Move) {
        if(drawingTool_==Tool::Gradient && !maskTarget_) for(const auto& layer:document_.state().layers) if(layer.id==selected_ && editable(layer.id) && ((isGradient(layer.effect) && (drawingTool_==Tool::Gradient || !isPattern(layer.effect))) || layer.gradientFill)) {
            const auto endpoints=gradientEndpoints(layer,seconds_); const auto a=endpoints.first,b=endpoints.second;
            if(QLineF(start_,a).length()<12/zoom_ || QLineF(start_,b).length()<12/zoom_) {
                handle_=QLineF(start_,a).length()<12/zoom_ ? 7 : 8;
                originalEffect_=workingEffect_=layer; dragging_=true; return;
            }
        }
        if(snapGesture_ && drawingTool_!=Tool::Pencil && drawingTool_!=Tool::Eraser && drawingTool_!=Tool::Fill)
            start_=last_=SnapGrid::load().snap(start_);
        beginDrawing(start_); return;
    }
    if (context_ == Context::Layout) {
        // Hit the exact painted label before member bodies or handles; it always moves the complete chain.
        for(auto it=document_.state().assignments.crbegin();it!=document_.state().assignments.crend();++it)
            if(editable(it->id) && visibleChain(*it) && groupLabel(*it).contains(start_)) { select(it->id); handle_=0; rotationBelow_=rotationBelow(); dragging_=true; return; }
        bool groupSelected=false;
        for(const auto& assignment:document_.state().assignments) if(assignment.id==selected_) groupSelected=true;
        if(groupSelected) for(auto it=document_.state().placements.crbegin();it!=document_.state().placements.crend();++it) {
            if(editable(it->id) && (componentBounds(*it).contains(start_) || (showLabels_ && componentLabel(*it).contains(start_)))) {
                select(it->id); handle_=0; rotationBelow_=rotationBelow(); dragging_=true; return;
            }
        }
        layoutFrame_=selectionFrame(); rotationBelow_=rotationBelow();
        if(layoutFrame_.size()>=4) {
            const int grip=gripAt(start_);
            if(grip==4) { handle_=5; layoutAnchor_=(layoutFrame_[0]+layoutFrame_[2])/2; }
            else if(grip>=0) { handle_=1; layoutAnchor_=layoutFrame_[(grip+2)%4]; }
            if(handle_) { dragging_=true; return; }
        }
        QUuid hit;
        for (auto it = document_.state().placements.crbegin(); it != document_.state().placements.crend(); ++it) {
            if(editable(it->id) && (componentBounds(*it).contains(start_) || (showLabels_ && componentLabel(*it).contains(start_)))) { hit=it->id; origin_=it->origin; break; }
            if(!editable(it->id))continue;
            for (auto point : componentPoints(*it))
                if (QLineF(point, start_).length() < 12 / zoom_) { hit = it->id; origin_ = it->origin; break; }
            if (!hit.isNull()) break;
        }
        if(hit.isNull() && !selected_.isNull() && layoutFrame_.containsPoint(start_,Qt::OddEvenFill)) { dragging_=true; return; }
        // The group label moves the chain; a member body always selects that component.
        if(!selectedIds_.contains(hit))select(hit);
        rotationBelow_=rotationBelow(); dragging_ = !hit.isNull();
    } else if (!maskTarget_) {
        for (const auto& layer : document_.state().layers) if (layer.id==selected_ && editable(layer.id) && hasGeometry(layer)) {
            const auto transform=effectTransform(layer,seconds_);
            const QRectF bounds(-0.5,-0.5,1,1);
            if (cropTool_ && (layer.effect!=EffectKind::Image || layer.image.isNull())) return;
            // The same decision as the cursor and the highlight (CodeRabbit PR #10: 12 px there, 10 px here).
            int handle=cropTool_ ? 0 : gripAt(start_)+1;
            if (handle==0 && bounds.contains(transform.inverted().map(start_))) handle=6;
            if (handle) { originalEffect_=layer; workingEffect_=layer; handle_=handle; dragging_=true; }
        }
    } else if (maskTarget_) {
        if(snapGesture_ && tool_==MaskTool::Gradient) start_=last_=SnapGrid::load().snap(start_);
        for (const auto& layer : document_.state().layers) if (layer.id == selected_) {
            workingMask_ = layer.mask;
            dragging_ = true;
            if (tool_ == MaskTool::Brush)
                LightingDocument::paintMask(workingMask_, start_, start_, radius_, hardness_, opacity_, gray_);
        }
    }
    update();
}

void LightingCanvas::mouseMoveEvent(QMouseEvent* event)
{
    pointer_=event->position();updateCursor(true);if(!dragging_)update();
    if(cropDragging_){updateCrop(canvasPoint(event->position()));return;}
    if(deferredHit_) {
        if(QLineF(viewportPoint(start_),event->position()).length()<QApplication::startDragDistance())return;
        deferredHit_=false;
    }
    if(marquee_){last_=canvasPoint(event->position());update();return;}
    if(navigating_){navigateMinimap(event->position());return;}
    if (panning_) { pan_ += event->position() - last_; last_ = event->position(); update(); return; }
    if(pendingDrawing_) {
        if(QLineF(viewportPoint(start_),event->position()).length()<QApplication::startDragDistance())return;
        pendingDrawing_=false;emit effectGestureStarted();
        if(drawingTool_==Tool::Gradient)for(const auto& layer:document_.state().layers)if(layer.id==selected_ && editable(layer.id) && ((isGradient(layer.effect) && (drawingTool_==Tool::Gradient || !isPattern(layer.effect))) || layer.gradientFill)) {
            const auto endpoints=gradientEndpoints(layer,seconds_);
            if(QLineF(start_,endpoints.first).length()<12/zoom_ || QLineF(start_,endpoints.second).length()<12/zoom_) {
                handle_=QLineF(start_,endpoints.first).length()<12/zoom_ ? 7 : 8;originalEffect_=workingEffect_=layer;dragging_=true;
                mouseMoveEvent(event);return;
            }
        }
        if(snapGesture_)start_=last_=SnapGrid::load().snap(start_);
        beginDrawing(start_);
        if(dragging_){updateDrawing(canvasPoint(event->position()));last_=canvasPoint(event->position());update();}return;
    }
    if (!dragging_) {
        if(context_==Context::Layout && !previewOnly_) {
            QString name;const auto point=canvasPoint(event->position());
            // A hidden (disconnected) component draws nothing, so it names nothing either (owner report 2026-11-29).
            for(const auto& placement:document_.state().placements) if(!hiddenPlacement(placement.id))
                if((showLabels_ && componentLabel(placement).contains(point)) || componentBounds(placement).contains(point)) {
                    name=document_.componentName(placement);
                    if(const auto note=document_.sharedColorNotes().value(placement.id);!note.isEmpty())name+="\n"+note;
                }
            setToolTip(name);
        }
        if(maskTarget_) update(); return;
    }
    pointer_=event->position(); pointerModifiers_=event->modifiers();
    if(context_==Context::Layout && !autoScroll_->isActive()) {autoScrollClock_.start();autoScroll_->start();}
    auto point = canvasPoint(event->position());
    snapGesture_=SnapGrid::load().enabled && !(event->modifiers() & Qt::AltModifier);
    if(snapGesture_) {
        auto grid=SnapGrid::load();
        if(context_==Context::Layout && handle_==0) {
            // Snap one anchor and apply the same delta to every member; never distort a chain.
            for(const auto& placement:document_.state().placements) if(selectedPlacement(placement.id)) {
                point=start_+grid.snap(placement.origin+point-start_)-placement.origin; break;
            }
        } else if((drawing_ && drawingTool_!=Tool::Pencil && drawingTool_!=Tool::Eraser && drawingTool_!=Tool::Fill) ||
                  (context_==Context::Layout && handle_!=5) ||
                  (workingEffect_ && handle_!=6 && handle_!=5 && handle_!=9) ||
                  (maskTarget_ && tool_==MaskTool::Gradient)) point=grid.snap(point);
    }
    guides_.clear();
    if(smartGuides_ && !(event->modifiers() & Qt::AltModifier) && !drawing_ &&
        ((context_==Context::Layout && handle_==0) || (context_==Context::Effects && handle_==6))) {
        const auto ids=selections();QRectF moving;QVector<QRectF> others;
        if(context_==Context::Layout){for(const auto& item:document_.state().placements){const auto bounds=componentBounds(item);if(ids.contains(item.id))moving=moving.united(bounds);else others.append(bounds);}}
        else for(const auto& layer:document_.state().layers)if(!layer.container && layer.visible && layer.effect!=EffectKind::Chase){const auto bounds=effectBounds(layer);if(ids.contains(layer.id))moving=moving.united(bounds);else others.append(bounds);}
        const auto shifted=moving.translated(point-start_);QPointF correction;
        for(int axis=0;axis<2;++axis) {
            const auto scale=displayScale();double best=6/(zoom_*(axis==0 ? scale.width() : scale.height()));std::optional<QLineF> guide;
            const auto values=[axis](const QRectF& bounds){return axis==0 ? QVector<double>{bounds.left(),bounds.center().x(),bounds.right()} : QVector<double>{bounds.top(),bounds.center().y(),bounds.bottom()};};
            for(const auto& bounds:others)for(const auto target:values(bounds))for(const auto value:values(shifted))if(std::abs(target-value)<best){
                const double delta=target-value;best=std::abs(delta);if(axis==0)correction.setX(delta);else correction.setY(delta);
                guide=axis==0 ? QLineF(target,std::min(bounds.top(),shifted.top())-20,target,std::max(bounds.bottom(),shifted.bottom())+20) : QLineF(std::min(bounds.left(),shifted.left())-20,target,std::max(bounds.right(),shifted.right())+20,target);
            }
            if(guide)guides_.append(*guide);
        }
        point+=correction;if(!guides_.isEmpty())snapGesture_=false;
    }
    if(drawing_) { updateDrawing(point); last_=point; update(); emit workingStateChanged(); return; }
    if (context_ == Context::Effects && maskTarget_ && tool_ == MaskTool::Brush)
        LightingDocument::paintMask(workingMask_, last_, point, radius_, hardness_, opacity_, gray_);
    last_ = point;
    if(context_==Context::Layout && handle_) {
        const auto a=start_-layoutAnchor_, b=point-layoutAnchor_;
        if(handle_==5) {
            layoutRotation_=(std::atan2(b.y(),b.x())-std::atan2(a.y(),a.x()))*180/3.141592653589793;
            if(snapGesture_) layoutRotation_=SnapGrid{true,15}.snap(layoutRotation_);
        }
        else {
            double minimum=.001, maximum=1000;
            for(const auto& placement:document_.state().placements) if(selectedPlacement(placement.id)) {
                minimum=std::max(minimum,.01/std::min(placement.scale.width(),placement.scale.height()));
                maximum=std::min(maximum,100/std::max(placement.scale.width(),placement.scale.height()));
            }
            layoutScale_=std::clamp(QPointF::dotProduct(a,b)/std::max(.001,QPointF::dotProduct(a,a)),minimum,maximum);
        }
    }
    if(context_==Context::Layout) emit layoutPreviewChanged();
    if (workingEffect_ && handle_!=9) updateEffectGesture(point);
    if (context_ == Context::Effects && maskTarget_ && tool_ == MaskTool::Gradient) {
        for (const auto& layer : document_.state().layers)
            if (layer.id == selected_) workingMask_ = layer.mask;
        LightingDocument::gradientMask(workingMask_, start_, last_);
    }
    update();emit workingStateChanged();
}

void LightingCanvas::updateEffectGesture(QPointF point)
{
    if (!originalEffect_) return;
    const auto& original=*originalEffect_; auto changed=original;
    // Pointer geometry uses the press-time transform while the visible source keeps animating.
    const auto transform=effectTransform(original,gestureSeconds_);
    if((handle_==7 || handle_==8) && original.gradientFill) {
        const auto local=transform.inverted().map(point)+QPointF(.5,.5);
        if(handle_==7) changed.gradientStart=local; else changed.gradientEnd=local;
    } else if(handle_==7 || handle_==8) {
        const auto endpoints=gradientEndpoints(original,gestureSeconds_); auto a=endpoints.first,b=endpoints.second;
        if(handle_==7) a=point; else b=point;
        const bool centered=centeredGradient(original.effect);
        changed.center=centered ? a : (a+b)/2; changed.extent.setWidth(std::clamp(QLineF(a,b).length()*(centered ? 2 : 1),1.0,10000.0));
        if(centered) changed.extent.setHeight(changed.extent.width());
        changed.rotation=std::remainder(std::atan2(b.y()-a.y(),b.x()-a.x())*180/3.141592653589793-original.spin*gestureSeconds_,360.0);
        const double zoom=1+original.zoom/100*std::sin(2*3.141592653589793*gestureSeconds_);
        if(std::abs(zoom)>.001){changed.extent.setWidth(changed.extent.width()/zoom);if(centered)changed.extent.setHeight(changed.extent.width());}
    } else if (handle_==6) {
        changed.center+=point-start_;
        if(snapGesture_) changed.center=SnapGrid::load().snap(changed.center);
        changed.center.setX(std::clamp(changed.center.x(),-10000.0,10000.0));
        changed.center.setY(std::clamp(changed.center.y(),-10000.0,10000.0));
    } else if (handle_==5) {
        const auto center=transform.map(QPointF());
        const auto first=start_-center, last=point-center;
        changed.rotation=std::remainder(original.rotation+(std::atan2(last.y(),last.x())-std::atan2(first.y(),first.x()))*180/3.141592653589793,360.0);
        if(snapGesture_) changed.rotation=SnapGrid{true,15}.snap(changed.rotation);
    } else {
        // Corner handles 1-4 (top-left, top-right, bottom-right, bottom-left) pin the opposite corner and keep
        // the aspect ratio; Shift allows free aspect, Alt scales about the center (drawing-program convention,
        // owner request 2026-11-24; replaces the former center-only, free-aspect resize).
        static const QPointF corners[]{{-.5,-.5},{.5,-.5},{.5,.5},{-.5,.5}};
        const auto corner=corners[std::clamp(handle_,1,4)-1];
        const bool fromCenter=pointerModifiers_ & Qt::AltModifier, proportional=!(pointerModifiers_ & Qt::ShiftModifier);
        const auto anchor=fromCenter ? QPointF() : -corner;
        const auto local=transform.inverted().map(point)-anchor;
        // Local units are fractions of the press-time box, so these are scale factors per axis.
        double sx=std::abs(local.x())*(fromCenter ? 2 : 1), sy=std::abs(local.y())*(fromCenter ? 2 : 1);
        // Signed shared factor: the larger drag wins on either side of the anchor, mixed signs add up. It passes through
        // zero where the box flips, so size and side change together; taking the side from the diagonal but the size from the larger
        // absolute axis jumped the box by its full width (CodeRabbit PR #10).
        const double ax=local.x()*std::copysign(1.0,corner.x()), ay=local.y()*std::copysign(1.0,corner.y());
        const double along=std::max({ax,ay,0.0})+std::min({ax,ay,0.0});
        if(proportional && !fromCenter) sx=sy=std::abs(along);
        if(proportional) {
            // Clamp the shared factor once so the 1..10000 extent bounds cannot change the aspect ratio
            // (CodeRabbit PR #10); if no factor fits both axes, the floor wins.
            const double w=original.extent.width(), h=original.extent.height();
            sx=sy=std::max(std::min(std::max(sx,sy),std::min(10000/w,10000/h)),std::max(1/w,1/h));
        }
        changed.extent={std::clamp(sx*original.extent.width(),1.0,10000.0),std::clamp(sy*original.extent.height(),1.0,10000.0)};
        if(!fromCenter) {
            // Dragging past the anchor flips the box to that side; the anchor itself never moves.
            QPointF side(local.x()!=0 ? std::copysign(1.0,local.x()) : std::copysign(1.0,corner.x()),
                         local.y()!=0 ? std::copysign(1.0,local.y()) : std::copysign(1.0,corner.y()));
            // Proportional: one shared scale, so flip only when the drag crosses the anchor along the diagonal, not when one axis does
            // (CodeRabbit PR #10: a 2 px move jumped the box a full width).
            if(proportional) side=QPointF(std::copysign(1.0,corner.x()),std::copysign(1.0,corner.y()))*(along>=0 ? 1.0 : -1.0);
            const QPointF middle=anchor+QPointF(side.x()*changed.extent.width()/original.extent.width(),
                                                side.y()*changed.extent.height()/original.extent.height())/2;
            changed.center=original.center+transform.map(middle)-transform.map(QPointF());
        }
    }
    if (original.maskLinked) changed.mask=transformedMask(original,effectTransform(original).inverted()*effectTransform(changed));
    workingEffect_=changed;
}

void LightingCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if(cropDragging_ && event->button()==Qt::LeftButton){updateCrop(canvasPoint(event->position()));cropDragging_=false;update();return;}
    if(previewOnly_) return;
    if(deferredHit_ && event->button()==Qt::LeftButton && QLineF(viewportPoint(start_),event->position()).length()<QApplication::startDragDistance()) {
        const auto point=canvasPoint(event->position());cancelGesture();selectAt(point);return;
    }
    if(marquee_ && event->button()==Qt::LeftButton) {
        last_=canvasPoint(event->position());const QRectF area=QRectF(start_,last_).normalized();auto ids=additiveMarquee_ ? marqueeBefore_ : QSet<QUuid>{};
        if(QLineF(viewportPoint(start_),event->position()).length()>=QApplication::startDragDistance()) {
            if(context_==Context::Layout){for(const auto& item:document_.state().placements)if(editable(item.id) && area.contains(componentBounds(item)))ids.insert(item.id);}
            else for(const auto& layer:document_.state().layers)if((activeLayer_.isNull() || document_.layerRoot(layer.id)==activeLayer_) && !layer.container && layer.visible && editable(layer.id) && area.contains(effectBounds(layer))) {
                bool visible=true;for(const auto& parent:document_.state().layers)if(parent.id==layer.parentId)visible=parent.visible && parent.transparency<100;
                if(visible && layer.transparency<100)ids.insert(layer.id);
            }
        }
        marquee_=false;selectMany(ids);return;
    }
    if(navigating_ && event->button()==Qt::LeftButton){navigating_=false;update();return;}
    if (event->button() == Qt::MiddleButton || (panning_ && event->button()==Qt::LeftButton)) { panning_ = false; updateCursor();update(); return; }
    if(pendingDrawing_ && event->button()==Qt::LeftButton){pendingDrawing_=false;selectAt(canvasPoint(event->position()));return;}
    if (event->button() != Qt::LeftButton) return;
    // Empty/unsupported drawing gestures still need to release the playback pause started on press.
    if(!dragging_) {if(context_==Context::Effects) emit gestureEnded();return;}
    if(canvasPoint(event->position())!=start_) mouseMoveEvent(event); // Include the final pointer position even without a preceding move event.
    const auto id = selected_;
    const auto created=createdObject_ && workingEffect_ ? workingEffect_->id : QUuid{};
    try {
    if(drawing_) {
        const auto changed=*workingEffect_; const auto mask=workingMask_;
        document_.edit(maskTarget_ ? "Draw mask" : "Draw layer",[&](LightingState& state) {
            if(createdObject_)state.layers.append(changed);
            else for(auto& layer:state.layers) if(layer.id==id) {
                if(maskTarget_) layer.mask=mask; else { layer.image=changed.image; layer.effect=changed.effect; layer.center=changed.center; layer.extent=changed.extent; layer.rotation=changed.rotation; layer.color=changed.color; layer.secondaryColor=changed.secondaryColor; layer.gradientFill=changed.gradientFill; layer.gradientStart=changed.gradientStart; layer.gradientEnd=changed.gradientEnd; layer.gradientColors=changed.gradientColors; layer.gradientPositions=changed.gradientPositions; }
            }
        });
    } else if (context_ == Context::Layout) {
        const auto placements=previewPlacements();
        dragging_=false;
        if(last_!=start_) document_.edit(handle_ ? "Transform components" : "Move components", [&](LightingState& state) {
            state.placements=placements;
        });
    } else if(handle_==9 && workingEffect_) {
        const auto color=workingEffect_->color;
        document_.edit("Fill source color",[&](auto& state) { for(auto& layer:state.layers) if(layer.id==id) { layer.color=color; layer.gradientFill=false; } });
    } else if (workingEffect_ && last_!=start_) {
        const auto ids=selections();QMap<QUuid,EffectLayer> changes;
        for(const auto& layer:document_.state().layers)if(ids.contains(layer.id))changes[layer.id]=transformedSelection(layer);
        document_.edit(cropTool_ ? "Crop image" : "Transform effects",[&](auto& state) {
            for(auto& layer:state.layers)if(changes.contains(layer.id))layer=changes.value(layer.id);
        });
    } else if (maskTarget_) {
        const auto mask = workingMask_;
        for (const auto& layer : document_.state().layers) if (layer.id == id && layer.mask != mask) {
            document_.edit("Edit layer mask", [&](LightingState& state) {
                for (auto& changed : state.layers) if (changed.id == id) changed.mask = mask;
            });
            break;
        }
    }
    } catch(const std::exception& failure) { emit editingError(QString::fromUtf8(failure.what())); }
    cancelGesture();if(!created.isNull() && std::any_of(document_.state().layers.cbegin(),document_.state().layers.cend(),[&](const auto& layer){return layer.id==created;}))select(created); emit gestureEnded();
}

bool LightingCanvas::beginCrop(QPointF point)
{
    if(!cropBase_) {
        for(const auto& layer:document_.state().layers)if(layer.id==selected_ && editable(layer.id) && layer.effect==EffectKind::Image && !layer.image.isNull())cropBase_=layer;
        if(!cropBase_)return true;
        cropSeconds_=seconds_;
        const auto& layer=*cropBase_;
        const QSizeF source(layer.image.width()*layer.crop.width(),layer.image.height()*layer.crop.height());
        const auto size=source.scaled(layer.extent,layer.imageFill ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);
        cropLimit_=QRectF(-size.width()/layer.extent.width()/2,-size.height()/layer.extent.height()/2,
                         size.width()/layer.extent.width(),size.height()/layer.extent.height()).intersected(QRectF(-.5,-.5,1,1));
    }
    const auto transform=effectTransform(*cropBase_,cropSeconds_);
    cropStart_=transform.inverted().map(point);cropDragRect_=cropRect_;cropGrip_=0;
    const QVector<QPointF> corners{cropRect_.topLeft(),cropRect_.topRight(),cropRect_.bottomRight(),cropRect_.bottomLeft()};
    if(!cropRect_.isEmpty())for(int i=0;i<4;++i)if(QLineF(viewportPoint(point),viewportPoint(transform.map(corners[i]))).length()<10)cropGrip_=i+1;
    if(!cropGrip_ && cropRect_.contains(cropStart_))cropGrip_=5;
    cropDragging_=true;updateCrop(point);return true;
}

void LightingCanvas::updateCrop(QPointF point)
{
    if(!cropBase_)return;
    auto local=effectTransform(*cropBase_,cropSeconds_).inverted().map(point);
    local.setX(std::clamp(local.x(),cropLimit_.left(),cropLimit_.right()));
    local.setY(std::clamp(local.y(),cropLimit_.top(),cropLimit_.bottom()));
    if(cropGrip_==5) {
        const auto delta=local-cropStart_;
        cropRect_=cropDragRect_.translated(std::clamp(delta.x(),cropLimit_.left()-cropDragRect_.left(),cropLimit_.right()-cropDragRect_.right()),
                                         std::clamp(delta.y(),cropLimit_.top()-cropDragRect_.top(),cropLimit_.bottom()-cropDragRect_.bottom()));
    } else {
        const QVector<QPointF> opposite{cropDragRect_.bottomRight(),cropDragRect_.bottomLeft(),cropDragRect_.topLeft(),cropDragRect_.topRight()};
        const auto anchor=cropGrip_ ? opposite[cropGrip_-1] : QPointF(std::clamp(cropStart_.x(),cropLimit_.left(),cropLimit_.right()),std::clamp(cropStart_.y(),cropLimit_.top(),cropLimit_.bottom()));
        cropRect_=QRectF(anchor,local).normalized().intersected(cropLimit_);
    }
    update();
}

void LightingCanvas::applyCrop()
{
    if(!cropBase_ || cropRect_.width()<.001 || cropRect_.height()<.001)return;
    const auto original=*cropBase_;auto changed=original;
    const QSizeF source(original.image.width()*original.crop.width(),original.image.height()*original.crop.height());
    const auto size=source.scaled(original.extent,original.imageFill ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);
    const QRectF target(-size.width()/original.extent.width()/2,-size.height()/original.extent.height()/2,size.width()/original.extent.width(),size.height()/original.extent.height());
    const QRectF relative((cropRect_.x()-target.x())/target.width(),(cropRect_.y()-target.y())/target.height(),cropRect_.width()/target.width(),cropRect_.height()/target.height());
    changed.crop={original.crop.x()+relative.x()*original.crop.width(),original.crop.y()+relative.y()*original.crop.height(),relative.width()*original.crop.width(),relative.height()*original.crop.height()};
    if(changed.crop.width()<.001 || changed.crop.height()<.001)return;
    // Preserve the selected pixels' world placement, including rotation and the current animation transform.
    const auto transform=effectTransform(original,cropSeconds_);
    changed.center+=transform.map(cropRect_.center())-transform.map(QPointF());
    changed.extent={original.extent.width()*cropRect_.width(),original.extent.height()*cropRect_.height()};
    try {
        document_.edit("Crop image",[&](auto& state){for(auto& layer:state.layers)if(layer.id==original.id)layer=changed;});
        cancelGesture();
    } catch(const std::exception& error){emit editingError(QString::fromUtf8(error.what()));}
}

void LightingCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    if(cropTool_ && cropBase_ && event->button()==Qt::LeftButton){applyCrop();event->accept();return;}
    QWidget::mouseDoubleClickEvent(event);
}

void LightingCanvas::zoomBy(double factor)
{
    if(!std::isfinite(factor) || factor<=0)return; // Reject invalid factors before they poison view/scroll coordinates.
    autoFit_=false; cancelGesture(); zoom_=std::clamp(zoom_*factor,.001,4.0); update();
}

void LightingCanvas::wheelEvent(QWheelEvent* event)
{
    if(previewOnly_) return;
    autoFit_=false;
    cancelGesture();
    const auto before = canvasPoint(event->position());
    zoom_ = std::clamp(zoom_ * std::pow(1.15, event->angleDelta().y() / 120.0), 0.001, 4.0);
    pan_ += event->position() - viewportPoint(before);
    update();
}

void LightingCanvas::keyPressEvent(QKeyEvent* event)
{
    if(cropBase_ && (event->key()==Qt::Key_Return || event->key()==Qt::Key_Enter)){applyCrop();event->accept();return;}
    if(event->key()==Qt::Key_Space){spaceHeld_=true;updateCursor();event->accept();return;}
    if (event->key() == Qt::Key_Escape) {
        // Canvas focus consumes Escape; allow returning from fullscreen once no edit needs cancelling.
        if(!cropBase_ && !dragging_ && !panning_ && !navigating_ && window()->objectName()=="canvasFullscreen") {emit fullscreenRequested();return;}
        cancelGesture(); emit gestureEnded(); return;
    }
    if (!selected_.isNull()) {
        QPointF delta;
        if (event->key() == Qt::Key_Left) delta.setX(-1);
        if (event->key() == Qt::Key_Right) delta.setX(1);
        if (event->key() == Qt::Key_Up) delta.setY(-1);
        if (event->key() == Qt::Key_Down) delta.setY(1);
        if (!delta.isNull()) {
            auto grid=SnapGrid::load(); grid.enabled=grid.enabled && !(event->modifiers() & Qt::AltModifier);
            if (event->modifiers() & Qt::ShiftModifier) delta *= 10;
            if(grid.enabled) {
                delta*=grid.spacing;
                for(const auto& placement:document_.state().placements) if(selectedPlacement(placement.id)) {
                    delta=grid.snap(placement.origin+delta)-placement.origin;break;
                }
            }
            auto ids=selections();
            if(context_==Context::Effects) { // Chase has no position; moving it would only add an undo step nobody sees.
                for(const auto& layer:document_.state().layers)if(layer.effect==EffectKind::Chase)ids.remove(layer.id);
                if(ids.isEmpty())return;
            }
            document_.edit("Nudge selection", [&](LightingState& state) {
                if(context_==Context::Layout){for(auto& placement:state.placements)if(ids.contains(placement.id))placement.origin+=delta;}
                else for(auto& layer:state.layers)if(ids.contains(layer.id))layer.center+=delta;
            });
            return;
        }
    }
    QWidget::keyPressEvent(event);
}
void LightingCanvas::hideEvent(QHideEvent* event) { spaceHeld_=false;cancelGesture(); QWidget::hideEvent(event); }
void LightingCanvas::focusOutEvent(QFocusEvent* event)
{
    // Space release may go to another window; never leave temporary pan latched.
    spaceHeld_=false;cancelGesture();QWidget::focusOutEvent(event);
}

QRectF LightingCanvas::contentRect() const
{
    if(previewOnly_) return rect();
    return QRectF(16,48,std::max(1,width()-32-(verticalScroll_->isHidden() ? 0 : verticalScroll_->width())),
                  std::max(1,height()-64-(horizontalScroll_->isHidden() ? 0 : horizontalScroll_->height())));
}
void LightingCanvas::setAutoScrollSpeed(double speed)
{
    if(std::isfinite(speed) && speed>=0 && speed<=4000) autoScrollSpeed_=speed;
}
void LightingCanvas::scrollAtEdge()
{
    if(!dragging_ || context_!=Context::Layout) {autoScroll_->stop();return;}
    const double dt=std::clamp(autoScrollClock_.restart()/1000.0,0.0,.05);
    const auto area=contentRect();
    const auto velocity=[](double point,double low,double high) {
        constexpr double band=48;
        if(point<low+band) return -std::clamp((low+band-point)/band,0.0,1.0);
        if(point>high-band) return std::clamp((point-high+band)/band,0.0,1.0);
        return 0.0;
    };
    const QPointF delta(velocity(pointer_.x(),area.left(),area.right()),velocity(pointer_.y(),area.top(),area.bottom()));
    if(delta.isNull() || autoScrollSpeed_==0) return;
    autoFit_=false; pan_-=delta*(autoScrollSpeed_*dt);
    // Re-evaluate the grabbed pointer after camera movement, including when the mouse stands still.
    QMouseEvent move(QEvent::MouseMove,pointer_,mapToGlobal(pointer_.toPoint()),Qt::NoButton,Qt::LeftButton,pointerModifiers_);
    mouseMoveEvent(&move);
}

void LightingCanvas::enterEvent(QEnterEvent* event)
{
    // Space and tool shortcuts reach the canvas under the pointer, unless the user is typing elsewhere.
    auto* focused=QApplication::focusWidget();
    if(focusPolicy()!=Qt::NoFocus && isActiveWindow() && !qobject_cast<QLineEdit*>(focused) && !qobject_cast<QAbstractSpinBox*>(focused) && !qobject_cast<QTextEdit*>(focused))
        setFocus(Qt::MouseFocusReason);
    QWidget::enterEvent(event);
}

void LightingCanvas::keyReleaseEvent(QKeyEvent* event)
{
    // Holding Space sends auto-repeated release/press pairs; only the real release ends panning.
    if(event->key()==Qt::Key_Space){if(!event->isAutoRepeat()){spaceHeld_=false;updateCursor();}event->accept();return;}
    QWidget::keyReleaseEvent(event);
}

QVector<QUuid> LightingCanvas::hitsAt(QPointF point) const
{
    QVector<QUuid> hits,frames;
    if(context_==Context::Layout){for(auto it=document_.state().placements.crbegin();it!=document_.state().placements.crend();++it)if(editable(it->id) && (componentBounds(*it).contains(point) || (showLabels_ && componentLabel(*it).contains(point))))hits.append(it->id);return hits;}
    const auto pixel=point.toPoint();
    QVector<const EffectLayer*> order;
    for(const auto& root:document_.state().layers)if(root.parentId.isNull()) {
        order.append(&root);for(const auto& child:document_.state().layers)if(child.parentId==root.id)order.append(&child);
    }
    for(auto position=order.crbegin();position!=order.crend();++position) {
        const auto* it=*position;
        // The navigator's active layer owns canvas picking, even below a covering full-canvas source.
        if(!activeLayer_.isNull() && document_.layerRoot(it->id)!=activeLayer_)continue;
        if(!editable(it->id) || it->container || !it->visible || it->transparency==100)continue;
        const EffectLayer* root=nullptr;for(const auto& parent:document_.state().layers)if(parent.id==it->parentId)root=&parent;
        if(root && (!root->visible || root->transparency==100))continue;
        if(!previewChannel_.isNull()) {const auto& target=root ? *root : *it;if(!target.allChannels && !target.channelTargets.contains(previewChannel_))continue;}
        const auto source=renderEffect(*it,seconds_);
        if(source.rect().contains(pixel) && (!root || !root->maskEnabled || renderMask(*root,seconds_).pixelColor(pixel).red()>0) && source.pixelColor(pixel).alpha()>0 && (!it->maskEnabled || renderMask(*it,seconds_).pixelColor(pixel).red()>0))hits.append(it->id);
        // Particles leave most of their frame empty; it is grabbed there too, after everything that is visible.
        else if(isParticle(it->effect) && effectTransform(*it,seconds_).map(QPolygonF(QRectF(-.5,-.5,1,1))).containsPoint(point,Qt::OddEvenFill))frames.append(it->id);
    }
    return hits+frames;
}
void LightingCanvas::selectAt(QPointF point) {const auto hits=hitsAt(point);selectMany(hits.isEmpty() ? QSet<QUuid>{} : QSet<QUuid>{hits.first()},hits.value(0));}

bool LightingCanvas::disconnectedObject(const QUuid& id) const
{
    if(disconnected_.isEmpty() || id.isNull())return false;
    if(disconnected_.contains(id))return true;
    for(const auto& assignment:document_.state().assignments)if(assignment.id==id)
        return !assignment.placements.isEmpty() && std::all_of(assignment.placements.cbegin(),assignment.placements.cend(),[this](const QUuid& item){return disconnected_.contains(item);});
    return false;
}
void LightingCanvas::setDisconnectedPlacements(QSet<QUuid> ids,bool dim)
{
    if(ids==disconnected_ && dim==dimDisconnected_)return;
    disconnected_=std::move(ids);dimDisconnected_=dim;
    // Drop disconnected objects from the selection, so Delete or a drag cannot act on something unseen.
    const auto before=selectedIds_;const auto primary=selected_;
    selectedIds_.removeIf([this](const QUuid& id){return disconnectedObject(id);});
    if(disconnectedObject(selected_))selected_=selectedIds_.isEmpty() ? QUuid{} : *selectedIds_.begin();
    if(before!=selectedIds_ || primary!=selected_){cancelGesture();emit selectionChanged();}
    // The visible extent changed: an active Fit frames what is left; manual zoom and pan stay (CodeRabbit PR #10).
    if(autoFit_ && !previewOnly_)fitToView();
    syncScrollbars();update();
}
bool LightingCanvas::editable(const QUuid& id) const
{
    if(disconnectedObject(id))return false;
    for(const auto& layer:document_.state().layers)if(layer.id==id) {
        if(layer.locked)return false;
        if(layer.parentId.isNull())for(const auto& child:document_.state().layers)if(child.parentId==layer.id && child.locked)return false;
        for(const auto& parent:document_.state().layers)if(parent.id==layer.parentId && parent.locked)return false;
        return true;
    }
    for(const auto& placement:document_.state().placements)if(placement.id==id)return !placement.locked;
    for(const auto& assignment:document_.state().assignments)if(assignment.id==id)
        return !assignment.placements.isEmpty() && std::none_of(document_.state().placements.cbegin(),document_.state().placements.cend(),[&](const auto& item){return assignment.placements.contains(item.id) && item.locked;});
    return false;
}
void LightingCanvas::selectMany(const QSet<QUuid>& ids,const QUuid& primary)
{
    cancelGesture();selectedIds_=ids;
    selected_=ids.contains(primary) ? primary : ids.isEmpty() ? QUuid{} : *ids.begin();
    emit selectionChanged();update();
}
QSet<QUuid> LightingCanvas::selections() const
{
    QSet<QUuid> ids;
    if(context_==Context::Layout) {
        for(const auto& item:document_.state().placements)if(selectedPlacement(item.id))ids.insert(item.id);
    } else {
        for(const auto& item:document_.state().layers)if(editable(item.id) &&
            (selectedIds_.contains(item.id) || (selectedIds_.contains(item.parentId) && editable(item.parentId))) && !item.container)ids.insert(item.id);
    }
    return ids;
}
bool LightingCanvas::selectionHasLocked() const
{
    const auto picked=[this](const QUuid& id){return id==selected_ || selectedIds_.contains(id);};
    if(context_==Context::Layout)
        return std::any_of(document_.state().placements.cbegin(),document_.state().placements.cend(),[&](const auto& item){return item.locked && picked(item.id);});
    return std::any_of(document_.state().layers.cbegin(),document_.state().layers.cend(),[&](const auto& item){return item.locked && picked(item.id);});
}
QRectF LightingCanvas::effectBounds(const EffectLayer& layer) const
{
    if(layer.effect==EffectKind::Chase) return {}; // no place on the canvas, its LEDs decide
    return layer.effect==EffectKind::StaticColor ? QRectF(0,0,640,400) : effectTransform(layer,seconds_).mapRect(QRectF(-.5,-.5,1,1));
}
EffectLayer LightingCanvas::transformedSelection(const EffectLayer& layer) const
{
    if(!workingEffect_ || !originalEffect_ || !selections().contains(layer.id) || layer.effect==EffectKind::Chase)return layer;
    if(layer.id==originalEffect_->id)return *workingEffect_;
    if(cropTool_ || handle_==7 || handle_==8 || drawing_)return layer;
    auto changed=layer;const auto& from=*originalEffect_;const auto& to=*workingEffect_;
    QTransform transform;transform.translate(to.center.x(),to.center.y());transform.rotate(to.rotation-from.rotation);
    transform.scale(to.extent.width()/from.extent.width(),to.extent.height()/from.extent.height());transform.translate(-from.center.x(),-from.center.y());
    const auto center=effectTransform(layer,seconds_).map(QPointF());changed.center+=transform.map(center)-center;changed.rotation=std::remainder(layer.rotation+to.rotation-from.rotation,360.0);
    changed.extent={layer.extent.width()*to.extent.width()/from.extent.width(),layer.extent.height()*to.extent.height()/from.extent.height()};
    if(layer.maskLinked)changed.mask=transformedMask(layer,effectTransform(layer).inverted()*effectTransform(changed));
    return changed;
}
void LightingCanvas::alignSelection(const QString& alignment)
{
    try {
    cancelGesture();const auto ids=selections();QVector<QPair<QUuid,QRectF>> items;QMap<QUuid,QSet<QUuid>> members;
    const auto append=[&](const QUuid& id,const QSet<QUuid>& group){
        QRectF bounds;
        if(context_==Context::Layout){for(const auto& item:document_.state().placements)if(group.contains(item.id))bounds=bounds.united(componentBounds(item));}
        else for(const auto& item:document_.state().layers)if(group.contains(item.id))bounds=bounds.united(effectBounds(item));
        if(!bounds.isEmpty()){items.append({id,bounds});members[id]=group;}
    };
    QSet<QUuid> grouped;
    if(context_==Context::Layout) {
        for(const auto& assignment:document_.state().assignments)if(selectedIds_.contains(assignment.id)) {
            QSet<QUuid> group;for(const auto& id:assignment.placements)if(ids.contains(id))group.insert(id);
            append(assignment.id,group);grouped.unite(group);
        }
        for(const auto& item:document_.state().placements)if(ids.contains(item.id) && !grouped.contains(item.id))append(item.id,{item.id});
    } else {
        for(const auto& root:document_.state().layers)if(root.parentId.isNull() && selectedIds_.contains(root.id)) {
            QSet<QUuid> group;for(const auto& item:document_.state().layers)if(ids.contains(item.id) && (item.id==root.id || item.parentId==root.id))group.insert(item.id);
            append(root.id,group);grouped.unite(group);
        }
        for(const auto& item:document_.state().layers)if(ids.contains(item.id) && !grouped.contains(item.id))append(item.id,{item.id});
    }
    const bool distribute=alignment.startsWith("distribute");
    if(items.size()<(distribute ? 3 : 2)){emit editingError(distribute ? "Select at least three objects to distribute." : "Select at least two objects to align.");return;}
    const bool horizontal=alignment=="left" || alignment=="center" || alignment=="right" || alignment=="distribute-horizontal";
    QRectF bounds;for(const auto& item:items)bounds=bounds.united(item.second);
    QMap<QUuid,QPointF> deltas;
    if(distribute) {
        std::stable_sort(items.begin(),items.end(),[horizontal](const auto& a,const auto& b){return horizontal ? a.second.center().x()<b.second.center().x() : a.second.center().y()<b.second.center().y();});
        const double first=horizontal ? items.first().second.center().x() : items.first().second.center().y();
        const double last=horizontal ? items.last().second.center().x() : items.last().second.center().y();
        for(int i=0;i<items.size();++i){const auto& item=items[i];const double delta=first+(last-first)*i/(items.size()-1)-(horizontal ? item.second.center().x() : item.second.center().y());deltas[item.first]=horizontal ? QPointF(delta,0) : QPointF(0,delta);}
    } else for(const auto& item:items) {
        const auto rect=item.second;
        deltas[item.first]=alignment=="left" ? QPointF(bounds.left()-rect.left(),0) : alignment=="right" ? QPointF(bounds.right()-rect.right(),0) : alignment=="center" ? QPointF(bounds.center().x()-rect.center().x(),0) : alignment=="top" ? QPointF(0,bounds.top()-rect.top()) : alignment=="bottom" ? QPointF(0,bounds.bottom()-rect.bottom()) : QPointF(0,bounds.center().y()-rect.center().y());
    }
    QMap<QUuid,QPointF> memberDeltas;for(auto it=deltas.cbegin();it!=deltas.cend();++it)for(const auto& id:members[it.key()])memberDeltas[id]=it.value();deltas=memberDeltas;
    document_.edit("Align selection",[&](auto& state){
        if(context_==Context::Layout){for(auto& item:state.placements)if(deltas.contains(item.id))item.origin+=deltas[item.id];}
        else for(auto& item:state.layers)if(deltas.contains(item.id)){auto before=item;item.center+=deltas[item.id];if(item.maskLinked)item.mask=transformedMask(before,effectTransform(before).inverted()*effectTransform(item));}
    });

    } catch(const std::exception& error) {emit editingError(QString::fromUtf8(error.what()));}
}
void LightingCanvas::lockSelection(bool locked)
{
    try {
    auto ids=selectedIds_;
    if(context_==Context::Layout)for(const auto& assignment:document_.state().assignments)if(selectedIds_.contains(assignment.id))for(const auto& id:assignment.placements)ids.insert(id);
    document_.edit(locked ? "Lock selection" : "Unlock selection",[&](auto& state){
        if(context_==Context::Layout){for(auto& item:state.placements)if(ids.contains(item.id))item.locked=locked;}
        else for(auto& item:state.layers)if(ids.contains(item.id))item.locked=locked;
    });

    } catch(const std::exception& error) {emit editingError(QString::fromUtf8(error.what()));}
}
void LightingCanvas::deleteSelection()
{
    try {
    const auto ids=selections();
    if(ids.isEmpty() && !selectedIds_.isEmpty() && std::none_of(document_.state().layers.cbegin(),document_.state().layers.cend(),[&](const auto& item){return selectedIds_.contains(item.id) && item.container && !item.locked;})){emit editingError("Selection is locked or unavailable.");return;}
    for(const auto& layer:document_.state().layers)if(selectedIds_.contains(layer.parentId) && layer.locked){emit editingError("Unlock the layer's objects before deleting their parent.");return;}
    if(ids.isEmpty() && selectedIds_.isEmpty())return;
    // Remove routing references atomically with placements; never leave dangling LED ownership.
    document_.edit("Delete selection",[&](auto& state){
        if(context_==Context::Layout){
            state.placements.removeIf([&](const auto& item){return ids.contains(item.id);});
            for(auto& assignment:state.assignments)assignment.placements.removeIf([&](const auto& id){return ids.contains(id);});
            QSet<QUuid> removed;for(const auto& assignment:state.assignments)if(assignment.software && assignment.placements.isEmpty())removed.insert(assignment.id);
            state.assignments.removeIf([&](const auto& item){return removed.contains(item.id);});for(auto& layer:state.layers)layer.channelTargets.removeIf([&](const auto& id){return removed.contains(id);});
        } else state.layers.removeIf([&](const auto& item){return ids.contains(item.id) || (selectedIds_.contains(item.id) && item.container && !item.locked);});
    });selectMany({});

    } catch(const std::exception& error) {emit editingError(QString::fromUtf8(error.what()));}
}
void LightingCanvas::duplicateSelection()
{
    try {
    auto ids=selections();QSet<QUuid> copies;
    if(context_==Context::Layout) {
        if(document_.state().placements.size()+ids.size()>256){emit editingError("Duplicate exceeds the 256 component limit.");return;}
        document_.edit("Duplicate components",[&](auto& state){const auto before=state.placements;for(auto item:before)if(ids.contains(item.id)){item.id=QUuid::createUuid();item.origin+=QPointF(10,10);copies.insert(item.id);state.placements.append(item);}});
    } else {
        for(const auto& item:document_.state().layers)if(selectedIds_.contains(item.id) && item.container && !item.locked)ids.insert(item.id);
        // Copying a whole layer includes locked children; reading their content does not edit the originals.
        for(const auto& item:document_.state().layers)if(selectedIds_.contains(item.parentId) && ids.contains(item.parentId))ids.insert(item.id);
        if(ids.isEmpty()){emit editingError("Select an unlocked object or layer to duplicate.");return;}
        if(document_.state().layers.size()+ids.size()>64){emit editingError("Duplicate exceeds the 64 layer/object limit.");return;}
        QMap<QUuid,QUuid> mapping;for(const auto& id:ids)mapping[id]=QUuid::createUuid();
        document_.edit("Duplicate objects",[&](auto& state){const auto before=state.layers;for(auto item:before)if(ids.contains(item.id)){item.id=mapping[item.id];if(mapping.contains(item.parentId))item.parentId=mapping[item.parentId];item.name+=" copy";const auto beforeMove=item;item.center+=QPointF(10,10);if(item.maskLinked)item.mask=transformedMask(beforeMove,effectTransform(beforeMove).inverted()*effectTransform(item));copies.insert(item.id);state.layers.append(item);}});
    }
    selectMany(copies);

    } catch(const std::exception& error) {emit editingError(QString::fromUtf8(error.what()));}
}
