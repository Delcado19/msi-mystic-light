#include "GpuComposer.h"
#include <QFile>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <QSet>
#include <QtMath>
#include <rhi/qrhi.h>

namespace {
// Sizes of effect.frag.
constexpr int entryLimit=64, maskLimit=16, rasterLimit=16; // glowing layers count as layer pictures
const QSize lightSize(1280,800);
struct EntryUniforms {
    float axes[4], shape[4], motion[4], info[4], layer[4], a[4], b[4], c[4], d[4], noiseFraction[4];
    qint32 noiseBase[4];
    float back[4], frame[4], maskX[4], maskY[4], stops[17][4], positions[5][4], sites[24][4];
};
struct SceneUniforms { float view[4], flip[4], count[4]; EntryUniforms entries[entryLimit]; };
static_assert(sizeof(SceneUniforms)<=65536);
QShader shader(const QString& name)
{
    QFile file(":/shaders/"+name+".qsb");
    return file.open(QIODevice::ReadOnly) ? QShader::fromSerialized(file.readAll()) : QShader{};
}
struct LedInstance { float place[4], form[4], color[4]; };
struct LightInstance { float place[4], color[4], core[4], form[4]; };
void set(float (&to)[4],double a,double b,double c,double d) { to[0]=float(a); to[1]=float(b); to[2]=float(c); to[3]=float(d); }
EntryUniforms uniforms(const GpuEffect& effect, int maskSlot, int rasterSlot) // rasterSlot: of the lights when it glows
{
    EntryUniforms data{};
    const auto color=[](float (&to)[4],QRgb value) { set(to,qRed(value)/255.0,qGreen(value)/255.0,qBlue(value)/255.0,qAlpha(value)/255.0); };
    set(data.axes,effect.cosine,effect.sine,effect.origin.x(),effect.origin.y());
    set(data.shape,effect.extent.width(),effect.extent.height(),effect.phase,effect.repetitions);
    set(data.motion,effect.warp,effect.warpY,effect.warpTime,effect.opacity);
    set(data.info,int(effect.kind),effect.stops.size(),effect.sites.size(),int(effect.operation));
    set(data.layer,effect.blend,maskSlot,effect.maskLinked,effect.clipToFrame);
    set(data.a,effect.width,effect.amplitude,effect.cells,effect.fillOrder);
    set(data.b,effect.detail,effect.height,effect.frequency,effect.contrast);
    set(data.c,effect.patternWarp,effect.wavelength,effect.distance,effect.seed);
    set(data.d,effect.gradientOffset,effect.travelling,effect.phaseAngle,effect.glow);
    for(int i=0;i<4;++i) { data.noiseFraction[i]=float(effect.noiseFraction[i]); data.noiseBase[i]=effect.noiseBase[i]; }
    color(data.back,effect.back); set(data.frame,effect.frameCenter.x(),effect.frameCenter.y(),rasterSlot,effect.hue);
    const auto& m=effect.maskTransform;
    set(data.maskX,m.m11(),m.m21(),m.dx(),0); set(data.maskY,m.m12(),m.m22(),m.dy(),0);
    for(int i=0;i<effect.stops.size();++i) { color(data.stops[i],effect.stops[i]); data.positions[i/4][i%4]=float(effect.positions[i]); }
    for(int i=0;i<effect.sites.size();++i) { data.sites[i/2][i%2*2]=float(effect.sites[i].x()); data.sites[i/2][i%2*2+1]=float(effect.sites[i].y()); }
    return data;
}

QSet<qint64> imageKeys(const QVector<GpuEffect>& steps, QImage GpuEffect::*image)
{
    QSet<qint64> keys;
    for(const auto& step:steps) if(!(step.*image).isNull()) keys.insert((step.*image).cacheKey());
    return keys;
}
// Slot of an image in a texture array, or -1. An image keeps its slot while it is shown, so it is uploaded only once.
int slotOf(const QImage& image, QImage::Format format, QVector<qint64>& slots_, const QSet<qint64>& wanted, QRhiTexture* texture, QRhiResourceUpdateBatch* updates)
{
    if(image.isNull()) return -1;
    if(const auto found=slots_.indexOf(image.cacheKey());found>=0) return int(found);
    for(int i=0;i<slots_.size();++i) if(!wanted.contains(slots_[i])) {
        slots_[i]=image.cacheKey();
        QRhiTextureSubresourceUploadDescription data(image.convertToFormat(format));
        updates->uploadTexture(texture,QRhiTextureUploadDescription({QRhiTextureUploadEntry(i,0,data)}));
        return i;
    }
    return -1;
}

// One layer with its mask, transparency and blending, as composeLighting().
// rasters: layer pictures still allowed; counted before they are drawn, the processor draws the whole frame when they do not fit.
bool appendLayer(QVector<GpuEffect>& result, const LightingState& state, const EffectLayer& layer, double seconds, int& rasters)
{
    if(!layer.visible || layer.transparency==100) return true;
    QVector<GpuEffect> source;
    const bool children=layer.parentId.isNull() && std::any_of(state.layers.cbegin(),state.layers.cend(),[&](const auto& item) { return item.parentId==layer.id; });
    if(!layer.container && layer.effect!=EffectKind::Chase) { // Chase shows on LEDs only
        if(layer.effect!=EffectKind::StaticColor && !isGradient(layer.effect))
            for(int i=layer.trails==0 ? 0 : 6;i>=0;--i) if(seconds-layer.trails*i/6>=0 && --rasters<0) return false;
        auto own=gpuEffect(layer,seconds);
        if(!own) return false;
        source=std::move(*own);
    }
    if(children && source.size()>1) { // trails of the group's own source are one picture below the children
        GpuEffect begin,end; begin.operation=GpuEffect::Operation::Begin; end.operation=GpuEffect::Operation::End;
        source.prepend(begin); source.append(end);
    }
    if(children) for(const auto& child:state.layers) if(child.parentId==layer.id && !appendLayer(source,state,child,seconds,rasters)) return false;
    if(source.isEmpty()) return true;
    if(source.size()>1 || children) {
        GpuEffect begin; begin.operation=GpuEffect::Operation::Begin; result.append(begin);
        GpuEffect end; end.operation=GpuEffect::Operation::End; source.append(end);
    }
    auto& last=source.last();
    if(source.size()>1) { last.warp=layer.warp; last.warpY=layer.warpY; last.warpTime=seconds-std::floor(seconds); } // of a linked mask
    last.opacity*=(100-layer.transparency)/100.0; last.blend=int(layer.blend);
    if(layer.maskEnabled && !whiteMask(layer.mask)) {
        last.mask=layer.mask; last.maskLinked=layer.maskLinked;
        if(layer.maskLinked) {
            const auto transform=linkedMaskTransform(layer,seconds);
            if(!transform) return false;
            last.maskTransform=*transform;
        }
    }
    result+=source;
    return true;
}
}

