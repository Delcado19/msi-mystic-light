#include "../OffscreenTestPlatform.h"
#include "editor/GpuComposer.h"
#include "editor/LightingCanvas.h"
#include "editor/PerformanceReadout.h"
#include <QPainter>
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
    QImage gpu(const QVector<GpuEffect>& layers,const GpuComposer::View& view,const QImage& picture={},const QVector<GpuLed>& leds={},const QImage& numbers={})
    {
        QRhiCommandBuffer* commands=nullptr; QRhiReadbackResult read;
        rhi_->beginOffscreenFrame(&commands);
        auto* updates=rhi_->nextResourceUpdateBatch(); if(!composer_.prepare(updates,layers,view,picture)) qFatal("no memory");  composer_.prepareLeds(updates,leds,{640,400},1,numbers);
        composer_.drawLights(commands,updates);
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
        QRhiD3D11InitParams params; // GPU_TEST_HARDWARE=1 uses a real card, QT_D3D_ADAPTER_INDEX selects which one.
        rhi_.reset(QRhi::create(QRhi::D3D11,&params,qEnvironmentVariableIsSet("GPU_TEST_HARDWARE") ? QRhi::Flags{} : QRhi::PreferSoftwareRenderer));
#endif
        if(!rhi_) QSKIP("no software QRhi device on this system");
        qInfo("device: %s",rhi_->driverInfo().deviceName.constData());
        texture_.reset(rhi_->newTexture(QRhiTexture::RGBA8,{640,400},1,QRhiTexture::RenderTarget|QRhiTexture::UsedAsTransferSource));
        QVERIFY(texture_->create());
        target_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription{QRhiColorAttachment(texture_.get())}));
        pass_.reset(target_->newCompatibleRenderPassDescriptor()); target_->setRenderPassDescriptor(pass_.get()); QVERIFY(target_->create());
        QElapsedTimer timer; timer.start(); QVERIFY(composer_.initialize(rhi_.get(),pass_.get(),1)); qInfo("shaders ready after %lld ms",timer.elapsed());
    }
    void cleanupTestCase() { composer_.release(); target_.reset(); pass_.reset(); texture_.reset(); rhi_.reset(); }
    void matchesCpu_data()
    {
        QTest::addColumn<QVector<EffectLayer>>("layers"); QTest::addColumn<double>("seconds");
        QVector<EffectKind> kinds{EffectKind::StaticColor};
        for(const auto& definition:effectDefinitions()) if(isGradient(definition.kind)) kinds.append(definition.kind);
        for(const auto kind:kinds) {
            const auto add=[&](const char* name,double seconds,const std::function<void(EffectLayer&)>& change) {
                auto item=layer(kind); change(item);
                QTest::newRow(qPrintable(effectDefinition(kind).id+" "+name))<<QVector<EffectLayer>{item}<<seconds;
            };
            add("plain",1.3,[](auto&){});
            add("rotated, offset, negative speed",7.7,[](auto& l){l.rotation=33;l.center={120,310};l.extent={300,210};l.patternSpeed=-.7;l.repetitions=7;});
            add("spin, zoom, drift across the edge",42.1,[kind](auto& l){l.spin=25;l.zoom=40;const bool wraps=kind==EffectKind::Pinwheel || kind==EffectKind::Spiral || kind==EffectKind::ConicalGradient || kind==EffectKind::LinearGradient || kind==EffectKind::Stripes || kind==EffectKind::Waves;l.driftX=wraps ? 90 : .5;l.driftY=wraps ? -70 : -.5;});
            add("stop positions, translucent",2.2,[](auto& l){l.gradientColors={QColor(255,0,0,90),QColor(0,255,0,255),QColor(0,0,255,30),QColor(255,255,0,200)};l.gradientPositions={.1,.2,.7,.95};});
            add("color animation and intensity",3.35,[](auto& l){l.cycleRate=.4;l.hueShift=50;l.pulse=.8;l.breathe=.3;});
            add("warp",5.45,[](auto& l){l.warp=37;l.warpY=21;});
            add("late",85999.37,[kind](auto& l){l.patternSpeed=3.3;l.spin=77;if(kind==EffectKind::Pinwheel || kind==EffectKind::LinearGradient || kind==EffectKind::Stripes)l.driftX=113;l.warp=20;});
        }
        const auto row=[&](const char* name,QVector<EffectLayer> layers,double seconds) { QTest::newRow(name)<<layers<<seconds; };
        for(const auto blend:{LayerBlend::Normal,LayerBlend::Multiply,LayerBlend::Screen,LayerBlend::Overlay}) {
            auto a=layer(EffectKind::Waves),b=layer(EffectKind::Plasma); a.gradientColors={QColor(255,40,0,120),QColor(0,90,255,255)}; b.blend=blend; b.transparency=20;
            row(qPrintable(QString("blend %1").arg(int(blend))),{a,b},2.6);
        }
        auto painted=layer(EffectKind::Plasma); for(int y=0;y<400;++y) for(int x=0;x<640;++x) painted.mask.scanLine(y)[x]=uchar(127+120*std::sin(x*.02)*std::cos(y*.03));
        row("painted mask",{layer(EffectKind::Waves),painted},1.2);
        painted.maskLinked=true; painted.spin=20; painted.zoom=20; painted.extent={300,260}; row("linked mask",{layer(EffectKind::Waves),painted},4.4);
        painted.warp=25; painted.warpY=12; row("linked mask with warp",{layer(EffectKind::Waves),painted},4.4);
        painted.trails=.6; painted.transparency=30; row("linked mask, trails, transparency",{layer(EffectKind::Waves),painted},4.4);
        auto trail=layer(EffectKind::Visor); trail.trails=1.5; trail.gradientColors={QColor(255,0,0,200),QColor(0,0,255,20)}; row("trails",{layer(EffectKind::Spiral),trail},5.1);
        row("trails near zero",{trail},.4);
        auto clipped=layer(EffectKind::Plasma); clipped.clipToFrame=true; clipped.extent={300,200}; clipped.rotation=25; row("clip to frame",{layer(EffectKind::Waves),clipped},2);
        auto group=layer(EffectKind::Ripples); group.transparency=35; group.blend=LayerBlend::Screen; group.trails=.5; group.mask=painted.mask;
        auto child=layer(EffectKind::Visor); child.parentId=group.id; child.trails=.8; child.blend=LayerBlend::Overlay; child.gradientColors={QColor(255,255,0,180),QColor(0,0,0,0)};
        row("group with trails, mask and blending",{layer(EffectKind::Waves),group,child},3.3);
        auto folder=layer(EffectKind::Paint); folder.container=true; folder.transparency=20; auto inside=layer(EffectKind::Kaleidoscope); inside.parentId=folder.id; inside.transparency=40;
        row("folder",{layer(EffectKind::Waves),folder,inside},3.3);
        auto cells=layer(EffectKind::PixelFill); cells.fillOrder=2; cells.patternCells=9; row("spiral fill",{cells},2.2); cells.fillOrder=1; row("snake fill",{cells},2.2);
        for(int metric=0;metric<3;++metric) { auto v=layer(EffectKind::Voronoi); v.patternDistance=metric; v.patternSites=48; row(qPrintable(QString("voronoi distance %1").arg(metric)),{v},2.2); }
        // Sources the processor draws, with everything the GPU adds to them.
        QImage photo(300,200,QImage::Format_ARGB32); for(int y=0;y<200;++y) for(int x=0;x<300;++x) photo.setPixel(x,y,qRgba(x*255/299,y*255/199,(x+y)/2,255-y/2));
        QImage strokes(640,400,QImage::Format_ARGB32_Premultiplied); strokes.fill(Qt::transparent);
        { QPainter painter(&strokes); painter.setRenderHint(QPainter::Antialiasing); painter.setPen(QPen(QColor(255,160,0,180),30)); painter.drawLine(80,60,560,330); }
        for(const auto& definition:effectDefinitions()) {
            const auto kind=definition.kind; if(isGradient(kind) || kind==EffectKind::StaticColor || kind==EffectKind::Chase) continue;
            const auto add=[&](const char* name,const std::function<void(EffectLayer&)>& change) {
                auto item=layer(kind); item.extent={300,240}; item.particleSize=8;
                if(kind==EffectKind::Image) item.image=photo;
                if(kind==EffectKind::Paint) item.image=strokes;
                change(item); row(qPrintable(definition.id+" "+name),{layer(EffectKind::Waves),item},kind==EffectKind::Lightning ? .2 : 2.6);
            };
            add("plain",[](auto&){});
            add("rotated across the edge",[](auto& l){l.center={40,390};l.rotation=25;l.driftX=11;});
            add("warp and intensity",[](auto& l){l.warp=24;l.warpY=13;l.pulse=.7;l.breathe=.3;l.transparency=20;l.blend=LayerBlend::Screen;});
            add("linked mask with warp",[&](auto& l){l.mask=painted.mask;l.maskLinked=true;l.spin=20;l.warp=18;});
            add("trails",[](auto& l){l.trails=1.2;l.spin=40;});
            if(canClipToFrame(kind)) { add("limited to frame",[](auto& l){l.clipToFrame=true;l.rotation=30;}); add("limited to frame across the edge",[](auto& l){l.clipToFrame=true;l.center={40,390};l.rotation=25;}); }
            if(canGlow(kind)) add("limited glow",[](auto& l){l.clipToFrame=true;l.rotation=-20;l.particleGlow=newParticleGlow;});
            if(kind==EffectKind::Starfield) { add("spiral",[](auto& l){l.particleSpiral=90;l.rotation=30;}); add("spiral glow",[](auto& l){l.particleSpiral=-60;l.particleGlow=newParticleGlow;}); }
            if(canGlow(kind)) { add("glow",[](auto& l){l.particleGlow=newParticleGlow;}); add("glow across the edge",[](auto& l){l.particleGlow=10;l.center={40,390};l.rotation=25;l.warp=12;}); }
            add("color animation",[](auto& l){l.cycleRate=.4;l.hueShift=70;});
        }
        auto wrapped=layer(EffectKind::Plasma); wrapped.clipToFrame=true; wrapped.center={5,5}; wrapped.extent={300,200}; row("clip to frame across the edge",{layer(EffectKind::Waves),wrapped},2);
        auto far=layer(EffectKind::Plasma); far.driftX=500; row("drift beyond float precision",{layer(EffectKind::Waves),far},1000);
        auto below=layer(EffectKind::LavaLamp),above=layer(EffectKind::Pinwheel),hidden=layer(EffectKind::Star);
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
        QSet<QRgb> colors; for(int y=0;y<400;y+=4) for(int x=0;x<640;x+=4) colors.insert(expected.pixel(x,y));
        if(!layers.isEmpty() && layers.first().effect!=EffectKind::StaticColor) QVERIFY2(colors.size()>=2,"the picture is uniform, the comparison would prove nothing");
        // Very similar is enough (owner decision 2026-12-01); this catches a wrong direction, palette, position or clock.
        // Single pixels at hard color edges may differ more.
        constexpr int allowed=8,strays=256;
        int worst=0,over=0;
        for(int y=0;y<400;++y) for(int x=0;x<640;++x) {
            // A sharper edge may lie beside the CPU's, so the range of the direct neighbours counts; a shift by one pixel passes, followsTheView() checks places.
            const auto q=reinterpret_cast<const QRgb*>(actual.constScanLine(y))[x];
            int low[4]{255,255,255,255},high[4]{};
            for(int py=std::max(0,y-1);py<=std::min(399,y+1);++py) for(int px=std::max(0,x-1);px<=std::min(639,x+1);++px) {
                const auto p=reinterpret_cast<const QRgb*>(expected.constScanLine(py))[px]; const int value[4]{qRed(p),qGreen(p),qBlue(p),qAlpha(p)};
                for(int c=0;c<4;++c) { low[c]=std::min(low[c],value[c]); high[c]=std::max(high[c],value[c]); }
            }
            const int value[4]{qRed(q),qGreen(q),qBlue(q),qAlpha(q)}; int difference=0;
            for(int c=0;c<4;++c) difference=std::max({difference,low[c]-value[c],value[c]-high[c]});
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
    void picture()
    {
        // A whole picture from the processor is shown as it is.
        const auto frame=LightingDocument::render(state({layer(EffectKind::Plasma),layer(EffectKind::Star)}),2);
        const auto shown=gpu({},plain(),frame); int worst=0;
        for(int y=0;y<400;++y) for(int x=0;x<640;++x) {
            const auto p=frame.pixel(x,y),q=shown.pixel(x,y);
            worst=std::max({worst,std::abs(qRed(p)-qRed(q)),std::abs(qGreen(p)-qGreen(q)),std::abs(qBlue(p)-qBlue(q))});
        }
        QVERIFY2(worst<=1,qPrintable(QString::number(worst)));
    }
    void leds()
    {
        QImage numbers(640,400,QImage::Format_Alpha8); numbers.fill(0);
        for(int y=98;y<102;++y) for(int x=98;x<102;++x) { numbers.scanLine(y)[x]=255; numbers.scanLine(y)[x+100]=255; }
        const auto image=gpu({},plain(),{},{{{100,100},{10,10},10,0,QColor("#101010")},{{200,100},{10,10},10,0,QColor("#ffff80")},
            {{300,200},{30,5},1,90,QColor("#00ff00")},{{400,300},{.1,.1},.1,0,QColor("#ff0000")}},numbers);
        QCOMPARE(image.pixelColor(100,100),QColor("#f4f8ff")); // light number on a dark LED
        QCOMPARE(image.pixelColor(200,100),QColor("#0b1220")); // dark number on a bright one
        QCOMPARE(image.pixelColor(106,100),QColor("#101010")); QCOMPARE(image.pixelColor(206,100),QColor("#ffff80"));
        QCOMPARE(image.pixelColor(109,109).alpha(),0); // a circle, no square
        QCOMPARE(image.pixelColor(300,225),QColor("#00ff00")); QCOMPARE(image.pixelColor(325,200).alpha(),0); // a key, turned
        QVERIFY(image.pixelColor(399,299).alpha()+image.pixelColor(400,300).alpha()+image.pixelColor(399,300).alpha()>100); // tiny stays visible
    }
    void loosePartColors()
    {
        // Parts on no connector need no picture any more; same colors as sampling one.
        ComponentCatalog parts; for(const auto& definition:loadComponentCatalog(TEST_COMPONENT_DIR)) parts.insert(definition.id,definition);
        LightingDocument document(parts);
        document.addLayer(EffectKind::Pinwheel); document.addLayer(EffectKind::Star); document.addLayer(EffectKind::Chase);
        for(int i=0;i<3;++i) document.addComponent("generic.fan.12");
        document.edit("place",[](auto& s){double x=100;for(auto& p:s.placements){p.origin={x,150};x+=200;}});
        for(const double seconds:{.0,1.7,9.3}) QCOMPARE(document.previewComponentColors(seconds),document.previewComponentColors(document.render(seconds),seconds));
    }
    void canvasWithoutGraphicsDevice()
    {
        // The offscreen platform has no graphics device: the canvas must end up with exactly the CPU picture.
        LightingDocument document(ComponentCatalog{}); document.addLayer(EffectKind::Pinwheel); document.addLayer(EffectKind::LavaLamp);
        LightingCanvas canvas(document,LightingCanvas::Context::Effects),reference(document,LightingCanvas::Context::Effects);
        canvas.enableGpu();
        for(auto* item:{&canvas,&reference}) { item->resize(900,600); item->show(); QVERIFY(QTest::qWaitForWindowExposed(item)); item->fitToView(); }
        canvas.showGpuFrame(1);
        QTRY_VERIFY(!canvas.gpuActive());
        QVERIFY(!canvas.showGpuFrame(1)); // refused from now on, so the window computes the picture
        const auto frame=document.render(1); canvas.setPreviewFrame(frame,1); reference.setPreviewFrame(frame,1);
        QCOMPARE(canvas.grab().toImage(),reference.grab().toImage());
        for(auto* item:{&canvas,&reference}) item->zoomBy(3); // the overview appears
        QCOMPARE(canvas.grab().toImage(),reference.grab().toImage());
    }
    void gpuRequestsThatNeedTheCpu()
    {
        LightingDocument document(ComponentCatalog{}); document.addLayer(EffectKind::Pinwheel);
        LightingCanvas layout(document,LightingCanvas::Context::Layout); layout.enableGpu(); QVERIFY(!layout.showGpuFrame(1)); // nothing placed
        LightingCanvas off(document,LightingCanvas::Context::Effects); QVERIFY(!off.showGpuFrame(1));
        LightingCanvas canvas(document,LightingCanvas::Context::Effects); canvas.enableGpu(); QVERIFY(canvas.showGpuFrame(1)); QVERIFY(canvas.gpuActive());
        canvas.setMaskTarget(true); QVERIFY(!canvas.showGpuFrame(1)); canvas.setMaskTarget(false);
        QVERIFY(canvas.showGpuFrame(1)); canvas.setPreviewFrame(document.render(1),1); QVERIFY(!canvas.gpuActive());
        document.addLayer(EffectKind::Star); QVERIFY(canvas.showGpuFrame(1));
        for(int i=0;i<16;++i) document.addLayer(EffectKind::Star);
        QVERIFY(!canvas.showGpuFrame(1)); // more layer pictures than the GPU holds
    }
    void performanceReadout()
    {
        QCOMPARE(PerformanceReadout::format(29.7,6.14,92.6,"GPU off"),QString("30 fps · 6.1 ms · CPU 93 % · GPU off"));
        PerformanceReadout::Totals totals{0,0,"GPU on"};
        PerformanceReadout readout([&]{return totals;});
        QVERIFY(readout.isHidden());
        readout.setRunning(true); const int width=readout.minimumWidth();
        totals.frames=25; totals.nanoseconds=25*4000000LL;
        QTRY_VERIFY_WITH_TIMEOUT(readout.text().contains(" 4.0 ms"),3000);
        QVERIFY2(QRegularExpression("^\\d+ fps · 4\\.0 ms · CPU \\d+ % · GPU on$").match(readout.text()).hasMatch(),qPrintable(readout.text()));
        QCOMPARE(readout.minimumWidth(),width); QVERIFY(width>=readout.fontMetrics().horizontalAdvance(readout.text()));
        readout.setRunning(false); QVERIFY(readout.isHidden());
    }
    void fallsBackToCpu()
    {
        const auto refused=[](const std::function<void(EffectLayer&)>& change) {
            auto changed=layer(EffectKind::Pinwheel); change(changed);
            return !gpuLayers(state({layer(EffectKind::LavaLamp),changed}),1).has_value();
        };
        QVERIFY(!refused([](auto&){}));
        QVERIFY(!refused([](auto& l){l.effect=EffectKind::Star;}));
        const auto stars=[](int count) { QVector<EffectLayer> list; for(int i=0;i<count;++i) list.append(layer(EffectKind::Star)); return gpuLayers(state(list),1).has_value(); };
        QVERIFY(stars(16)); QVERIFY(!stars(17)); // layer pictures
        QVector<EffectLayer> many; for(int i=0;i<10;++i) { auto l=layer(EffectKind::Plasma); l.trails=1; many.append(l); }
        QVERIFY(!gpuLayers(state(many),5).has_value()); // 90 steps
    }
};
QTEST_MAIN(GpuPreviewTest)
#include "test_gpu_preview.moc"
