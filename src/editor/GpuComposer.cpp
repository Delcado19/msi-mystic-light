#include "GpuComposer.h"
#include <QFile>
#include <algorithm>
#include <cmath>
#include <QtMath>
#include <rhi/qrhi.h>

namespace {
constexpr int layerLimit=64; // the document's own limit
struct LayerUniforms { float view[4], flip[4], axes[4], shape[4], motion[4], info[4], stops[17][4], positions[17][4], sites[48][4]; };
QShader shader(const QString& name)
{
    QFile file(":/shaders/"+name+".qsb");
    return file.open(QIODevice::ReadOnly) ? QShader::fromSerialized(file.readAll()) : QShader{};
}
struct LedInstance { float place[4], form[4], color[4]; };
void set(float (&to)[4],double a,double b,double c,double d) { to[0]=float(a); to[1]=float(b); to[2]=float(c); to[3]=float(d); }
LayerUniforms uniforms(const GpuEffect& effect)
{
    LayerUniforms data{};
    set(data.axes,effect.cosine,effect.sine,effect.origin.x(),effect.origin.y());
    set(data.shape,effect.extent.width(),effect.extent.height(),effect.phase,effect.repetitions);
    set(data.motion,effect.warp,effect.warpY,effect.warpTime,effect.opacity);
    set(data.info,effect.kind==EffectKind::Pinwheel ? 0 : 1,effect.stops.size(),effect.sites.size(),0);
    for(int i=0;i<effect.stops.size();++i) {
        const auto stop=effect.stops[i];
        set(data.stops[i],qRed(stop)/255.0,qGreen(stop)/255.0,qBlue(stop)/255.0,qAlpha(stop)/255.0);
        set(data.positions[i],effect.positions[i],0,0,0);
    }
    for(int i=0;i<effect.sites.size();++i) set(data.sites[i],effect.sites[i].x(),effect.sites[i].y(),0,0);
    return data;
}
}

std::optional<QVector<GpuEffect>> gpuLayers(const LightingState& state, double seconds)
{
    QVector<GpuEffect> result;
    for(const auto& layer:state.layers) {
        if(layer.container || !layer.parentId.isNull()) return {}; // Groups stay on the CPU.
        if(!layer.visible || layer.transparency==100) continue;
        if(layer.blend!=LayerBlend::Normal || (layer.maskEnabled && !whiteMask(layer.mask))) return {};
        auto effect=gpuEffect(layer,seconds);
        if(!effect) return {};
        effect->opacity*=(100-layer.transparency)/100.0;
        result.append(*effect);
    }
    return result;
}

GpuComposer::GpuComposer() = default;
GpuComposer::~GpuComposer() = default;

void GpuComposer::release()
{
    ledPipeline_.reset(); ledBindings_.reset(); ledInstances_.reset(); ledView_.reset();
    pipeline_.reset(); bindings_.reset(); uniforms_.reset(); sampler_.reset(); picture_.reset(); numbers_.reset();
    rhi_=nullptr; count_=leds_=ledCapacity_=0; numbersKey_=0;
}

bool GpuComposer::initialize(QRhi* rhi, QRhiRenderPassDescriptor* pass, int samples)
{
    if(rhi_==rhi && samples_==samples && pipeline_) return true;
    release(); rhi_=rhi; samples_=samples;
    stride_=rhi->ubufAligned(sizeof(LayerUniforms));
    uniforms_.reset(rhi->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,quint32(stride_*(layerLimit+1))));
    picture_.reset(rhi->newTexture(QRhiTexture::RGBA8,LightingDocument::canvasSize()));
    numbers_.reset(rhi->newTexture(QRhiTexture::R8,{1,1}));
    // Hard pixels, as QPainter shows the raster; the number mask has the size of the target.
    sampler_.reset(rhi->newSampler(QRhiSampler::Nearest,QRhiSampler::Nearest,QRhiSampler::None,QRhiSampler::ClampToEdge,QRhiSampler::ClampToEdge));
    if(!picture_->create() || !numbers_->create() || !sampler_->create()) { release(); return false; }
    bindings_.reset(rhi->newShaderResourceBindings());
    bindings_->setBindings({QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(0,QRhiShaderResourceBinding::FragmentStage,uniforms_.get(),sizeof(LayerUniforms)),
        QRhiShaderResourceBinding::sampledTexture(1,QRhiShaderResourceBinding::FragmentStage,picture_.get(),sampler_.get())});
    pipeline_.reset(rhi->newGraphicsPipeline());
    pipeline_->setShaderStages({{QRhiShaderStage::Vertex,shader("effect.vert")},{QRhiShaderStage::Fragment,shader("effect.frag")}});
    QRhiGraphicsPipeline::TargetBlend over; over.enable=true; // premultiplied source over
    over.srcColor=QRhiGraphicsPipeline::One; over.dstColor=QRhiGraphicsPipeline::OneMinusSrcAlpha;
    over.srcAlpha=QRhiGraphicsPipeline::One; over.dstAlpha=QRhiGraphicsPipeline::OneMinusSrcAlpha;
    pipeline_->setTargetBlends({over}); pipeline_->setVertexInputLayout({}); pipeline_->setSampleCount(samples);
    pipeline_->setShaderResourceBindings(bindings_.get()); pipeline_->setRenderPassDescriptor(pass);
    ledView_.reset(rhi->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,80));
    const auto bothStages=QRhiShaderResourceBinding::VertexStage|QRhiShaderResourceBinding::FragmentStage;
    ledBindings_.reset(rhi->newShaderResourceBindings());
    ledBindings_->setBindings({QRhiShaderResourceBinding::uniformBuffer(0,bothStages,ledView_.get()),
        QRhiShaderResourceBinding::sampledTexture(1,QRhiShaderResourceBinding::FragmentStage,numbers_.get(),sampler_.get())});
    ledPipeline_.reset(rhi->newGraphicsPipeline()); ledPipeline_->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    ledPipeline_->setShaderStages({{QRhiShaderStage::Vertex,shader("led.vert")},{QRhiShaderStage::Fragment,shader("led.frag")}});
    QRhiVertexInputLayout layout; layout.setBindings({{sizeof(LedInstance),QRhiVertexInputBinding::PerInstance}});
    layout.setAttributes({{0,0,QRhiVertexInputAttribute::Float4,0},{0,1,QRhiVertexInputAttribute::Float4,16},{0,2,QRhiVertexInputAttribute::Float4,32}});
    ledPipeline_->setVertexInputLayout(layout); ledPipeline_->setTargetBlends({over}); ledPipeline_->setSampleCount(samples);
    ledPipeline_->setShaderResourceBindings(ledBindings_.get()); ledPipeline_->setRenderPassDescriptor(pass);
    if(!uniforms_->create() || !bindings_->create() || !pipeline_->create() ||
        !ledView_->create() || !ledBindings_->create() || !ledPipeline_->create()) { release(); return false; }
    return true;
}

