#pragma once
#include "GpuComposer.h"
#include <QRhiWidget>

// The picture of the Effects canvas, drawn by the graphics card (Direct3D 11, Metal or OpenGL through Qt, any vendor).
// Takes no input; LightingCanvas falls back to the CPU picture when it fails.
class GpuSurface : public QRhiWidget {
public:
    explicit GpuSurface(QWidget* parent);
    ~GpuSurface() override;
    // view in logical pixels of this widget; it is converted to target pixels while drawing.
    void setFrame(QVector<GpuEffect> layers, GpuComposer::View view) { layers_=std::move(layers); view_=view; update(); }
    void setView(const GpuComposer::View& view);
    qint64 frames() const { return frames_; }
    qint64 nanoseconds() const { return nanoseconds_; }
    bool failed() const { return failed_; }
protected:
    void initialize(QRhiCommandBuffer* commands) override;
    void render(QRhiCommandBuffer* commands) override;
    void releaseResources() override;
private:
    GpuComposer composer_;
    QVector<GpuEffect> layers_;
    GpuComposer::View view_;
    qint64 frames_=0, nanoseconds_=0;
    bool failed_=false;
};
