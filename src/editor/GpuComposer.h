#pragma once
#include "LightingDocument.h"
#include <memory>
#include <optional>
#include <vector>

class QRhi;
class QRhiBuffer;
class QRhiCommandBuffer;
class QRhiGraphicsPipeline;
class QRhiRenderPassDescriptor;
class QRhiSampler;
class QRhiTexture;
class QRhiTextureRenderTarget;
class QRhiResourceUpdateBatch;
class QRhiShaderResourceBindings;

// The visible layers as GPU steps. Shapes, particles and images come as a picture of that one layer from the processor; the
// GPU warps, masks and blends it. Nothing when there are too many steps, masks or layer pictures: the CPU draws that frame.
std::optional<QVector<GpuEffect>> gpuLayers(const LightingState& state, double seconds);

// One LED in logical pixels of the surface. The size is half its extent; the corner radius makes it a circle or a key.
struct GpuLed { QPointF center; QSizeF half; double corner=0, rotation=0; QColor color; };

// Draws the checkerboard, the layers (or a finished picture) and the LEDs straight into a render target, at its resolution.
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
    bool prepare(QRhiResourceUpdateBatch* updates, const QVector<GpuEffect>& layers, const View& view, const QImage& picture = {}); // false: out of memory
    // Adds up the glowing particles of each such layer in a texture, before the pass of draw(). Takes the updates if it needs a pass.
    void drawLights(QRhiCommandBuffer* commands, QRhiResourceUpdateBatch*& updates);
    // pixelRatio: target pixels per logical pixel. numbers: Alpha8 in target pixels; uploaded only when it is another image.
    void prepareLeds(QRhiResourceUpdateBatch* updates, const QVector<GpuLed>& leds, QSize target, double pixelRatio, const QImage& numbers);
    void draw(QRhiCommandBuffer* commands, QSize target); // inside a pass
    void release();
private:
    QRhi* rhi_ = nullptr;
    int samples_ = 0, leds_ = 0, ledCapacity_ = 0;
    qint64 numbersKey_ = 0;
    bool resizeLights(int layers, QSize size);
    QVector<qint64> maskKeys_, rasterKeys_;
    struct LightRange { quint32 first, count; };
    QVector<LightRange> lightRanges_; // per slot, of this frame
    int lightCapacity_ = 0;
    std::unique_ptr<QRhiTexture> lights_;
    std::unique_ptr<QRhiRenderPassDescriptor> lightPass_;
    std::vector<std::unique_ptr<QRhiTextureRenderTarget>> lightTargets_;
    std::unique_ptr<QRhiBuffer> lightView_, lightInstances_;
    std::unique_ptr<QRhiShaderResourceBindings> lightBindings_;
    std::unique_ptr<QRhiGraphicsPipeline> lightPipeline_;
    std::unique_ptr<QRhiTexture> picture_, numbers_, masks_, rasters_;
    std::unique_ptr<QRhiSampler> sampler_, maskSampler_, rasterSampler_;
    std::unique_ptr<QRhiBuffer> ledView_, ledInstances_;
    std::unique_ptr<QRhiShaderResourceBindings> ledBindings_;
    std::unique_ptr<QRhiGraphicsPipeline> ledPipeline_;
    std::unique_ptr<QRhiBuffer> uniforms_;
    std::unique_ptr<QRhiShaderResourceBindings> bindings_;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline_;
};
