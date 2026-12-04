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
    void setFrame(QVector<GpuEffect> layers, QImage picture) { layers_=std::move(layers); picture_=std::move(picture); update(); }
    // Geometry of everything, set while the canvas paints itself (this widget is painted right after it).
    void setView(const GpuComposer::View& view) { view_=view; }
    void setBackground(const QColor& color) { background_=color; } // outside the canvas
    void setLeds(QVector<GpuLed> leds, QImage numbers) { leds_=std::move(leds); numbers_=std::move(numbers); }
    QVector<GpuLed>& leds() { return leds_; }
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
    QVector<GpuLed> leds_;
    QImage picture_, numbers_;
    QColor background_=Qt::black;
    qint64 frames_=0, nanoseconds_=0;
    bool failed_=false;
};