std::optional<QVector<GpuEffect>> gpuLayers(const LightingState& state, double seconds)
{
    QVector<GpuEffect> result; int rasters=rasterLimit;
    for(const auto& layer:state.layers) if(layer.parentId.isNull() && !appendLayer(result,state,layer,seconds,rasters)) return {};
    if(result.size()>entryLimit || imageKeys(result,&GpuEffect::mask).size()>maskLimit || imageKeys(result,&GpuEffect::raster).size()>rasterLimit) return {};
    return result;
}

GpuComposer::GpuComposer() = default;
GpuComposer::~GpuComposer() = default;

void GpuComposer::release()
{
    ledPipeline_.reset(); ledBindings_.reset(); ledInstances_.reset(); ledView_.reset();
    lightPipeline_.reset(); lightBindings_.reset(); lightInstances_.reset(); lightView_.reset(); lightTargets_.clear(); lightPass_.reset();
    pipeline_.reset(); bindings_.reset(); uniforms_.reset(); sampler_.reset(); maskSampler_.reset(); rasterSampler_.reset();
    picture_.reset(); numbers_.reset(); masks_.reset(); rasters_.reset(); lights_.reset(); lightRanges_.clear(); lightCapacity_=0;
    rhi_=nullptr; leds_=ledCapacity_=0; numbersKey_=0; maskKeys_.clear(); rasterKeys_.clear();
}

