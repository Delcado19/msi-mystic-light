#pragma once
#include "LightingDocument.h"
#include <memory>
#include <optional>

class QRhi;
class QRhiBuffer;
class QRhiCommandBuffer;
class QRhiGraphicsPipeline;
class QRhiRenderPassDescriptor;
class QRhiResourceUpdateBatch;
class QRhiShaderResourceBindings;

// The visible layers as GPU parameters, or nothing when any of them needs the CPU renderer. The whole frame then falls
// back, so a picture never mixes both (stage 1, owner decision 2026-12-01: Pinwheel, Lava Lamp, several layers, warp).
std::optional<QVector<GpuEffect>> gpuLayers(const LightingState& state, double seconds);

// Draws the checkerboard and the layers straight into a render target, at its resolution.
class GpuComposer {
public:
    struct View {
        QPointF origin;        // canvas origin in target pixels
        QSizeF scale{1,1};     // target pixels per canvas unit
        double flipHeight=0;   // target height when the framebuffer's y axis points up, else 0
        double tile=16;        // checkerboard, canvas units
        bool checkerboard=true;
    };
    GpuComposer();
    ~GpuComposer();
    bool initialize(QRhi* rhi, QRhiRenderPassDescriptor* pass, int samples); // Same rhi and samples again: no work.
    void prepare(QRhiResourceUpdateBatch* updates, const QVector<GpuEffect>& layers, const View& view);
    void draw(QRhiCommandBuffer* commands, QSize target); // inside a pass
    void release();
private:
    QRhi* rhi_ = nullptr;
    int stride_ = 0, samples_ = 0, count_ = 0;
    std::unique_ptr<QRhiBuffer> uniforms_;
    std::unique_ptr<QRhiShaderResourceBindings> bindings_;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline_;
};