void GpuComposer::prepare(QRhiResourceUpdateBatch* updates, const QVector<GpuEffect>& layers, const View& view, const QImage& picture)
{
    count_=0;
    const auto add=[&](LayerUniforms data) {
        set(data.view,view.origin.x(),view.origin.y(),view.scale.width(),view.scale.height());
        set(data.flip,view.flipHeight,view.tile,0,0);
        updates->updateDynamicBuffer(uniforms_.get(),quint32(count_++*stride_),sizeof(data),&data);
    };
    if(view.checkerboard) {
        LayerUniforms data{}; set(data.info,2,0,0,0);
        const QColor dark("#35383d"),light("#484b50"); // as LightingCanvas::paintEvent
        set(data.stops[0],dark.redF(),dark.greenF(),dark.blueF(),1); set(data.stops[1],light.redF(),light.greenF(),light.blueF(),1);
        add(data);
    }
    if(!picture.isNull()) {
        updates->uploadTexture(picture_.get(),picture.convertToFormat(QImage::Format_RGBA8888_Premultiplied));
        LayerUniforms data{}; set(data.info,3,0,0,0); add(data);
    } else for(const auto& layer:layers.first(std::min(int(layers.size()),layerLimit))) add(uniforms(layer));
}

void GpuComposer::prepareLeds(QRhiResourceUpdateBatch* updates, const QVector<GpuLed>& leds, QSize target, double pixelRatio, const QImage& numbers)
{
    leds_=int(leds.size()); if(leds_==0) return;
    if(leds_>ledCapacity_) {
        ledCapacity_=leds_+64;
        ledInstances_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::VertexBuffer,quint32(ledCapacity_*sizeof(LedInstance))));
        if(!ledInstances_->create()) { leds_=ledCapacity_=0; return; }
    }
    QVector<LedInstance> data; data.reserve(leds_);
    for(const auto& led:leds) {
        LedInstance item; const double angle=qDegreesToRadians(led.rotation);
        // Never thinner than a pixel: far zoomed out the color must stay visible.
        set(item.place,led.center.x()*pixelRatio,led.center.y()*pixelRatio,std::max(.75,led.half.width()*pixelRatio),std::max(.75,led.half.height()*pixelRatio));
        set(item.form,led.corner*pixelRatio,std::cos(angle),std::sin(angle),0);
        set(item.color,led.color.redF(),led.color.greenF(),led.color.blueF(),1);
        data.append(item);
    }
    updates->updateDynamicBuffer(ledInstances_.get(),0,quint32(leds_*sizeof(LedInstance)),data.constData());
    if(!numbers.isNull() && numbers.cacheKey()!=numbersKey_) {
        if(numbers_->pixelSize()!=numbers.size()) { numbers_->setPixelSize(numbers.size()); numbers_->create(); }
        updates->uploadTexture(numbers_.get(),numbers); numbersKey_=numbers.cacheKey();
    }
    struct { float clip[16]; float size[4]; } view;
    std::copy_n(rhi_->clipSpaceCorrMatrix().constData(),16,view.clip);
    set(view.size,target.width(),target.height(),numbers.isNull() ? 0 : 1,0);
    updates->updateDynamicBuffer(ledView_.get(),0,sizeof(view),&view);
}

void GpuComposer::draw(QRhiCommandBuffer* commands, QSize target)
{
    commands->setGraphicsPipeline(pipeline_.get()); commands->setViewport({0,0,float(target.width()),float(target.height())});
    for(int i=0;i<count_;++i) {
        const QRhiCommandBuffer::DynamicOffset offset(0,quint32(i*stride_));
        commands->setShaderResources(bindings_.get(),1,&offset); commands->draw(3);
    }
    if(leds_==0) return;
    commands->setGraphicsPipeline(ledPipeline_.get()); commands->setShaderResources(ledBindings_.get());
    const QRhiCommandBuffer::VertexInput input(ledInstances_.get(),0);
    commands->setVertexInput(0,1,&input); commands->draw(4,quint32(leds_));
}