bool GpuComposer::initialize(QRhi* rhi, QRhiRenderPassDescriptor* pass, int samples)
{
    if(rhi_==rhi && samples_==samples && pipeline_) return true;
    release(); rhi_=rhi; samples_=samples;
    if(rhi->resourceLimit(QRhi::MaxUniformBufferRange)<int(sizeof(SceneUniforms)) || !rhi->isTextureFormatSupported(QRhiTexture::RGBA16F,QRhiTexture::RenderTarget)) { release(); return false; }
    uniforms_.reset(rhi->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,sizeof(SceneUniforms)));
    picture_.reset(rhi->newTexture(QRhiTexture::RGBA8,LightingDocument::canvasSize()));
    numbers_.reset(rhi->newTexture(QRhiTexture::R8,{1,1}));
    // Hard pixels, as QPainter shows the raster; the number mask has the size of the target.
    sampler_.reset(rhi->newSampler(QRhiSampler::Nearest,QRhiSampler::Nearest,QRhiSampler::None,QRhiSampler::ClampToEdge,QRhiSampler::ClampToEdge));
    masks_.reset(rhi->newTextureArray(QRhiTexture::R8,maskLimit,LightingDocument::canvasSize())); maskKeys_.fill(0,maskLimit);
    maskSampler_.reset(rhi->newSampler(QRhiSampler::Linear,QRhiSampler::Linear,QRhiSampler::None,QRhiSampler::Repeat,QRhiSampler::Repeat)); // linked masks wrap
    rasters_.reset(rhi->newTextureArray(QRhiTexture::RGBA8,rasterLimit,LightingDocument::canvasSize())); rasterKeys_.fill(0,rasterLimit);
    rasterSampler_.reset(rhi->newSampler(QRhiSampler::Linear,QRhiSampler::Linear,QRhiSampler::None,QRhiSampler::ClampToEdge,QRhiSampler::ClampToEdge)); // warp reads between pixels
    if(!rasters_->create() || !rasterSampler_->create() || !masks_->create() || !maskSampler_->create() || !picture_->create() || !numbers_->create() || !sampler_->create()) { release(); return false; }
    lights_.reset(rhi->newTextureArray(QRhiTexture::RGBA16F,2,{1,1},1,QRhiTexture::RenderTarget)); // grows with the first glowing layer
    if(!resizeLights(2,{1,1})) { release(); return false; }
    bindings_.reset(rhi->newShaderResourceBindings());
    bindings_->setBindings({QRhiShaderResourceBinding::uniformBuffer(0,QRhiShaderResourceBinding::FragmentStage,uniforms_.get()),
        QRhiShaderResourceBinding::sampledTexture(1,QRhiShaderResourceBinding::FragmentStage,picture_.get(),sampler_.get()),
        QRhiShaderResourceBinding::sampledTexture(2,QRhiShaderResourceBinding::FragmentStage,masks_.get(),maskSampler_.get()),
        QRhiShaderResourceBinding::sampledTexture(3,QRhiShaderResourceBinding::FragmentStage,rasters_.get(),rasterSampler_.get()),
        QRhiShaderResourceBinding::sampledTexture(4,QRhiShaderResourceBinding::FragmentStage,lights_.get(),rasterSampler_.get())});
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
    lightView_.reset(rhi->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,80));
    lightBindings_.reset(rhi->newShaderResourceBindings());
    lightBindings_->setBindings({QRhiShaderResourceBinding::uniformBuffer(0,QRhiShaderResourceBinding::VertexStage,lightView_.get())});
    lightPipeline_.reset(rhi->newGraphicsPipeline()); lightPipeline_->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    lightPipeline_->setShaderStages({{QRhiShaderStage::Vertex,shader("light.vert")},{QRhiShaderStage::Fragment,shader("light.frag")}});
    QRhiVertexInputLayout lightLayout; lightLayout.setBindings({{sizeof(LightInstance),QRhiVertexInputBinding::PerInstance}});
    lightLayout.setAttributes({{0,0,QRhiVertexInputAttribute::Float4,0},{0,1,QRhiVertexInputAttribute::Float4,16},{0,2,QRhiVertexInputAttribute::Float4,32},{0,3,QRhiVertexInputAttribute::Float4,48}});
    QRhiGraphicsPipeline::TargetBlend add; add.enable=true;
    add.srcColor=add.dstColor=add.srcAlpha=add.dstAlpha=QRhiGraphicsPipeline::One;
    lightPipeline_->setVertexInputLayout(lightLayout); lightPipeline_->setTargetBlends({add});
    lightPipeline_->setShaderResourceBindings(lightBindings_.get()); lightPipeline_->setRenderPassDescriptor(lightPass_.get());
    if(!lightView_->create() || !lightBindings_->create() || !lightPipeline_->create()) { release(); return false; }
    if(!uniforms_->create() || !bindings_->create() || !pipeline_->create() ||
        !ledView_->create() || !ledBindings_->create() || !ledPipeline_->create()) { release(); return false; }
    return true;
}

