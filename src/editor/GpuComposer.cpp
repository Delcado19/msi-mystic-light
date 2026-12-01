#include "GpuComposer.h"
#include <QFile>
#include <algorithm>
#include <rhi/qrhi.h>

namespace {
constexpr int layerLimit=64; // the document's own limit
struct LayerUniforms { float view[4], flip[4], axes[4], shape[4], motion[4], info[4], stops[17][4], positions[17][4], sites[48][4]; };
QShader shader(const QString& name)
{
    QFile file(":/shaders/"+name+".qsb");
    return file.open(QIODevice::ReadOnly) ? QShader::fromSerialized(file.readAll()) : QShader{};
}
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
    pipeline_.reset(); bindings_.reset(); uniforms_.reset(); rhi_=nullptr; count_=0;
}

bool GpuComposer::initialize(QRhi* rhi, QRhiRenderPassDescriptor* pass, int samples)
{
    if(rhi_==rhi && samples_==samples && pipeline_) return true;
    release(); rhi_=rhi; samples_=samples;
    stride_=rhi->ubufAligned(sizeof(LayerUniforms));
    uniforms_.reset(rhi->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,quint32(stride_*(layerLimit+1))));
    bindings_.reset(rhi->newShaderResourceBindings());
    bindings_->setBindings({QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(0,QRhiShaderResourceBinding::FragmentStage,uniforms_.get(),sizeof(LayerUniforms))});
    pipeline_.reset(rhi->newGraphicsPipeline());
    pipeline_->setShaderStages({{QRhiShaderStage::Vertex,shader("effect.vert")},{QRhiShaderStage::Fragment,shader("effect.frag")}});
    QRhiGraphicsPipeline::TargetBlend over; over.enable=true; // premultiplied source over
    over.srcColor=QRhiGraphicsPipeline::One; over.dstColor=QRhiGraphicsPipeline::OneMinusSrcAlpha;
    over.srcAlpha=QRhiGraphicsPipeline::One; over.dstAlpha=QRhiGraphicsPipeline::OneMinusSrcAlpha;
    pipeline_->setTargetBlends({over}); pipeline_->setVertexInputLayout({}); pipeline_->setSampleCount(samples);
    pipeline_->setShaderResourceBindings(bindings_.get()); pipeline_->setRenderPassDescriptor(pass);
    if(!uniforms_->create() || !bindings_->create() || !pipeline_->create()) { release(); return false; }
    return true;
}

void GpuComposer::prepare(QRhiResourceUpdateBatch* updates, const QVector<GpuEffect>& layers, const View& view)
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
    for(const auto& layer:layers.first(std::min(int(layers.size()),layerLimit))) add(uniforms(layer));
}

void GpuComposer::draw(QRhiCommandBuffer* commands, QSize target)
{
    commands->setGraphicsPipeline(pipeline_.get()); commands->setViewport({0,0,float(target.width()),float(target.height())});
    for(int i=0;i<count_;++i) {
        const QRhiCommandBuffer::DynamicOffset offset(0,quint32(i*stride_));
        commands->setShaderResources(bindings_.get(),1,&offset); commands->draw(3);
    }
}
