#include "GpuSurface.h"
#include <QElapsedTimer>
#include <rhi/qrhi.h>

GpuSurface::GpuSurface(QWidget* parent) : QRhiWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
}
GpuSurface::~GpuSurface() = default;

void GpuSurface::setView(const GpuComposer::View& view)
{
    if(view.origin==view_.origin && view.scale==view_.scale && view.tile==view_.tile) return;
    view_=view; update();
}

void GpuSurface::initialize(QRhiCommandBuffer*)
{
    // Called again after a resize or a new QRhi (other screen, other window).
    failed_=!composer_.initialize(rhi(),renderTarget()->renderPassDescriptor(),sampleCount());
}

void GpuSurface::render(QRhiCommandBuffer* commands)
{
    QElapsedTimer timer; timer.start();
    const auto size=renderTarget()->pixelSize();
    auto* updates=rhi()->nextResourceUpdateBatch();
    if(!failed_) {
        auto view=view_; const double ratio=devicePixelRatioF();
        view.origin*=ratio; view.scale*=ratio;
        view.flipHeight=rhi()->isYUpInFramebuffer() ? size.height() : 0;
        composer_.prepare(updates,layers_,view);
    }
    commands->beginPass(renderTarget(),Qt::black,{1.f,0},updates);
    if(!failed_) composer_.draw(commands,size);
    commands->endPass();
    ++frames_; nanoseconds_+=timer.nsecsElapsed();
}

void GpuSurface::releaseResources() { composer_.release(); }