bool GpuComposer::resizeLights(int layers, QSize size)
{
    lightTargets_.clear();
    lights_->setArraySize(layers); lights_->setPixelSize(size);
    if(!lights_->create()) return false;
    for(int i=0;i<layers;++i) {
        QRhiColorAttachment attachment(lights_.get()); attachment.setLayer(i);
        std::unique_ptr<QRhiTextureRenderTarget> target(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription{attachment}));
        if(!lightPass_) lightPass_.reset(target->newCompatibleRenderPassDescriptor());
        target->setRenderPassDescriptor(lightPass_.get());
        if(!target->create()) { lightTargets_.clear(); return false; }
        lightTargets_.push_back(std::move(target));
    }
    return true;
}

bool GpuComposer::prepare(QRhiResourceUpdateBatch* updates, const QVector<GpuEffect>& layers, const View& view, const QImage& picture)
{
    auto scene=std::make_unique<SceneUniforms>();
    set(scene->view,view.origin.x(),view.origin.y(),view.scale.width(),view.scale.height());
    set(scene->flip,view.flipHeight,view.tile,view.checkerboard,!picture.isNull());
    int count=0; QVector<LightInstance> instances; lightRanges_.clear();
    if(!picture.isNull()) updates->uploadTexture(picture_.get(),picture.convertToFormat(QImage::Format_RGBA8888_Premultiplied));
    else {
        const auto masks=imageKeys(layers,&GpuEffect::mask),rasters=imageKeys(layers,&GpuEffect::raster);
        for(const auto& step:layers.first(std::min(int(layers.size()),entryLimit))) {
            int slot=slotOf(step.raster,QImage::Format_RGBA8888_Premultiplied,rasterKeys_,rasters,rasters_.get(),updates);
            if(step.glow) {
                slot=int(lightRanges_.size()); lightRanges_.append({quint32(instances.size()),quint32(step.lights.size())});
                for(const auto& p:step.lights) {
                    LightInstance item; set(item.place,p.x,p.y,p.dx,p.dy); set(item.color,p.color[0],p.color[1],p.color[2],p.halo);
                    set(item.core,p.core[0],p.core[1],p.core[2],p.spot); set(item.form,p.fade,p.reach,0,0);
                    instances.append(item);
                }
            }
            scene->entries[count++]=uniforms(step,slotOf(step.mask,QImage::Format_Grayscale8,maskKeys_,masks,masks_.get(),updates),slot);
        }
    }
    set(scene->count,count,0,0,0);
    updates->updateDynamicBuffer(uniforms_.get(),0,quint32(offsetof(SceneUniforms,entries)+count*sizeof(EntryUniforms)),scene.get());
    if(lightRanges_.isEmpty()) return true;
    // A failed resizeLights leaves no targets but keeps the texture size: rebuild then too (CodeRabbit 2026-12-02).
    if((lights_->pixelSize()!=lightSize || lights_->arraySize()<lightRanges_.size() || qsizetype(lightTargets_.size())<lightRanges_.size()) && !resizeLights(std::max(2,int(lightRanges_.size())),lightSize)) { lightRanges_.clear(); return false; }
    if(instances.size()>lightCapacity_) {
        lightCapacity_=int(instances.size())+64;
        lightInstances_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::VertexBuffer,quint32(lightCapacity_*sizeof(LightInstance))));
        if(!lightInstances_->create()) { lightCapacity_=0; lightRanges_.clear(); return false; }
    }
    if(!instances.isEmpty()) updates->updateDynamicBuffer(lightInstances_.get(),0,quint32(instances.size()*sizeof(LightInstance)),instances.constData());
    struct { float clip[16]; float up[4]; } view2;
    std::copy_n(rhi_->clipSpaceCorrMatrix().constData(),16,view2.clip);
    // The texture is read with its first row at the top, also where rendering puts the first row at the bottom.
    set(view2.up,rhi_->isYUpInFramebuffer() ? 1 : -1,0,0,0);
    updates->updateDynamicBuffer(lightView_.get(),0,sizeof(view2),&view2);
    return true;
}

