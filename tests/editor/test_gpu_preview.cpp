#include "../OffscreenTestPlatform.h"
#include "editor/GpuComposer.h"
#include <QtTest>
#include <cmath>
#include <functional>
#include <memory>
#include <rhi/qrhi.h>
#ifdef Q_OS_WIN
#include <rhi/qrhi_platform.h>
#endif

// Compares the GPU preview with the CPU renderer, pixel by pixel. Uses WARP, Direct3D's software device: no graphics card needed.
class GpuPreviewTest : public QObject {
    Q_OBJECT
    std::unique_ptr<QRhi> rhi_;
    GpuComposer composer_;
    std::unique_ptr<QRhiTexture> texture_;
    std::unique_ptr<QRhiTextureRenderTarget> target_;
    std::unique_ptr<QRhiRenderPassDescriptor> pass_;
    static EffectLayer layer(EffectKind kind)
    {
        auto result=LightingDocument::effectDefaults(kind); result.center={320,200}; result.extent={640,400};
        result.mask=QImage(LightingDocument::canvasSize(),QImage::Format_Grayscale8); result.mask.fill(255);
        result.gradientColors={QColor("#ff2010"),QColor("#10ff40"),QColor("#2040ff")};
        return result;
    }
    static GpuComposer::View plain() { GpuComposer::View view; view.checkerboard=false; return view; }
    static LightingState state(const QVector<EffectLayer>& layers) { LightingState result; result.layers=layers; return result; }
    QImage gpu(const QVector<GpuEffect>& layers,const GpuComposer::View& view)
    {
        QRhiCommandBuffer* commands=nullptr; QRhiReadbackResult read;
        rhi_->beginOffscreenFrame(&commands);
        auto* updates=rhi_->nextResourceUpdateBatch(); composer_.prepare(updates,layers,view);
        commands->beginPass(target_.get(),Qt::transparent,{1.f,0},updates); composer_.draw(commands,{640,400});
        auto* after=rhi_->nextResourceUpdateBatch(); after->readBackTexture({texture_.get()},&read);
        commands->endPass(after); rhi_->endOffscreenFrame();
        return QImage(reinterpret_cast<const uchar*>(read.data.constData()),640,400,QImage::Format_RGBA8888_Premultiplied)
            .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
private slots:
    void initTestCase()
    {
#ifdef Q_OS_WIN
        QRhiD3D11InitParams params; rhi_.reset(QRhi::create(QRhi::D3D11,&params,QRhi::PreferSoftwareRenderer));
#endif
        if(!rhi_) QSKIP("no software QRhi device on this system");
        qInfo("device: %s",rhi_->driverInfo().deviceName.constData());
        texture_.reset(rhi_->newTexture(QRhiTexture::RGBA8,{640,400},1,QRhiTexture::RenderTarget|QRhiTexture::UsedAsTransferSource));
        QVERIFY(texture_->create());
        target_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription{QRhiColorAttachment(texture_.get())}));
        pass_.reset(target_->newCompatibleRenderPassDescriptor()); target_->setRenderPassDescriptor(pass_.get()); QVERIFY(target_->create());
        QVERIFY(composer_.initialize(rhi_.get(),pass_.get(),1));
    }
    void cleanupTestCase() { composer_.release(); target_.reset(); pass_.reset(); texture_.reset(); rhi_.reset(); }
    void matchesCpu_data()
    {
        QTest::addColumn<QVector<EffectLayer>>("layers"); QTest::addColumn<double>("seconds");
        for(const auto kind:{EffectKind::Pinwheel,EffectKind::LavaLamp}) {
            const auto add=[&](const char* name,double seconds,const std::function<void(EffectLayer&)>& change) {
                auto item=layer(kind); change(item);
                QTest::newRow(qPrintable(effectDefinition(kind).id+" "+name))<<QVector<EffectLayer>{item}<<seconds;
            };
            add("plain",1.3,[](auto&){});
            add("rotated, offset, negative speed",7.7,[](auto& l){l.rotation=33;l.center={120,310};l.extent={300,210};l.patternSpeed=-.7;l.repetitions=7;});
            add("spin, zoom, drift across the edge",41.2,[kind](auto& l){l.spin=25;l.zoom=40;const bool wraps=kind==EffectKind::Pinwheel;l.driftX=wraps ? 90 : 3;l.driftY=wraps ? -70 : -2;});
            add("stop positions, translucent",2.2,[](auto& l){l.gradientColors={QColor(255,0,0,90),QColor(0,255,0,255),QColor(0,0,255,30),QColor(255,255,0,200)};l.gradientPositions={.1,.2,.7,.95};});
            add("color animation and intensity",3.35,[](auto& l){l.cycleRate=.4;l.hueShift=50;l.pulse=.8;l.breathe=.3;});
            add("warp",5.45,[](auto& l){l.warp=37;l.warpY=21;});
            add("late",85999.37,[kind](auto& l){l.patternSpeed=3.3;l.spin=77;if(kind==EffectKind::Pinwheel)l.driftX=113;l.warp=20;});
        }
        auto below=layer(EffectKind::LavaLamp),above=layer(EffectKind::Pinwheel),hidden=layer(EffectKind::Plasma);
        above.transparency=45; above.warp=15; above.pulse=.5; hidden.visible=false;
        QTest::newRow("two layers, hidden CPU layer")<<QVector<EffectLayer>{below,hidden,above}<<9.1;
        auto third=layer(EffectKind::LavaLamp); third.transparency=70; third.patternSeed=99; third.patternSites=48;
        QTest::newRow("three layers")<<QVector<EffectLayer>{below,above,third}<<12.6;
        QTest::newRow("no layer")<<QVector<EffectLayer>{}<<1.0;
    }
    void matchesCpu()
    {
        QFETCH(QVector<EffectLayer>,layers); QFETCH(double,seconds);
        const auto document=state(layers);
        const auto prepared=gpuLayers(document,seconds); QVERIFY(prepared.has_value());
        const auto expected=LightingDocument::render(document,seconds),actual=gpu(*prepared,plain());
        QSet<QRgb> colors; for(int x=0;x<640;x+=7) colors.insert(expected.pixel(x,(x*3)%400));
        if(!layers.isEmpty()) QVERIFY2(colors.size()>5,"the picture is uniform, the comparison would prove nothing");
        // Very similar is enough (owner decision 2026-12-01); this catches a wrong direction, palette, position or clock.
        // Single pixels at hard color edges may differ more.
        constexpr int allowed=8,strays=256;
        int worst=0,over=0;
        for(int y=0;y<400;++y) for(int x=0;x<640;++x) {
            const auto p=reinterpret_cast<const QRgb*>(expected.constScanLine(y))[x],q=reinterpret_cast<const QRgb*>(actual.constScanLine(y))[x];
            const int difference=std::max({std::abs(qRed(p)-qRed(q)),std::abs(qGreen(p)-qGreen(q)),std::abs(qBlue(p)-qBlue(q)),std::abs(qAlpha(p)-qAlpha(q))});
            worst=std::max(worst,difference); over+=difference>allowed;
        }
        qInfo("worst difference %d of 255, pixels above %d: %d of 256000",worst,allowed,over);
        QVERIFY2(over<=strays,qPrintable(QString("worst %1, %2 pixels above %3").arg(worst).arg(over).arg(allowed)));
    }
    void followsTheView()
    {
        // Zoomed in twice and moved: a target pixel shows the canvas point under it, and the checkerboard fills the canvas only.
        const auto document=state({layer(EffectKind::LavaLamp)}); const auto layers=*gpuLayers(document,2);
        const auto expected=LightingDocument::render(document,2);
        GpuComposer::View view=plain(); view.origin={-100,-60}; view.scale={2,2};
        const auto zoomed=gpu(layers,view); int over=0;
        for(int y=2;y<398;y+=3) for(int x=2;x<638;x+=3) {
            const auto p=zoomed.pixelColor(x,y),q=expected.pixelColor((x+100)/2,(y+60)/2);
            over+=std::abs(p.red()-q.red())>12 || std::abs(p.green()-q.green())>12 || std::abs(p.blue()-q.blue())>12;
        }
        QVERIFY2(over<300,qPrintable(QString::number(over)));
        GpuComposer::View board; board.origin={100,50}; board.scale={.5,.5};
        const auto empty=gpu({},board);
        QCOMPARE(empty.pixelColor(10,10).alpha(),0); QCOMPARE(empty.pixelColor(430,60).alpha(),0);
        QCOMPARE(empty.pixelColor(101,51),QColor("#35383d")); QCOMPARE(empty.pixelColor(109,51),QColor("#484b50"));
    }
    void fallsBackToCpu()
    {
        const auto refused=[](const std::function<void(EffectLayer&)>& change) {
            auto changed=layer(EffectKind::Pinwheel); change(changed);
            return !gpuLayers(state({layer(EffectKind::LavaLamp),changed}),1).has_value();
        };
        QVERIFY(!refused([](auto&){}));
        QVERIFY(refused([](auto& l){l.effect=EffectKind::Plasma;}));
        QVERIFY(refused([](auto& l){l.trails=1;}));
        QVERIFY(refused([](auto& l){l.clipToFrame=true;}));
        QVERIFY(refused([](auto& l){l.blend=LayerBlend::Screen;}));
        QVERIFY(refused([](auto& l){l.mask.fill(100);}));
        QVERIFY(!refused([](auto& l){l.mask.fill(100);l.maskEnabled=false;}));
        QVERIFY(refused([](auto& l){l.container=true;}));
        QVERIFY(refused([](auto& l){l.parentId=QUuid::createUuid();}));
        QVERIFY(!refused([](auto& l){l.effect=EffectKind::Plasma;l.visible=false;}));
    }
};
QTEST_MAIN(GpuPreviewTest)
#include "test_gpu_preview.moc"
