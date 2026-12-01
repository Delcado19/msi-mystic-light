#include "GpuComposer.h"
#include <QFile>
#include <algorithm>
#include <rhi/qrhi.h>

namespace {
struct LayerUniforms { float axes[4], shape[4], motion[4], info[4], stops[17][4], positions[17][4], sites[48][4]; };
QShader shader(const QString& name)
{
    QFile file(":/shaders/"+name+".qsb");
    return file.open(QIODevice::ReadOnly) ? QShader::fromSerialized(file.readAll()) : QShader{};
}
LayerUniforms uniforms(const GpuEffect& effect)
{
    LayerUniforms data{};
    const auto set=[](float (&to)[4],double a,double b,double c,double d) { to[0]=float(a); to[1]=float(b); to[2]=float(c); to[3]=float(d); };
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
    pipeline_.reset(); bindings_.reset(); uniforms_.reset(); target_.reset(); pass_.reset(); texture_.reset();
    rhi_=nullptr; capacity_=0;
}

bool GpuComposer::initialize(QRhi* rhi)
{
    if(rhi_==rhi && pipeline_) return true;
    release(); rhi_=rhi;
    capacity_=64; // the document's layer limit
    stride_=rhi->ubufAligned(sizeof(LayerUniforms));
    texture_.reset(rhi->newTexture(QRhiTexture::RGBA8,LightingDocument::canvasSize(),1,QRhiTexture::RenderTarget|QRhiTexture::UsedAsTransferSource));
    if(!texture_->create()) { release(); return false; }
    target_.reset(rhi->newTextureRenderTarget(QRhiTextureRenderTargetDescription{QRhiColorAttachment(texture_.get())}));
    pass_.reset(target_->newCompatibleRenderPassDescriptor()); target_->setRenderPassDescriptor(pass_.get());
    uniforms_.reset(rhi->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,quint32(stride_*capacity_)));
    bindings_.reset(rhi->newShaderResourceBindings());
    bindings_->setBindings({QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(0,QRhiShaderResourceBinding::FragmentStage,uniforms_.get(),sizeof(LayerUniforms))});
    pipeline_.reset(rhi->newGraphicsPipeline());
    pipeline_->setShaderStages({{QRhiShaderStage::Vertex,shader("effect.vert")},{QRhiShaderStage::Fragment,shader("effect.frag")}});
    QRhiGraphicsPipeline::TargetBlend over; over.enable=true; // premultiplied source over
    over.srcColor=QRhiGraphicsPipeline::One; over.dstColor=QRhiGraphicsPipeline::OneMinusSrcAlpha;
    over.srcAlpha=QRhiGraphicsPipeline::One; over.dstAlpha=QRhiGraphicsPipeline::OneMinusSrcAlpha;
    pipeline_->setTargetBlends({over}); pipeline_->setVertexInputLayout({});
    pipeline_->setShaderResourceBindings(bindings_.get()); pipeline_->setRenderPassDescriptor(pass_.get());
    if(!target_->create() || !uniforms_->create() || !bindings_->create() || !pipeline_->create()) { release(); return false; }
    return true;
}

void GpuComposer::render(QRhiCommandBuffer* commands, const QVector<GpuEffect>& layers, QRhiResourceUpdateBatch* after)
{
    const int count=std::min(int(layers.size()),capacity_);
    auto* updates=rhi_->nextResourceUpdateBatch();
    for(int i=0;i<count;++i) { const auto data=uniforms(layers[i]); updates->updateDynamicBuffer(uniforms_.get(),quint32(i*stride_),sizeof(data),&data); }
    const auto size=LightingDocument::canvasSize();
    commands->beginPass(target_.get(),Qt::transparent,{1.f,0},updates);
    commands->setGraphicsPipeline(pipeline_.get()); commands->setViewport({0,0,float(size.width()),float(size.height())});
    for(int i=0;i<count;++i) {
        const QRhiCommandBuffer::DynamicOffset offset(0,quint32(i*stride_));
        commands->setShaderResources(bindings_.get(),1,&offset); commands->draw(3);
    }
    commands->endPass(after);
}