void GpuComposer::drawLights(QRhiCommandBuffer* commands, QRhiResourceUpdateBatch*& updates)
{
    for(int slot=0;slot<lightRanges_.size();++slot) {
        commands->beginPass(lightTargets_[size_t(slot)].get(),QColor(0,0,0,0),{1.f,0},updates); updates=nullptr;
        const auto range=lightRanges_[slot];
        if(range.count>0) {
            commands->setGraphicsPipeline(lightPipeline_.get()); commands->setViewport({0,0,float(lightSize.width()),float(lightSize.height())});
            commands->setShaderResources(lightBindings_.get());
            const QRhiCommandBuffer::VertexInput input(lightInstances_.get(),quint32(range.first*sizeof(LightInstance)));
            commands->setVertexInput(0,1,&input); commands->draw(4,range.count);
        }
        commands->endPass();
    }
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
        if(numbers_->pixelSize()!=numbers.size()) { numbers_->setPixelSize(numbers.size());
            // Without the memory for it: no numbers, but a valid texture to bind.
            if(!numbers_->create()) { numbers_->setPixelSize({1,1}); numbers_->create(); numbersKey_=0; }
        }
        if(numbers_->pixelSize()==numbers.size()) { updates->uploadTexture(numbers_.get(),numbers); numbersKey_=numbers.cacheKey(); }
    }
    struct { float clip[16]; float size[4]; } view;
    std::copy_n(rhi_->clipSpaceCorrMatrix().constData(),16,view.clip);
    set(view.size,target.width(),target.height(),numbers.isNull() || numbers_->pixelSize()!=numbers.size() ? 0 : 1,0);
    updates->updateDynamicBuffer(ledView_.get(),0,sizeof(view),&view);
}

void GpuComposer::draw(QRhiCommandBuffer* commands, QSize target)
{
    commands->setGraphicsPipeline(pipeline_.get()); commands->setViewport({0,0,float(target.width()),float(target.height())});
    commands->setShaderResources(bindings_.get()); commands->draw(3);
    if(leds_==0) return;
    commands->setGraphicsPipeline(ledPipeline_.get()); commands->setShaderResources(ledBindings_.get());
    const QRhiCommandBuffer::VertexInput input(ledInstances_.get(),0);
    commands->setVertexInput(0,1,&input); commands->draw(4,quint32(leds_));
}
