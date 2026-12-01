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
class QRhiTexture;
class QRhiTextureRenderTarget;

// The visible layers as GPU parameters, or nothing when any of them needs the CPU renderer. The whole frame then falls
// back, so a picture never mixes both (stage 1, owner decision 2026-12-01: Pinwheel, Lava Lamp, several layers, warp).
std::optional<QVector<GpuEffect>> gpuLayers(const LightingState& state, double seconds);

// Draws layers into a texture of the canvas size, premultiplied like LightingDocument::render().
class GpuComposer {
public:
    GpuComposer();
    ~GpuComposer();
    bool initialize(QRhi* rhi); // Same rhi again: no work.
    void render(QRhiCommandBuffer* commands, const QVector<GpuEffect>& layers, QRhiResourceUpdateBatch* after = nullptr);
    QRhiTexture* texture() const { return texture_.get(); }
    void release();
private:
    QRhi* rhi_ = nullptr;
    int stride_ = 0, capacity_ = 0;
    std::unique_ptr<QRhiTexture> texture_;
    std::unique_ptr<QRhiTextureRenderTarget> target_;
    std::unique_ptr<QRhiRenderPassDescriptor> pass_;
    std::unique_ptr<QRhiBuffer> uniforms_;
    std::unique_ptr<QRhiShaderResourceBindings> bindings_;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline_;
};
