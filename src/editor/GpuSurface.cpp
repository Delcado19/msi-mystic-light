#include "GpuSurface.h"
#include <QElapsedTimer>
#include <rhi/qrhi.h>

GpuSurface::GpuSurface(QWidget* parent) : QRhiWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
}
GpuSurface::~GpuSurface() = default;

void GpuSurface::initialize(QRhiCommandBuffer*)
{
    // Called again after a resize or a new QRhi (other screen, other window).
    failed_=!composer_.initialize(rhi(),renderTarget()->renderPassDescriptor(),sampleCount());
    if(failed_) emit renderFailed(); // a device without enough room: the canvas must repaint itself, also while paused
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
        if(!composer_.prepare(updates,layers_,view,picture_)) { failed_=true; emit renderFailed(); }
        composer_.prepareLeds(updates,leds_,size,ratio,numbers_);
    }
    if(!failed_) composer_.drawLights(commands,updates);
    commands->beginPass(renderTarget(),background_,{1.f,0},updates);
    if(!failed_) composer_.draw(commands,size);
    commands->endPass();
    ++frames_; nanoseconds_+=timer.nsecsElapsed();
}

void GpuSurface::releaseResources() { composer_.release(); }
