#include "../OffscreenTestPlatform.h"
#include <QCryptographicHash>
#include <QLockFile>
#include "editor/ParameterSpinBox.h"
#include <QPolygonF>
#include <QDialogButtonBox>
#include <QMenuBar>
#include <QMenu>
#include <QColorDialog>
#include <QVariantAnimation>
#include "editor/LightingWindow.h"
#include "editor/PerformanceReadout.h"
#include "editor/ComponentDraft.h"
#include "editor/ComponentCanvas.h"
#include "editor/ComponentEditorPage.h"
#include <QMessageBox>
#include "editor/SnapGrid.h"
#include "editor/HardwareIdentity.h"
#include "editor/HardwareArtwork.h"
#include "editor/ChannelEditor.h"
#include "editor/AppSession.h"
#include "editor/StudioWidgets.h"
#include "editor/StudioTheme.h"
#include "editor/HardwarePicker.h"
#include "editor/UntestedHardware.h"
#include "editor/LegacyHardware.h"
#include "components/ComponentLibrary.h"
#include <QStackedWidget>
#include <numeric>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QToolButton>
#include <QToolBar>
#include <QListWidget>
#include <QTimer>
#include <QTableWidget>
#include <QDialogButtonBox>
#include <QMenu>
#include <QColorDialog>
#include <QVariantAnimation>
#include <QLabel>
#include <QStatusBar>
#include <QLayout>
#include <QFileSystemWatcher>
#include <QApplication>
#include <QDir>
#include <QComboBox>
#include <QCheckBox>
#include <QHeaderView>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QWheelEvent>
#include <QRadioButton>
#include <QTabWidget>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QTemporaryDir>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFontMetrics>
#include <QJsonArray>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QSvgRenderer>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QLineF>
#include <QGraphicsView>
#include <QScrollBar>
#include <QScrollArea>
#include <QSplitter>
#include <QSplitterHandle>
#include <QDockWidget>
#include <QStyleOptionSlider>
#include <QStyleOptionSlider>
#include <limits>
#include <QGraphicsEllipseItem>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsScene>
#include <QtTest>
#include <QLibrary>
#include <QScopeGuard>
#include <stdexcept>

namespace {
QString artifactDirectory()
{
    // Offscreen correctness runs must never overwrite native screenshots intended for documentation.
    const auto platform=QGuiApplication::platformName();
    const auto directory=QString(TEST_ARTIFACT_DIR)+"/"+platform;
    if(!QDir().mkpath(directory))qFatal("Cannot create screenshot artifact directory");
    QFile metadata(directory+"/rendering.json");
    if(!metadata.open(QIODevice::WriteOnly))qFatal("Cannot write screenshot rendering metadata");
    const QFontMetrics metrics(QApplication::font());
    metadata.write(QJsonDocument(QJsonObject{{"platform",platform},
        {"latinGlyphsAvailable",metrics.inFont(QChar('A')) && metrics.inFont(QChar('a')) && metrics.inFont(QChar('0'))}}).toJson());
    return directory;
}
ComponentCatalog catalog()
{
    ComponentDefinition strip;
    strip.id = "test.strip"; strip.name = "Test strip";
    strip.positions = {{0, 0}, {1, 0}, {2, 0}};
    strip.mapping = {2, 1, 0};
    return {{strip.id, strip}};
}
// The test strip plus every shipped component file (built-ins are files only, plan 2026-11-27 Task 4).
ComponentCatalog shippedCatalog()
{
    auto parts=catalog();
    for(const auto& definition:loadComponentCatalog(TEST_COMPONENT_DIR)) parts.insert(definition.id,definition);
    return parts;
}
DeviceProfile channelProfile()
{
    DeviceProfile profile; profile.id="test.device"; profile.driverId="test.driver"; profile.name="Test device";
    ChannelProfile direct; direct.id="Direct"; direct.maxLeds=6; direct.direct=true;
    direct.nativeModes={"steady","breathing"}; profile.channels.append(direct);
    auto native=direct; native.id="Native"; native.direct=false; native.maxLeds=1; native.fixedLeds=1;
    profile.channels.append(native);
    auto fixed=direct; fixed.id="Fixed"; fixed.fixedLeds=6; profile.channels.append(fixed);
    return profile;
}
// A dialog the callback did not expect is rejected, so the click returns and the assertions name the
// failed step instead of the test hanging in the modal loop (CodeRabbit PR #10).
void rejectModal()
{
    if (auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())) dialog->reject();
}
void addEffect(LightingWindow& window,EffectKind kind=EffectKind::StaticColor)
{
    window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    if(isParticle(kind) || (kind>=EffectKind::Circle && kind<=EffectKind::Moon)) {
        auto* action=window.findChild<QAction*>("create_"+effectDefinition(kind).id); QVERIFY(action); action->trigger(); return;
    }
    const auto id=window.document().addLayer(kind);
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");
    for(int i=0;i<tree->topLevelItemCount();++i) if(tree->topLevelItem(i)->data(0,Qt::UserRole).toUuid()==id)
        tree->setCurrentItem(tree->topLevelItem(i));
}
EffectLayer layer(QColor color)
{
    EffectLayer result; result.color = color;
    result.mask = LightingDocument::whiteMask(); return result;
}
}

class EditorTest : public QObject {
    Q_OBJECT
    QTemporaryDir settingsDirectory_;
private slots:
    void pointsMatchRaster();
    void pointOutputMatchesFrameSampling();
    void initTestCase() {
        QVERIFY(settingsDirectory_.isValid());
        QCoreApplication::setOrganizationName("LightingStudioTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDirectory_.path());
    }
    void init() { SnapGrid{false,10}.save(); QSettings().setValue("editor/paletteSnapPercent",1);QSettings().setValue("editor/showComponentLabels",false); } // Legacy gesture tests exercise free placement; grid tests enable it explicitly.
    void eraserPlayback_data();
    void eraserPlayback();
    void layerEyesAndStroke();
    void initialMaskBrushSize();
    void maskPlaybackAndInventory();
    void stableMinimapAnchor();
    void detailedHardwareArtwork();
    void layoutPresentationFixes();
    void denseHardwareArtwork();
    void gamingWorkspace();
    void creativeWorkspaceNavigation();
    void colorAnimationAlignment();
    void iceStudioChrome();
    void layerModeAndOrder();
    void fixedComponentLabels();
    void labelRevealControls();
    void hardwarePreviewProjection();
    void deviceArtworkAlignment();
    void singleZoneGpuArtwork();
    void modelLabelsAndFullsizeKeyboard();
    void dedicatedDeviceIsNotAChain();
    void fixedDeviceSettings_data();
    void fixedDeviceSettings();
    void sharedOutputsLayout();
    void identifyFlash();
    void componentLibraryMigration();
    void connectorEditsAndChase();
    void customEffectRoundTrip();
    void phanteksSharedAddresses();
    void offlineDevicesWorkflow();
    void outputLedCount();
    void layoutAutoFitKeepsComponentsVisible();
    void sliderWheelStepsOneUnit();
    void savedLayoutKeepsLogoRightAndEffectAspect();
    void fixedDeviceRejectsChain();
    void scrollbarAppearance();
    void effectPreviewDivider();
    void sharedCanvasExtent();
    void deleteSelections();
    void protectedGroupLabels();
    void effectsOverflowNavigation();
    void anchoredResize_data();
    void anchoredResize();
    void edgeScrolling_data();
    void edgeScrolling();
    void workspaceNavigation();
    void hardwareIdentityAndSave();
    void snapGridBoundaries();
    void snapLayoutGroup();
    void snapLayoutPositions_data();
    void snapLayoutPositions();
    void snapEffectAndGradient();
    void snapLedArrangement();
    void ledSmartGuides();
    void snapPaletteStops();
    void dragCycleColors();
    void snapControls();
    void drawingAndAnimationRegressions();
    void restoredLayoutAndDrawing();
    void legacyHardware();
    void periodicEffectsAndGradientStops();
    void globalColorControls();
    void integerDisplayRoundTrip();
    void liveColorPicker();
    void hueSliderColorizesGrayStop();
    void pickerApplyKeepsEveryInputPath();
    void menusFollowWorkspace();
    void effectLibraryCategorized();
    void chaseInspector();
    void projectSuffixEnforced();
    void hueTrackRetainsSpectrum();
    void screenEyedropperGeometry();
    void auditWorkspace();
    void explicitGroupCreationRules();
    void compactInteractionContracts();
    void canvasTeardownWithActiveGesture();
    void objectLayersAndGestures();
    void unifiedEditorWorkflow();
    void selectionActionsAndLocks();
    void gradientMotionGeometry();
    void overlapAndSmartGuides();
    void activeLayerPickingAndCanvasControls();
    void routedCompositionCache();
    void drawingTools();
    void hardwareLibrary();
    void visualWorkspace();
    void channelScopesAndClocks();
    void scopedPreviewDimsForeignLeds();
    void sessionRecovery();
    void recoveryDuringContinuousEdits();
    void recoveryTimerFailureAndCleanState();
    void channelAssignments();
    void channelControls();
    void devicesTreeGroupsByBoard();
    void componentSampling();
    void componentAuthoring();
    void deviceLedArrangement();
    void placementArrangementStaysInProject();
    void variantPointsBackWhenUnchanged();
    void projectsFromEarlierBuildsOpen();
    void libraryReadCost();
    void libraryCacheSeesExternalChanges();
    void recreatedComponentFolderIsWatched();
    void clippedGradientWrapsWithoutSeam();
    void aioCatalog();
    void layoutSelectionChrome();
    void layoutLabelsKeepScreenSize();
    void layoutInspectorWithoutSelection();
    void layoutPhotosAreMuted();
    void componentEditor();
    void componentDraftOperations();
    void componentDraftLayers();
    void componentLibraryEditing();
    void componentLibraryFolder();
    void componentFilesHaveReadableNames();
    void builtInCatalogFromFiles();
    void componentFolderSetup();
    void attachComponentDialog();
    void attachQuickCreate();
    void stripFixedTiles();
    void moonIsCentred();
    void glowingParticles();
    void flowingParticlesWrapCleanly();
    void starfieldSpiral();
    void limitToFrameForParticles();
    void particlesCoverTheCanvas();
    void gripsBeyondTheCanvas();
    void bentStripsStayStrips();
    void componentEditorCleanup();
    void libraryReviewFixes();
    void chaseProjectWithoutLibrary();
    void switchComponentAfterSave();
    void undoKeepsIdAndShapeCountFollows();
    void shapeArrangesSelection();
    void failedLibraryWriteLeavesHistory();
    void offlinePlanStaysVisible();
    void componentFileLimitAndHandleUndo();
    void typedCountStaysWithItsPart();
    void componentFitFramesFarLeds();
    void proportionalResizeKeepsAspectAtLimit();
    void hiddenPlacementLeavesFit();
    void quickCreateShowsSavedButNotFitting();
    void chaseMotionControls();
    void identifyWithoutSoftwareStaysLocal();
    void vendorProductsShipped();
    void builtInsDoNotCountTowardLimit();
    void verifiedHardwareCategories();
    void productPhotosByCategory();
    void photosStayDecoded();
    void undoLibraryEditThenSave();
    void componentEditorSurvivesBrokenLibraryFile();
    void variantRespectsDefinitionCap();
    void centeredPatternsWrapWhileMoving();
    void layoutShowsPhotos();
    void componentWiringChains();
    void componentWiringLegend();
    void toolIconsAreVector();
    void searchLensCentered();
    void hiddenComponentHasNoTooltip();
    void componentFolderMoveKeepsProjects();
    void independentCopyIsAProduct();
    void libraryFreeProjectsReopen();
    void libraryOnlyCopyNeedsSave();
    void settingsFolderMigratesLegacyLibrary();
    void bundledVariantIdConflict();
    void migrationRetryReusesCopy();
    void migratedProjectOpensWithoutLock();
    void quickCreateKeepsListTidy();
    void fitFollowsHiddenParts();
    void disconnectedPartIsReadOnly();
    void matrixRowsAndColumns();
    void strimersHaveTheirOwnCategory();
    void importAndMoveKeepData();
    void componentCanvasInteractions();
    void componentCanvasLayers();
    void componentEditorPageLibrary();
    void componentEditorPageEditing();
    void componentEditorBuiltInReadOnly();
    void glacierOneProduct();
    void componentHousingFrame();
    void componentEditorPageLayers();
    void componentEditorInstanceMode();
    void disabledControlsLookDisabled();
    void keyboardLedPresentation();
    void placementTransforms();
    void rgbaAndMask();
    void blending();
    void softPaintingAndGradient();
    void independentMasksAndUndo();
    void invalidEditsAreAtomic();
    void separateEditingContexts();
    void explicitDiscovery();
    void documentPersistence();
    void layerPanelOperations();
    void gradientAndShapeRendering();
    void effectPersistenceAndLegacy();
    void nativePatterns();
    void expandedPatternLimits();
    void effectReferenceGallery();
    void continuousGesturePreview();
    void proceduralSourceControls();
    void legacyArtworkToolbarRestore();
    void firstRunArtworkStartup();
    void sessionRestoresWorkspaceTab();
    void panelsSurviveMinimizeAndClose();
    void disconnectedDevicesHidden();
    void untestedHardwareNeedsOptIn();
    void missingDeviceAssistantReadsOnly();
    void portChangeKeepsSetup();
    void cornerCursorOnWideParts();
    void devicesPreviewNeedsNoCanvas();
    void previewRunsAtThirtyFrames();
    void threadedRasterIsIdentical();
    void rotateGripStartsWhereItsCursorShows();
    void moveRefusesTakenComponentIds();
    void libraryWritesCheckTheFilesThemselves();
    void moveToolGrabsParticles();
    void removeAbsentDevice();
    void hotplugRescansHardware();
    void recordedWindowArtworkStartup();
    void headerArtworkFits_data();
    void headerArtworkFits();
    void windowBackgroundResizes();
    void minimizedPreviewIdle();
    void cropImageEditorContract();
    void savedPicturesFollowPixelEdits();
    void maskInspectorMakesScopeExplicit();
    void maskBrushPresetsAndEraser();
    void neutralContainerPreservesStandaloneSources();
    void extendedEffectsAndMultizone();
    void authoringControlsRegression();
    void panControlsSurviveRefresh();
    void desktopDesignPolish();
    void restoredPanelPreferences();
    void patternAuthoringRegressions();
    void effectControls();
    void imageImportAndCrop();
    void rotationGripReachableOnTop();
    void animationPreview();
    void advancedEffects();
    void distinctiveParticleSources();
    void canvasTransformsAndCrop();
    void triangleAfterCrop();
    void expandingLayoutAndFullscreen();
    void canvasScrollbars();
    void invalidCanvasZoom_data();
    void invalidCanvasZoom();
    void canvasZoomLimits();
    void invalidLayoutGeometry();
    void invalidDraftSampling_data();
    void invalidDraftSampling();
    void scrollbarMouseInteraction();
    void scrollbarExactFit_data();
    void scrollbarExactFit();
    void advancedControls();
};

void EditorTest::pointsMatchRaster()
{
    // The service evaluates only the sampled pixels (2026-11-30); they must equal the editor raster bit for bit.
    QVector<QPoint> points;
    for(int y=0;y<21;++y) for(int x=0;x<21;++x) points.append({x*639/20,y*399/20});
    const QStringList variants{"plain","rotated+spin","drift","zoom","warp+warpY","trails","pulse+breathe",
        "hueShift","cycleRate","clipToFrame","transparency","mask","linked spin","linked warp","gradient fill","combined","disabled linked mask"};
    for(const auto& definition:effectDefinitions()) {
        if(definition.kind==EffectKind::Chase) continue;
        for(int variant=0;variant<variants.size();++variant) {
            const double seconds=QVector<double>{0.0,.4,7.3,1234.5}[variant%4];
            auto effect=LightingDocument::effectDefaults(definition.kind);
            effect.color=QColor(219,37,93,179);effect.secondaryColor=QColor(19,181,231,113);
            effect.gradientColors={effect.color,QColor(71,219,43,207),effect.secondaryColor};
            effect.gradientPositions={0,.31,1};
            effect.image=QImage(640,400,QImage::Format_ARGB32_Premultiplied);effect.image.fill(effect.color);
            switch(variant) {
            case 1:effect.rotation=37;effect.spin=19;break;
            case 2:effect.driftX=73;effect.driftY=-41;break;
            case 3:effect.zoom=63;break;
            case 4:effect.warp=23;effect.warpY=17;break;
            case 5:effect.trails=.8;break;
            case 6:effect.pulse=.7;effect.breathe=.3;break;
            case 7:effect.hueShift=83;break;
            case 8:effect.cycleRate=.37;effect.colorCyclePositions={0,.23,1};break;
            case 9:effect.clipToFrame=true;effect.center={19,27};effect.rotation=31;break;
            case 10:effect.transparency=30;break;
            case 16:effect.maskEnabled=false;effect.maskLinked=true;effect.mask.fill(0);effect.spin=19;effect.warp=17;break;
            case 14:effect.gradientFill=isShape(effect.effect);break;
            case 15:effect.rotation=37;effect.spin=19;effect.zoom=63;effect.warp=23;effect.warpY=17;
                effect.driftX=73;effect.driftY=-41;effect.trails=.8;effect.clipToFrame=true;break;
            case 11:case 12:case 13:
                LightingDocument::gradientMask(effect.mask,{17,23},{597,359});
                effect.maskLinked=variant!=11;effect.spin=variant==12 ? 31 : 0;
                if(variant==13){effect.warp=23;effect.warpY=17;}break;
            }
            const auto raster=renderEffect(effect,seconds);
            const auto atlas=renderEffectPoints(effect,points,seconds);
            QCOMPARE(atlas.size(),QSize(points.size(),1));
            const auto maskRaster=renderMask(effect,seconds);
            const auto maskAtlas=renderMaskPoints(effect,points,seconds);
            for(int i=0;i<points.size();++i) {
                const auto message=QString("%1 %2 t=%3 pixel=(%4,%5)").arg(definition.id,variants[variant]).arg(seconds).arg(points[i].x()).arg(points[i].y());
                QVERIFY2(atlas.pixel(i,0)==raster.pixel(points[i]),qPrintable(message));
                QVERIFY2(maskAtlas.pixel(i,0)==maskRaster.pixel(points[i]),qPrintable("mask "+message));
            }
        }
    }
}

void EditorTest::pointOutputMatchesFrameSampling() try
{
    for(int count:{2,5}) for(auto blend:{LayerBlend::Normal,LayerBlend::Multiply,LayerBlend::Screen,LayerBlend::Overlay})
    for(int scenario=0;scenario<3;++scenario) {
        auto parts=catalog();parts["test.strip"].positions[1]={0,0};
        parts["test.strip"].positions.append({2,0});parts["test.strip"].mapping.append(1);parts["test.strip"].addressCount=3;
        LightingDocument doc(parts,nullptr,{channelProfile()});
        const auto first=doc.addComponent("test.strip"),second=doc.addComponent("test.strip");
        ChannelAssignment a;a.profileId="test.device";a.endpoint="fixture:first";a.channelId="Direct";
        a.software=true;a.placements={first,second};a.starts.insert(first,3);a.starts.insert(second,4);doc.assignChannel(a);
        auto b=a;b.id=QUuid::createUuid();b.endpoint="fixture:second";b.placements={doc.addComponent("test.strip")};b.starts.clear();
        if(scenario>0){b.timeScale=.37;b.timeOffset=7.3;}doc.assignChannel(b);
        for(int i=0;i<count;++i)doc.addLayer(i%2 ? EffectKind::Plasma : EffectKind::Pinwheel);
        doc.edit("Point parity fixture",[&](auto& state){
            state.placements[1].origin={479,301};state.placements[1].rotation=37;
            for(auto& effect:state.layers){effect.blend=blend;effect.transparency=30;effect.maskLinked=true;effect.spin=17;
                LightingDocument::gradientMask(effect.mask,{17,23},{597,359});}
            if(scenario==1 || scenario==2){state.layers[1].parentId=state.layers[0].id;
                if(scenario==2){state.layers[0].container=true;state.layers[0].effect=EffectKind::Paint;}}
            state.layers[0].allChannels=false;state.layers[0].channelTargets={a.id};
            if(scenario==0){state.layers.last().effect=EffectKind::Circle;state.layers.last().gradientFill=true;}
            if(scenario==2){state.layers.last().effect=EffectKind::Chase;state.layers.last().chaseLength=1;state.layers.last().chaseSpeed=3;}
        });
        for(double seconds:{7.3}) {
            QCOMPARE(doc.sampleChannels(seconds),doc.sampleChannels(doc.render(seconds),seconds));
            doc.setIdentifyPlacement(first);
            auto preview=doc.state().placements;preview[0].origin={-73,431};preview[0].rotation=61;
            QCOMPARE(doc.sampleChannels(seconds,&preview),doc.sampleChannels(doc.render(seconds),seconds,&preview));
            preview.removeAt(1);
            QCOMPARE(doc.sampleChannels(seconds,&preview),doc.sampleChannels(doc.render(seconds),seconds,&preview));
            doc.setIdentifyPlacement({});
        }
    }
} catch(const std::exception& error) { QFAIL(error.what()); }

void EditorTest::periodicEffectsAndGradientStops()
{
    auto effect=layer(Qt::red); effect.effect=EffectKind::Circle; effect.center={638,200}; effect.extent={40,40};
    const auto base=renderEffect(effect); QCOMPARE(base.pixelColor(2,200),QColor(Qt::red)); QCOMPARE(base.pixelColor(638,200),QColor(Qt::red));
    effect.driftX=320; QCOMPARE(renderEffect(effect,2),base); effect.driftX=-320; QCOMPARE(renderEffect(effect,2),base);
    effect.driftX=20; effect.maskLinked=true; effect.mask.fill(0); effect.mask.scanLine(200)[638]=255;
    QCOMPARE(renderMask(effect,1).constScanLine(200)[18],uchar(255));
    auto gradient=layer(Qt::red); gradient.effect=EffectKind::LinearGradient; gradient.extent={640,400};
    gradient.gradientColors={Qt::red,Qt::green,Qt::blue}; const auto frame=renderEffect(gradient);
    QVERIFY(frame.pixelColor(320,200).green()>253); QVERIFY(frame.pixelColor(1,200).red()>250); QVERIFY(frame.pixelColor(638,200).blue()>250);
    gradient.rotation=-30; gradient.driftX=114;
    for(const double time:{0.,.25,1.,144.87}) {
        const auto moving=renderEffect(gradient,time);
        int worst=0;
        for(int y=0;y<400;++y) for(int x=1;x<640;++x) {
            const auto a=moving.pixelColor(x-1,y),b=moving.pixelColor(x,y);
            worst=std::max({worst,std::abs(a.red()-b.red()),std::abs(a.green()-b.green()),std::abs(a.blue()-b.blue())});
        }
        QVERIFY2(worst<=4,"Travelling diagonal gradient must not contain a canvas-edge color discontinuity");
        const auto a=moving.pixelColor(250,150), b=moving.pixelColor(300,237);
        QVERIFY(std::abs(a.red()-b.red())<=2 && std::abs(a.blue()-b.blue())<=2);
    }
    const auto direction=renderEffect(gradient,1);
    const auto earlier=renderEffect(gradient,0);
    QCOMPARE(direction.pixelColor(300,200),earlier.pixelColor(186,200));
    LightingDocument document(catalog()); document.addLayer(EffectKind::LinearGradient);
    document.edit("Three stops",[&](auto& state) { state.layers[0].gradientColors=gradient.gradientColors; });
    QTemporaryDir dir; const auto file=dir.filePath("gradient.json"); document.save(file); LightingDocument loaded(catalog()); loaded.load(file);
    QCOMPARE(loaded.state().layers[0].gradientColors,gradient.gradientColors); QCOMPARE(loaded.render(),document.render());
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid stops",[](auto& state) { state.layers[0].gradientColors={Qt::red}; }),std::invalid_argument);
}
void EditorTest::hardwareLibrary()
{
    auto parts=catalog();
    auto fan=ComponentDefinition::fromJson({{"schemaVersion",1},{"id","hardware.fixture"},{"name","Fixture fan"},{"ledCount",3},
        {"positions",QJsonArray{QJsonArray{0,0},QJsonArray{3,0},QJsonArray{1.5,3}}},{"mapping",QJsonArray{2,0,1}}});
    fan.manufacturer="Test brand"; fan.category="Fans"; parts.insert(fan.id,fan);
    HardwarePicker picker(parts,{{"Header",{{"channelId","Direct"}},12}},{{"channelId","Direct"}});
    auto* list=picker.findChild<QListWidget*>("hardwareProducts");
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("Fixture fan"); QVERIFY(list->currentItem());
    QCOMPARE(picker.component().mapping,QVector<int>({2,0,1}));
    picker.findChild<QSpinBox*>("hardwareQuantity")->setValue(5); QVERIFY(!picker.findChild<QPushButton*>("confirmAddHardware")->isEnabled());
    auto* category=picker.findChild<QComboBox*>("hardwareCategory");category->setCurrentText("Strips");QVERIFY(!list->currentItem());
    category->setCurrentIndex(0);auto* brand=picker.findChild<QComboBox*>("hardwareManufacturer");brand->setCurrentText("Test brand");QVERIFY(list->currentItem());
}

void EditorTest::drawingAndAnimationRegressions()
{
    LightingDocument document(catalog()); const auto id=document.addPaintLayer();
    LightingCanvas canvas(document,LightingCanvas::Context::Effects); canvas.resize(800,600); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas)); canvas.select(id);
    auto drag=[&](LightingCanvas::Tool tool,QPointF a,QPointF b) { canvas.setTool(tool); QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint(a).toPoint()); QTest::mouseMove(&canvas,canvas.viewportPoint(b).toPoint()); QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint(b).toPoint()); };
    canvas.setDrawing(QColor("#ff5a00"),6,true); drag(LightingCanvas::Tool::Ellipse,{120,100},{280,260});
    const auto before=document.state().layers[0].image;
    canvas.setDrawing(Qt::cyan,6,true); drag(LightingCanvas::Tool::Fill,{200,180},{200,180});
    const auto filled=document.state().layers[0].image;
    for(int y=0;y<400;++y) for(int x=0;x<640;++x) {
        QCOMPARE(qAlpha(filled.pixel(x,y)),qAlpha(before.pixel(x,y)));
        if(qAlpha(before.pixel(x,y))>0) QCOMPARE(qRed(filled.pixel(x,y)),0);
    }
    canvas.setGradientStops({Qt::red,Qt::blue},{0,1}); drag(LightingCanvas::Tool::Gradient,{120,180},{280,180});
    QCOMPARE(document.state().layers.size(),2);QCOMPARE(document.state().layers[0].image,filled);
    QCOMPARE(document.state().layers.last().effect,EffectKind::LinearGradient);
    const auto shape=document.addLayer(EffectKind::Heart);canvas.select(shape);const auto geometry=document.state().layers.last();
    document.edit("Shape fill",[&](auto& state){auto& shapeFill=state.layers.last();shapeFill.gradientFill=true;shapeFill.gradientColors={Qt::red,Qt::blue};shapeFill.gradientStart={0,.5};shapeFill.gradientEnd={1,.5};});
    const auto& shapeFill=document.state().layers.last();QVERIFY(shapeFill.gradientFill);QCOMPARE(shapeFill.center,geometry.center);QCOMPARE(shapeFill.extent,geometry.extent);
    QTemporaryDir saved; const auto path=saved.filePath("shape-gradient.json"); document.save(path);
    LightingDocument restored(catalog()); restored.load(path); QCOMPARE(restored.render(),document.render());
    QVERIFY(restored.state().layers.last().gradientFill);
    QFile jsonFile(path); QVERIFY(jsonFile.open(QIODevice::ReadOnly)); auto json=QJsonDocument::fromJson(jsonFile.readAll()).object(); jsonFile.close();
    json["schemaVersion"]=11; QVERIFY(jsonFile.open(QIODevice::WriteOnly)); jsonFile.write(QJsonDocument(json).toJson()); jsonFile.close();
    QVERIFY_EXCEPTION_THROWN(restored.load(path),std::invalid_argument);
    auto paint=document.state().layers[0]; paint.cycleRate=1; paint.colorCycle={Qt::red,Qt::blue};
    QCOMPARE(renderEffect(paint,0).pixelColor(200,180),QColor(Qt::red)); QCOMPARE(renderEffect(paint,.5).pixelColor(200,180),QColor(Qt::blue));
    auto gradient=layer(Qt::red); gradient.effect=EffectKind::LinearGradient; gradient.center={250,200}; gradient.extent={200,400}; gradient.secondaryColor=Qt::blue;
    QCOMPARE(renderEffect(gradient).pixelColor(639,200),QColor(Qt::blue));
    // Opt-in frame clip: outside stays transparent, inside still renders.
    gradient.clipToFrame=true; QCOMPARE(renderEffect(gradient).pixelColor(639,200).alpha(),0); QVERIFY(renderEffect(gradient).pixelColor(250,200).alpha()==255); gradient.clipToFrame=false;
    // A clipped frame larger than the canvas keeps its own colors where wrapped copies overlap.
    {auto big=gradient; big.center={320,200}; big.extent={1280,800}; const auto open=renderEffect(big); big.clipToFrame=true; QCOMPARE(renderEffect(big).pixelColor(400,250),open.pixelColor(400,250));
     big.color.setAlpha(128); big.secondaryColor.setAlpha(128); big.clipToFrame=false; const auto translucent=renderEffect(big); big.clipToFrame=true; QCOMPARE(renderEffect(big).pixelColor(400,250),translucent.pixelColor(400,250));}
    gradient.driftX=100; QCOMPARE(renderEffect(gradient,1).pixelColor(300,200),renderEffect(gradient,0).pixelColor(200,200));
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{channelProfile()}); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    addEffect(window,EffectKind::LinearGradient); addEffect(window,EffectKind::Circle);
    window.findChild<QDoubleSpinBox*>("driftX")->setValue(80);
    QCOMPARE(window.document().state().layers[0].driftX,0.0);window.findChild<QPushButton*>("applyMotionToAll")->click();
    QCOMPARE(window.document().state().layers[0].driftX,80.0); QCOMPARE(window.document().state().layers[1].driftX,80.0);
    // A locked object, or one in a locked group, keeps its own (CodeRabbit PR #10).
    {
        const auto group=window.document().addEmptyLayer(); const auto inside=window.document().addLayer(EffectKind::Circle,group); const auto locked=window.document().addLayer(EffectKind::Circle);
        window.document().edit("Lock",[&](LightingState& state){for(auto& l:state.layers) if(l.id==locked || l.id==group) l.locked=true;});
        const auto drift=[&](const QUuid& id){for(const auto& l:window.document().state().layers) if(l.id==id) return l.driftX;return -1.;};
        window.findChild<QPushButton*>("applyMotionToAll")->click();
        QCOMPARE(drift(locked),0.0); QCOMPARE(drift(inside),0.0);
        window.document().edit("Remove",[&](LightingState& state){state.layers.removeIf([&](const auto& l){return l.id==locked || l.id==inside || l.id==group;});});
    }
    QVERIFY(!window.findChild<QCheckBox*>("enableColorCycle"));window.findChild<QDoubleSpinBox*>("cycleRate")->setValue(.25); QVERIFY(window.findChild<QPushButton*>("playPreview")->isChecked());
    window.findChild<QPushButton*>("applyMotionToAll")->click();
    for(const auto& source:window.document().state().layers) QVERIFY(source.cycleRate>0);
    for(const auto& name:{"driftX","driftY","zoom","warp","breathe","trails"}) {
        auto* value=window.findChild<QDoubleSpinBox*>(name); bool linked=false;
        for(auto* slider:window.findChildren<QSlider*>()) if(slider->property("numericField").value<QObject*>()==value) linked=true;
        QVERIFY2(linked,name);
    }
    auto* tree=window.findChild<QTreeView*>("hardwareComponents"); QCOMPARE(tree->model(),window.findChild<QTreeWidget*>("layoutComponents")->model());
    const auto component=window.document().addComponent("test.strip");
    auto* live=window.findChild<LightingCanvas*>("hardwareLivePreview"); auto* time=window.findChild<QDoubleSpinBox*>("previewTime");
    window.findChild<QPushButton*>("playPreview")->setChecked(false); time->setValue(0); const auto first=live->grab().toImage();
    time->setValue(2); const auto next=live->grab().toImage();
    const auto pixel=(live->viewportPoint({80,80})*first.devicePixelRatio()).toPoint(); QVERIFY(first.pixelColor(pixel)!=next.pixelColor(pixel));
    window.findChild<QAction*>("workspaceHardware")->trigger();
    auto* layoutTree=window.findChild<QTreeWidget*>("layoutComponents");
    for(QTreeWidgetItemIterator it(layoutTree);*it;++it) if((*it)->data(0,Qt::UserRole).toUuid()==component) tree->setCurrentIndex(layoutTree->indexFromItem(*it));
    QVERIFY(window.findChild<QPushButton*>("removeHardwareComponent")->isEnabled()); window.findChild<QAction*>("removeDeviceComponent")->trigger();
    QVERIFY(window.document().state().placements.isEmpty()); window.document().history()->undo(); QCOMPARE(window.document().state().placements.size(),1);
    window.document().history()->setClean();
}

void EditorTest::legacyHardware()
{
    QTemporaryDir directory; const auto path=directory.filePath("settings.json");
    QJsonObject component{{"DisplayName","Saved fan"},{"LedCount",3},{"LedMapping",QJsonArray{2,0,1}},
        {"LedCoordinates",QJsonArray{QJsonArray{0,0},QJsonArray{50,0},QJsonArray{100,50}}}};
    QJsonObject saved{{"channelName","Direct"},{"components",QJsonArray{component}},
        {"placement",QJsonObject{{"x",110},{"y",70},{"width",101},{"height",51},{"rotation",0}}}};
    auto write=[&](QJsonObject channel) { QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(QJsonObject{{"activeProfile","Saved"},{"profiles",QJsonArray{QJsonObject{{"name","Saved"},{"channels",QJsonArray{channel}}}}}}).toJson()); };
    write(saved); LightingDocument document({},nullptr,{channelProfile()}); DeviceIdentity identity; identity.path="exact-test-endpoint";
    const QVector<ProfileCandidate> candidates{{identity,"test.device"}};
    const auto notes=importLegacyHardware(document,path,candidates); QVERIFY(notes.first().contains("1 channel"));
    QCOMPARE(document.state().assignments.size(),1); QCOMPARE(document.state().assignments[0].endpoint,identity.path);
    const auto definition=document.catalog().first(); QCOMPARE(definition.mapping,QVector<int>({2,0,1}));
    QVERIFY(QLineF(document.componentPoints(document.state().placements[0])[0],QPointF(64,40)).length()<.01);
    document.history()->undo(); QVERIFY(document.state().placements.isEmpty());
    component["LedMapping"]=QJsonArray{0,0,1}; saved["components"]=QJsonArray{component}; write(saved);
    QVERIFY_EXCEPTION_THROWN(importLegacyHardware(document,path,candidates),std::invalid_argument);
    QVERIFY(document.state().placements.isEmpty());
}

void EditorTest::restoredLayoutAndDrawing()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{channelProfile()});
    window.resize(1440,900); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    window.findChild<QAction*>("workspaceEffects")->trigger(); window.findChild<QPushButton*>("newLayer")->click();
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    auto* color=window.findChild<ColorEditor*>("effectColor"); QVERIFY(color);
    auto setColor=[&](QString value) { auto* hex=color->findChild<QLineEdit*>("rgbHex"); hex->setText(value); QMetaObject::invokeMethod(hex,"editingFinished",Qt::DirectConnection); };
    auto drag=[&](LightingCanvas* target,QPointF a,QPointF b) { QTest::mousePress(target,Qt::LeftButton,Qt::NoModifier,target->viewportPoint(a).toPoint()); QTest::mouseMove(target,target->viewportPoint(b).toPoint()); QTest::mouseRelease(target,Qt::LeftButton,Qt::NoModifier,target->viewportPoint(b).toPoint()); };
    window.findChild<QPushButton*>("rectangleTool")->click(); setColor("#ff0000"); drag(canvas,{80,80},{200,180});
    window.findChild<QPushButton*>("fillTool")->click(); setColor("#0000ff"); QVERIFY(color->isVisible()); drag(canvas,{130,120},{130,120});
    QCOMPARE(window.document().render().pixelColor(130,120),QColor(Qt::blue));
    window.findChild<QPushButton*>("newLayer")->click();
    window.findChild<QPushButton*>("gradientTool")->click(); drag(canvas,{40,240},{500,240});
    const auto gradient=window.document().state().layers.last();
    drag(canvas,{500,240},{400,330});
    const auto adjusted=window.document().state().layers.last(); QVERIFY(adjusted.rotation>10);
    QVERIFY(QLineF(effectTransform(adjusted).map(QPointF(-.5,0)),QPointF(40,240)).length()<3);
    window.document().history()->undo(); QCOMPARE(window.document().state().layers.last().center,gradient.center);
    const auto one=window.document().addComponent("test.strip"),two=window.document().addComponent("test.strip");
    window.document().edit("Space components",[&](auto& state) { state.placements[0].origin={150,120}; state.placements[1].origin={250,180}; });
    ChannelAssignment chain; chain.endpoint="fake"; chain.profileId="test.device"; chain.channelId="Direct"; chain.software=true; chain.placements={one,two}; window.document().assignChannel(chain);
    window.findChild<QAction*>("workspaceLayout")->trigger(); auto* layout=window.findChild<LightingCanvas*>("layoutCanvas"); layout->select(chain.id);
    layout->select(one);
    const auto original=window.document().state().placements;
    const auto labelPoint=QPointF(140,120-25-layout->fontMetrics().height()/2.-4);
    drag(layout,labelPoint,labelPoint+QPointF(35,20));
    QCOMPARE(layout->selection(),chain.id);
    for(int i=0;i<original.size();++i) QVERIFY(QLineF(window.document().state().placements[i].origin,original[i].origin+QPointF(35,20)).length()<2);
    window.document().history()->undo(); QCOMPARE(window.document().state().placements[0].origin,original[0].origin);
    layout->select(chain.id);
    drag(layout,{135,105},{90,70}); QVERIFY(window.document().state().placements[0].scale.width()>1.1);
    window.document().history()->undo(); QCOMPARE(window.document().state().placements[0].scale,QSizeF(1,1));
    drag(layout,{220,81},{310,155}); QVERIFY(std::abs(window.document().state().placements[0].rotation)>30);
    window.document().history()->undo(); QCOMPARE(window.document().state().placements[0].rotation,0.0);
    QVERIFY(window.grab().save(artifactDirectory()+"/restored-layout.png"));
    window.findChild<QAction*>("workspaceHardware")->trigger(); QVERIFY(window.findChild<QTreeView*>("hardwareComponents")->isVisible()); QVERIFY(!layout->isVisible());
    QCoreApplication::processEvents(); // Let queued dock layout updates settle before capturing the workspace.
    QVERIFY(window.grab().save(artifactDirectory()+"/restored-hardware.png"));
    window.document().history()->setClean();
}

void EditorTest::drawingTools()
{
    LightingDocument document(catalog()); const auto id=document.addPaintLayer();
    QCOMPARE(document.render().pixelColor(100,100).alpha(),0);
    LightingCanvas canvas(document,LightingCanvas::Context::Effects); canvas.resize(800,600); canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas)); canvas.select(id); canvas.setDrawing(Qt::red,12,true);
    auto drag=[&](LightingCanvas::Tool tool,QPointF from,QPointF to) {
        canvas.setTool(tool); const auto a=canvas.viewportPoint(from).toPoint(), b=canvas.viewportPoint(to).toPoint();
        QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,a); QTest::mouseMove(&canvas,b); QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,b);
    };
    drag(LightingCanvas::Tool::Rectangle,{80,80},{180,180});
    QCOMPARE(document.render().pixelColor(120,120),QColor(Qt::red)); QCOMPARE(document.render().pixelColor(300,300).alpha(),0);
    QCOMPARE(document.history()->count(),2); document.history()->undo(); QCOMPARE(document.render().pixelColor(120,120).alpha(),0); document.history()->redo();
    canvas.setDrawing(Qt::blue,12,true); drag(LightingCanvas::Tool::Fill,{120,120},{120,120});
    QCOMPARE(document.render().pixelColor(120,120),QColor(Qt::blue)); QCOMPARE(document.render().pixelColor(300,300).alpha(),0);
    document.edit("Similar edge colors",[](auto& state) { state.layers[0].image.setPixelColor(121,120,QColor(0,0,235)); });
    canvas.setDrawing(QColor(0,0,245),12,true); drag(LightingCanvas::Tool::Fill,{120,120},{120,120});
    QCOMPARE(document.render().pixelColor(121,120),QColor(0,0,245));
    document.history()->undo(); document.history()->undo(); canvas.setDrawing(Qt::blue,12,true);
    drag(LightingCanvas::Tool::Eraser,{110,120},{150,120}); QCOMPARE(document.render().pixelColor(130,120).alpha(),0);
    document.history()->undo(); QCOMPARE(document.render().pixelColor(130,120),QColor(Qt::blue));
    drag(LightingCanvas::Tool::Line,{250,250},{300,250}); QVERIFY(document.render().pixelColor(275,250).blue()>200);
    drag(LightingCanvas::Tool::Ellipse,{350,250},{400,300}); QVERIFY(document.render().pixelColor(375,275).blue()>200);
    drag(LightingCanvas::Tool::Pencil,{250,300},{300,300}); QVERIFY(document.render().pixelColor(275,300).blue()>200);
    canvas.setMaskTarget(true); canvas.setBrush(20,0,1,0); drag(LightingCanvas::Tool::Pencil,{120,140},{120,140});
    QVERIFY(document.state().layers[0].mask.constScanLine(140)[120]<20); document.history()->undo();
    canvas.setMaskTarget(false);
    const auto blank=document.addPaintLayer(); canvas.select(blank); drag(LightingCanvas::Tool::Gradient,{20,200},{620,200});
    QCOMPARE(document.state().layers.size(),3); QCOMPARE(document.state().layers.last().effect,EffectKind::LinearGradient);
    document.edit("Move gradient stops",[](auto& state) { auto& layer=state.layers.last(); layer.gradientColors={Qt::red,Qt::green,Qt::blue}; layer.gradientPositions={0,.25,1}; });
    const auto expected=document.render(); QTemporaryDir dir; const auto path=dir.filePath("paint.json"); document.save(path);
    LightingDocument loaded(catalog()); loaded.load(path); QCOMPARE(loaded.render(),expected);
    QCOMPARE(loaded.state().layers.last().gradientPositions,QVector<double>({0,.25,1}));
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid stop order",[](auto& state) { state.layers.last().gradientPositions={0,.7,.4}; }),std::invalid_argument);
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid paint resolution",[](auto& state) { state.layers[0].image=QImage(8,8,QImage::Format_ARGB32_Premultiplied); }),std::invalid_argument);
    LightingDocument limited(catalog()); for(int i=0;i<64;++i) limited.addLayer();
    LightingCanvas capped(limited,LightingCanvas::Context::Effects); capped.resize(800,600); capped.show(); capped.setTool(LightingCanvas::Tool::Pencil);
    QSignalSpy errors(&capped,&LightingCanvas::editingError); QTest::mouseClick(&capped,Qt::LeftButton,Qt::NoModifier,capped.viewportPoint({320,200}).toPoint());
    QCOMPARE(errors.count(),1); QCOMPARE(limited.state().layers.size(),64);
    const auto heart=document.addLayer(EffectKind::Heart); canvas.select(heart); canvas.setMaskTarget(false); canvas.setDrawing(Qt::green,6,true);
    drag(LightingCanvas::Tool::Fill,{320,200},{320,200});
    QCOMPARE(document.state().layers.last().effect,EffectKind::Heart);
    QCOMPARE(document.state().layers.last().color,QColor(Qt::green));
    document.history()->undo(); document.history()->undo();
    const auto radial=document.addLayer(EffectKind::RadialGradient); canvas.select(radial); canvas.setMaskTarget(false);
    drag(LightingCanvas::Tool::Gradient,{200,180},{400,200});
    QCOMPARE(document.state().layers.last().effect,EffectKind::LinearGradient);
    QVERIFY(QLineF(document.state().layers.last().center,QPointF(300,190)).length()<2);
    drag(LightingCanvas::Tool::Gradient,{400,200},{350,380});
    QVERIFY(QLineF(document.state().layers.last().center,QPointF(275,280)).length()<2);
    QVERIFY(document.state().layers.last().rotation>45);
    document.history()->undo(); document.history()->undo(); document.history()->undo();
    canvas.select(document.state().layers.last().id); canvas.setMaskTarget(false);
    drag(LightingCanvas::Tool::Eraser,{320,200},{330,200});
    QCOMPARE(document.state().layers.last().effect,EffectKind::LinearGradient);
    QVERIFY(document.state().layers.last().mask.constScanLine(200)[325]<255);
}

void EditorTest::globalColorControls()
{
    ColorEditor editor; editor.setColor(Qt::red); QSignalSpy colors(&editor,&ColorEditor::colorChanged);
    auto* hex=editor.findChild<QLineEdit*>("rgbHex"); hex->setText("#12AB34"); QMetaObject::invokeMethod(hex,"editingFinished",Qt::DirectConnection);
    QCOMPARE(editor.color(),QColor("#12ab34")); QCOMPARE(colors.count(),1);
    hex->setText("#bad"); QMetaObject::invokeMethod(hex,"editingFinished",Qt::DirectConnection); QCOMPARE(editor.color(),QColor("#12ab34")); QCOMPARE(colors.count(),1);
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    for(const auto& name:{"moveEffectTool","pencilTool","lineTool","rectangleTool","ellipseTool","gradientTool","fillTool","eraserTool"}) QVERIFY(window.findChild<QPushButton*>(name));
    QVERIFY(!window.findChild<QToolButton*>("addEffect_circle"));
    window.findChild<QPushButton*>("newLayer")->click();
    QVERIFY(!QApplication::activeModalWidget()); QCOMPARE(window.document().state().layers.last().effect,EffectKind::Paint);
    QCOMPARE(window.document().render().pixelColor(320,200).alpha(),0);
    window.document().history()->undo();
    window.document().addLayer(EffectKind::LinearGradient); auto* stops=window.findChild<ColorListEditor*>("gradientColors");
    QCOMPARE(stops->colors().size(),2);
    for(auto* button:stops->findChildren<QPushButton*>()) if(button->text()=="Add") button->click();
    QCOMPARE(window.document().state().layers[0].gradientColors.size(),3);
    window.document().history()->undo(); QVERIFY(window.document().state().layers[0].gradientColors.isEmpty());
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("pencilTool")->click();
    const auto revision=window.document().revision(); const auto oldFrame=window.document().render();
    auto* foreground=window.findChild<ColorEditor*>("effectColor")->findChild<QLineEdit*>("rgbHex"); foreground->setText("#22AA66"); QMetaObject::invokeMethod(foreground,"editingFinished",Qt::DirectConnection);
    QCOMPARE(window.document().revision(),revision); QCOMPARE(window.document().render(),oldFrame);

    for(auto* value:window.findChildren<QDoubleSpinBox*>()) QVERIFY2(!value->toolTip().isEmpty(),qPrintable(value->objectName()));
    for(auto* slider:window.findChildren<QSlider*>()) QVERIFY2(!slider->toolTip().isEmpty(),qPrintable(slider->accessibleName()));
    window.document().history()->setClean();
}

void EditorTest::visualWorkspace()
{
    QDir().mkpath(artifactDirectory());
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    window.resize(1200,800); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas"); QVERIFY(canvas->isVisible());
    QVERIFY(canvas->width()>=360); QVERIFY(canvas->height()>=280);
    auto* tabs=window.findChild<QTabWidget*>("layerInspectorTabs"); QVERIFY(!tabs->isEnabled());
    const int before=window.document().history()->count();
    QVERIFY(!window.findChild<QPushButton*>("effectPresets"));
    QCOMPARE(window.document().history()->count(),before); QVERIFY(window.document().state().layers.isEmpty());
    addEffect(window,EffectKind::Star); QVERIFY(tabs->isEnabled());
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");
    QCOMPARE(tree->topLevelItem(0)->data(0,Qt::UserRole+1).toString(),QString("Star"));
    QVERIFY(!window.findChild<QDoubleSpinBox*>("effectGeometry0")->isVisible());
    QVERIFY(!window.findChild<QDoubleSpinBox*>("particleSeed")->isVisible());
    const auto old=window.previewFrame(); window.findChild<QSlider*>("layerTransparency")->setValue(80);
    QVERIFY(window.previewFrame()!=old); QVERIFY(!window.findChild<LightingCanvas*>("hardwareLivePreview")->isVisible());
    window.document().history()->undo(); QCOMPARE(window.previewFrame(),old);
    QSignalSpy output(&window,&LightingWindow::outputRequested);
    QVERIFY(!window.findChild<QAction*>("reviewOutput")->isEnabled());
    window.findChild<QAction*>("reviewOutput")->trigger(); QCOMPARE(output.count(),0);
    window.findChild<QAction*>("workspaceHardware")->trigger();
    QCOMPARE(window.findChild<QStackedWidget*>("applicationPages")->currentIndex(),0);
    QCOMPARE(window.findChild<QTabWidget*>("lightingViews")->currentIndex(),2);
    window.findChild<QAction*>("workspaceEffects")->trigger();
    tabs->setCurrentIndex(2);
    window.findChild<QPushButton*>("pencilTool")->click();
    QVERIFY(!window.findChild<QDoubleSpinBox*>("effectGeometry0")->isVisible());
    tabs->setCurrentIndex(0); window.findChild<QPushButton*>("moveEffectTool")->click();
    window.resize(1060,680); QCoreApplication::processEvents(); QVERIFY(canvas->width()>=360);
    const auto center=canvas->viewportPoint({320,200}); QVERIFY(canvas->rect().contains(center.toPoint()));
    QVERIFY(window.grab().save(artifactDirectory()+"/studio-compact.png"));
    window.document().history()->setClean();
}

void EditorTest::channelScopesAndClocks()
{
    const auto profile=channelProfile(); LightingDocument document(catalog(),nullptr,{profile});
    const auto first=document.addComponent("test.strip"), second=document.addComponent("test.strip");
    ChannelAssignment a; a.endpoint="first"; a.profileId=profile.id; a.channelId="Direct"; a.software=true; a.placements={first};
    auto b=a; b.id=QUuid::createUuid(); b.endpoint="second"; b.placements={second}; b.timeScale=2; b.timeOffset=0.25;
    document.assignChannel(a); document.assignChannel(b);
    document.addLayer(); document.addLayer();
    document.edit("Separate channels",[&](LightingState& state) {
        state.layers[0].color=Qt::red; state.layers[0].allChannels=false; state.layers[0].channelTargets={a.id};
        state.layers[1].color=Qt::blue; state.layers[1].allChannels=false; state.layers[1].channelTargets={b.id};
    });
    QCOMPARE(document.renderForChannel(a.id,0).pixelColor(80,80),QColor(Qt::red));
    QCOMPARE(document.renderForChannel(b.id,0).pixelColor(80,80),QColor(Qt::blue));
    const auto sampled=document.sampleChannels(document.render(),0);
    QCOMPARE(sampled[a.id][0],QColor(Qt::red)); QCOMPARE(sampled[b.id][0],QColor(Qt::blue));
    document.edit("Separate preview components",[&](auto& state) { for(auto& placement:state.placements) if(placement.id==second) placement.origin={240,80}; });
    LightingCanvas live(document,LightingCanvas::Context::Layout); live.resize(800,600); live.setPreviewOnly(); live.show();
    QVERIFY(QTest::qWaitForWindowExposed(&live)); live.setPreviewFrame(document.render(),0); const auto pixels=live.grab().toImage();
    QCOMPARE(pixels.pixelColor((live.viewportPoint({80,80})*pixels.devicePixelRatio()).toPoint()),QColor(Qt::red));
    QCOMPARE(pixels.pixelColor((live.viewportPoint({240,80})*pixels.devicePixelRatio()).toPoint()),QColor(Qt::blue));
    const auto outputBefore=document.sampleChannels(document.render(),0);const auto historyBefore=document.history()->index();
    live.setPreviewFrame(document.render(),0,a.id);const auto scopedPixels=live.grab().toImage();
    QCOMPARE(scopedPixels.pixelColor((live.viewportPoint({80,80})*scopedPixels.devicePixelRatio()).toPoint()),QColor(Qt::red));
    QVERIFY(scopedPixels.pixelColor((live.viewportPoint({240,80})*scopedPixels.devicePixelRatio()).toPoint()).blue()<100);
    QCOMPARE(document.sampleChannels(document.render(),0),outputBefore);QCOMPARE(document.history()->index(),historyBefore);
    live.setPreviewFrame(document.render(),0);QCOMPARE(live.grab().toImage(),pixels);


    QCOMPARE(document.channelTime(b.id,1),2.25); QCOMPARE(document.channelTime(b.id,86400),86400.0);
    document.edit("Pulse",[](LightingState& state) { state.layers[1].pulse=1; });
    QVERIFY(document.renderForChannel(b.id,0).pixelColor(80,80).alpha()<255);
    b.timeScale=0; document.assignChannel(b);
    QCOMPARE(document.renderForChannel(b.id,0),document.renderForChannel(b.id,20));
    document.edit("No hardware target",[](LightingState& state) { state.layers[0].channelTargets.clear(); });
    QCOMPARE(document.renderForChannel(a.id,0).pixelColor(80,80).alpha(),0);
    document.history()->undo(); QCOMPARE(document.renderForChannel(a.id,0).pixelColor(80,80),QColor(Qt::red));
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid target",[](LightingState& state) {
        state.layers[0].channelTargets={QUuid::createUuid()};
    }),std::invalid_argument);
    auto invalid=a; invalid.timeScale=-1; QVERIFY_EXCEPTION_THROWN(document.assignChannel(invalid),std::invalid_argument);
    QTemporaryDir directory; const auto file=directory.filePath("scopes.lighting.json"); document.save(file);
    LightingDocument loaded({},nullptr,{profile}); loaded.load(file);
    QCOMPARE(loaded.renderForChannel(a.id,0),document.renderForChannel(a.id,0));
    QCOMPARE(loaded.state().layers[0].channelTargets,QVector<QUuid>{a.id});
    QCOMPARE(loaded.state().assignments[1].timeScale,0.0);
    QFile input(file); QVERIFY(input.open(QIODevice::ReadOnly)); auto root=QJsonDocument::fromJson(input.readAll()).object(); input.close();
    root.insert("schemaVersion",8); auto layers=root.value("layers").toArray(); auto assignments=root.value("assignments").toArray();
    for(int i=0;i<layers.size();++i) { auto json=layers[i].toObject(); json.remove("targets");json.remove("locked");json.remove("parentId");json.remove("container"); json.remove("gradientColors"); json.remove("gradientPositions"); layers[i]=json; }
    for(int i=0;i<assignments.size();++i) { auto json=assignments[i].toObject(); json.remove("timeScale"); json.remove("timeOffset"); assignments[i]=json; }
    root.insert("layers",layers); root.insert("assignments",assignments);
    auto oldPlacements=root["placements"].toArray();for(int i=0;i<oldPlacements.size();++i){auto item=oldPlacements[i].toObject();item.remove("locked");oldPlacements[i]=item;}root["placements"]=oldPlacements;
    QVERIFY(input.open(QIODevice::WriteOnly)); input.write(QJsonDocument(root).toJson()); input.close(); loaded.load(file);
    QVERIFY(loaded.state().layers[0].allChannels); QCOMPARE(loaded.state().assignments[1].timeScale,1.0);
    auto native=a; native.software=false; document.assignChannel(native);
    QVERIFY(document.state().layers[0].channelTargets.isEmpty()); QVERIFY(!document.state().layers[0].allChannels);

    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{profile});
    const auto instance=window.document().addComponent("test.strip"); auto configured=a; configured.placements={instance};
    window.document().assignChannel(configured); window.document().addLayer();
    auto* tree=window.findChild<QTreeWidget*>("effectLayers"); tree->setCurrentItem(tree->topLevelItem(0),1);
    auto* all=window.findChild<QCheckBox*>("allChannels"); all->setChecked(false);
    auto* targets=window.findChild<QListWidget*>("layerChannelTargets"); QCOMPARE(targets->count(),1);
    targets->item(0)->setCheckState(Qt::Checked);
    QTRY_COMPARE(window.document().state().layers[0].channelTargets,QVector<QUuid>{a.id});
    auto* preview=window.findChild<QComboBox*>("previewChannel"); QCOMPARE(preview->count(),2); preview->setCurrentIndex(1);
    // Owner screenshot 2026-12-07: entries named by the endpoint path were cut to unreadable ends; the path is the tooltip.
    QVERIFY(!preview->itemText(1).contains(a.endpoint)); QVERIFY(preview->itemData(1,Qt::ToolTipRole).toString().contains(a.endpoint));
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));window.findChild<QAction*>("workspaceEffects")->trigger();
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());QCOMPARE(preview->currentIndex(),1);
    window.findChild<QAction*>("splitHardwarePreview")->setChecked(true);
    auto* hardware=window.findChild<LightingCanvas*>("hardwareLivePreview");QVERIFY(hardware);
    const auto canonical=window.document().render();const auto cleanIndex=window.document().history()->index();
    preview->setCurrentIndex(0);const auto allHardware=hardware->grab().toImage();
    // Add a second output so switching scope changes actual preview pixels, not only the combo label.
    const auto other=window.document().addComponent("test.strip");auto otherAssignment=b;otherAssignment.placements={other};
    window.document().edit("Separate second output",[&](auto& state){state.placements.last().origin={240,80};});window.document().assignChannel(otherAssignment);
    preview->setCurrentIndex(0);const auto global=window.document().render();const auto output=window.document().sampleChannels(global,0);
    const auto index=window.document().history()->index();const auto visibleAll=hardware->grab().toImage();
    preview->setCurrentIndex(preview->findData(a.id));const auto visibleScoped=hardware->grab().toImage();
    QVERIFY(visibleAll!=visibleScoped);QCOMPARE(window.document().render(),global);
    QCOMPARE(window.document().sampleChannels(global,0),output);QCOMPARE(window.document().history()->index(),index);
    window.document().history()->setClean();
}

// Owner report 2026-12-03: with one output in the preview scope, the other outputs' artwork dimmed but their LEDs kept a
// full white outline and a bright number. The whole LED of another output must stay dark.
void EditorTest::scopedPreviewDimsForeignLeds()
{
    const auto profile=channelProfile(); LightingDocument document(catalog(),nullptr,{profile});
    const auto first=document.addComponent("test.strip"), second=document.addComponent("test.strip");
    ChannelAssignment a; a.endpoint="first"; a.profileId=profile.id; a.channelId="Direct"; a.software=true; a.placements={first};
    auto b=a; b.id=QUuid::createUuid(); b.endpoint="second"; b.placements={second};
    document.assignChannel(a); document.assignChannel(b);
    document.addLayer(); document.addLayer();
    document.edit("Black for the first, white for the second",[&](LightingState& state) {
        state.layers[0].color=Qt::black; state.layers[0].allChannels=false; state.layers[0].channelTargets={a.id};
        state.layers[1].color=Qt::white; state.layers[1].allChannels=false; state.layers[1].channelTargets={b.id};
        // Large LEDs, so their numbers are drawn too; LEDs at origin + 0, 120, 240.
        for(auto& placement:state.placements) { placement.scale={6,6}; placement.origin=placement.id==second ? QPointF(360,200) : QPointF(40,200); }
    });
    LightingCanvas canvas(document,LightingCanvas::Context::Layout); canvas.resize(900,600); canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    QImage image;
    const auto brightest=[&](QPointF world) {
        // Inside the LED only: the faded artwork around it may be light.
        const double unit=QLineF(canvas.viewportPoint({0,0}),canvas.viewportPoint({1,0})).length();
        const double ratio=image.devicePixelRatio(), radius=(hardwarePreviewLedRadius(document.catalog()["test.strip"],{6,6})*unit-1)*ratio;
        const auto center=canvas.viewportPoint(world)*ratio; int most=0;
        for(int y=int(center.y()-radius);y<=int(center.y()+radius);++y) for(int x=int(center.x()-radius);x<=int(center.x()+radius);++x)
            if(image.rect().contains(x,y) && QLineF(center,QPointF(x,y)).length()<=radius) most=std::max(most,image.pixelColor(x,y).lightness());
        return most;
    };
    canvas.setPreviewFrame(document.render(),0); image=canvas.grab().toImage();
    QVERIFY(brightest({480,200})>200); // unscoped, the second output's middle LED is white
    canvas.setPreviewFrame(document.render(),0,a.id); image=canvas.grab().toImage();
    QVERIFY2(brightest({480,200})<128,qPrintable(QString::number(brightest({480,200}))));
}

void EditorTest::sessionRecovery()
{
    QTemporaryDir directory;
    QSettings settings(directory.filePath("settings.ini"),QSettings::IniFormat);
    const auto recovery=directory.filePath("recovery.lighting.json");
    const auto project=directory.filePath("saved.lighting.json");
    {
        LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
        AppSession session(window,settings,recovery);
        window.document().addLayer();
        const auto index=window.document().history()->index();
        QVERIFY(session.writeRecovery()); QVERIFY(QFileInfo::exists(recovery));
        QCOMPARE(window.document().history()->index(),index); QVERIFY(!window.document().history()->isClean());
    }
    {
        LightingWindow window({},[] { return QVector<ProfileCandidate>{}; });
        AppSession session(window,settings,recovery); bool asked=false;
        session.restore([&] { asked=true; return true; }); QVERIFY(asked);
        QCOMPARE(window.document().state().layers.size(),1); QVERIFY(!window.document().history()->isClean());
        QCoreApplication::processEvents(); QVERIFY(QFileInfo::exists(recovery));
        QVERIFY(session.writeRecovery());
        window.document().save(project); window.loadProject(project);
        QCoreApplication::processEvents(); QVERIFY(!QFileInfo::exists(recovery));
        window.close(); QCOMPARE(settings.value("project/path").toString(),project);
    }
    {
        LightingWindow window({},[] { return QVector<ProfileCandidate>{}; });
        AppSession session(window,settings,recovery); bool asked=false;
        session.restore([&] { asked=true; return true; }); QVERIFY(!asked);
        QCOMPARE(window.projectFile(),project); QCOMPARE(window.document().state().layers.size(),1);
        QVERIFY(window.document().history()->isClean());
        window.document().addLayer();
        AppSession cannotWrite(window,settings,directory.path());
        QVERIFY(!cannotWrite.writeRecovery()); QVERIFY(!window.document().history()->isClean());
        window.document().history()->setClean(); window.close();
    }
    QVERIFY(QFile::copy(project,recovery));
    {
        LightingWindow window({},[] { return QVector<ProfileCandidate>{}; });
        AppSession session(window,settings,recovery); session.restore([] { return false; });
        QVERIFY(!QFileInfo::exists(recovery)); QCOMPARE(window.document().state().layers.size(),1);
    }
}

void EditorTest::recoveryDuringContinuousEdits()
{
    QTemporaryDir directory;QSettings settings(directory.filePath("settings.ini"),QSettings::IniFormat);
    const auto recovery=directory.filePath("recovery.json");
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    AppSession session(window,settings,recovery);window.document().addEmptyLayer();
    QTimer edits;edits.setInterval(100);int revision=0;
    connect(&edits,&QTimer::timeout,&window,[&] {
        window.document().edit("Continuous edit",[&](auto& state){state.layers[0].name=QString::number(++revision);});
    });edits.start();
    // No two-second idle gap occurs: recovery must still advance while editing continues.
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(recovery),3500);
    LightingDocument saved(catalog());saved.load(recovery);const auto first=saved.state().layers[0].name;
    const auto newer=[&] {saved.load(recovery);return saved.state().layers[0].name!=first;};
    QTRY_VERIFY_WITH_TIMEOUT(newer(),3500);
    QVERIFY(edits.isActive());QVERIFY(!window.document().history()->isClean());
    edits.stop();window.document().history()->setClean();
}

void EditorTest::recoveryTimerFailureAndCleanState()
{
    QTemporaryDir directory;QSettings settings(directory.filePath("settings.ini"),QSettings::IniFormat);
    const auto parent=directory.filePath("blocked"),recovery=parent+"/recovery.json";
    QFile blocker(parent);QVERIFY(blocker.open(QIODevice::WriteOnly));blocker.close();
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    AppSession session(window,settings,recovery);window.document().addEmptyLayer();
    QTRY_VERIFY_WITH_TIMEOUT(window.statusBar()->currentMessage().startsWith("Recovery save failed:"),3500);
    QVERIFY(!QFileInfo::exists(recovery));QVERIFY(!window.document().history()->isClean());
    QVERIFY(blocker.remove());QVERIFY(QDir().mkpath(parent));
    window.document().edit("Retry recovery",[](auto& state){state.layers[0].name="Retried";});
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(recovery),3500);
    LightingDocument saved(catalog());saved.load(recovery);QCOMPARE(saved.state().layers[0].name,QString("Retried"));
    window.document().edit("Pending edit",[](auto& state){state.layers[0].name="Pending";});
    window.document().history()->setClean();QCoreApplication::processEvents();
    QVERIFY(!QFileInfo::exists(recovery));QTest::qWait(2200);QVERIFY(!QFileInfo::exists(recovery));
    // Undo away from a saved state must arm recovery again, without marking the document saved.
    window.document().history()->undo();QVERIFY(!window.document().history()->isClean());
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(recovery),3500);
    window.document().history()->setClean();QCoreApplication::processEvents();
    QVERIFY(!QFileInfo::exists(recovery));QVERIFY(QDir(parent).entryList(QDir::Files).isEmpty());
}

void EditorTest::headerArtworkFits_data()
{
    QTest::addColumn<QSize>("viewport");
    QTest::newRow("minimum-width")<<QSize(240,100);
    QTest::newRow("normal")<<QSize(1440,180);
    QTest::newRow("wide")<<QSize(2560,180);
}

void EditorTest::headerArtworkFits()
{
    QFETCH(QSize,viewport);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    std::unique_ptr<QWidget> banner(studioBanner(nullptr,viewport.height()));banner->resize(viewport);
    const auto grab=banner->grab();const auto pixels=grab.toImage().convertToFormat(QImage::Format_RGB32);
    const QPixmap source(":/branding/lighting-studio-banner.png");QVERIFY(!source.isNull());
    QRect occupied;const auto background=studioThemeColor("@surround").rgb();
    for(int y=0;y<pixels.height();++y)for(int x=0;x<pixels.width();++x)
        if(pixels.pixel(x,y)!=background)occupied=occupied.united(QRect(x,y,1,1));
    QVERIFY(!occupied.isEmpty());
    // Inspect the painted bounds, not a reference rendered with the production scaling formula.
    const auto rounding=std::ceil(grab.devicePixelRatio());
    QVERIFY(std::abs(qint64(occupied.width())*source.height()-qint64(occupied.height())*source.width())<=(source.width()+source.height())*rounding);
    QVERIFY(occupied.width()==pixels.width() || occupied.height()==pixels.height());
    QVERIFY(std::abs(occupied.left()-(pixels.width()-occupied.right()-1))<=rounding);
    QVERIFY(std::abs(occupied.top()-(pixels.height()-occupied.bottom()-1))<=rounding);
    QVERIFY(grab.save(artifactDirectory()+"/header-fit-"+QString::fromLatin1(QTest::currentDataTag())+".png"));
}

// A minimized editor beside the installed service rendered its preview every 16 ms and kept one core
// busy (owner report 2026-11-25, fans spinning up); the service renders the lights itself.
void EditorTest::minimizedPreviewIdle()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    window.setRenderWhenMinimized(false);
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QPushButton*>("playPreview")->setChecked(false); // Exact frame counts, no 16 ms ticks.
    auto* time=window.findChild<QDoubleSpinBox*>("previewTime");QVERIFY(time);
    QSignalSpy frames(&window,&LightingWindow::previewFrameChanged);
    window.showMinimized();QCoreApplication::processEvents();QVERIFY(window.isMinimized());
    frames.clear();
    time->setValue(time->value()+1.5);
    QCOMPARE(frames.size(),0);
    QCOMPARE(window.previewSeconds(),time->value()); // The clock still advances for the service sync.
    window.showNormal();QCoreApplication::processEvents();QVERIFY(!window.isMinimized());
    QCOMPARE(frames.size(),1); // One catch-up frame on restore.
    // Portable mode drives hardware from these frames, so the default keeps rendering while minimized.
    LightingWindow portable(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    portable.show();QVERIFY(QTest::qWaitForWindowExposed(&portable));
    portable.findChild<QPushButton*>("playPreview")->setChecked(false);portable.showMinimized();QCoreApplication::processEvents();
    QSignalSpy portableFrames(&portable,&LightingWindow::previewFrameChanged);
    auto* portableTime=portable.findChild<QDoubleSpinBox*>("previewTime");portableTime->setValue(portableTime->value()+1.5);
    QCOMPARE(portableFrames.size(),1);
}

void EditorTest::savedPicturesFollowPixelEdits()
{
    // Saving reuses each picture's PNG bytes (owner measurement 2026-12-07); a changed image or mask must still be saved anew.
    LightingDocument doc(catalog()); doc.addLayer(EffectKind::Image);
    QImage image(40,30,QImage::Format_ARGB32); image.fill(Qt::blue);
    doc.edit("Image fixture",[&](auto& state){ state.layers.last().image=image; });
    QTemporaryDir dir; const auto first=dir.filePath("a.json"),second=dir.filePath("b.json");
    doc.save(first,false);
    doc.edit("Move",[](auto& state){ state.layers.last().center={100,80}; });
    doc.save(second,false);
    const auto imagePng=[](const QString& file) { QFile f(file); f.open(QIODevice::ReadOnly);
        return QJsonDocument::fromJson(f.readAll()).object().value("layers").toArray().last().toObject().value("imagePng").toString(); };
    QCOMPARE(imagePng(second),imagePng(first)); // moved, not changed
    doc.edit("Pixel",[](auto& state){ state.layers.last().image.setPixel(3,4,qRgb(255,0,0)); state.layers.last().mask.scanLine(5)[6]=0; });
    doc.save(second,false); QVERIFY(imagePng(second)!=imagePng(first));
    LightingDocument loaded(catalog()); loaded.load(second);
    QCOMPARE(QColor(loaded.state().layers.last().image.pixel(3,4)),QColor(Qt::red));
    QCOMPARE(QColor(loaded.state().layers.last().image.pixel(5,5)),QColor(Qt::blue));
    QCOMPARE(int(loaded.state().layers.last().mask.constScanLine(5)[6]),0);
    QCOMPARE(int(loaded.state().layers.last().mask.constScanLine(5)[7]),255);
}

void EditorTest::cropImageEditorContract()
{
    LightingDocument doc(catalog());const auto id=doc.addLayer(EffectKind::Image);
    QImage image(200,100,QImage::Format_ARGB32);image.fill(Qt::blue);
    doc.edit("Crop fixture",[&](auto& state){auto& layer=state.layers.last();layer.image=image;layer.center={320,200};layer.extent={400,200};layer.rotation=30;});
    LightingCanvas canvas(doc,LightingCanvas::Context::Effects);canvas.resize(1000,700);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(id);canvas.setCropTool(true);
    const auto original=doc.state().layers.last();const auto frame=doc.render();const auto history=doc.history()->index();
    const auto drag=[&](QPointF a,QPointF b) {
        const auto transform=effectTransform(doc.state().layers.last());
        const auto from=canvas.viewportPoint(transform.map(a)).toPoint(),to=canvas.viewportPoint(transform.map(b)).toPoint();
        QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from);QTest::mouseMove(&canvas,to);QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,to);
    };
    drag({-.25,-.25},{.25,.25});QCOMPARE(doc.history()->index(),history);QCOMPARE(doc.render(),frame);
    QTest::keyClick(&canvas,Qt::Key_Escape);QCOMPARE(doc.state().layers.last().crop,original.crop);
    drag({.25,.25},{-.25,-.25});QTest::keyClick(&canvas,Qt::Key_Return);
    QCOMPARE(doc.history()->index(),history+1);const auto cropped=doc.state().layers.last();
    QVERIFY(std::abs(cropped.crop.x()-.25)<.01);QVERIFY(std::abs(cropped.crop.width()-.5)<.01);
    QVERIFY(QLineF(cropped.center,original.center).length()<2);QVERIFY(std::abs(cropped.extent.width()-200)<2);
    QCOMPARE(cropped.rotation,original.rotation);QCOMPARE(cropped.image,image);
    doc.history()->undo();QCOMPARE(doc.render(),frame);
    drag({-.25,-.25},{.25,.25});
    const auto center=canvas.viewportPoint(original.center).toPoint();QTest::mouseDClick(&canvas,Qt::LeftButton,Qt::NoModifier,center);
    QCOMPARE(doc.history()->index(),history+1);QVERIFY(doc.state().layers.last().crop.width()<.51);
    const auto once=doc.state().layers.last();drag({0,-.5},{.5,.5});QTest::keyClick(&canvas,Qt::Key_Enter);
    const auto twice=doc.state().layers.last();QVERIFY(twice.crop.width()<once.crop.width()*.52);
    QCOMPARE(twice.image,image);doc.history()->undo();QCOMPARE(doc.state().layers.last().crop,once.crop);
    canvas.setCropTool(false);canvas.setCropTool(true);const auto before=doc.history()->index();
    drag({0,0},{0,0});QTest::keyClick(&canvas,Qt::Key_Return);QCOMPARE(doc.history()->index(),before);
    QTest::keyClick(&canvas,Qt::Key_Escape);
    while(doc.history()->index()>history)doc.history()->undo();
    drag({-.25,-.25},{.25,.25});drag({.25,.25},{.3,.3});drag({0,0},{.05,.03});
    QCOMPARE(doc.history()->index(),history);QTest::keyClick(&canvas,Qt::Key_Return);
    const auto moved=doc.state().layers.last();QVERIFY(std::abs(moved.crop.width()-.55)<.02);
    const auto expectedCenter=effectTransform(original).map(QPointF(.075,.055));
    QVERIFY(QLineF(moved.center,expectedCenter).length()<3);QCOMPARE(moved.image,image);
    doc.history()->setClean();
}

void EditorTest::windowBackgroundResizes()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    QVERIFY(!window.findChild<QWidget*>("studioArtworkBanner"));
    const QPixmap source(":/branding/lighting-studio-background.png");
    QCOMPARE(source.size(),QSize(3840,2160));
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    for(const auto size:{QSize(960,900),QSize(1440,940),QSize(2560,1440),QSize(1180,940),QSize(959,900)}) {
        window.resize(size);QCoreApplication::processEvents();
        auto* logo=window.findChild<QLabel*>("studioBrand");QVERIFY(logo && logo->isVisible());
        QVERIFY(logo->width()>=logo->pixmap().width());
        QCOMPARE(logo->pixmap().height(),56); // Slim header (2026-11-26); transparent margins trimmed.
        QVERIFY(logo->height()>=56);
        // The logo sits at the right end of its row.
        auto* row=window.findChild<QToolBar*>("workspaceNavigation");
        QVERIFY(logo->mapTo(row,QPoint(logo->width(),0)).x()>row->width()-80);
        // Render the window itself without children to exercise cover cropping and overlay.
        QPixmap actual(window.size());actual.fill(Qt::magenta);
        window.render(&actual,QPoint(),QRegion(),QWidget::DrawWindowBackground);
        const qreal scale=std::max(qreal(window.width())/source.width(),qreal(window.height())/source.height());
        const QSizeF crop(window.width()/scale,window.height()/scale);
        QPixmap expected(window.size());QPainter paint(&expected);
        paint.setRenderHint(QPainter::SmoothPixmapTransform);
        paint.drawPixmap(QRectF(window.rect()),source,QRectF(QPointF((source.width()-crop.width())/2,(source.height()-crop.height())/2),crop));
        paint.fillRect(window.rect(),QColor(4,12,22,205));paint.end();
        QCOMPARE(actual.toImage(),expected.toImage());
    }
    window.resize(1440,940);QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/window-background.png"));
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");QVERIFY(canvas);
    const QPoint sample(31,81); // Away from grid dots, captions and controls on the empty workplane.
    const auto canvasPixels=canvas->grab().toImage();
    const auto nativeSample=(QPointF(sample)*canvasPixels.devicePixelRatio()).toPoint();
    QVERIFY(canvasPixels.pixelColor(nativeSample)!=studioThemeColor("@surround"));
    LightingCanvas standalone(window.document(),LightingCanvas::Context::Layout);
    standalone.resize(640,480);standalone.show();QVERIFY(QTest::qWaitForWindowExposed(&standalone));
    const auto standalonePixels=standalone.grab().toImage();
    QCOMPARE(standalonePixels.pixelColor((QPointF(sample)*standalonePixels.devicePixelRatio()).toPoint()),studioThemeColor("@surround"));

}

void EditorTest::maskInspectorMakesScopeExplicit()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    auto& doc=window.document();const auto root=doc.addEmptyLayer(),child=doc.addLayer(EffectKind::StaticColor,root);
    doc.edit("Name mask targets",[&](auto& state){state.layers[0].name="Base group";state.layers[1].name="Glow";});
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");
    const auto select=[&](const QUuid& id) {
        for(auto* item:tree->findItems("*",Qt::MatchWildcard|Qt::MatchRecursive,0))
            if(item->data(0,Qt::UserRole).toUuid()==id){tree->setCurrentItem(item);return true;}
        return false;
    };
    QVERIFY(select(child));window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(2);
    auto* scope=window.findChild<QLabel*>("maskScopeSummary");auto* applied=window.findChild<QCheckBox*>("maskEnabled");
    auto* preview=window.findChild<QCheckBox*>("maskPreview");QVERIFY(scope);QVERIFY(applied);QVERIFY(preview);
    QVERIFY(scope->text().contains("Base group > Glow"));QVERIFY(scope->text().contains("only this effect"));
    QVERIFY(window.findChild<QLabel*>("layerEditingContext")->text().contains("Glow"));
    const auto source=doc.state().layers[1];applied->setChecked(false);const auto visible=doc.render();
    window.findChild<QPushButton*>("maskHideAll")->click();
    QCOMPARE(doc.state().layers[1].mask.constScanLine(200)[320],uchar(0));QVERIFY(!doc.state().layers[1].maskEnabled);
    QCOMPARE(doc.render(),visible);QVERIFY(scope->text().contains("Bypassed"));
    QCOMPARE(doc.state().layers[1].color,source.color);QCOMPARE(doc.state().layers[1].effect,source.effect);
    const int history=doc.history()->count();preview->setChecked(true);QCOMPARE(doc.render(),visible);QCOMPARE(doc.history()->count(),history);
    applied->setChecked(true);QCOMPARE(doc.render().pixelColor(320,200).alpha(),0);
    QVERIFY(select(root));QVERIFY(scope->text().contains("combined layer"));
    const auto count=doc.history()->count();QVERIFY(select(child));QVERIFY(select(root));QCOMPARE(doc.history()->count(),count);
    window.findChild<QPushButton*>("maskHideAll")->click();
    QCOMPARE(doc.state().layers[0].mask.constScanLine(200)[320],uchar(0));
    doc.history()->undo();QCOMPARE(doc.state().layers[0].mask.constScanLine(200)[320],uchar(255));
    doc.history()->setClean();
}

void EditorTest::maskBrushPresetsAndEraser()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    addEffect(window,EffectKind::Circle);window.resize(1440,1200);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tabs=window.findChild<QTabWidget*>("layerInspectorTabs");tabs->setCurrentIndex(2);
    auto* value=window.findChild<QDoubleSpinBox*>("maskPaintValue");auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    auto* hint=window.findChild<QLabel*>("maskBrushSummary");QVERIFY(value);QVERIFY(hint);
    auto* reveal=window.findChild<QPushButton*>("maskRevealBrush");
    auto* hide=window.findChild<QPushButton*>("maskHideBrush");
    reveal->click();QCOMPARE(value->value(),255.);QCOMPARE(canvas->tool(),LightingCanvas::Tool::Pencil);
    QVERIFY(reveal->isChecked());QVERIFY(!hide->isChecked());
    QVERIFY(hint->text().contains("100%"));value->setValue(-1);QCOMPARE(value->value(),0.);
    value->setValue(256);QCOMPARE(value->value(),255.);value->setValue(127.5);QVERIFY(hint->text().contains("50%"));
    QVERIFY(!reveal->isChecked());QVERIFY(!hide->isChecked());
    reveal->click();
    window.findChild<QPushButton*>("eraserTool")->click();QVERIFY(hint->text().contains("regardless"));
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());
    QVERIFY(window.document().state().layers.last().mask.constScanLine(200)[320]<32);
    window.document().history()->undo();QCOMPARE(window.document().state().layers.last().mask.constScanLine(200)[320],uchar(255));
    QVERIFY(!reveal->isChecked());QVERIFY(!value->isEnabled());
    hide->click();QCOMPARE(value->value(),0.);QCOMPARE(canvas->tool(),LightingCanvas::Tool::Pencil);
    QVERIFY(hide->isChecked());QVERIFY(value->isEnabled());
    window.findChild<QCheckBox*>("maskPreview")->setChecked(true);
    QCoreApplication::processEvents();QVERIFY(window.grab().save(artifactDirectory()+"/mask-inspector-clear.png"));
    window.document().history()->setClean();
}

void EditorTest::neutralContainerPreservesStandaloneSources()
{
    // Feasibility proof for the layer proposal only; creation rules and old documents stay unchanged.
    for(const auto& definition:effectDefinitions()) {
        if(!isPattern(definition.kind) && definition.kind!=EffectKind::Fireworks && definition.kind!=EffectKind::Lightning && definition.kind!=EffectKind::Starfield)continue;
        LightingDocument original(catalog());original.addLayer(definition.kind);
        auto grouped=original.state();EffectLayer root;root.effect=EffectKind::Paint;root.container=true;
        root.mask=LightingDocument::whiteMask();root.extent=LightingDocument::canvasSize();
        grouped.layers[0].parentId=root.id;grouped.layers.prepend(root);
        for(double time:{0.,.37,2.,86400.}) {
            const auto expected=original.render(time),actual=LightingDocument::render(grouped,time);
            QVERIFY2(actual==expected,qPrintable(definition.id+" differs in a neutral container at "+QString::number(time)));
        }
    }
}

void EditorTest::channelAssignments()
{
    const auto profile=channelProfile();
    auto otherProfile=profile; otherProfile.id="other.device";
    LightingDocument document(catalog(), nullptr, {profile,otherProfile});
    const auto first=document.addComponent("test.strip"), second=document.addComponent("test.strip");
    document.edit("Position", [](LightingState& state) { state.placements[1].origin={200,80}; });
    ChannelAssignment direct; direct.endpoint="fake://one"; direct.profileId=profile.id; direct.channelId="Direct";
    direct.software=true; direct.placements={second,first}; document.assignChannel(direct);
    ChannelAssignment native; native.endpoint=direct.endpoint; native.profileId=profile.id; native.channelId="Native";
    native.native.id="breathing"; native.native.colors={{1,2,3},{200,100,50}};
    native.native.brightness=3; native.native.speed=2; native.native.inward=true; document.assignChannel(native);
    QImage frame(LightingDocument::canvasSize(),QImage::Format_ARGB32); frame.fill(Qt::transparent);
    frame.setPixelColor(80,80,Qt::red); frame.setPixelColor(100,80,Qt::green); frame.setPixelColor(120,80,Qt::blue);
    frame.setPixelColor(240,80,QColor(200,100,50,128));
    auto samples=document.sampleChannels(frame);
    QCOMPARE(samples.size(),1); QVERIFY(!samples.contains(native.id));
    QCOMPARE(samples[direct.id].size(),6); QCOMPARE(samples[direct.id][0],QColor(100,50,25));
    QCOMPARE(samples[direct.id][3],QColor(Qt::blue)); QCOMPARE(samples[direct.id][5],QColor(Qt::red));
    auto reversed=direct; reversed.placements={first,second}; document.assignChannel(reversed);
    QCOMPARE(document.sampleChannels(frame)[direct.id][0],QColor(Qt::blue));
    document.history()->undo(); QCOMPARE(document.sampleChannels(frame),samples);
    // Shared positions (docs/JARGB2_TOPOLOGY_TEST.md): the earlier chain item supplies overlapping outputs.
    auto shared=direct; shared.starts={{second,1},{first,1}}; document.assignChannel(shared);
    QCOMPARE(document.sampleChannels(frame)[direct.id],samples[direct.id].mid(0,3));
    {
        // Layout shows exactly what the hardware gets: both strips repeat the first one's colors.
        const auto preview=document.previewComponentColors(frame);
        QCOMPARE(preview[first],preview[second]); QCOMPARE(preview[second],document.sampleChannels(frame)[direct.id]);
        QString secondName; for(const auto& placement:document.state().placements) if(placement.id==second) secondName=document.componentName(placement);
        QCOMPARE(document.sharedColorNotes().value(first),"Same as "+secondName.mid(secondName.lastIndexOf('#')));
        QCOMPARE(document.sharedColorNotes().value(second),QString("Color source"));
        QCOMPARE(sharedColorNote(chainSharing({6,15},{1,1})[1],1,{"Fan","Strip"}),QString("LEDs 1-6 same as Fan"));
        QCOMPARE(sharedColorNote(chainSharing({6,6},{1,1})[1],1,{"Fan #2","Fan #3"}),QString("Same colors as #2"));
        QVERIFY(sharedColorNote(chainSharing({6,15},{})[1],1,{"Fan","Strip"}).isEmpty());
    }
    {
        QTemporaryDir sharedDirectory; const auto sharedPath=sharedDirectory.filePath("shared.lighting.json"); document.save(sharedPath,false);
        QFile sharedFile(sharedPath); QVERIFY(sharedFile.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(sharedFile.readAll()).object().value("schemaVersion").toInt(),23); sharedFile.close();
        LightingDocument reloaded({},nullptr,{profile}); reloaded.load(sharedPath);
        QCOMPARE(reloaded.sampleChannels(frame),document.sampleChannels(frame));
        // Frame clipping is gated behind schema 24; older schemas must reject the key.
        reloaded.edit("Clip",[](auto& state){auto clip=layer(Qt::red);clip.effect=EffectKind::SineWave;clip.clipToFrame=true;state.layers.prepend(clip);});
        const auto clipPath=sharedDirectory.filePath("clip.lighting.json"); reloaded.save(clipPath,false);
        QFile clipFile(clipPath); QVERIFY(clipFile.open(QIODevice::ReadOnly)); auto clipJson=QJsonDocument::fromJson(clipFile.readAll()).object(); clipFile.close();
        QCOMPARE(clipJson.value("schemaVersion").toInt(),24);
        LightingDocument clipped({},nullptr,{profile}); clipped.load(clipPath); QVERIFY(clipped.state().layers[0].clipToFrame);
        clipJson["schemaVersion"]=23; QVERIFY(clipFile.open(QIODevice::WriteOnly)); clipFile.write(QJsonDocument(clipJson).toJson()); clipFile.close();
        QVERIFY_EXCEPTION_THROWN(clipped.load(clipPath),std::invalid_argument);
    }
    // An explicit position equal to the serial one, and a stale entry for a removed placement, change nothing.
    shared.starts={{first,4},{QUuid::createUuid(),2}}; document.assignChannel(shared);
    QCOMPARE(document.sampleChannels(frame),samples);
    // Positions before an explicit start are unaddressed and stay black.
    shared.placements={second}; shared.starts={{second,3}}; document.assignChannel(shared);
    QCOMPARE(document.sampleChannels(frame)[direct.id],QVector<QColor>({Qt::black,Qt::black})+samples[direct.id].mid(0,3));
    for(int i=0;i<3;++i) document.history()->undo();
    QCOMPARE(document.sampleChannels(frame),samples);
    const int before=document.history()->index();
    auto reject=[&](ChannelAssignment invalid) {
        QVERIFY_EXCEPTION_THROWN(document.assignChannel(invalid),std::invalid_argument);
        QCOMPARE(document.history()->index(),before); QCOMPARE(document.sampleChannels(frame),samples);
    };
    auto invalid=direct; invalid.placements={first,first}; reject(invalid);
    invalid=direct; invalid.placements={QUuid::createUuid()}; reject(invalid);
    invalid=direct; invalid.placements.clear(); reject(invalid);
    invalid=direct; invalid.channelId="Native"; reject(invalid);
    invalid=direct; invalid.id=QUuid::createUuid(); reject(invalid);
    invalid=direct; invalid.id=QUuid::createUuid(); invalid.channelId="Fixed"; reject(invalid);
    invalid=direct; invalid.profileId=otherProfile.id; reject(invalid);
    invalid=native; invalid.native.id="unsupported"; reject(invalid);
    invalid=native; invalid.native.speed=3; reject(invalid);
    invalid=native; invalid.native.colors.clear(); reject(invalid);
    invalid=direct; invalid.endpoint.clear(); reject(invalid);
    invalid=direct; invalid.starts={{first,5}}; reject(invalid); // 5..7 exceeds the six-LED channel.
    QVERIFY_EXCEPTION_THROWN(document.edit("Delete assigned instance",[&](LightingState& state) {
        state.placements.removeIf([&](const auto& item){return item.id==first;});
    }),std::invalid_argument);
    auto expanded=catalog().first(); expanded.positions.append({3,0}); expanded.mapping.append(3);
    QVERIFY_EXCEPTION_THROWN(document.defineComponent(expanded,true),std::invalid_argument);
    QCOMPARE(document.catalog()[expanded.id].positions.size(),3);
    QVERIFY_EXCEPTION_THROWN(document.sampleChannels(QImage()),std::invalid_argument);

    QTemporaryDir directory; const auto path=directory.filePath("channels.lighting.json"); document.save(path);
    LightingDocument loaded({},nullptr,{profile}); loaded.load(path);
    QCOMPARE(loaded.sampleChannels(frame),samples);
    const auto effect=loaded.state().assignments[1].native;
    QCOMPARE(effect.id,QString("breathing")); QCOMPARE(effect.colors.size(),2);
    QCOMPARE(effect.colors[1].r,quint8(200)); QCOMPARE(effect.brightness,3); QCOMPARE(effect.speed,2); QVERIFY(effect.inward);
    LightingDocument unavailable(catalog()); unavailable.addLayer(); const int unchanged=unavailable.history()->index();
    QVERIFY_EXCEPTION_THROWN(unavailable.load(path),std::invalid_argument); QCOMPARE(unavailable.history()->index(),unchanged);
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    const auto original=QJsonDocument::fromJson(file.readAll()).object(); file.close();
    QCOMPARE(original.value("schemaVersion").toInt(),22); // Serial chains remain readable by schema-22 hosts.
    auto write=[&](QJsonObject root) { QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(root).toJson()); file.close(); };
    auto root=original; auto assignments=root.value("assignments").toArray();
    auto malformed=assignments[0].toObject(); malformed.insert("software","true"); assignments[0]=malformed;
    root.insert("assignments",assignments); write(root);
    loaded.addLayer(); const int history=loaded.history()->index();
    QVERIFY_EXCEPTION_THROWN(loaded.load(path),std::invalid_argument); QCOMPARE(loaded.history()->index(),history);
    root=original; root.insert("schemaVersion",7); write(root);
    QVERIFY_EXCEPTION_THROWN(loaded.load(path),std::invalid_argument);
    root.remove("assignments");auto legacyPlacements=root["placements"].toArray();for(int i=0;i<legacyPlacements.size();++i){auto item=legacyPlacements[i].toObject();item.remove("locked");legacyPlacements[i]=item;}root["placements"]=legacyPlacements; write(root); loaded.load(path); QVERIFY(loaded.state().assignments.isEmpty());

    LightingDocument fixed(catalog(),nullptr,{profile}); const auto one=fixed.addComponent("test.strip");
    auto configured=direct; configured.channelId="Fixed"; configured.placements={one};
    QVERIFY_EXCEPTION_THROWN(fixed.assignChannel(configured),std::invalid_argument);
    const auto two=fixed.addComponent("test.strip"); configured.placements.append(two); fixed.assignChannel(configured);
    QCOMPARE(fixed.sampleChannels(frame)[configured.id].size(),6);
    auto positioned=direct; positioned.starts={{first,1}}; const auto positionedJson=channelAssignmentJson(positioned);
    QCOMPARE(parseChannelAssignment(positionedJson,23).starts,positioned.starts);
    QVERIFY_EXCEPTION_THROWN(parseChannelAssignment(positionedJson,22),std::invalid_argument);
    auto bad=channelAssignmentJson(native); auto badNative=bad.value("native").toObject();
    badNative.insert("colors",QJsonArray{QJsonArray{1.5,0,0}}); bad.insert("native",badNative);
    QVERIFY_EXCEPTION_THROWN(parseChannelAssignment(bad),std::invalid_argument);
}

void EditorTest::devicesTreeGroupsByBoard()
{
    // Plan 2026-11-27 Task 2: connectors sit under their board and show the printed label and kind.
    const auto profile=DeviceProfile::load(QString(TEST_COMPONENT_DIR)+"/../profiles/msi-mpg-b850-edge-ti-wifi.json");
    LightingWindow window(loadComponentCatalog(TEST_COMPONENT_DIR),[profile] {
        ProfileCandidate candidate; candidate.profileId=profile.id; candidate.device.path="fake://board";
        return QVector<ProfileCandidate>{candidate};
    },nullptr,{profile});
    window.findChild<QPushButton*>("refreshHeaders")->click();
    auto* tree=window.findChild<QTreeWidget*>("layoutComponents");
    QCOMPARE(tree->topLevelItemCount(),1);
    auto* board=tree->topLevelItem(0);
    QCOMPARE(board->text(0),QString("MSI MPG B850 EDGE TI WIFI (MS-7E62)"));
    QVERIFY(board->data(0,Qt::UserRole+1).toMap().isEmpty());
    QTreeWidgetItem* first=nullptr; QTreeWidgetItem* jrgb=nullptr;
    for(int i=0;i<board->childCount();++i) {
        auto* child=board->child(i); const auto channel=child->data(0,Qt::UserRole+1).toMap().value("channelId").toString();
        if(channel=="JARGB1") first=child;
        if(channel=="JRGB1") jrgb=child;
    }
    QVERIFY(first && jrgb);
    QVERIFY(first->text(0).startsWith("JARGB_V2_1"));
    QVERIFY(first->text(1).contains("5 V ARGB"));
    QVERIFY(!(jrgb->flags() & Qt::ItemIsEnabled));
    QCOMPARE(jrgb->toolTip(0),QString("12 V RGB · not supported yet"));
    tree->setCurrentItem(first);
    auto* attach=window.findChild<QPushButton*>("addHeaderComponents");
    QCOMPARE(attach->text(),QString("Attach component…"));
    QVERIFY(attach->isEnabled());
    tree->setCurrentItem(board);
    QVERIFY(attach->isEnabled()); // the board row keeps the connector selection
}

void EditorTest::channelControls()
{
    const auto profile=channelProfile();
    LightingWindow window(catalog(), [profile] {
        ProfileCandidate candidate; candidate.profileId=profile.id; candidate.device.path="fake://one";
        return QVector<ProfileCandidate>{candidate};
    },nullptr,{profile});
    const auto first=window.document().addComponent("test.strip"), second=window.document().addComponent("test.strip");
    ChannelAssignment initial; initial.endpoint="fake://one"; initial.profileId=profile.id; initial.channelId="Direct";
    ChannelEditor editor(window.document(),initial);
    editor.show(); QVERIFY(QTest::qWaitForWindowExposed(&editor));
    auto* mode=editor.findChild<QComboBox*>("channelMode"); mode->setCurrentIndex(mode->findData(true));
    auto* append=editor.findChild<QPushButton*>("appendInstance"); append->click(); append->click();
    auto* buttons=editor.findChild<QDialogButtonBox*>(); buttons->button(QDialogButtonBox::Ok)->click();
    QVERIFY(!editor.findChild<QLabel*>("channelError")->text().isEmpty()); QCOMPARE(editor.result(),int(QDialog::Rejected));
    editor.findChild<QPushButton*>("removeInstance")->click();
    editor.findChild<QComboBox*>("availableInstances")->setCurrentIndex(1); append->click();
    editor.findChild<QPushButton*>("instanceUp")->click();
    QCOMPARE(editor.assignment().placements,QVector<QUuid>({second,first}));
    // Every row shows its own visible start control; nothing depends on a hidden selection.
    auto* chainList=editor.findChild<QListWidget*>("channelChain");
    auto row=[chainList](int index) { return chainList->itemWidget(chainList->item(index)); };
    QCOMPARE(row(0)->findChild<QSpinBox*>("chainStart")->text(),QString("Auto"));
    QVERIFY(editor.findChild<QRadioButton*>("wiringSerial")->isChecked());
    row(0)->findChild<QToolButton*>("chainStartUp")->click();
    QCOMPARE(editor.assignment().starts,(QMap<QUuid,int>{{second,1}}));
    QVERIFY(editor.findChild<QLabel*>("wiringCustom")->isVisible());
    editor.findChild<QRadioButton*>("wiringSplitter")->click();
    QCOMPARE(editor.assignment().starts,(QMap<QUuid,int>{{second,1},{first,1}}));
    const auto firstName=row(0)->findChildren<QLabel*>().first()->text();
    QCOMPARE(row(1)->findChild<QLabel*>("chainResult")->text(),"Same colors as "+firstName.mid(firstName.lastIndexOf('#')));
    int visibleRows=0; for(auto* spin:chainList->viewport()->findChildren<QSpinBox*>("chainStart")) visibleRows+=spin->isVisibleTo(chainList);
    QCOMPARE(visibleRows,2); // No stale rows remain painted after add/remove/move.
    QVERIFY(editor.findChild<QLabel*>("chainSummary")->text().startsWith("Uses LED 1-3 of 6 on Direct."));
    QVERIFY(editor.grab().save(artifactDirectory()+"/editor-channel-shared.png"));
    row(1)->findChild<QSpinBox*>("chainStart")->setValue(5);
    QVERIFY(editor.findChild<QLabel*>("chainSummary")->text().startsWith("Too many LEDs"));
    editor.findChild<QRadioButton*>("wiringSerial")->click(); QVERIFY(editor.assignment().starts.isEmpty());
    QCOMPARE(row(1)->findChild<QLabel*>("chainResult")->text(),QString("LED 4-6"));
    QVERIFY(editor.grab().save(artifactDirectory()+"/editor-channel.png"));
    buttons->button(QDialogButtonBox::Ok)->click(); QCOMPARE(editor.result(),int(QDialog::Accepted));
    window.document().assignChannel(editor.assignment());
    auto* tree=window.findChild<QTreeWidget*>("layoutComponents");
    QCoreApplication::processEvents(); QCOMPARE(tree->topLevelItemCount(),1); QCOMPARE(tree->topLevelItem(0)->childCount(),3);
    QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(),2);
    window.document().history()->undo(); QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(),0);
    window.document().history()->redo(); QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(),2);
    tree->setCurrentItem(tree->topLevelItem(0)->child(0));
    bool modalSeen=false, keptSoftware=false;
    QTimer::singleShot(0,[&] {
        auto* dialog=dynamic_cast<ChannelEditor*>(QApplication::activeModalWidget());
        modalSeen=dialog!=nullptr;
        if(dialog) {
            keptSoftware=dialog->assignment().software;
            dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        }
    });
    window.findChild<QPushButton*>("headerSettings")->click();
    QVERIFY(modalSeen); QVERIFY(keptSoftware);
    QCOMPARE(window.document().state().assignments.size(),1);
    window.document().history()->setClean();
    auto native=initial; native.channelId="Native";
    ChannelEditor nativeEditor(window.document(),native);
    QCOMPARE(nativeEditor.findChild<QComboBox*>("channelMode")->count(),1);
    nativeEditor.findChild<QComboBox*>("nativeMode")->setCurrentText("breathing");
    nativeEditor.findChild<ColorListEditor*>("nativeColors")->setColors({QColor("#112233"),QColor("#445566")});
    QCOMPARE(nativeEditor.assignment().native.colors.size(),2);
    nativeEditor.findChild<ColorListEditor*>("nativeColors")->setColors({QColor("#80112233")});
    QVERIFY_EXCEPTION_THROWN(nativeEditor.assignment(),std::invalid_argument);
}

void EditorTest::libraryCacheSeesExternalChanges()
{
    // Plan 2026-11-28 Task 4: reading 500 library files took ~135 ms and runs on many actions; an unchanged
    // folder is now served from a cache that any added, changed or removed file invalidates at once.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Components"); QVERIFY(QDir().mkpath(folder));
    auto part=catalog().first();
    const auto put=[&](const QString& file,const ComponentDefinition& definition){
        QFile out(folder+"/"+file); QVERIFY(out.open(QIODevice::WriteOnly|QIODevice::Truncate)); out.write(QJsonDocument(definition.toJson()).toJson()); };
    for(int i=0;i<300;++i) { part.id=QString("custom.bulk%1").arg(i); part.name=QString("Bulk %1").arg(i); put(QString("bulk%1.json").arg(i),part); }
    LightingDocument document(catalog(),nullptr,{},folder);
    // Two reads share their data only when the second came from the cache; a wall-clock ratio was flaky (CodeRabbit PR #10).
    const auto first=document.customComponents(), cached=document.customComponents(); QCOMPARE(first.size(),300); QCOMPARE(cached.size(),300);
    QCOMPARE(cached.value("custom.bulk0").positions.constData(),first.value("custom.bulk0").positions.constData());
    // Added, changed and removed files show at once.
    part.id="custom.extra"; part.name="Extra"; put("extra.json",part);
    QVERIFY(document.customComponents().contains("custom.extra"));
    part.name="Extra renamed"; put("extra.json",part);
    QCOMPARE(document.customComponents().value("custom.extra").name,QString("Extra renamed"));
    QVERIFY(QFile::remove(folder+"/extra.json")); QVERIFY(!document.customComponents().contains("custom.extra"));
}

void EditorTest::recreatedComponentFolderIsWatched()
{
    // CodeRabbit PR #10: Windows drops the watch with the folder, so a recreated folder stayed unnoticed.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto parent=temporary.filePath("Sync"), folder=parent+"/Mine"; QVERIFY(QDir().mkpath(folder));
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,folder);
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* watcher=window.findChild<QFileSystemWatcher*>("componentWatcher"); QVERIFY(watcher);
    QTRY_COMPARE(watcher->directories(),QStringList{folder});
    // The parent can go too (a removed sync root): the nearest folder that still exists is watched.
    QVERIFY(QDir(parent).removeRecursively());
    QTRY_VERIFY(!watcher->directories().contains(folder));
    QTRY_COMPARE(watcher->directories(),QStringList{QDir::cleanPath(temporary.path())});
    QVERIFY(QDir().mkpath(folder));
    QTRY_COMPARE(watcher->directories(),QStringList{folder});
    QTest::qWait(200); window.statusBar()->clearMessage();
    QFile bad(folder+"/broken.json"); QVERIFY(bad.open(QIODevice::WriteOnly)); bad.write("{"); bad.close();
    QTRY_VERIFY2(window.statusBar()->currentMessage().contains("broken.json"),qPrintable(window.statusBar()->currentMessage()));
    window.document().history()->setClean();
}

namespace {
// The selection frame the canvas draws: 6 screen pixels around the housing and its LEDs, turned with the part.
QPolygonF frameOf(const LightingCanvas& canvas,const ComponentPlacement& placement,const ComponentDefinition& definition)
{
    auto body=hardwareBodyBounds(definition);
    for(int i=0;i<definition.positions.size();++i) if(!definition.nonPhysicalSlots.contains(definition.mapping.value(i)))
        body=body.united(QRectF(definition.positions[i],QSizeF(.0005,.0005)));
    QTransform size; size.scale(20*placement.scale.width(),20*placement.scale.height());
    QTransform place; place.translate(placement.origin.x(),placement.origin.y()); place.rotate(placement.rotation);
    const double zoom=canvas.viewportPoint({1,0}).x()-canvas.viewportPoint({0,0}).x(), pad=6/zoom;
    return place.map(QPolygonF(size.mapRect(body).adjusted(-pad,-pad,pad,pad)));
}
}
void EditorTest::layoutSelectionChrome()
{
    // Owner review 2026-11-30: the light blue frame vanished on colourful effects (median contrast 1.3:1), stayed axis
    // aligned on a rotated part and sat far off the housing. It is two-tone, 6 px around the housing and turns with it.
    for(const auto& color:{QColor(Qt::white),QColor(Qt::black),QColor("#a9c2ff")}) {
        LightingDocument document(shippedCatalog()); const auto id=document.addComponent("corsair.nautilus-240-rs-argb");
        document.addLayer(EffectKind::StaticColor);
        document.edit("Fixture",[&](auto& state){state.placements[0].origin={260,160};state.layers[0].color=color;});
        LightingCanvas canvas(document,LightingCanvas::Context::Layout); canvas.resize(1000,700); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
        canvas.setPreviewFrame(document.render(),0); canvas.fitToView(); canvas.select(id); canvas.repaint();
        const auto frame=frameOf(canvas,document.state().placements[0],document.catalog()["corsair.nautilus-240-rs-argb"]);
        const auto image=canvas.grab().toImage(); const double dpr=image.devicePixelRatio();
        const auto a=canvas.viewportPoint(frame[0]),b=canvas.viewportPoint(frame[3]); const QPointF middle=(a+b)/2+QPointF(0,30);
        double dark=1,light=0; for(int dx=-4;dx<=4;++dx) { const auto c=image.pixelColor(((middle+QPointF(dx,0))*dpr).toPoint()); dark=std::min(dark,double(c.lightnessF())); light=std::max(light,double(c.lightnessF())); }
        QVERIFY2(dark<.25 && light>.8,qPrintable(QString("%1: %2..%3").arg(color.name()).arg(dark).arg(light)));
        // Grips are white with a dark edge, on every background.
        QVERIFY(image.pixelColor((a*dpr).toPoint()).lightnessF()>.8);
        // Resize at a corner, rotate at the round grip; the Layout canvas showed an arrow for both.
        QTest::mouseMove(&canvas,a.toPoint()); QCoreApplication::processEvents(); QCOMPARE(canvas.cursor().shape(),Qt::SizeFDiagCursor);
        const auto top=(canvas.viewportPoint(frame[0])+canvas.viewportPoint(frame[1]))/2-QPointF(0,24);
        QTest::mouseMove(&canvas,top.toPoint()); QCoreApplication::processEvents(); QCOMPARE(canvas.cursor().shape(),Qt::BitmapCursor);
        document.edit("Rotate",[](auto& state){state.placements[0].rotation=30;}); canvas.fitToView(); canvas.repaint();
        const auto turned=frameOf(canvas,document.state().placements[0],document.catalog()["corsair.nautilus-240-rs-argb"]);
        const auto after=canvas.grab().toImage();
        for(int i=0;i<4;++i) QVERIFY(after.pixelColor((canvas.viewportPoint(turned[i])*dpr).toPoint()).lightnessF()>.8);
        // Dragging a turned corner scales about the opposite one.
        const auto from=canvas.viewportPoint(turned[2]),to=canvas.viewportPoint(turned[0]+(turned[2]-turned[0])*1.5);
        QMouseEvent press(QEvent::MouseButtonPress,from,canvas.mapToGlobal(from.toPoint()),Qt::LeftButton,Qt::LeftButton,Qt::AltModifier);QApplication::sendEvent(&canvas,&press);
        QMouseEvent release(QEvent::MouseButtonRelease,to,canvas.mapToGlobal(to.toPoint()),Qt::LeftButton,Qt::NoButton,Qt::AltModifier);QApplication::sendEvent(&canvas,&release);
        QVERIFY2(qAbs(document.state().placements[0].scale.width()-1.5)<.01,qPrintable(QString::number(document.state().placements[0].scale.width())));
        document.history()->setClean();
    }
}

void EditorTest::layoutLabelsKeepScreenSize()
{
    // Owner review 2026-11-30: header tabs and shared-colour tags grew with the zoom, and "Same as #1" named a number
    // shown nowhere. They keep their size; the source carries its number, the sentence appears on hover.
    QCOMPARE(sharedColorChip(chainSharing({6,6},{1,1})[1],1,{"Fan #1","Fan #2"}),QString("= #1"));
    QCOMPARE(sharedColorChip(chainSharing({6,15},{1,1})[1],1,{"Fan #1","Strip"}),QString("1-6 = #1"));
    QCOMPARE(sharedColorChip(chainSharing({6,15},{1,1})[1],1,{"Fan","Strip"}),QString("1-6 = Fan")); // a unique part has no number (CodeRabbit PR #10)
    {
        auto parts=catalog(); auto fan=parts.first(); fan.id="test.fan"; fan.name="Test fan"; parts.insert(fan.id,fan);
        LightingDocument mixed(parts,nullptr,{channelProfile()}); const auto source=mixed.addComponent("test.fan"),mirror=mixed.addComponent("test.strip");
        ChannelAssignment chain;chain.profileId="test.device";chain.endpoint="test";chain.channelId="Direct";chain.software=true;chain.placements={source,mirror};chain.starts={{source,1},{mirror,1}};mixed.assignChannel(chain);
        const auto name=[&](const QUuid& id){for(const auto& p:mixed.state().placements)if(p.id==id)return mixed.componentName(p);return QString();};
        QVERIFY(!name(source).contains('#'));
        QCOMPARE(mixed.sharedColorNotes(true).value(source),name(source)); QCOMPARE(mixed.sharedColorNotes(true).value(mirror),"= "+name(source));
    }
    LightingDocument document(catalog(),nullptr,{channelProfile()});
    const auto first=document.addComponent("test.strip"),second=document.addComponent("test.strip");
    document.edit("Spread",[](auto& state){state.placements[0].origin={60,120};state.placements[1].origin={300,120};});
    ChannelAssignment assignment;assignment.profileId="test.device";assignment.endpoint="test";assignment.channelId="Direct";assignment.software=true;assignment.placements={first,second};assignment.starts={{first,1},{second,1}};document.assignChannel(assignment);
    const auto chips=document.sharedColorNotes(true);
    QCOMPARE(chips.value(first),QString("#1")); QCOMPARE(chips.value(second),QString("= #1"));
    LightingCanvas canvas(document,LightingCanvas::Context::Layout); canvas.resize(1200,800); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    QList<int> widths;
    for(const double factor:{1.0,1.6}) {
        canvas.fitToView(); canvas.zoomBy(.5*factor); canvas.repaint(); const auto image=canvas.grab().toImage(); int count=0;
        for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) if(image.pixelColor(x,y)==QColor("#1a2130")) ++count;
        widths.append(count);
    }
    QVERIFY2(widths[0]>500 && qAbs(widths[0]-widths[1])<widths[0]*.06,qPrintable(QString("%1 vs %2").arg(widths[0]).arg(widths[1])));
    document.history()->setClean();
}

void EditorTest::layoutInspectorWithoutSelection()
{
    // Owner screenshot 2026-11-30: a second help text was cut off and two disabled buttons stood there without a selection.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{});
    const auto id=window.document().addComponent("test.strip"); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceLayout")->trigger(); auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas"); canvas->select({}); QTest::qWait(100);
    auto* edit=window.findChild<QPushButton*>("editLayoutLeds"); auto* remove=window.findChild<QPushButton*>("removeComponent");
    QVERIFY(!edit->isVisible()); QVERIFY(!remove->isVisible());
    QVERIFY(window.grab().save(artifactDirectory()+"/layout-inspector-empty.png"));
    int hints=0; for(auto* label:edit->parentWidget()->findChildren<QLabel*>()) if(label->isVisible() && label->wordWrap()) {
        ++hints; QVERIFY2(label->height()>=label->heightForWidth(label->width()),qPrintable(QString("%1x%2 needs %3, panel %4 min %5 viewport %6").arg(label->width()).arg(label->height()).arg(label->heightForWidth(label->width())).arg(label->parentWidget()->height()).arg(label->parentWidget()->minimumHeight()).arg(label->parentWidget()->parentWidget()->height()))); }
    QCOMPARE(hints,1);
    canvas->select(id); QCoreApplication::processEvents(); QVERIFY(edit->isVisible()); QVERIFY(remove->isVisible());
    // Stale layout geometry squeezed every text in this panel; nothing may be cut at the smallest window either.
    for(const QSize size:{QSize(1060,680),QSize(1440,900)}) for(const bool selected:{true,false}) {
        window.resize(size); canvas->select(selected ? id : QUuid{}); QTest::qWait(60);
        for(auto* label:edit->parentWidget()->findChildren<QLabel*>()) if(label->isVisible()) QVERIFY2(label->height()>=(label->wordWrap() ? label->heightForWidth(label->width()) : label->sizeHint().height()),qPrintable(label->text()));
    }
    window.document().history()->setClean();
}

void EditorTest::layoutPhotosAreMuted()
{
    // Owner decision 2026-11-30: the photos' own rainbow outshone the sampled LEDs; Layout shows them at 40 % brightness
    // and desaturated, opaque as before. Devices and the Attach dialog keep the original.
    const auto part=shippedCatalog().value("corsair.nautilus-240-rs-argb"); const auto photo=hardwarePreviewPhoto(part);
    QImage image(photo.size(),QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
    { QPainter painter(&image); painter.scale(photo.width()/part.housing.width(),photo.height()/part.housing.height()); painter.translate(-part.housing.topLeft()); drawHardwareLayoutArtwork(painter,part); }
    const auto original=photo.toImage(); double before=0,after=0,vivid=0,muted=0; int opaque=0;
    for(int y=0;y<original.height();y+=3) for(int x=0;x<original.width();x+=3) { const auto a=original.pixelColor(x,y),b=image.pixelColor(x,y); if(a.alpha()<250) continue;
        ++opaque; QVERIFY(b.alpha()>200); before+=qGray(a.rgb()); after+=qGray(b.rgb()); vivid+=std::max({a.red(),a.green(),a.blue()})-std::min({a.red(),a.green(),a.blue()}); muted+=std::max({b.red(),b.green(),b.blue()})-std::min({b.red(),b.green(),b.blue()}); }
    QVERIFY(opaque>1000); QVERIFY2(qAbs(after/before-.4)<.05,qPrintable(QString::number(after/before)));
    {   // The LED strip is a drawing, not a photo; R58 left it at full brightness (owner 2026-11-30).
        const auto strip=shippedCatalog().value("generic.strip.8"); QVERIFY(!strip.id.isEmpty()); const auto body=hardwareBodyBounds(strip); double full=0,dim=0; int pixels=0;
        const auto draw=[&](bool layout) { QImage out(400,400,QImage::Format_ARGB32_Premultiplied); out.fill(Qt::transparent); QPainter p(&out); p.translate(20,200); p.scale(360/body.width(),360/body.width()); p.translate(-body.left(),-body.center().y());
            if(layout) drawHardwareLayoutArtwork(p,strip); else drawHardwareComponentArtwork(p,strip); return out; };
        const auto a=draw(false),b=draw(true);
        for(int y=0;y<400;++y) for(int x=0;x<400;++x) if(qAlpha(a.pixel(x,y))>250) { ++pixels; QVERIFY(qAlpha(b.pixel(x,y))>250); full+=qGray(a.pixel(x,y)); dim+=qGray(b.pixel(x,y)); }
        QVERIFY(pixels>500); QVERIFY2(qAbs(dim/full-.4)<.05,qPrintable(QString::number(dim/full)));
    } QVERIFY2(muted/vivid<.4,qPrintable(QString::number(muted/vivid)));
}

void EditorTest::aioCatalog()
{
    // Owner report 2026-11-30: an all-in-one cooler (radiator, fans, hoses, pump) was filed as a pump, or showed the
    // 240 mm photo whatever its size. Every size is its own part with the photo of its fan count.
    const auto parts=shippedCatalog();
    const auto photo=[&](const QString& id) { return hardwarePreviewPhoto(parts.value(id)).cacheKey(); };
    const auto one=photo("nzxt.kraken-120"), two=photo("nzxt.kraken-core-240-rgb"), three=photo("nzxt.kraken-core-360-rgb");
    QVERIFY(one!=two && two!=three && one!=three);
    static const QRegularExpression size("(?<!\\d)(120|140|240|280|360|420)(?!\\d)");
    int coolers=0; QStringList pumps;
    for(const auto& part:parts) {
        if(hardwareCategory(part)=="Pumps") pumps.append(part.name);
        if(hardwareCategory(part)!="AiO") continue;
        ++coolers; const auto match=size.match(part.name); QVERIFY2(match.hasMatch(),qPrintable(part.name));
        QVERIFY2(!part.name.contains("pump",Qt::CaseInsensitive),qPrintable(part.name));
        const int mm=match.captured(1).toInt();
        QCOMPARE(hardwarePreviewPhoto(part).cacheKey(),mm<=140 ? one : mm<=280 ? two : three);
        // LEDs lie on the cooler of the photo, not around it.
        const auto image=hardwarePreviewPhoto(part);
        QVERIFY2(qAbs(part.housing.width()/part.housing.height()-double(image.width())/image.height())<.02,qPrintable(part.name));
        for(const auto& point:part.positions) QVERIFY2(part.housing.contains(point),qPrintable(part.name));
    }
    QVERIFY(coolers>60); QCOMPARE(pumps,QStringList{"Corsair Hydro X XD5 RGB Pump/Reservoir Combo"});
    // Whole coolers from maker data. NZXT: the cap output mirrors its input, so the fans share the cap's addresses.
    QCOMPARE(parts.value("nzxt.kraken-core-240-rgb").addresses(),19); QCOMPARE(parts.value("nzxt.kraken-core-240-rgb").positions.size(),35);
    QCOMPARE(parts.value("nzxt.kraken-core-360-rgb").addresses(),24); QCOMPARE(parts.value("nzxt.kraken-120").addresses(),9);
    QCOMPARE(parts.value("corsair.nautilus-240-rs-argb").addresses(),24); QCOMPARE(parts.value("corsair.nautilus-360-rs-argb").addresses(),32);
    QCOMPARE(parts.value("lianli.galahad-ii-trinity-360").addresses(),20); QCOMPARE(parts.value("bequiet.light-loop-240").addresses(),16);
    // A cooler whose name states no size shows the drawing instead of a wrong photo.
    auto unknown=parts.value("nzxt.kraken-120"); unknown.name="NZXT Kraken"; QVERIFY(hardwarePreviewPhoto(unknown).isNull());
    // The size is found by its digits (CodeRabbit PR #10: a lost backslash tested for the letter d instead).
    unknown.name="AiO 1240"; QVERIFY(hardwarePreviewPhoto(unknown).isNull());
    unknown.name="Liquid240"; QCOMPARE(hardwarePreviewPhoto(unknown).cacheKey(),two);
    // A part filed under Strimers is drawn as a cable whatever its name (CodeRabbit PR #10).
    ComponentDefinition extension; extension.id="custom.extension"; extension.name="ARGB power extension"; extension.category="Strimers"; extension.positions={{0,0},{1,0},{2,0}}; extension.mapping={0,1,2};
    QCOMPARE(hardwareArtworkCategory(extension),QString("Cables")); QVERIFY(!hardwareHousingFixed(extension));
    // Saved projects keep resolving: the old IDs are still there.
    QCOMPARE(hardwareCategory(parts.value("hardware.b6a173c30d5c22e1")),QString("AiO"));
    HardwarePicker picker(parts,{},{});
    picker.findChild<QComboBox*>("hardwareCategory")->setCurrentText("AiO");
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("Kraken Core 240");
    QCOMPARE(picker.findChild<QLabel*>("attachSelectionAddresses")->text(),QString("19 addresses · LED layout not verified"));
    QVERIFY(picker.findChild<QListWidget*>("hardwareProducts")->currentItem()->toolTip().contains("not verified"));
    picker.findChild<QLineEdit*>("hardwareSearch")->clear(); QVERIFY(picker.grab().save(artifactDirectory()+"/aio-picker.png"));
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("Pure Loop 2 240");
    QCOMPARE(picker.findChild<QLabel*>("attachSelectionAddresses")->text(),QString("10 addresses"));
    LightingDocument document(parts); const QMap<QString,QPointF> shown{{"nzxt.kraken-core-240-rgb",{10,30}},{"corsair.nautilus-360-rs-argb",{220,30}},
        {"nzxt.kraken-120",{470,30}},{"lianli.galahad-ii-trinity-360",{220,220}},{"bequiet.light-loop-240",{10,220}},{"hardware.b6a173c30d5c22e1",{470,220}}};
    for(auto it=shown.cbegin();it!=shown.cend();++it) { const auto id=document.addComponent(it.key());
        document.edit("Place",[&](auto& state){for(auto& item:state.placements) if(item.id==id) item.origin=it.value();}); }
    LightingCanvas canvas(document,LightingCanvas::Context::Layout); canvas.resize(1600,1000); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas)); canvas.fitToView();
    QVERIFY(canvas.grab().save(artifactDirectory()+"/aio-layout.png"));
}

void EditorTest::clippedGradientWrapsWithoutSeam()
{
    // CodeRabbit PR #10: the #8 center wrap also moved the wrapped copy's origin, so the part that re-enters at the
    // opposite canvas edge showed another texture. It must equal the same frame drawn in the canvas middle.
    for(const auto kind:{EffectKind::Pinwheel,EffectKind::Spiral,EffectKind::ConicalGradient}) for(const double drift:{0.,30.}) {
        auto middle=layer(Qt::cyan); middle.effect=kind; middle.center={320,200}; middle.extent={200,200}; middle.repetitions=3;
        middle.secondaryColor=Qt::magenta; middle.clipToFrame=true; middle.driftX=drift;
        auto edge=middle; edge.center={600,200};
        const auto expected=renderEffect(middle,1), wrapped=renderEffect(edge,1);
        for(const int x:{5,20,50}) for(const int y:{140,190,260})
            QVERIFY2(wrapped.pixelColor(x,y)==expected.pixelColor(x+360,y),qPrintable(QString("kind %1 drift %2 at %3,%4").arg(int(kind)).arg(drift).arg(x).arg(y)));
    }
}

void EditorTest::libraryReadCost()
{
    // Plan 2026-11-28 Task 4: measure before caching. Records timings; asserts nothing about them.
    QElapsedTimer clock; clock.start();
    const auto builtIns=loadComponentCatalog(TEST_COMPONENT_DIR);
    const auto builtInMs=clock.elapsed();
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Components"); QVERIFY(QDir().mkpath(folder));
    auto part=catalog().first();
    for(int i=0;i<500;++i) { part.id=QString("custom.bulk%1").arg(i); part.name=QString("Bulk %1").arg(i);
        QFile file(folder+QString("/bulk%1.json").arg(i)); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(part.toJson()).toJson()); }
    auto parts=catalog(); for(const auto& definition:builtIns) parts.insert(definition.id,definition);
    LightingDocument document(parts,nullptr,{},folder);
    clock.restart(); for(int i=0;i<20;++i) QCOMPARE(document.customComponents().size(),500);
    const double readMs=clock.elapsed()/20.0;
    clock.restart();
    for(int i=0;i<5;++i) { HardwarePicker picker(parts,document.customComponents(),{},{}); QVERIFY(picker.findChild<QListWidget*>("hardwareProducts")); }
    const double pickerMs=clock.elapsed()/5.0;
    qInfo("libraryReadCost: %d built-ins loaded in %lld ms; 500 library files read in %.1f ms; Attach dialog with both opened in %.1f ms",
          int(builtIns.size()),builtInMs,readMs,pickerMs);
}

void EditorTest::undoLibraryEditThenSave()
{
    // CodeRabbit PR #10 (LightingDocument.cpp:498): edit a library part used by the open project, undo the edit,
    // save. Undo restores the old shape in the project while the folder keeps the new one under the same ID.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Components");
    auto product=catalog().first(); product.id="custom.fan"; product.name="Fan";
    LightingDocument document(catalog(),nullptr,{},folder); document.registerComponent(product);
    document.addComponent(product.id);
    auto edited=product; edited.positions[0]+=QPointF(2,2); document.updateCustomComponent(edited);
    document.history()->undo();
    QCOMPARE(document.catalog().value(product.id).positions,product.positions);
    const auto path=temporary.filePath("p.lighting.json");
    try { document.save(path); } catch(const std::exception& error) { QFAIL(error.what()); }
    LightingDocument reopened(catalog(),nullptr,{},folder);
    try { reopened.load(path); } catch(const std::exception& error) { QFAIL(error.what()); }
    // Since 2026-11-28 the save embeds the differing shape instead of rejecting it; on reopen it gets its own ID.
    const auto id=reopened.state().placements[0].componentId;
    QVERIFY(id!=product.id);
    QCOMPARE(reopened.catalog().value(id).positions,product.positions);              // project keeps the undone shape
    QCOMPARE(reopened.customComponents().value(product.id).positions,edited.positions); // folder keeps the edit
    QCOMPARE(QDir(folder).entryList({"*.json"},QDir::Files).size(),1);              // no extra library file
}

void EditorTest::projectsFromEarlierBuildsOpen()
{
    // Plan 2026-11-28 Task 3: an R49 project references a placement copy (instance.*) held as a library file.
    // It still opens, adopts the copy (baseId from the matching product) and asks to be saved; saving embeds
    // the copy; "Remove placement copies…" then deletes the library file after confirmation.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Components"); QVERIFY(QDir().mkpath(folder));
    auto product=catalog().first(); product.id="custom.fan"; product.name="Fan"; product.manufacturer="Maker";
    auto copy=product; copy.id="instance.x"; copy.name="Fan #1"; copy.positions[0]+=QPointF(1,1);
    writeComponentFile(folder,product); writeComponentFile(folder,copy);
    const auto path=temporary.filePath("old.lighting.json");
    {
        LightingDocument old(catalog(),nullptr,{},folder); old.addComponent(copy.id); old.save(path);
        // Earlier builds left the copy in the folder only: strip the embedded definitions.
        QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly)); auto root=QJsonDocument::fromJson(file.readAll()).object(); file.close();
        root.remove("components"); QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate)); file.write(QJsonDocument(root).toJson());
    }
    LightingDocument document(catalog(),nullptr,{},folder); document.load(path);
    QCOMPARE(document.state().placements[0].componentId,copy.id);
    QCOMPARE(document.catalog().value(copy.id).positions,copy.positions);
    QCOMPARE(document.catalog().value(copy.id).baseId,product.id);
    QVERIFY(!document.history()->isClean());
    // While unsaved, the open project still needs the file: it is not offered for removal.
    QVERIFY(!document.placementCopiesInLibrary().contains(copy.id));
    document.save(path);
    QFile saved(path); QVERIFY(saved.open(QIODevice::ReadOnly));
    const auto embedded=QJsonDocument::fromJson(saved.readAll()).object().value("components").toArray();
    QCOMPARE(embedded.size(),1); QCOMPARE(embedded.first().toObject().value("baseId").toString(),product.id);
    QVERIFY(!componentFilePath(folder,copy.id).isEmpty());
    QCOMPARE(document.placementCopiesInLibrary(),QStringList{copy.id});
    // The page asks first; cancelling keeps the file.
    // The copy is open in the editor (CodeRabbit PR #10: after removal it stayed open and Save wrote it back).
    ComponentEditorPage page(document,catalog()); page.openLibrary(copy.id); QCOMPARE(page.draft().name,QString("Fan #1"));
    QString asked; bool answer=false;
    page.confirm=[&](const QString& text){ asked=text; return answer; };
    auto* button=page.findChild<QPushButton*>("componentRemoveCopies"); QVERIFY(button);
    button->click(); QVERIFY2(asked.contains("Fan #1"),qPrintable(asked)); QVERIFY(!componentFilePath(folder,copy.id).isEmpty());
    answer=true; button->click(); QVERIFY(componentFilePath(folder,copy.id).isEmpty());
    QVERIFY(page.draft().positions.isEmpty());
    QVERIFY(!componentFilePath(folder,product.id).isEmpty());
    QCOMPARE(document.catalog().value(copy.id).positions,copy.positions); // the project keeps its copy
    LightingDocument reopened(catalog(),nullptr,{},folder); reopened.load(path);
    QCOMPARE(reopened.catalog().value(reopened.state().placements[0].componentId).positions,copy.positions);
    // A copy without a matching product, already embedded but still in the folder too: opening must not mark
    // the project unsaved every time (final review 2026-11-28).
    auto orphan=copy; orphan.id="restored.y"; orphan.name="Unknown mouse"; orphan.manufacturer.clear(); orphan.mapping={0,1,2};
    orphan.positions={{0,0},{1,0},{2,0}}; writeComponentFile(folder,orphan);
    const auto second=temporary.filePath("orphan.lighting.json");
    { LightingDocument made(catalog(),nullptr,{},folder); made.addComponent(orphan.id); made.save(second); }
    LightingDocument orphanOpen(catalog(),nullptr,{},folder); orphanOpen.load(second);
    QVERIFY(orphanOpen.catalog().value(orphan.id).baseId.isEmpty());
    QVERIFY(orphanOpen.history()->isClean());
}

void EditorTest::variantPointsBackWhenUnchanged()
{
    // A placement variant names its product (baseId); an arrangement edited back to the product's points the
    // placement at the product again and drops the variant (plan 2026-11-28 Task 2).
    LightingDocument document(catalog());
    const auto product=catalog().first();
    const auto a=document.addComponent(product.id);
    auto moved=product.positions; moved[0]+=QPointF(2,3);
    document.setComponentGeometry(a,moved);
    const auto variant=document.state().placements[0].componentId;
    QVERIFY(variant!=product.id); QCOMPARE(document.catalog().value(variant).baseId,product.id);
    // A second edit of the variant keeps the product as its base.
    auto again=moved; again[1]+=QPointF(1,0); document.setComponentGeometry(a,again);
    const auto second=document.state().placements[0].componentId;
    QCOMPARE(document.catalog().value(second).baseId,product.id); QVERIFY(!document.catalog().contains(variant));
    document.setComponentGeometry(a,product.positions);
    QCOMPARE(document.state().placements[0].componentId,product.id);
    for(const auto& definition:document.state().components) QVERIFY2(definition.baseId.isEmpty(),qPrintable(definition.id));
    // The field survives a round trip; products have none.
    auto copy=product; copy.id="custom.copy"; copy.baseId=product.id;
    QCOMPARE(ComponentDefinition::fromJson(copy.toJson()).baseId,product.id);
    QVERIFY(!product.toJson().contains("baseId"));
}

void EditorTest::variantRespectsDefinitionCap()
{
    // Deferred item 2026-11-28: a new placement variant skipped the 256-definition cap that defineComponent checks.
    LightingDocument document(catalog());
    const auto product=catalog().first();
    for(int i=0;i<255;++i) { auto extra=product; extra.id=QString("custom.extra%1").arg(i); extra.name=extra.id; document.defineComponent(extra); }
    const auto a=document.addComponent(product.id), b=document.addComponent(product.id);
    auto moved=product.positions; moved[0]+=QPointF(2,3);
    document.setComponentGeometry(a,moved);                 // 256th project definition: allowed
    QVERIFY(document.definitionLimitReached(document.state()));
    auto again=moved; again[1]+=QPointF(1,0);
    document.setComponentGeometry(a,again);                 // replaces its own variant: count unchanged, allowed
    const auto before=document.state().placements[1].componentId;
    auto other=product.positions; other[2]+=QPointF(4,0);
    QVERIFY_EXCEPTION_THROWN(document.setComponentGeometry(b,other),std::invalid_argument); // would be the 257th (Qt 6.2 has no QVERIFY_THROWS_EXCEPTION)
    QCOMPARE(document.state().placements[1].componentId,before);
}

void EditorTest::placementArrangementStaysInProject()
{
    // Owner decision 2026-11-28 (variant 2): one library file per product; a placement's own LED arrangement
    // lives in the project file and never adds a file to the component folder.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Components");
    LightingDocument document(catalog(),nullptr,{},folder);
    auto product=catalog().first(); product.id="custom.fan"; product.name="Fan"; document.registerComponent(product);
    const auto files=[&]{ return QDir(folder).entryList({"*.json"},QDir::Files,QDir::Name); };
    const auto before=files(); QCOMPARE(before.size(),1);
    const auto a=document.addComponent(product.id), b=document.addComponent(product.id);
    auto moved=product.positions; moved[0]+=QPointF(2,3);
    document.setComponentGeometry(a,moved);
    QCOMPARE(files(),before);
    const auto variant=document.state().placements[0].componentId;
    QVERIFY(variant!=product.id); QCOMPARE(document.state().placements[1].componentId,product.id);
    const auto path=temporary.filePath("project.lighting.json"); document.save(path);
    QCOMPARE(files(),before);
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    const auto embedded=QJsonDocument::fromJson(file.readAll()).object().value("components").toArray();
    QCOMPARE(embedded.size(),1); QCOMPARE(embedded.first().toObject().value("id").toString(),variant);
    QJsonArray playback; document.save(temporary.filePath("playback.json"),false,nullptr,&playback);
    bool carried=false; for(const auto& entry:playback) carried=carried || entry.toObject().value("id").toString()==variant;
    QVERIFY(carried);
    LightingDocument reopened(catalog(),nullptr,{},folder); reopened.load(path);
    QCOMPARE(reopened.catalog().value(reopened.state().placements[0].componentId).positions,moved);
    QCOMPARE(reopened.state().placements[1].componentId,product.id);
    QCOMPARE(reopened.catalog().value(product.id).positions,product.positions);
    QCOMPARE(files(),before);
}

void EditorTest::deviceLedArrangement()
{
    LightingDocument document(catalog());
    const auto definition=catalog().first();
    const auto first=document.addComponent(definition.id), second=document.addComponent(definition.id);
    auto positions=definition.positions; positions[0]+=QPointF(2,3);
    document.setComponentGeometry(first,positions);
    const auto local=document.state().placements[0].componentId;
    QVERIFY(local!=definition.id);
    QCOMPARE(document.catalog()[local].positions,positions);
    QCOMPARE(document.catalog()[local].mapping,definition.mapping);
    QCOMPARE(document.state().placements[1].componentId,definition.id);
    QCOMPARE(document.catalog()[definition.id].positions,definition.positions);
    QImage frame(LightingDocument::canvasSize(),QImage::Format_ARGB32_Premultiplied); frame.fill(Qt::black);
    const auto points=document.componentPoints(document.state().placements[0]);
    for(int row=0;row<points.size();++row) frame.setPixelColor(points[row].toPoint(),QColor(40+row*20,70,110));
    const auto sampled=document.sampleComponents(frame).value(first);
    for(int row=0;row<points.size();++row)
        QCOMPARE(sampled[definition.mapping[row]],QColor(40+row*20,70,110));
    document.history()->undo();
    QCOMPARE(document.state().placements[0].componentId,definition.id);
    QVERIFY(!document.catalog().contains(local));
    document.history()->redo();
    const auto index=document.history()->index();
    QVERIFY_EXCEPTION_THROWN(document.setComponentGeometry(first,{}),std::invalid_argument);
    QVERIFY_EXCEPTION_THROWN(document.setComponentGeometry(QUuid::createUuid(),positions),std::invalid_argument);
    QCOMPARE(document.history()->index(),index);
    // Arrangement-only edits carry display layers; omitting them keeps the current ones.
    document.setComponentGeometry(first,positions,QVector<int>{0,1,1});
    QCOMPARE(document.catalog()[document.state().placements[0].componentId].layers,(QVector<int>{0,1,1}));
    document.setComponentGeometry(first,positions);
    QCOMPARE(document.catalog()[document.state().placements[0].componentId].layers,(QVector<int>{0,1,1}));
    document.history()->undo(); document.history()->undo();
    QTemporaryDir directory; const auto file=directory.filePath("geometry.json"); document.save(file);
    LightingDocument loaded({}); loaded.load(file);
    QCOMPARE(loaded.catalog()[local].positions,positions);
    QCOMPARE(loaded.state().placements[1].id,second);
    // Arranging a placed device keeps its LED count and wire order.
    const auto draft=ComponentDraft::fromDefinition(definition);
    for(const auto& arranged:{withMirror(draft,{},Qt::Horizontal),withRotation90(draft,{})}) {
        QCOMPARE(arranged.mapping,definition.mapping);
        QCOMPARE(arranged.positions.size(),definition.positions.size());
        QVERIFY(arranged.positions!=draft.positions);
    }
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    const auto id=window.document().addComponent(definition.id);
    window.findChild<LightingCanvas*>("layoutCanvas")->select(id);
    QVERIFY(window.findChild<QPushButton*>("editLayoutLeds")->isEnabled());
    QVERIFY(!window.findChild<QPushButton*>("editHardwareLeds")); // single entry: Layout only (2026-11-26)
    window.findChild<QPushButton*>("editLayoutLeds")->click();
    auto* page=window.findChild<ComponentEditorPage*>("componentEditorPage"); QVERIFY(page);
    page->findChild<QToolButton*>("componentRotate")->click();
    page->findChild<QPushButton*>("componentSave")->click();
    QVERIFY(window.document().state().placements[0].componentId!=definition.id);
}

void EditorTest::componentDraftOperations()
{
    ComponentDraft empty; empty.id="custom.t"; empty.name="T";
    const auto ring=withShape(empty,DraftShape::Ring,12);
    QCOMPARE(ring.positions.size(),12);
    for(const auto& p:ring.positions) QVERIFY(qAbs(QLineF(p,QPointF(1.3,1.3)).length()-1.3)<1e-9);
    QCOMPARE(ring.mapping,(QVector<int>{0,1,2,3,4,5,6,7,8,9,10,11}));
    QCOMPARE(withShape(empty,DraftShape::Ring,12).category,QString()); // only the Category field makes a part a fan
    // Frame (owner request 2026-12-01, replaces Fan): once around a square from the top-left corner, clockwise, every
    // LED one unit further along the edge. 16 LEDs: five on each side, the corners shared.
    const auto frame=withShape(empty,DraftShape::Frame,16).positions;
    QCOMPARE(frame[0],QPointF(0,0)); QCOMPARE(frame[4],QPointF(4,0)); QCOMPARE(frame[8],QPointF(4,4)); QCOMPARE(frame[12],QPointF(0,4)); QCOMPARE(frame[15],QPointF(0,1));
    for(const int n:{1,2,3,5,14,17,1024}) {
        const double side=n/4.0; const auto points=withShape(empty,DraftShape::Frame,n).positions; QCOMPARE(points.size(),n);
        for(int i=0;i<n;++i) {
            const auto p=points[i]; double along=-1; // how far along the edge it lies
            if(p.y()==0) along=p.x(); else if(p.x()==side) along=side+p.y(); else if(p.y()==side) along=3*side-p.x(); else if(p.x()==0) along=4*side-p.y();
            QVERIFY2(qAbs(along-i)<1e-9,qPrintable(QString("%1 of %2: %3,%4").arg(i).arg(n).arg(p.x()).arg(p.y())));
        }
    }
    const auto strip=withShape(empty,DraftShape::Strip,16);
    for(int i=1;i<16;++i) {QCOMPARE(strip.positions[i].y(),strip.positions[0].y());QVERIFY(strip.positions[i].x()>strip.positions[i-1].x());}
    ComponentDraft matrix=empty; matrix.positions={{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}}; matrix.mapping={5,4,3,2,1,0};
    QCOMPARE(withPreset(matrix,WiringPreset::RowsSerpentine).mapping,(QVector<int>{0,1,2,5,4,3}));
    QCOMPARE(withPreset(matrix,WiringPreset::RowsLeftToRight).mapping,(QVector<int>{0,1,2,3,4,5}));
    const auto shared=withSharedAddress(ring,{0,11},0);
    QCOMPARE(shared.mapping[0],0);QCOMPARE(shared.mapping[11],0);
    QCOMPARE(*std::max_element(shared.mapping.begin(),shared.mapping.end()),10);
    QCOMPARE(QSet<int>(shared.mapping.begin(),shared.mapping.end()).size(),11);
    // Reshape keeps count, addresses, layers and slots of fixed parts; only positions move (2026-11-26).
    for(const int n:{8,11}) {
        ComponentDraft fixed=empty; fixed.nonPhysicalSlots={3};
        for(int i=0;i<n;++i){fixed.positions.append({double(i),0.0});fixed.mapping.append(n-1-i);fixed.layers.append(i%2);}
        QVERIFY(draftLocksCount(fixed));
        for(const auto shape:{DraftShape::Matrix,DraftShape::Strip,DraftShape::Ring,DraftShape::Frame,DraftShape::LShape,DraftShape::UShape}) {
            const auto reshaped=withReshaped(fixed,shape);
            QCOMPARE(reshaped.positions.size(),n);QCOMPARE(reshaped.mapping,fixed.mapping);
            QCOMPARE(reshaped.layers,fixed.layers);QCOMPARE(reshaped.nonPhysicalSlots,fixed.nonPhysicalSlots);
            QCOMPARE(reshaped.category,fixed.category);
            // Address order walks the template (address 0 on its first slot), scaled to the part's former
            // extent (n-1 wide here) and centred where the LEDs were.
            const auto templatePoints=withShape(empty,shape,n).positions;
            const auto box=[](const QVector<QPointF>& points){
                QPolygonF polygon(points); return polygon.boundingRect();
            };
            const auto before=box(fixed.positions),after=box(reshaped.positions),plain=box(templatePoints);
            QVERIFY(QLineF(after.center(),before.center()).length()<1e-9);
            QVERIFY(qAbs(std::max(after.width(),after.height())-(n-1))<1e-9);
            const double scale=(n-1)/std::max(plain.width(),plain.height());
            for(int row=0;row<n;++row)
                QVERIFY(QLineF(reshaped.positions[row],before.center()+(templatePoints[fixed.mapping[row]]-plain.center())*scale).length()<1e-9);
        }
    }
    QCOMPARE(shared.toDefinition().addresses(),11);
    const auto removed=withRemoved(strip,{3});
    QCOMPARE(removed.positions.size(),15);QCOMPARE(removed.mapping,(QVector<int>{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14}));
    const auto added=withAdded(strip,{9,9});QCOMPARE(added.positions.last(),QPointF(9,9));QCOMPARE(added.mapping.last(),16);
    auto turned=ring; for(int i=0;i<4;++i) turned=withRotation90(turned,{});
    for(int i=0;i<12;++i) QVERIFY(QLineF(turned.positions[i],ring.positions[i]).length()<1e-9);
    QVERIFY(QLineF(withRotation90(matrix,{}).positions[2],matrix.positions[2]).length()>.5);
    QCOMPARE(withMirror(withMirror(ring,{},Qt::Horizontal),{},Qt::Horizontal).positions,ring.positions);
    QCOMPARE(withMirror(matrix,{},Qt::Horizontal).positions[0],QPointF(2,0));
    const auto copy=withDuplicated(strip,{0,1},{0,1});
    QCOMPARE(copy.positions.size(),18);QCOMPARE(copy.positions[16],strip.positions[0]+QPointF(0,1));QCOMPARE(copy.mapping[17],17);
    QCOMPARE(withWireOrder(strip,QVector<int>{15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0}).mapping.first(),15);
    const auto original=catalog().first();
    QCOMPARE(ComponentDraft::fromDefinition(original).toDefinition().toJson(),original.toJson());
    const auto vulcan=ComponentDraft::fromDefinition(loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.Roccat Vulcan 100_120 Aimo.2b8d3549.json"));
    QVERIFY(draftLocksCount(vulcan));QVERIFY(!draftLocksCount(strip));
    QVERIFY_EXCEPTION_THROWN(withRemoved(vulcan,{0}),std::invalid_argument);
    QCOMPARE(ComponentDraft::fromDefinition(vulcan.toDefinition()).nonPhysicalSlots,vulcan.nonPhysicalSlots);
    // Review Focus 4: value semantics make whole-draft undo snapshots exact, even for large drafts.
    const auto big=withShape(empty,DraftShape::Matrix,1000); const auto snapshot=big;
    const auto changed=withShape(big,DraftShape::Ring,1000);
    QCOMPARE(big,snapshot);QVERIFY(!(changed==snapshot));QCOMPARE(big.positions.size(),1000);
}

void EditorTest::componentDraftLayers()
{
    // Display-only depth layers (owner request 2026-11-25): positions never move.
    ComponentDraft empty; empty.id="custom.layers"; empty.name="L";
    auto ring=withShape(empty,DraftShape::Ring,4);
    QVERIFY(ring.layers.isEmpty()); QCOMPARE(ring.layerCount(),1);
    auto back=withLayer(ring,{2,3},1);
    QCOMPARE(back.layers,(QVector<int>{0,0,1,1})); QCOMPARE(back.layerCount(),2); QCOMPARE(back.positions,ring.positions);
    QCOMPARE(withLayer(back,{0},2).layerCount(),3);
    QVERIFY_EXCEPTION_THROWN(withLayer(back,{0},3),std::invalid_argument); // more than one new layer
    QVERIFY_EXCEPTION_THROWN(withLayer(back,{0},-1),std::invalid_argument);
    auto deep=ring; for(int layer=1;layer<16;++layer) deep=withLayer(deep,{0},layer);
    QVERIFY_EXCEPTION_THROWN(withLayer(deep,{0},16),std::invalid_argument);
    QCOMPARE(withAdded(back,{5,5},1).layers.last(),1);
    QCOMPARE(withAdded(ring,{5,5}).layers.isEmpty(),true);
    QCOMPARE(withAdded(ring,{5,5},1).layers,(QVector<int>{0,0,0,0,1}));
    QCOMPARE(withRemoved(back,{0}).layers,(QVector<int>{0,1,1}));
    QCOMPARE(withDuplicated(back,{3},{1,1}).layers.last(),1);
    QCOMPARE(withMirror(back,{},Qt::Horizontal).layers,back.layers);
    QCOMPARE(withRotation90(back,{}).layers,back.layers);
    QCOMPARE(withPreset(back,WiringPreset::Clockwise).layers,back.layers);
    QCOMPARE(withSharedAddress(back,{0,2},0).layers,back.layers);
    QCOMPARE(withWireOrder(back,{3,2,1,0}).layers,back.layers);
    QVERIFY(withShape(back,DraftShape::Strip,4).layers.isEmpty());
    QVERIFY(!(back==ring));
    // Saving drops empty layers and keeps their order.
    auto gap=ring; gap.layers={0,2,2,0};
    QCOMPARE(gap.toDefinition().layers,(QVector<int>{0,1,1,0}));
    QCOMPARE(ComponentDraft::fromDefinition(back.toDefinition()).layers,back.layers);
    QVERIFY(withLayer(back,{2,3},0).toDefinition().layers.isEmpty());
}

void EditorTest::componentLibraryEditing()
{
    QTemporaryDir folder; QVERIFY(folder.isValid());
    const auto library=folder.filePath("components");
    LightingDocument document(catalog(),nullptr,{},library);
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha";
    auto b=catalog().first(); b.id="custom.b"; b.name="Bravo";
    document.registerComponent(a); document.registerComponent(b);
    document.removeCustomComponent("custom.a");
    QVERIFY(!document.customComponents().contains("custom.a"));
    QVERIFY_EXCEPTION_THROWN(document.removeCustomComponent("test.strip"),std::invalid_argument);
    const auto placement=document.addComponent("custom.b");
    QCOMPARE(document.componentUsers("custom.b"),QVector<QUuid>{placement});
    try { document.removeCustomComponent("custom.b"); QFAIL("in-use definition was removed"); }
    catch(const std::invalid_argument& error) { QVERIFY(QString::fromUtf8(error.what()).contains("Bravo")); }
    QVERIFY(document.customComponents().contains("custom.b"));
    auto moved=b; moved.positions[0]={0,5};
    document.updateCustomComponent(moved);
    QCOMPARE(document.customComponents().size(),1);
    QCOMPARE(document.customComponents().value("custom.b").positions[0],QPointF(0,5));
    QCOMPARE(document.catalog().value("custom.b").positions[0],QPointF(0,5));
    document.history()->undo();
    QCOMPARE(document.catalog().value("custom.b").positions[0],b.positions[0]);
    // The service may still play the previous definition (e.g. after that undo). Reopening must not
    // fail; the project keeps the playing geometry under a variant and the library keeps the edit.
    {
        LightingDocument service(catalog(),nullptr,{},library);
        service.addComponent("custom.b");
        const auto projectFile=folder.filePath("service.lighting.json");
        QJsonArray playing; service.save(projectFile,false,nullptr,&playing);
        LightingDocument reopened(catalog(),nullptr,{},library);
        reopened.load(projectFile,QJsonArray{b.toJson()});
        const auto shown=reopened.state().placements.first().componentId;
        QVERIFY(shown!="custom.b");
        QCOMPARE(reopened.catalog().value(shown).positions,b.positions);
        QCOMPARE(reopened.customComponents().value("custom.b").positions[0],QPointF(0,5));
    }
    // Updating never writes built-in definitions; a copy gets a fresh custom ID.
    QVERIFY_EXCEPTION_THROWN(document.updateCustomComponent(catalog().first()),std::invalid_argument);
    const auto copy=document.saveComponentCopy(catalog().first());
    QVERIFY(copy.startsWith("custom."));QVERIFY(document.customComponents().contains(copy));
    QCOMPARE(document.installedCatalog().keys(),catalog().keys());
    // Review Focus 1: deleting an entry a closed layout still references makes that layout report it missing.
    LightingDocument other(catalog(),nullptr,{},library);
    other.addComponent(copy);
    const auto file=folder.filePath("other.lighting.json"); other.save(file);
    document.removeCustomComponent(copy);
    LightingDocument reopened(catalog(),nullptr,{},library);
    QVERIFY_EXCEPTION_THROWN(reopened.load(file),MissingComponents);
}

void EditorTest::componentFilesHaveReadableNames()
{
    // Owner request 2026-11-28: "instance.<uuid>.json" said nothing about the part. Files are named
    // "<name> - <tag>"; the library still finds them by the ID inside, so projects keep resolving.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Components"); QVERIFY(QDir().mkpath(folder));
    const auto jsonFiles=[&]{ return QDir(folder).entryList({"*.json"},QDir::Files,QDir::Name); };
    auto a=catalog().first(); a.id="instance.16d369dd-3687-4c85-98c9-25a7cec82122"; a.name="M25 Gen2 120 #4";
    const auto first=QFileInfo(writeComponentFile(folder,a)).fileName();
    QVERIFY2(QRegularExpression(R"(^M25 Gen2 120 #4 - [0-9a-f]{8}\.json$)").match(first).hasMatch(),qPrintable(first));
    // Characters Windows forbids become '_'; a second part with the same name gets its own file.
    auto odd=a; odd.id="custom.odd"; odd.name="Fan: 120/RGB?";
    const auto oddName=QFileInfo(writeComponentFile(folder,odd)).fileName();
    QVERIFY2(oddName.startsWith("Fan_ 120_RGB_ - "),qPrintable(oddName));
    auto twin=a; twin.id="custom.twin";
    QVERIFY(QFileInfo(writeComponentFile(folder,twin)).fileName()!=first);
    // Renaming the part renames its file; the old one is gone and the ID still resolves.
    a.name="Front fan";
    const auto renamed=QFileInfo(writeComponentFile(folder,a)).fileName();
    QVERIFY2(renamed.startsWith("Front fan - "),qPrintable(renamed)); QVERIFY(!QFileInfo::exists(folder+"/"+first));
    QCOMPARE(readComponentFolder(folder,catalog()).components.value(a.id).name,QString("Front fan"));
    QCOMPARE(jsonFiles().size(),3);
    // Files of earlier builds get readable names once; skipped files (duplicate or built-in ID) stay as they are.
    const auto put=[&](const QString& name,const ComponentDefinition& definition){QFile file(folder+"/"+name);QVERIFY(file.open(QIODevice::WriteOnly));file.write(QJsonDocument(definition.toJson()).toJson());};
    auto old=a; old.id="restored.22ad495e-13b5-47f6-a051-2933d6a96bed"; old.name="Rear fan";
    put("restored.22ad495e-13b5-47f6-a051-2933d6a96bed.json",old);
    auto dup=a; dup.id="custom.dup"; dup.name="Dup"; put("dup1.json",dup); put("dup2.json",dup);
    put("shadow.json",catalog().first());
    QCOMPARE(renameComponentFiles(folder,catalog()),1);
    QVERIFY(!QFileInfo::exists(folder+"/restored.22ad495e-13b5-47f6-a051-2933d6a96bed.json"));
    QVERIFY(QFileInfo(componentFilePath(folder,old.id)).fileName().startsWith("Rear fan - "));
    for(const auto* name:{"dup1.json","dup2.json","shadow.json"}) QVERIFY2(QFileInfo::exists(folder+"/"+name),name);
    QCOMPARE(renameComponentFiles(folder,catalog()),0); // already tidy
    QCOMPARE(readComponentFolder(folder,catalog()).components.value(old.id).toJson(),old.toJson());
    // The editor tidies its folder at startup.
    auto late=a; late.id="restored.late"; late.name="Late fan"; put("restored.late.json",late);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,folder);
    QTRY_VERIFY(!QFileInfo::exists(folder+"/restored.late.json"));
    QVERIFY(QFileInfo(componentFilePath(folder,late.id)).fileName().startsWith("Late fan - "));
}

void EditorTest::componentLibraryFolder()
{
    // Plan 2026-11-27 Task 3: one JSON file per user component; bad files are reported, never fatal.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Components"); QVERIFY(QDir().mkpath(folder));
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha";
    auto b=catalog().first(); b.id="custom.b/odd:name"; b.name="Bravo";
    const auto pathA=writeComponentFile(folder,a), pathB=writeComponentFile(folder,b);
    QVERIFY(QFileInfo(pathA).fileName().startsWith("Alpha - "));
    QVERIFY(QFileInfo::exists(pathB)); QCOMPARE(QFileInfo(pathB).dir().absolutePath(),QDir(folder).absolutePath());
    auto read=readComponentFolder(folder,catalog());
    QVERIFY(read.issues.isEmpty());
    QCOMPARE(read.components.value("custom.a").toJson(),a.toJson());
    QCOMPARE(read.components.value("custom.b/odd:name").toJson(),b.toJson());
    // Invalid JSON, a built-in ID and a second file with an existing ID: reported by file name, skipped.
    const auto put=[&](const QString& name,const QByteArray& bytes){QFile file(folder+"/"+name);QVERIFY(file.open(QIODevice::WriteOnly));file.write(bytes);};
    put("broken.json","{nope");
    auto builtIn=catalog().first(); put("shadow.json",QJsonDocument(builtIn.toJson()).toJson());
    auto twin=a; twin.name="Alpha twin"; put("zz-twin.json",QJsonDocument(twin.toJson()).toJson());
    read=readComponentFolder(folder,catalog());
    QCOMPARE(read.components.size(),2);
    QCOMPARE(read.components.value("custom.a").name,QString("Alpha"));
    QStringList files; for(const auto& issue:read.issues) { files.append(issue.file); QVERIFY(!issue.reason.isEmpty()); }
    files.sort(); QCOMPARE(files,QStringList({"broken.json","shadow.json","zz-twin.json"}));
    // A missing folder (USB stick removed) is one issue, not an exception.
    read=readComponentFolder(temporary.filePath("gone"),catalog());
    QVERIFY(read.components.isEmpty()); QCOMPARE(read.issues.size(),1); QCOMPARE(read.issues.first().reason,QString("folder not found"));
    // Unwritable target: a clear runtime_error.
    QVERIFY_EXCEPTION_THROWN(writeComponentFile(temporary.filePath("gone/deeper"),a),std::runtime_error);
    // Migration of the old single-file library.
    const auto legacy=temporary.filePath("custom-components.json"), migrated=temporary.filePath("Migrated");
    auto c=a; c.id="custom.c";
    { QFile file(legacy); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(QJsonArray{a.toJson(),b.toJson(),c.toJson()}).toJson()); }
    QCOMPARE(migrateLibraryFile(legacy,migrated),3);
    QVERIFY(!QFileInfo::exists(legacy)); QVERIFY(QFileInfo::exists(temporary.filePath("custom-components.migrated.json")));
    QCOMPARE(readComponentFolder(migrated,catalog()).components.size(),3);
    QCOMPARE(migrateLibraryFile(legacy,migrated),0); // already migrated
    // The document reads and writes the folder; the service (built-ins only) still resolves the project.
    LightingDocument document(catalog(),nullptr,{},migrated);
    QCOMPARE(document.customComponents().size(),3);
    const auto placement=document.addComponent("custom.c");
    // Library projects reference definitions; the service gets them as playback definitions.
    const auto project=temporary.filePath("service.lighting.json"); QJsonArray playing; document.save(project,false,nullptr,&playing);
    LightingDocument service(catalog());
    service.load(project,playing);
    QVERIFY(service.componentName(service.state().placements.first()).endsWith("Alpha")); // "Generic Alpha": no manufacturer
    document.removeCustomComponent("custom.a");
    QVERIFY(componentFilePath(migrated,"custom.a").isEmpty());
    QVERIFY(document.componentUsers("custom.c").contains(placement));
}

void EditorTest::builtInCatalogFromFiles()
{
    // Plan 2026-11-27 Task 4: every built-in component is a shipped file; the code adds none.
    const auto files=loadComponentCatalog(TEST_COMPONENT_DIR);
    QVERIFY(files.contains("phanteks.m25.paired"));
    const auto m25=files.value("phanteks.m25.paired");
    QCOMPARE(m25.positions.size(),12); QCOMPARE(m25.addresses(),6);
    for(int k=0;k<6;++k) { QCOMPARE(m25.mapping[2*k],k); QCOMPARE(m25.mapping[2*k+1],k); QCOMPARE(m25.positions[2*k].y(),m25.positions[2*k+1].y()); }
    QCOMPARE(m25.verification,QString("verified"));
    QCOMPARE(files.value("phanteks.nv5mk2.internal-strip").verification,QString("verified"));
    QCOMPARE(files.value("phanteks.glacier-one-360m25g2").verification,QString("verified"));
    QCOMPARE(files.value("peripheral.ajazz-ak35i-v4").verification,QString("verified"));
    for(const auto* id:{"generic.fan.6","generic.fan.8","generic.fan.12","generic.fan.16","generic.strip.8","generic.strip.30","generic.strip.60"})
        QVERIFY2(files.contains(id),id);
    QVERIFY(files.value("generic.fan.6").verification.isEmpty());
    // Round trip keeps the field, and an unknown value is rejected.
    QCOMPARE(ComponentDefinition::fromJson(m25.toJson()).verification,QString("verified"));
    auto json=m25.toJson(); json.insert("verification","maybe");
    QVERIFY_EXCEPTION_THROWN(ComponentDefinition::fromJson(json),std::invalid_argument);
}

void EditorTest::componentFolderSetup()
{
    // Plan 2026-11-27 Task 5: the user folder is asked for at the first save, then read automatically.
    QSettings().remove("components/userFolder");
    const auto cleanup=qScopeGuard([]{QSettings().remove("components/userFolder");});
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto chosen=temporary.filePath("Mine");
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,QString());
    QVERIFY(window.componentFolder().isEmpty());
    int prompts=0; QString suggested;
    window.chooseComponentFolder=[&](const QString& proposal){++prompts;suggested=proposal;return chosen;};
    window.findChild<QPushButton*>("openComponentEditor")->click();
    auto* page=window.findChild<ComponentEditorPage*>("componentEditorPage"); QVERIFY(page);
    auto* message=page->findChild<QLabel*>("componentMessage");
    page->findChild<QPushButton*>("componentNew")->click();
    page->findChild<QPushButton*>("componentShapeRing")->click();
    page->findChild<QPushButton*>("componentSave")->click();
    QCOMPARE(prompts,1);
    QCOMPARE(suggested,QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath("Lighting Studio/Components"));
    QCOMPARE(window.componentFolder(),chosen);
    QCOMPARE(QSettings().value("components/userFolder").toString(),chosen);
    QVERIFY2(QDir(chosen).entryList({"*.json"},QDir::Files).size()==1,qPrintable(message->text()+" | "+QDir(chosen).entryList().join(",")));
    QCOMPARE(message->text(),QString("\"New component\" saved to %1").arg(QDir::toNativeSeparators(chosen)));
    QVERIFY(!page->isDirty());
    // A second save does not ask again.
    page->findChild<QPushButton*>("componentSave")->click(); QCOMPARE(prompts,1);
    // A file copied into the folder appears without restart (watcher + reread).
    auto extra=catalog().first(); extra.id="custom.dropped"; extra.name="Dropped in";
    { QFile file(chosen+"/dropped.json"); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(extra.toJson()).toJson()); }
    QTRY_VERIFY(window.document().customComponents().contains("custom.dropped"));
    // Changing the folder in Settings with existing components offers to move them.
    const auto moved=temporary.filePath("Moved"); int moveQuestions=0;
    window.confirmMoveComponents=[&](const QString&){++moveQuestions;return true;};
    QVERIFY(window.setComponentFolder(moved));
    QCOMPARE(moveQuestions,1);
    QCOMPARE(QDir(moved).entryList({"*.json"},QDir::Files).size(),2);
    QCOMPARE(QDir(chosen).entryList({"*.json"},QDir::Files).size(),0);
    QCOMPARE(window.document().customComponents().size(),2);
    // Unwritable folder: the save fails visibly and the draft stays dirty.
    { QFile blocker(temporary.filePath("blocked")); QVERIFY(blocker.open(QIODevice::WriteOnly)); }
    window.confirmMoveComponents=[](const QString&){return false;};
    QVERIFY(window.setComponentFolder(temporary.filePath("blocked"))); // a file, not a folder
    page->findChild<QPushButton*>("componentNew")->click();
    page->findChild<QPushButton*>("componentShapeStrip")->click();
    page->findChild<QPushButton*>("componentSave")->click();
    QVERIFY2(message->text().startsWith("Could not save \"New component\":"),qPrintable(message->text()));
    QVERIFY(page->isDirty());
    page->askUnsaved=[](const QString&){return QMessageBox::Discard;};
    // Add from file: an invalid file names file and reason; a duplicate ID asks Replace / Save as copy.
    QVERIFY(window.setComponentFolder(moved));
    page->findChild<QPushButton*>("componentNew")->click();
    QVERIFY(page->findChild<QPushButton*>("componentShowInFolder"));
    auto* add=page->findChild<QPushButton*>("componentAddFromFile"); QVERIFY(add);
    const auto broken=temporary.filePath("broken.json"); { QFile file(broken); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("{nope"); }
    page->pickImportFile=[&]{return broken;};
    add->click();
    QVERIFY2(message->text().startsWith("Could not add broken.json:"),qPrintable(message->text()));
    const auto twin=temporary.filePath("twin.json"); extra.name="Dropped twin";
    { QFile file(twin); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(extra.toJson()).toJson()); }
    int duplicateQuestions=0;
    page->askDuplicate=[&](const QString&){++duplicateQuestions;return ComponentEditorPage::DuplicateChoice::Copy;};
    page->pickImportFile=[&]{return twin;};
    add->click();
    QCOMPARE(duplicateQuestions,1);
    QCOMPARE(window.document().customComponents().size(),3);
    QCOMPARE(window.document().customComponents().value("custom.dropped").name,QString("Dropped in"));
    page->askDuplicate=[&](const QString&){++duplicateQuestions;return ComponentEditorPage::DuplicateChoice::Replace;};
    add->click();
    QCOMPARE(window.document().customComponents().size(),3);
    QCOMPARE(window.document().customComponents().value("custom.dropped").name,QString("Dropped twin"));
    window.document().history()->setClean();
}

void EditorTest::attachComponentDialog()
{
    // Plan 2026-11-27 Task 6: header row with remaining addresses, two catalogs, segmented search.
    auto builtIn=catalog();
    auto ek=catalog().first(); ek.id="ek.nucleus"; ek.name="EK-Nucleus AIO CR360"; ek.manufacturer="EK"; ek.category="AiO"; builtIn.insert(ek.id,ek);
    auto alpha=catalog().first(); alpha.id="zz.alpha"; alpha.name="Alpha strip"; alpha.manufacturer="Zeta"; builtIn.insert(alpha.id,alpha);
    ComponentCatalog user;
    auto mine=catalog().first(); mine.id="custom.mine"; mine.name="Six pack"; mine.manufacturer="Acme";
    mine.positions={{0,0},{1,0},{2,0},{3,0},{4,0},{5,0}}; mine.mapping={0,1,2,3,4,5}; user.insert(mine.id,mine);
    const QVariantMap jargb{{"channelId","JARGB1"}}, jrgb{{"channelId","JRGB1"}};
    HeaderChoice first{"JARGB_V2_1",jargb,114,0}; first.kind="5 V ARGB";
    HeaderChoice twelve{"JRGB1",jrgb,1,1}; twelve.kind="12 V RGB"; twelve.supported=false; twelve.reason="12 V RGB · not supported yet";
    HardwarePicker picker(builtIn,user,{first,twelve},jargb);
    QCOMPARE(picker.windowTitle(),QString("Attach component"));
    auto* header=picker.findChild<QComboBox*>("hardwareHeader");
    auto* model=qobject_cast<QStandardItemModel*>(header->model()); QVERIFY(model);
    QVERIFY(!(model->item(1)->flags() & Qt::ItemIsEnabled));
    QCOMPARE(model->item(1)->toolTip(),QString("12 V RGB · not supported yet"));
    auto* remaining=picker.findChild<QLabel*>("attachRemaining");
    QCOMPARE(remaining->text(),QString("114 addresses remaining"));
    auto* list=picker.findChild<QListWidget*>("hardwareProducts");
    QVERIFY(!list->currentItem());
    QStringList order; for(int i=0;i<list->count();++i) if(!list->item(i)->isHidden()) order.append(list->item(i)->text());
    QCOMPARE(order.first(),QString("My components"));
    const int builtInRow=int(order.indexOf("Built-in")); QVERIFY(builtInRow>1);
    QVERIFY(order.indexOf(hardwareName(ek))>builtInRow);
    QVERIFY(order.indexOf(hardwareName(ek))<order.indexOf(hardwareName(alpha))); // EK before Zeta
    // Row 0 is the hidden "+ Create" row; the "My components" header follows it.
    QVERIFY(list->item(0)->isHidden()); QVERIFY(!(list->item(1)->flags() & Qt::ItemIsSelectable));
    list->setCurrentItem(list->item(2));
    QCOMPARE(picker.findChild<QLabel*>("attachSelectionAddresses")->text(),QString("6 addresses"));
    QCOMPARE(picker.findChild<QLabel*>("attachSelectionName")->text(),hardwareName(mine));
    auto* quantity=picker.findChild<QSpinBox*>("hardwareQuantity"); quantity->setValue(2);
    QCOMPARE(remaining->text(),QString("114 → 102 addresses remaining"));
    auto* attach=picker.findChild<QPushButton*>("confirmAddHardware"); QCOMPARE(attach->text(),QString("Attach")); QVERIFY(attach->isEnabled());
    quantity->setValue(22); // 132 on 114
    QVERIFY2(remaining->text().contains("exceeds by 18"),qPrintable(remaining->text())); QVERIFY(!attach->isEnabled());
    quantity->setValue(1);
    // Type and manufacturer are separate criteria combined with the search text, in both catalogs.
    picker.findChild<QComboBox*>("hardwareCategory")->setCurrentText("AiO");
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("nucleus");
    QVERIFY(list->currentItem()); QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(),QString("ek.nucleus"));
    picker.findChild<QComboBox*>("hardwareCategory")->setCurrentIndex(0);
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("zzz");
    QStringList visible; for(int i=0;i<list->count();++i) if(!list->item(i)->isHidden()) visible.append(list->item(i)->text());
    QCOMPARE(visible,QStringList({"+ Create \"zzz\""}));
    QVERIFY(!attach->isEnabled());
    QVERIFY(!picker.findChild<QSpinBox*>("hardwareLedCount"));
}

void EditorTest::attachQuickCreate()
{
    // Plan 2026-11-27 Task 7: create a component inside Attach component and attach it in one step.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Quick"); QVERIFY(QDir().mkpath(folder));
    const QVariantMap jargb{{"channelId","JARGB1"}};
    HeaderChoice first{"JARGB_V2_1",jargb,114,0};
    {
        HardwarePicker picker(catalog(),{},{first},jargb);
        picker.saveComponent=[&](const ComponentDefinition& definition){ auto saved=definition; saved.id="custom.quick"; writeComponentFile(folder,saved); return saved.id; };
        auto* list=picker.findChild<QListWidget*>("hardwareProducts");
        const auto findRow=[&](const QString& text){ for(int i=0;i<list->count();++i) if(list->item(i)->text()==text) return i; return -1; };
        // Owner critique 2026-11-28: "New component…" is a fixed button, not the list's last row; while
        // searching, "+ Create" heads the results even when products match.
        QCOMPARE(findRow("+ New component"),-1);
        auto* newButton=picker.findChild<QPushButton*>("attachNewComponent"); QVERIFY(newButton && newButton->isVisibleTo(&picker));
        newButton->click(); QVERIFY(picker.findChild<QWidget*>("quickForm")->isVisibleTo(&picker));
        QVERIFY(picker.findChild<QLineEdit*>("quickName")->text().isEmpty());
        picker.findChild<QLineEdit*>("hardwareSearch")->setText("Test");
        int firstVisible=-1; for(int i=0;i<list->count() && firstVisible<0;++i) if(!list->item(i)->isHidden()) firstVisible=i;
        QCOMPARE(list->item(firstVisible)->text(),QString("+ Create \"Test\"")); QVERIFY(list->currentItem()->text()!="+ Create \"Test\"");
        picker.findChild<QLineEdit*>("hardwareSearch")->setText("Test bar");
        list->setCurrentRow(findRow("+ Create \"Test bar\""));
        auto* quickName=picker.findChild<QLineEdit*>("quickName"); QVERIFY(quickName && quickName->isVisibleTo(&picker));
        QCOMPARE(quickName->text(),QString("Test bar"));
        picker.findChild<QToolButton*>("quickType_Strips")->click();
        picker.findChild<QSpinBox*>("quickAddresses")->setValue(16);
        picker.findChild<QPushButton*>("quickCreateAttach")->click();
        QVERIFY(!componentFilePath(folder,"custom.quick").isEmpty());
        QCOMPARE(picker.result(),int(QDialog::Accepted));
        const auto created=picker.component();
        QCOMPARE(created.id,QString("custom.quick")); QCOMPARE(created.addresses(),16); QCOMPARE(created.name,QString("Test bar"));
        QCOMPARE(created.category,QString("Strips"));
        QCOMPARE(picker.findChild<QLabel*>("attachRemaining")->text(),QString("114 → 98 addresses remaining"));
        const int row=list->currentRow(); QVERIFY(row>findRow("My components")); QVERIFY(findRow("Built-in")<0 || row<findRow("Built-in"));
    }
    // "Open in editor…": the editor creates it, "Save & attach" brings the dialog back with it selected.
    QSettings().remove("components/userFolder");
    const auto cleanup=qScopeGuard([]{QSettings().remove("components/userFolder");});
    auto profile=channelProfile(); profile.channels[0].maxLeds=40;
    LightingWindow window(catalog(),[profile] {
        ProfileCandidate candidate; candidate.profileId=profile.id; candidate.device.path="fake://one";
        return QVector<ProfileCandidate>{candidate};
    },nullptr,{profile},true,QString());
    window.chooseComponentFolder=[&](const QString&){return folder;};
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tree=window.findChild<QTreeWidget*>("layoutComponents"); tree->setCurrentItem(tree->topLevelItem(0)->child(0));
    QTimer::singleShot(0,&window,[&] { // window as context: cancelled if the test returns early (CodeRabbit PR #10)
        const auto close=qScopeGuard(rejectModal); // also when a step below fails (CodeRabbit PR #10)
        auto* dialog=dynamic_cast<HardwarePicker*>(QApplication::activeModalWidget()); QVERIFY(dialog);
        auto* list=dialog->findChild<QListWidget*>("hardwareProducts");
        dialog->findChild<QLineEdit*>("hardwareSearch")->setText("Edited bar");
        for(int i=0;i<list->count();++i) if(list->item(i)->text()=="+ Create \"Edited bar\"") list->setCurrentRow(i);
        dialog->findChild<QPushButton*>("quickOpenEditor")->click();
    });
    window.findChild<QPushButton*>("addHeaderComponents")->click();
    auto* page=window.findChild<ComponentEditorPage*>("componentEditorPage"); QVERIFY(page && page->isVisible());
    auto* save=page->findChild<QPushButton*>("componentSave"); QCOMPARE(save->text(),QString("Save & attach"));
    auto* banner=page->findChild<QLabel*>("componentAttachBanner"); QVERIFY(banner && banner->isVisible()); QVERIFY(banner->text().contains("Direct"));
    QCOMPARE(page->findChild<QLineEdit*>("componentName")->text(),QString("Edited bar"));
    page->findChild<QPushButton*>("componentShapeStrip")->click();
    bool reopened=false; QString selected;
    QTimer::singleShot(0,&window,[&] {
        auto* dialog=dynamic_cast<HardwarePicker*>(QApplication::activeModalWidget()); reopened=dialog!=nullptr;
        if(dialog) { try { selected=dialog->component().name; } catch(...) {} }
        rejectModal();
    });
    save->click();
    QVERIFY(reopened); QCOMPARE(selected,QString("Edited bar"));
    QVERIFY(!page->isVisible());
    // The project holds one definition, the file was changed outside to another under the same ID: the dialog counts
    // with the one that will be placed (CodeRabbit PR #10).
    const auto library=window.document().customComponents(); ComponentDefinition held;
    for(const auto& definition:library) if(definition.name=="Edited bar") held=definition;
    QVERIFY(!held.id.isEmpty()); const int addresses=held.addresses();
    window.document().edit("Hold",[&](LightingState& state){state.components.insert(held.id,held);});
    auto changed=held; changed.positions.append({50,50}); changed.mapping.append(addresses); writeComponentFile(folder,changed);
    QTRY_COMPARE(window.document().customComponents().value(held.id).addresses(),addresses+1);
    int offered=0;
    QTimer::singleShot(0,&window,[&] {
        auto* dialog=dynamic_cast<HardwarePicker*>(QApplication::activeModalWidget());
        if(dialog) { dialog->selectComponent(held.id); try { offered=dialog->component().addresses(); } catch(...) {} }
        rejectModal();
    });
    window.findChild<QPushButton*>("addHeaderComponents")->click();
    QCOMPARE(offered,addresses);
    window.document().history()->setClean();
}

void EditorTest::stripFixedTiles()
{
    // Plan 2026-11-27 Task 8 (owner idea): a strip is a connector plus one fixed square tile per LED;
    // moving an LED away fills the gap with plain band, tiles never scale.
    QCOMPARE(withShape({},DraftShape::Strip,16).positions[1].x()-withShape({},DraftShape::Strip,16).positions[0].x(),kStripTile);
    QCOMPARE(withShape({},DraftShape::Strip,4).positions[3].x(),3*kStripTile);
    ComponentDefinition strip; strip.id="test.tiles"; strip.name="Tiles"; strip.category="Strips";
    for(int i=0;i<16;++i){strip.positions.append({i*kStripTile,0});strip.mapping.append(i);}
    const double scale=100; // px per component unit: one tile = 40 px
    const auto render=[&](const ComponentDefinition& c) {
        QImage image(1200,120,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
        QPainter painter(&image); painter.translate(80,60); painter.scale(scale,scale); drawHardwareEditorArtwork(painter,c);
        return image;
    };
    const auto tile=[&](const QImage& image,int led){ return image.copy(QRect(80+qRound(led*kStripTile*scale)-20,40,40,40)); };
    const auto even=render(strip);
    QVERIFY(even.save(artifactDirectory()+"/editor-strip-tiles.png"));
    // Identical tiles: every interior LED looks the same, so all tiles have the same width.
    for(int led:{2,5,9,13}) QCOMPARE(tile(even,led),tile(even,3));
    // No light seam: alpha on the strip's centre line stays the same across tile boundaries.
    for(int led=1;led<15;++led) {
        const int boundary=80+qRound((led+.5)*kStripTile*scale);
        QVERIFY2(qAbs(qAlpha(even.pixel(boundary,60))-qAlpha(even.pixel(boundary-5,60)))<=8,qPrintable(QString("seam at LED %1").arg(led)));
    }
    // Move LED 9 (and the rest) three tiles further: tiles keep their size, the gap shows band.
    auto moved=strip; for(int i=9;i<16;++i) moved.positions[i].rx()+=3*kStripTile;
    const auto gapped=render(moved);
    QVERIFY(gapped.save(artifactDirectory()+"/editor-strip-gap.png"));
    QCOMPARE(tile(gapped,3),tile(even,3));
    QCOMPARE(gapped.copy(QRect(80+qRound(12*kStripTile*scale)-20,40,40,40)),tile(even,9)); // LED 9 now at tile 12
    for(double x=9.5;x<=11.5;x+=.5) QVERIFY2(qAlpha(gapped.pixel(80+qRound(x*kStripTile*scale),60))>0,qPrintable(QString::number(x)));
    QCOMPARE(qAlpha(gapped.pixel(80+qRound(20*kStripTile*scale),60)),0); // nothing beyond the end
    // Adding an LED to a strip continues it by one tile along its last direction, wherever you click.
    ComponentDraft draft=ComponentDraft::fromDefinition(strip);
    QCOMPARE(stripNextPosition(draft),std::optional<QPointF>(QPointF(16*kStripTile,0)));
    auto bent=draft; bent.positions[15]=bent.positions[14]+QPointF(0,kStripTile);
    QCOMPARE(stripNextPosition(bent),std::optional<QPointF>(bent.positions[15]+QPointF(0,kStripTile)));
    auto fan=draft; fan.category="Fans"; QVERIFY(!stripNextPosition(fan));
    ComponentCanvas canvas; canvas.resize(640,420);
    connect(&canvas,&ComponentCanvas::draftEdited,&canvas,[&](const ComponentDraft& after,const QString&){draft=after;canvas.setDraft(after);});
    canvas.setDraft(draft); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas)); canvas.fit();
    QTest::mouseClick(canvas.viewport(),Qt::LeftButton,Qt::NoModifier,canvas.mapFromScene(QPointF(2*kStripTile,1.5)*ComponentCanvas::unit));
    QCOMPARE(draft.positions.size(),17);
    QVERIFY(QLineF(draft.positions.last(),QPointF(16*kStripTile,0)).length()<1e-9);
}

void EditorTest::moonIsCentred()
{
    // Owner report 2026-12-01: the crescent hung in the left of its frame with two different horns. Measured in a
    // reference photo: half a circle outside, half an ellipse with .65 of its width inside, horns at the poles.
    auto moon=layer(Qt::white); moon.effect=EffectKind::Moon; moon.center={320,200}; moon.extent={300,300};
    LightingState state; state.layers={moon}; const auto image=LightingDocument::render(state,0); QVERIFY(image.save(artifactDirectory()+"/moon.png"));
    int left=640,right=-1,top=400,bottom=-1;
    for(int y=0;y<400;++y) for(int x=0;x<640;++x) {
        QVERIFY(qAbs(qGray(image.pixel(x,y))-qGray(image.pixel(x,399-y)))<=8); // upper and lower horn alike
        if(qGray(image.pixel(x,y))>5) {left=std::min(left,x); right=std::max(right,x); top=std::min(top,y); bottom=std::max(bottom,y); } // the horns end thinner than a pixel
    }
    QVERIFY2(qAbs(left+right-639)<=4 && qAbs(top+bottom-399)<=2,qPrintable(QString("%1-%2 %3-%4").arg(left).arg(right).arg(top).arg(bottom)));
    QVERIFY2(qAbs(right-left-150)<=3 && bottom-top>285,qPrintable(QString("%1x%2").arg(right-left).arg(bottom-top)));
    const auto lit=[&](int y) { int count=0; for(int x=0;x<640;++x) count+=qGray(image.pixel(x,y))>127; return count; };
    QVERIFY2(qAbs(lit(200)-52)<=2 && qAbs(lit(110)-42)<=2,qPrintable(QString("%1 %2").arg(lit(200)).arg(lit(110))));
}

void EditorTest::gripsBeyondTheCanvas()
{
    // Owner request 2026-12-01: the handles of an effect larger than the canvas were cut off at its edge.
    LightingDocument document(catalog()); const auto id=document.addLayer(EffectKind::Plasma);
    document.edit("size",[](auto& s){s.layers[0].center={320,200};s.layers[0].extent={900,560};});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects); canvas.resize(1000,720); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.fitToView(); canvas.zoomBy(.6); QCoreApplication::processEvents();
    canvas.select({}); const auto without=canvas.grab().toImage();
    canvas.select(id); const auto with=canvas.grab().toImage();
    const auto differs=[&](QPointF world) { const auto p=(canvas.viewportPoint(world)*with.devicePixelRatio()).toPoint(); int n=0; for(int y=-6;y<=6;++y) for(int x=-6;x<=6;++x) n+=with.pixel(p+QPoint(x,y))!=without.pixel(p+QPoint(x,y)); return n; };
    for(const QPointF corner:{QPointF(-130,-80),QPointF(770,-80),QPointF(770,480),QPointF(-130,480)}) QVERIFY2(differs(corner)>30,qPrintable(QString("%1,%2: %3").arg(corner.x()).arg(corner.y()).arg(differs(corner))));
    QVERIFY(differs({320,-80})>0 && differs({-130,200})>0); // frame and rotation line
    QCOMPARE(differs({-220,200}),0); // nothing else out there
    const auto corner=canvas.viewportPoint({770,480}).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,corner); QTest::mouseMove(&canvas,corner-QPoint(40,25)); QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,corner-QPoint(40,25));
    QVERIFY2(document.state().layers[0].extent.width()<880,qPrintable(QString::number(document.state().layers[0].extent.width())));
}

// CodeRabbit 2026-12-03: flowing particles (spread Rain and Fireflies) cross the canvas edges without artefacts.
void EditorTest::flowingParticlesWrapCleanly()
{
    // A turned Rain draws an unturned field; its wrapped side copies were culled with the frame's rotation and cut drops at
    // the left and right edges. At time 0 the fall direction moves nothing, so both pictures must be equal.
    auto rain=LightingDocument::effectDefaults(EffectKind::Rain); rain.clipToFrame=false; rain.particleGlow=0;
    rain.particleCount=400; rain.particleSize=8;
    auto turned=rain; turned.rotation=90;
    QCOMPARE(renderEffect(turned,0),renderEffect(rain,0));
    // A Firefly crossing an edge wrapped head and tail apart: a glow streak across the whole canvas.
    auto flies=LightingDocument::effectDefaults(EffectKind::Fireflies); flies.clipToFrame=false; flies.particleCount=400;
    double longest=0;
    for(int frame=0;frame<200;++frame) {
        const auto steps=gpuEffect(flies,frame*.37); QVERIFY(steps);
        for(const auto& step:*steps) for(const auto& light:step.lights) longest=std::max(longest,double(light.length2));
    }
    QVERIFY2(longest>0 && longest<40*40,qPrintable(QString::number(std::sqrt(longest))));
}

void EditorTest::glowingParticles()
{
    // Owner request 2026-12-01: hard particles hit an LED for one or two frames and looked like gray flicker. Glow is on for
    // new sources and off in older projects.
    QCOMPARE(EffectLayer{}.particleGlow,0.0);
    QVector<QPoint> leds; for(const QPoint center:{QPoint(130,110),QPoint(320,235),QPoint(520,130)})
        for(int i=0;i<16;++i) leds.append(center+QPoint(qRound(26*std::cos(i*.3926990817)),qRound(26*std::sin(i*.3926990817))));
    leds.append({-1,-1});
    QTemporaryDir dir;
    for(const auto kind:{EffectKind::Rain,EffectKind::Orbit,EffectKind::Fireflies,EffectKind::Burst,EffectKind::Starfield}) for(bool spread:{false,true}) {
        const auto name=effectDefinition(kind).label+(spread ? " spread" : "");
        // The frame limit at canvas size keeps the measured R67 geometry; spread particles cover the canvas (owner 2026-12-02).
        auto source=LightingDocument::effectDefaults(kind); source.extent={640,400}; source.clipToFrame=!spread; QCOMPARE(source.particleGlow,newParticleGlow);
        auto hard=source; hard.particleGlow=0;
        int jumps[2]{},lit[2]{}; QVector<QRgb> before[2];
        for(int frame=0;frame<300;++frame) for(int glow=0;glow<2;++glow) {
            const auto atlas=renderEffectPoints(glow ? source : hard,leds,5+frame/30.0); QVector<QRgb> now(leds.size());
            for(int i=0;i<leds.size();++i) {
                now[i]=reinterpret_cast<const QRgb*>(atlas.constScanLine(0))[i]; const int brightest=std::max({qRed(now[i]),qGreen(now[i]),qBlue(now[i])});
                QVERIFY(brightest<=qAlpha(now[i])); // premultiplied
                lit[glow]+=brightest>8;
                if(frame) jumps[glow]+=std::max({qAbs(qRed(now[i])-qRed(before[glow][i])),qAbs(qGreen(now[i])-qGreen(before[glow][i])),qAbs(qBlue(now[i])-qBlue(before[glow][i]))})>85;
            }
            QCOMPARE(now.last(),0u); before[glow]=now;
        }
        qInfo("%s: lit %d -> %d, jumps %d -> %d",qPrintable(name),lit[0],lit[1],jumps[0],jumps[1]);
        if(spread) continue;
        QVERIFY2(lit[1]>5*lit[0] && jumps[1]*5<jumps[0],qPrintable(QString("%1: lit %2 -> %3, jumps %4 -> %5").arg(name).arg(lit[0]).arg(lit[1]).arg(jumps[0]).arg(jumps[1])));
        // LEDs read what the picture shows, also across the edge, turned and distorted; the frame is reproducible.
        auto moved=source; moved.center={30,390}; moved.rotation=25; moved.extent={300,200};
        auto distorted=source; distorted.warp=20; distorted.warpY=9; distorted.trails=.3;
        for(const auto& layer:{source,moved,distorted}) {
            const auto picture=renderEffect(layer,3.7),atlas=renderEffectPoints(layer,leds,3.7); QCOMPARE(picture,renderEffect(layer,3.7));
            for(int i=0;i+1<leds.size();++i) QCOMPARE(reinterpret_cast<const QRgb*>(atlas.constScanLine(0))[i],reinterpret_cast<const QRgb*>(picture.constScanLine(leds[i].y()))[leds[i].x()]);
        }
        // Colors stay saturated, also where lights overlap: a red palette gives no green or blue (owner 2026-12-02).
        auto red=source; red.gradientColors.clear(); red.color=red.secondaryColor=QColor(255,0,0);
        const auto redPicture=renderEffect(red,3.7); bool anyRed=false;
        for(int y=0;y<redPicture.height();++y) for(int x=0;x<redPicture.width();++x) { const auto pixel=redPicture.pixel(x,y); QCOMPARE(qGreen(pixel)|qBlue(pixel),0); anyRed|=qRed(pixel)>200; }
        QVERIFY2(anyRed,qPrintable(name));
        auto frozen=source; frozen.particleSpeed=0; QCOMPARE(renderEffect(frozen,0),renderEffect(frozen,10));
        auto clear=source; for(auto& color:clear.gradientColors) color.setAlpha(0); QImage empty(640,400,QImage::Format_ARGB32_Premultiplied); empty.fill(Qt::transparent); QCOMPARE(renderEffect(clear,3.7),empty);
        // Project file: 27 with glow (no Chase in it), as before without; an older number with glow keeps the hard dots.
        LightingDocument document(catalog()); document.addLayer(kind); const auto path=dir.filePath(effectDefinition(kind).id+".json"); document.save(path);
        const auto read=[&] { QFile file(path); if(!file.open(QIODevice::ReadOnly)) return QJsonObject{}; return QJsonDocument::fromJson(file.readAll()).object(); };
        auto json=read(); QCOMPARE(json.value("schemaVersion").toInt(),27);
        LightingDocument loaded(catalog()); loaded.load(path); QCOMPARE(loaded.state().layers[0].particleGlow,newParticleGlow); QCOMPARE(loaded.render(2),document.render(2));
        auto layers=json.value("layers").toArray(); auto first=layers[0].toObject(); auto advanced=first.value("advanced").toObject(); advanced.remove("particleGlow"); first["advanced"]=advanced; layers[0]=first; json["layers"]=layers;
        { QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(json).toJson()); }
        QVERIFY_EXCEPTION_THROWN(loaded.load(path),std::invalid_argument); // 27 without its parameter
        document.edit("off",[](auto& s){s.layers[0].particleGlow=0;}); document.save(path); QCOMPARE(read().value("schemaVersion").toInt(),22);
        LightingDocument old(catalog()); old.load(path); QCOMPARE(old.state().layers[0].particleGlow,0.0);
    }
    for(const auto kind:{EffectKind::Fireworks,EffectKind::Lightning}) { auto source=LightingDocument::effectDefaults(kind); QCOMPARE(source.particleGlow,0.0); const auto plain=renderEffect(source,.1); source.particleGlow=20; QCOMPARE(renderEffect(source,.1),plain); }
    auto invalid=LightingDocument::effectDefaults(EffectKind::Rain); invalid.particleGlow=61; QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};}); window.resize(1440,960); addEffect(window,EffectKind::Starfield); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* glow=window.findChild<QDoubleSpinBox*>("particleGlow"); QVERIFY(glow->isVisible()); QCOMPARE(glow->value(),newParticleGlow);
    glow->setValue(8); QCOMPARE(window.document().state().layers[0].particleGlow,8.0);
    addEffect(window,EffectKind::Fireworks); QVERIFY(!glow->isVisible());
    window.document().history()->setClean();
}

void EditorTest::limitToFrameForParticles()
{
    // Owner 2026-12-02: "Limit source to its frame" for every source where it makes sense, not for shapes.
    for(const auto& definition:effectDefinitions()) {
        const auto kind=definition.kind;
        QCOMPARE(canClipToFrame(kind),isGradient(kind) || isParticle(kind));
    }
    for(auto kind:{EffectKind::Circle,EffectKind::Star,EffectKind::StaticColor,EffectKind::Paint,EffectKind::Chase,EffectKind::Image}) QVERIFY(!canClipToFrame(kind));
    // Images are always cut to their frame (owner 2026-12-02): the option changes nothing for them.
    QImage photo(300,100,QImage::Format_ARGB32); photo.fill(QColor(255,120,0));
    auto picture=LightingDocument::effectDefaults(EffectKind::Image); picture.image=photo; picture.imageFill=true; picture.center={320,200}; picture.extent={200,200}; picture.rotation=0;
    auto cutPicture=picture; cutPicture.clipToFrame=true;
    const auto pictureImage=renderEffect(picture,1);
    QCOMPARE(renderEffect(cutPicture,1),pictureImage);
    QCOMPARE(qAlpha(pictureImage.pixel(230,200)),255); QCOMPARE(qAlpha(pictureImage.pixel(210,200)),0); // the filled photo (600 wide) is cut at its frame (220..420)
    // Owner 2026-12-07: an image crossing the right edge ends there instead of re-entering on the left; its frame stays
    // where it was moved. A drifting image still wraps, or it would leave the canvas for good.
    auto edge=picture; edge.center={700,200}; // frame 600..800
    const auto edgeImage=renderEffect(edge,1); QCOMPARE(qAlpha(edgeImage.pixel(620,200)),255); QCOMPARE(qAlpha(edgeImage.pixel(40,200)),0);
    QCOMPARE(effectTransform(edge,1).map(QPointF(0,0)),QPointF(700,200));
    edge.driftX=320; QCOMPARE(qAlpha(renderEffect(edge,2).pixel(40,200)),255); // 640 moved: back at 700, wrapped
    QVector<QPoint> points; for(int i=0;i<400;++i) points.append({(i*53)%640,(i*37)%400}); points.append({-1,-1});
    for(const auto& definition:effectDefinitions()) {
        const auto kind=definition.kind; if(!canClipToFrame(kind) || isGradient(kind)) continue;
        for(double glow:{0.,16.}) {
            if(glow>0 && !canGlow(kind)) continue;
            auto free=LightingDocument::effectDefaults(kind); free.center={600,380}; free.extent={260,200}; free.rotation=30; free.particleGlow=glow;
            auto limited=free; limited.clipToFrame=true;
            const double seconds=kind==EffectKind::Lightning ? .1 : 2.6;
            const auto plain=renderEffect(free,seconds),cut=renderEffect(limited,seconds);
            // The frame crosses the right and bottom canvas edges: its wrapped copies count as inside, as for gradients.
            QPainterPath frame; for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x) {
                QTransform t; t.translate(600+x*640,380+y*400); t.rotate(30); t.scale(260,200); frame.addPolygon(t.map(QPolygonF(QRectF(-.5,-.5,1,1))));
            }
            int kept=0;
            for(int y=0;y<400;++y) for(int x=0;x<640;++x) {
                // Pixels within one pixel of the frame edge are left out: only clearly outside or inside ones are checked.
                int inside=0; for(const QPointF step:{QPointF(0,0),QPointF(-1,0),QPointF(1,0),QPointF(0,-1),QPointF(0,1)}) inside+=frame.contains(QPointF(x+.5,y+.5)+step);
                const auto after=cut.pixel(x,y);
                if(inside==0) { if(qAlpha(after)!=0) QFAIL(qPrintable(QString("%1 glow %2: lit outside at %3,%4").arg(definition.id).arg(glow).arg(x).arg(y))); }
                else if(inside==5) kept+=qAlpha(after)>0;
            }
            QVERIFY2(kept>0 || kind==EffectKind::Lightning,qPrintable(definition.id));
            // Owner 2026-12-02: without the option the effect covers the canvas whatever its frame size; with it, the frame sets the size.
            auto wider=free; wider.extent={90,300}; QCOMPARE(renderEffect(wider,seconds),plain);
            auto canvasFrame=free; canvasFrame.extent=LightingDocument::canvasSize(); QCOMPARE(renderEffect(canvasFrame,seconds),plain);
            auto widerLimited=limited; widerLimited.extent={90,300}; if(kind!=EffectKind::Lightning) QVERIFY2(renderEffect(widerLimited,seconds)!=cut,qPrintable(definition.id));
            QCOMPARE(LightingDocument::effectDefaults(kind).extent,QSizeF(120,120)); // small frame: corners and rotation handle easy to grab
            // LEDs read exactly what the picture shows.
            const auto atlas=renderEffectPoints(limited,points,seconds);
            for(int i=0;i+1<points.size();++i) QCOMPARE(reinterpret_cast<const QRgb*>(atlas.constScanLine(0))[i],reinterpret_cast<const QRgb*>(cut.constScanLine(points[i].y()))[points[i].x()]);
        }
    }
    // The option sits directly under Blend mode, for particles and images too, and is hidden for shapes.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};}); window.resize(1440,960); addEffect(window,EffectKind::Starfield); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* clip=window.findChild<QCheckBox*>("clipToFrame"); auto* blend=window.findChild<QComboBox*>("layerBlendMode");
    QVERIFY(clip->isVisible()); QVERIFY(clip->mapTo(&window,QPoint()).y()>blend->mapTo(&window,QPoint()).y());
    QVERIFY(clip->mapTo(&window,QPoint()).y()-blend->mapTo(&window,QPoint()).y()<2*blend->height()+20);
    QVERIFY(clip->toolTip().contains("this source"));
    clip->setChecked(true); QVERIFY(window.document().state().layers[0].clipToFrame);
    addEffect(window,EffectKind::Circle); QVERIFY(!clip->isVisible());
    addEffect(window,EffectKind::Plasma); QVERIFY(clip->isVisible()); QVERIFY(!clip->isChecked()); QVERIFY(clip->isEnabled());
    // Image: the row stays (the card does not move), checked and greyed out.
    const int plasmaRowY=clip->mapTo(&window,QPoint()).y()-blend->mapTo(&window,QPoint()).y();
    addEffect(window,EffectKind::Image); QVERIFY(clip->isVisible()); QVERIFY(clip->isChecked()); QVERIFY(!clip->isEnabled());
    QCOMPARE(clip->mapTo(&window,QPoint()).y()-blend->mapTo(&window,QPoint()).y(),plasmaRowY);
    QVERIFY(!window.document().state().layers.last().clipToFrame);
    addEffect(window,EffectKind::Plasma); QVERIFY(clip->isEnabled()); QVERIFY(!clip->isChecked());
    window.document().history()->setClean();
}

void EditorTest::particlesCoverTheCanvas()
{
    // Owner 2026-12-02: without the frame limit, particles cover the canvas; a turned frame left empty corners and Orbit
    // was an ellipse. Lit pixels are collected over several moments, with glow 0 and with glow (the light pass).
    const auto collect=[](EffectLayer layer,int moments) {
        QImage lit(640,400,QImage::Format_Alpha8); lit.fill(0);
        for(int m=0;m<moments;++m) { const auto image=renderEffect(layer,.37*m+.1);
            for(int y=0;y<400;++y) for(int x=0;x<640;++x) if(qAlpha(image.pixel(x,y))>8) lit.scanLine(y)[x]=255; }
        return lit;
    };
    // Fireflies drift around homes all over the canvas; the frame's rotation does not change them.
    auto fireflies=LightingDocument::effectDefaults(EffectKind::Fireflies); fireflies.center={500,330}; auto turnedFireflies=fireflies; turnedFireflies.rotation=30;
    for(double glow:{0.,16.}) { fireflies.particleGlow=turnedFireflies.particleGlow=glow; QCOMPARE(renderEffect(turnedFireflies,2.2),renderEffect(fireflies,2.2)); }
    for(auto kind:{EffectKind::Rain}) for(double glow:{0.,16.}) {
        auto layer=LightingDocument::effectDefaults(kind); layer.center={500,330}; layer.rotation=30; layer.particleGlow=glow;
        const auto lit=collect(layer,glow>0 ? 6 : 12);
        for(int by=0;by<400;by+=50) for(int bx=0;bx<640;bx+=64) { // every block of the canvas gets particles: no empty corner
            bool any=false; for(int y=by;y<by+50 && !any;++y) for(int x=bx;x<bx+64;++x) if(lit.constScanLine(y)[x]) { any=true; break; }
            QVERIFY2(any,qPrintable(QString("%1 glow %2: empty at %3,%4").arg(int(kind)).arg(glow).arg(bx).arg(by)));
        }
    }
    // Rain falls along the turned frame: at 90 degrees a drop moves sideways, not down.
    auto drop=LightingDocument::effectDefaults(EffectKind::Rain); drop.particleCount=1; drop.particleGlow=0; drop.rotation=90; drop.particleSize=4;
    const auto centroid=[](const QImage& image) { double sx=0,sy=0,sum=0; for(int y=0;y<400;++y) for(int x=0;x<640;++x) { const double a=qAlpha(image.pixel(x,y)); sx+=a*x; sy+=a*y; sum+=a; } return QPointF(sx/sum,sy/sum); };
    const auto before=centroid(renderEffect(drop,1)),after=centroid(renderEffect(drop,1.2));
    QVERIFY2(std::abs(after.y()-before.y())<1 && std::abs(after.x()-before.x())>2,qPrintable(QString("%1,%2 -> %3,%4").arg(before.x()).arg(before.y()).arg(after.x()).arg(after.y())));
    // Orbit is round: as wide as tall around its center (it was 288 x 180), and drawn once, without wrapped copies.
    auto orbit=LightingDocument::effectDefaults(EffectKind::Orbit); orbit.center={320,200}; orbit.particleGlow=0; orbit.particleSize=2;
    const auto ring=collect(orbit,12); double reach=0,wide=0;
    for(int y=0;y<400;++y) for(int x=0;x<640;++x) if(ring.constScanLine(y)[x]) { const double dx=x+.5-320,dy=y+.5-200; reach=std::max(reach,std::hypot(dx,dy)); if(std::abs(dy)<40) wide=std::max(wide,std::abs(dx)); }
    QVERIFY2(wide>300 && reach<.45*755+6,qPrintable(QString("wide %1 reach %2").arg(wide).arg(reach)));
    // Spread Starfield shows far stars (variant C, owner 2026-12-02): a small (far, depth > .7) star has at least 39 %
    // opacity; the frame-limited formula gives it at most 35 %.
    auto star=LightingDocument::effectDefaults(EffectKind::Starfield); star.center={320,200}; star.particleGlow=0; star.particleCount=1; star.particleSize=20;
    int far=0;
    for(int frame=0;frame<300;++frame) {
        const auto image=renderEffect(star,frame/30.0); int area=0,strongest=0;
        for(int y=0;y<400;++y) for(int x=0;x<640;++x) { const int a=qAlpha(image.pixel(x,y)); area+=a>0; strongest=std::max(strongest,a); }
        if(area==0 || area>=380) continue; ++far;
        QVERIFY2(strongest>=100,qPrintable(QString("t %1: area %2, opacity %3").arg(frame/30.0).arg(area).arg(strongest)));
    }
    QVERIFY(far>=5);
}

void EditorTest::starfieldSpiral()
{
    // Owner 2026-12-02: with Spiral 90, a star that starts at 20 degrees leaves the side of its frame at 110 degrees.
    // One star; its light centroid at the time it reaches the side (radius 120 of a 240 frame) is compared with Spiral 0.
    auto star=LightingDocument::effectDefaults(EffectKind::Starfield); star.center={320,200}; star.extent={240,240}; star.clipToFrame=true; // the frame sets the size
    star.particleCount=1; star.particleSize=2; star.particleGlow=0;
    const auto centroid=[](const QImage& image) { double sx=0,sy=0,sum=0; for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) { const double a=qAlpha(image.pixel(x,y)); sx+=a*(x+.5); sy+=a*(y+.5); sum+=a; } return sum>0 ? QPointF(sx/sum-320,sy/sum-200) : QPointF(); };
    // The star is checked when it reaches the side (max(|x|,|y|) = 120), also when it flies towards a corner (CodeRabbit 2026-12-02).
    int checked=0,diagonal=0;
    for(double seed:{1.,2.,3.,4.,5.,6.,7.,8.}) for(double spiral:{90.,-45.}) {
        auto plain=star; plain.particleSeed=seed; auto turned=plain; turned.particleSpiral=spiral;
        for(int frame=0;frame<400;++frame) {
            const double seconds=frame/30.0; const auto spun=centroid(renderEffect(turned,seconds));
            if(std::abs(std::max(std::abs(spun.x()),std::abs(spun.y()))-120)>1.5) continue;
            const auto straight=centroid(renderEffect(plain,seconds)); if(std::hypot(straight.x(),straight.y())<20) continue;
            const double start=std::atan2(straight.y(),straight.x()),turn=std::remainder(std::atan2(spun.y(),spun.x())-start,6.283185307179586)*57.29577951308232;
            QVERIFY2(std::abs(turn-spiral)<4,qPrintable(QString("seed %1 spiral %2 turned %3").arg(seed).arg(spiral).arg(turn))); ++checked;
            const double fromAxis=std::abs(std::remainder(std::atan2(spun.y(),spun.x()),1.5707963267948966))*57.29577951308232; diagonal+=fromAxis>25;
        }
    }
    QVERIFY(checked>=8); QVERIFY2(diagonal>=2,qPrintable(QString("%1 exits near a corner").arg(diagonal)));
    // Owner video 2026-12-02: a turned frame cut big hard stars into wedges. Without the cut a star keeps its area.
    auto big=LightingDocument::effectDefaults(EffectKind::Starfield); big.center={320,200}; big.extent={120,120};
    big.particleCount=1; big.particleSize=13; big.particleGlow=0;
    // Unlimited stars cover the canvas (owner 2026-12-02) and may leave it: only moments with the star fully on the canvas count.
    const auto area=[](const QImage& image) { int n=0; for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) { const bool lit=qAlpha(image.pixel(x,y))>0;
        if(lit && (x==0 || y==0 || x==image.width()-1 || y==image.height()-1)) return -1; n+=lit; } return n; };
    auto turnedFrame=big; turnedFrame.rotation=30; int compared=0;
    for(int frame=0;frame<300;frame+=3) {
        const int plain=area(renderEffect(big,frame/30.0)),turned=area(renderEffect(turnedFrame,frame/30.0));
        if(plain<0 || turned<0) continue; ++compared;
        QVERIFY2(std::abs(plain-turned)<=std::max(12,plain/20),qPrintable(QString("t %1: %2 vs %3 pixels").arg(frame/30.0).arg(plain).arg(turned)));
    }
    QVERIFY2(compared>=30,qPrintable(QString::number(compared)));
    // Project file 28 keeps the value; 27 must reject it.
    QTemporaryDir dir; const auto path=dir.filePath("spiral.json");
    LightingDocument document(catalog()); document.addLayer(EffectKind::Starfield); document.edit("spiral",[](auto& s){s.layers[0].particleSpiral=-120;}); document.save(path);
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly)); auto json=QJsonDocument::fromJson(file.readAll()).object(); file.close();
    QCOMPARE(json.value("schemaVersion").toInt(),28);
    LightingDocument loaded(catalog()); loaded.load(path); QCOMPARE(loaded.state().layers[0].particleSpiral,-120.0); QCOMPARE(loaded.render(2),document.render(2));
    json["schemaVersion"]=27; QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(json).toJson()); file.close();
    LightingDocument older(catalog()); older.load(path); QCOMPARE(older.state().layers[0].particleSpiral,0.0); // 27 does not know it
    auto invalid=big; invalid.particleSpiral=361; QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};}); window.resize(1440,960); addEffect(window,EffectKind::Starfield); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* spiral=window.findChild<QDoubleSpinBox*>("particleSpiral"); QVERIFY(spiral->isVisible()); QCOMPARE(spiral->value(),0.0);
    spiral->setValue(90); QCOMPARE(window.document().state().layers[0].particleSpiral,90.0);
    addEffect(window,EffectKind::Rain); QVERIFY(!spiral->isVisible());
    window.document().history()->setClean();
}

void EditorTest::bentStripsStayStrips()
{
    // Owner report 2026-12-01: another shape for a strip showed an SVG drawing. The NV5 strip (PSU shrouds) became the
    // generic symbol; a part of the Strips category became one strip stretched over the whole area in Layout and Devices.
    const auto parts=shippedCatalog();
    for(const auto* id:{"phanteks.nv5mk2.internal-strip","generic.strip.8"}) for(const auto shape:{DraftShape::LShape,DraftShape::UShape,DraftShape::Ring,DraftShape::Frame,DraftShape::Matrix}) {
        const auto part=withReshaped(ComponentDraft::fromDefinition(parts.value(id)),shape).toDefinitionUnchecked(); QVERIFY(part.positions.size()>=8);
        const auto name=QString("%1 %2").arg(id).arg(int(shape)); const auto body=hardwareBodyBounds(part);
        QVERIFY2(hardwareArtworkCategory(part)=="Strips",qPrintable(name)); QVERIFY2(!hardwareHousingFixed(part),qPrintable(name));
        QVERIFY2(hardwarePreviewPhoto(part).isNull(),qPrintable(name)); // the photo is a straight strip
        for(int surface=0;surface<3;++surface) { // Component Editor, Layout, Devices and Attach dialog
            const double scale=360/std::max(body.width(),body.height());
            QImage image(480,480,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
            { QPainter p(&image); p.translate(240,240); p.scale(scale,scale); p.translate(-body.center());
              if(surface==0) drawHardwareEditorArtwork(p,part); else if(surface==1) drawHardwareLayoutArtwork(p,part); else drawHardwareComponentArtwork(p,part); }
            if(shape==DraftShape::LShape) QVERIFY(image.save(artifactDirectory()+QString("/bent-strip-%1-%2.png").arg(id).arg(surface)));
            const auto alpha=[&](QPointF point) { point=QPointF(240,240)+(point-body.center())*scale; return qAlpha(image.pixel(point.toPoint())); };
            for(const auto& led:part.positions) QVERIFY2(alpha(led)>0,qPrintable(name));
            if(shape!=DraftShape::Matrix) QVERIFY2(alpha(shape==DraftShape::LShape ? (body.topRight()+body.center())/2 : body.center())==0,qPrintable(name+" surface "+QString::number(surface))); // empty inside
        }
    }
    // Owner report 2026-12-20: on a rewired NV5 strip the drawn strip cut across the shape. It follows the addresses
    // like the LED chain, whatever order the LEDs are stored in.
    for(const auto shape:{DraftShape::Strip,DraftShape::Ring,DraftShape::Frame,DraftShape::Matrix}) for(int surface=0;surface<3;++surface) {
        const auto ordered=withReshaped(ComponentDraft::fromDefinition(parts.value("phanteks.nv5mk2.internal-strip")),shape).toDefinitionUnchecked();
        auto rewired=ordered; const int count=int(ordered.positions.size());
        for(int row=0;row<count;++row) { const int address=(row*5+3)%count; rewired.positions[row]=ordered.positions[address]; rewired.mapping[row]=address; }
        const auto render=[&](const ComponentDefinition& part) {
            const auto body=hardwareBodyBounds(part); const double scale=360/std::max(body.width(),body.height());
            QImage image(480,480,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
            QPainter p(&image); p.translate(240,240); p.scale(scale,scale); p.translate(-body.center());
            if(surface==0) drawHardwareEditorArtwork(p,part); else if(surface==1) drawHardwareLayoutArtwork(p,part); else drawHardwareComponentArtwork(p,part);
            p.end(); return image; };
        const auto image=render(rewired);
        QVERIFY(image.save(artifactDirectory()+QString("/rewired-strip-%1-%2.png").arg(int(shape)).arg(surface)));
        QVERIFY2(image==render(ordered),qPrintable(QString("shape %1 surface %2").arg(int(shape)).arg(surface)));
    }
    // A fan stays a fan whatever its LEDs' arrangement; a part of the category Other is only a strip while it is straight.
    auto fan=withReshaped(ComponentDraft::fromDefinition(parts.value("generic.fan.12")),DraftShape::LShape); fan.category="Fans";
    QCOMPARE(hardwareArtworkCategory(fan.toDefinitionUnchecked()),QString("Fans"));
    fan.category="Other"; QCOMPARE(hardwareArtworkCategory(fan.toDefinitionUnchecked()),QString("Other"));
}

void EditorTest::componentEditorCleanup()
{
    // Plan 2026-11-27 Task 9 (owner review): no coordinates in LED tooltips, no preview transport in the
    // Component Editor, Align for LEDs, AK35i laid out on the Roccat Vulcan grid.
    ComponentCanvas canvas; canvas.resize(640,420);
    auto draft=ComponentDraft::fromDefinition(catalog().first()); draft.category="Other";
    draft.positions={{0,0},{1,.5},{3,.2}}; draft.mapping={0,1,2};
    canvas.setDraft(draft);
    QStringList tips; for(auto* item:canvas.scene()->items()) if(item->toolTip().startsWith("LED")) tips.append(item->toolTip());
    QVERIFY(tips.contains("LED 3"));
    for(const auto& tip:tips) QVERIFY2(!tip.contains(','),qPrintable(tip));
    // Align and distribute selected LEDs, one undoable edit each, same rules as the Layout.
    QVector<ComponentDraft> edits;
    connect(&canvas,&ComponentCanvas::draftEdited,&canvas,[&](const ComponentDraft& after,const QString& label){QCOMPARE(label,QString("Align LEDs"));edits.append(after);draft=after;canvas.setDraft(after);});
    canvas.selectRows({0,1});
    QCOMPARE(canvas.alignSelection("distribute-horizontal"),QString("Select at least three objects to distribute."));
    canvas.selectRows({0});
    QCOMPARE(canvas.alignSelection("top"),QString("Select at least two objects to align."));
    canvas.selectRows({0,1,2});
    QVERIFY(canvas.alignSelection("top").isEmpty());
    QCOMPARE(edits.size(),1);
    for(const auto& point:draft.positions) QCOMPARE(point.y(),0.0);
    QVERIFY(canvas.alignSelection("distribute-horizontal").isEmpty());
    QCOMPARE(draft.positions[1].x(),1.5);
    // The toolbar's Align menu acts on the Component Editor while it is open; Play/Stop is hidden there.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* play=window.findChild<QPushButton*>("playPreview"); QVERIFY(play->isVisible());
    window.findChild<QPushButton*>("openComponentEditor")->click();
    auto* page=window.findChild<ComponentEditorPage*>("componentEditorPage"); QVERIFY(page->isVisible());
    QTRY_VERIFY(!play->isVisible());
    QVERIFY(window.findChild<QToolButton*>("alignSelection")->isEnabled());
    page->findChild<QPushButton*>("componentNew")->click();
    page->findChild<QPushButton*>("componentShapeRing")->click();
    auto* editorCanvas=page->findChild<ComponentCanvas*>(); editorCanvas->selectRows({0,1,2});
    const auto before=page->draft().positions;
    const int undo=page->undoStack()->count();
    window.findChild<QAction*>("align_left")->trigger();
    QVERIFY2(page->undoStack()->count()==undo+1,qPrintable(page->findChild<QLabel*>("componentMessage")->text()+QString(" enabled=%1").arg(window.findChild<QAction*>("align_left")->isEnabled())));
    QCOMPARE(page->draft().positions[1].x(),std::min({before[0].x(),before[1].x(),before[2].x()}));
    page->askUnsaved=[](const QString&){return QMessageBox::Discard;};
    page->findChild<QPushButton*>("componentBack")->click();
    QTRY_VERIFY(play->isVisible());
    // AK35i: the Vulcan's even grid, row by row; wiring untouched.
    const auto ajazz=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.AJAZZ AK35I V4 (ISO-DE).5e48a8f2.json");
    const auto vulcan=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.Roccat Vulcan 100_120 Aimo.2b8d3549.json");
    QVector<QPointF> grid; for(int i=0;i<vulcan.positions.size();++i) if(!vulcan.nonPhysicalSlots.contains(vulcan.mapping[i])) grid.append(vulcan.positions[i]);
    auto sorted=[](QVector<QPointF> points){ std::sort(points.begin(),points.end(),[](QPointF a,QPointF b){return a.y()!=b.y() ? a.y()<b.y() : a.x()<b.x();}); return points; };
    QCOMPARE(sorted(ajazz.positions),sorted(grid));
    QVector<int> wires(105); std::iota(wires.begin(),wires.end(),0); QCOMPARE(ajazz.mapping,wires);
    window.document().history()->setClean();
}

void EditorTest::libraryReviewFixes()
{
    // Final review 2026-11-27: library writes never delete files they did not mean to (C1); projects that
    // still carry former code-only components as playback definitions keep playing (C2); old library
    // entries with now built-in IDs are not shadowed silently (C2); missing folders are reported with the
    // way out (I1); a failed migration does not store the folder (I2).
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Lib"); QVERIFY(QDir().mkpath(folder));
    auto shadow=catalog().first(); shadow.name="Old copy of a built-in";
    { QFile file(folder+"/shadow.json"); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(shadow.toJson()).toJson()); }
    {
        LightingDocument document(catalog(),nullptr,{},folder);
        auto mine=catalog().first(); mine.id="custom.mine"; mine.name="Mine";
        document.registerComponent(mine);
        QVERIFY2(QFileInfo::exists(folder+"/shadow.json"),"C1: a library write deleted a file it skipped");
        document.removeCustomComponent("custom.mine");
        QVERIFY(componentFilePath(folder,"custom.mine").isEmpty());
        QVERIFY(QFileInfo::exists(folder+"/shadow.json"));
    }
    // C2: the playing project carries "custom.fan", which is now a built-in.
    auto fan=catalog().first(); fan.id="custom.fan"; fan.name="Former code fan";
    QJsonArray playing; QString project=temporary.filePath("service.lighting.json");
    {
        LightingDocument editor(catalog(),nullptr,{},temporary.filePath("Other"));
        editor.registerComponent(fan); editor.addComponent("custom.fan");
        editor.save(project,false,nullptr,&playing);
    }
    auto builtIn=catalog(); builtIn.insert(fan.id,fan);
    { LightingDocument service(builtIn); service.load(project,playing); QCOMPARE(service.state().placements.first().componentId,QString("custom.fan")); }
    // A shipped part that was only renamed (2026-12-20) stays the shipped part: no variant, no library copy.
    auto renamed=fan; renamed.name="New name"; auto renamedCatalog=catalog(); renamedCatalog.insert(renamed.id,renamed);
    { LightingDocument service(renamedCatalog); service.load(project,playing);
      QCOMPARE(service.state().placements.first().componentId,fan.id); QCOMPARE(service.catalog().value(fan.id).name,renamed.name); }
    {
        const auto old=temporary.filePath("old.lighting.json"), oldFolder=temporary.filePath("OldLib");
        { LightingDocument editor(builtIn); editor.addComponent(fan.id); editor.save(old); } // embeds every definition
        { QFile file(old); QVERIFY(file.open(QIODevice::ReadOnly)); const auto root=QJsonDocument::fromJson(file.readAll()).object();
          QVERIFY(root.value("schemaVersion").toInt()<25); QVERIFY(!root.value("components").toArray().isEmpty()); }
        LightingDocument editor(renamedCatalog,nullptr,{},oldFolder); editor.load(old);
        QCOMPARE(editor.state().placements.first().componentId,fan.id);
        QCOMPARE(editor.catalog().value(fan.id).name,renamed.name);
        QVERIFY(QDir(oldFolder).entryList({"*.json"},QDir::Files).isEmpty());
    }
    auto changed=fan; changed.positions[0]={0,7}; auto shipped=catalog(); shipped.insert(changed.id,changed);
    {
        LightingDocument service(shipped); service.load(project,playing);
        const auto id=service.state().placements.first().componentId;
        QCOMPARE(service.catalog().value(id).positions,fan.positions); // keeps what was playing
    }
    // C2 migration: an equal entry needs no file; a different one is kept under its own ID and reported.
    const auto legacy=temporary.filePath("custom-components.json"), target=temporary.filePath("Migrated");
    auto edited=changed; edited.positions[0]={0,9}; edited.name="My edited fan";
    { QFile file(legacy); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(QJsonArray{changed.toJson(),edited.toJson()}).toJson()); }
    QStringList kept;
    QCOMPARE(migrateLibraryFile(legacy,target,shipped,&kept),1);
    const auto read=readComponentFolder(target,shipped);
    QVERIFY(read.issues.isEmpty()); QCOMPARE(read.components.size(),1);
    QCOMPARE(read.components.first().positions[0],QPointF(0,9)); QVERIFY(read.components.first().id!="custom.fan");
    QCOMPARE(kept,QStringList({"My edited fan"}));
    // I1: a folder that is gone is named at startup with the way out.
    QSettings().remove("components/userFolder");
    const auto cleanup=qScopeGuard([]{QSettings().remove("components/userFolder");});
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,temporary.filePath("Unplugged"));
    QTRY_VERIFY(window.statusBar()->currentMessage().contains("File > Settings"));
    // I2: a migration that fails keeps the setting empty, so the next start tries again.
    LightingWindow fresh(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,QString());
    const auto broken=temporary.filePath("broken-legacy.json"); { QFile file(broken); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("{nope"); }
    fresh.setLegacyComponentLibrary(broken);
    fresh.chooseComponentFolder=[&](const QString&){return temporary.filePath("Second");};
    QVERIFY(!fresh.ensureComponentFolder());
    QVERIFY(fresh.componentFolder().isEmpty()); QVERIFY(QSettings().value("components/userFolder").toString().isEmpty());
    QVERIFY(fresh.statusBar()->currentMessage().contains("old component library"));
}

void EditorTest::chaseProjectWithoutLibrary()
{
    // CodeRabbit PR #10: a Chase project saved without a component folder must still carry the
    // definitions of its own components, or it cannot be opened again.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    LightingDocument document(catalog());
    auto own=catalog().first(); own.id="hardware.0123456789abcdef"; own.name="Imported fan";
    document.registerComponent(own);
    document.addComponent(own.id);
    document.addLayer(EffectKind::Chase);
    const auto file=temporary.filePath("chase.lighting.json"); document.save(file);
    LightingDocument reopened(catalog());
    reopened.load(file);
    QCOMPARE(reopened.state().placements.first().componentId,own.id);
    QCOMPARE(reopened.catalog().value(own.id).name,QString("Imported fan"));
}

void EditorTest::componentEditorSurvivesBrokenLibraryFile()
{
    // CodeRabbit PR #10 (ComponentEditorPage.cpp:277): a truncated library file threw through openLibrary(). The
    // library is a folder now; a broken file is skipped (the main window reports it) and the rest stays usable.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    LightingDocument document(catalog(),nullptr,{},temporary.filePath("Lib"));
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha"; document.registerComponent(a);
    QFile broken(temporary.filePath("Lib/broken.json")); QVERIFY(broken.open(QIODevice::WriteOnly)); broken.write("{\"id\":\"custom.b\",\"positions\":[["); broken.close();
    ComponentEditorPage page(document,catalog());
    try { page.openLibrary("custom.a"); } catch(const std::exception& error) { QFAIL(error.what()); }
    QCOMPARE(page.draft().id,QString("custom.a"));
    QCOMPARE(document.customComponents().keys(),QStringList{"custom.a"});
    QVERIFY(QFileInfo::exists(temporary.filePath("Lib/broken.json"))); // never deleted or overwritten
}

void EditorTest::switchComponentAfterSave()
{
    // CodeRabbit PR #10: saving A while switching to B rebuilt the list and then read the deleted B item.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    LightingDocument document(catalog(),nullptr,{},temporary.filePath("Lib"));
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha"; document.registerComponent(a);
    auto b=catalog().first(); b.id="custom.b"; b.name="Bravo"; document.registerComponent(b);
    ComponentEditorPage page(document,catalog()); page.openLibrary("custom.a");
    page.askUnsaved=[](const QString&){return QMessageBox::Save;};
    auto* name=page.findChild<QLineEdit*>("componentName"); name->setText("Alpha 2"); emit name->editingFinished();
    QVERIFY(page.isDirty());
    auto* list=page.findChild<QTreeWidget*>("componentList"); QTreeWidgetItem* target=nullptr;
    for(QTreeWidgetItemIterator it(list);*it;++it) if((*it)->data(0,Qt::UserRole).toString()=="custom.b") target=*it;
    QVERIFY(target); list->setCurrentItem(target);
    QCOMPARE(page.draft().name,QString("Bravo"));
    QCOMPARE(list->currentItem()->data(0,Qt::UserRole).toString(),QString("custom.b"));
    QCOMPARE(document.customComponents().value("custom.a").name,QString("Alpha 2"));
}

void EditorTest::undoKeepsIdAndShapeCountFollows()
{
    // CodeRabbit PR #10 #19: undo after the first save keeps the assigned ID, so the next save updates it.
    LightingDocument document(catalog());
    ComponentEditorPage page(document,catalog()); page.openLibrary();
    auto* message=page.findChild<QLabel*>("componentMessage");
    page.findChild<QPushButton*>("componentNew")->click();
    page.findChild<QPushButton*>("componentShapeRing")->click();
    auto* name=page.findChild<QLineEdit*>("componentName"); name->setText("Renamed"); emit name->editingFinished();
    page.findChild<QPushButton*>("componentSave")->click();
    const auto saved=document.customComponents(); QCOMPARE(saved.size(),1);
    page.undoStack()->undo(); QCOMPARE(page.draft().name,QString("New component"));
    QCOMPARE(page.draft().id,saved.firstKey());
    page.findChild<QPushButton*>("componentSave")->click();
    QVERIFY2(!message->text().contains("Unknown"),qPrintable(message->text()));
    QCOMPARE(document.customComponents().size(),1);
    QCOMPARE(document.customComponents().first().name,QString("New component"));
    // #20: after adding an LED the LEDs field follows the part, so a shape click rearranges instead of replacing.
    auto* count=page.findChild<QSpinBox*>("componentShapeCount");
    const int before=int(page.draft().positions.size());
    auto* canvas=page.findChild<ComponentCanvas*>();
    emit canvas->draftEdited(withAdded(page.draft(),{9,9},0),"Add LED");
    QCOMPARE(count->value(),before+1);
    const auto wiring=page.draft().mapping;
    page.findChild<QPushButton*>("componentShapeLShape")->click();
    QCOMPARE(int(page.draft().positions.size()),before+1);
    QCOMPARE(page.draft().mapping,wiring);
    // A count the user typed still replaces the LEDs.
    count->setValue(5); page.findChild<QPushButton*>("componentShapeStrip")->click();
    QCOMPARE(int(page.draft().positions.size()),5);
}

void EditorTest::shapeArrangesSelection()
{
    // Owner request 2026-12-20: with several LEDs selected, SHAPE arranges only those.
    LightingDocument document(catalog());
    ComponentEditorPage page(document,catalog()); page.openLibrary(); page.resize(1450,900); page.show();
    page.findChild<QPushButton*>("componentNew")->click();
    auto* count=page.findChild<QSpinBox*>("componentShapeCount"); auto* canvas=page.findChild<ComponentCanvas*>("componentCanvas");
    const auto button=[&](const char* shape){return page.findChild<QPushButton*>(QString("componentShape")+shape);};
    count->setValue(16); button("Strip")->click(); const auto strip=page.draft();
    const QSet<int> chosen{4,5,6,7,8,9,10,11,12};
    canvas->selectRows(chosen);
    QCOMPARE(count->value(),9); QVERIFY(!count->isEnabled()); QVERIFY(button("Strip")->isChecked());
    const double zoom=canvas->zoom();
    const auto othersStay=[&]{ for(int row=0;row<16;++row) if(!chosen.contains(row) && page.draft().positions[row]!=strip.positions[row]) return false; return true; };
    for(const char* shape:{"Ring","Frame","LShape","UShape","Matrix"}) {
        button(shape)->click();
        QVERIFY2(othersStay(),shape); QVERIFY2(button(shape)->isChecked(),shape);
        QCOMPARE(page.draft().mapping,strip.mapping); QCOMPARE(canvas->selectedRows(),chosen); QCOMPARE(canvas->zoom(),zoom);
        // Same middle as before: LED 9 (row 8) was the centre of the nine.
        double left=1e9,right=-1e9; for(const int row:chosen){left=std::min(left,page.draft().positions[row].x());right=std::max(right,page.draft().positions[row].x());}
        QVERIFY2(std::abs((left+right)/2-strip.positions[8].x())<1e-6,shape);
    }
    // Rows and Columns belong to the selection as well.
    auto* rows=page.findChild<QDoubleSpinBox*>("componentMatrixRows"); auto* columns=page.findChild<QDoubleSpinBox*>("componentMatrixColumns");
    QCOMPARE(columns->value(),3.); QCOMPARE(rows->value(),3.); columns->setValue(5); QCOMPARE(rows->value(),2.);
    QVERIFY(othersStay()); QSet<double> lines; for(const int row:chosen) lines.insert(page.draft().positions[row].y()); QCOMPARE(lines.size(),2);
    QCoreApplication::processEvents(); QVERIFY(page.grab().save(artifactDirectory()+"/shape-selection.png"));
    // One undo step per click, back to the strip.
    for(int i=0;i<6;++i) page.undoStack()->undo(); QCOMPARE(page.draft().positions,strip.positions);
    // One selected LED (it stays selected after a drag) or none: the whole part.
    canvas->selectRows({3}); QCOMPARE(count->value(),16); QVERIFY(count->isEnabled());
    button("Ring")->click(); QVERIFY(page.draft().positions[0]!=strip.positions[0]); QVERIFY(page.draft().positions[15]!=strip.positions[15]);
    // A typed count survives while nothing that matters is selected.
    count->setValue(5); canvas->selectRows({}); QCOMPARE(count->value(),5); button("Strip")->click(); QCOMPARE(page.draft().positions.size(),5);
}

void EditorTest::failedLibraryWriteLeavesHistory()
{
    // CodeRabbit PR #10 #25: a library write that fails must leave the project and its undo history as they were.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Lib");
    LightingDocument document(catalog(),nullptr,{},folder);
    auto own=catalog().first(); own.id="custom.own"; own.name="Own"; document.registerComponent(own);
    document.addComponent("custom.own");
    const auto file=componentFilePath(folder,"custom.own"); QVERIFY(!file.isEmpty());
    QVERIFY(QFile::setPermissions(file,QFileDevice::ReadOwner|QFileDevice::ReadUser));
    const auto restore=qScopeGuard([&]{QFile::setPermissions(file,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ReadUser|QFileDevice::WriteUser);});
    const int count=document.history()->count(), index=document.history()->index();
    auto moved=own; moved.positions[0]={0,4};
    QVERIFY_EXCEPTION_THROWN(document.updateCustomComponent(moved),std::runtime_error);
    QCOMPARE(document.history()->count(),count); QCOMPARE(document.history()->index(),index);
    QVERIFY(!document.history()->canRedo());
    QCOMPARE(document.catalog().value("custom.own").positions[0],own.positions[0]);
}

void EditorTest::offlinePlanStaysVisible()
{
    // CodeRabbit PR #10 #27: components planned on an offline connector stay visible once a real
    // controller is found; only real endpoints that the scan did not find count as disconnected.
    QSettings().remove("editor/disconnectedDevices");
    const auto profile=channelProfile();
    LightingWindow window(catalog(),[profile] {
        ProfileCandidate candidate;candidate.profileId=profile.id;candidate.device.path="fake://one";return QVector<ProfileCandidate>{candidate};
    },nullptr,{profile});
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QTRY_COMPARE(window.discoveredHardware().size(),1);
    const auto planned=window.document().addComponent("test.strip");
    window.document().edit("Plan",[&](LightingState& state) {
        ChannelAssignment plan;plan.endpoint="offline:"+profile.id;plan.profileId=profile.id;plan.channelId="Direct";plan.placements={planned};
        state.assignments={plan};
    });
    window.findChild<QPushButton*>("refreshHeaders")->click();
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");canvas->selectMany({planned},planned);
    QCOMPARE(canvas->selections(),QSet<QUuid>({planned}));
    window.document().history()->setClean();
}

void EditorTest::componentFileLimitAndHandleUndo()
{
    // CodeRabbit PR #10 #32: what can be written can be read back; a too large part is refused up front.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Lib"); QVERIFY(QDir().mkpath(folder));
    ComponentDefinition huge; huge.id="custom.huge"; huge.name="Huge";
    for(int i=0;i<60000;++i){huge.positions.append({i*0.123456789,i*0.987654321});huge.mapping.append(i);}
    QVERIFY_EXCEPTION_THROWN(writeComponentFile(folder,huge),std::runtime_error);
    QVERIFY(QDir(folder).entryList({"*.json"},QDir::Files).isEmpty());
    ComponentDefinition keyboard=huge; keyboard.id="custom.keys"; keyboard.positions.resize(144); keyboard.mapping.resize(144);
    writeComponentFile(folder,keyboard);
    QCOMPARE(readComponentFolder(folder,{}).components.value("custom.keys").positions.size(),144);
    // #33: undo (a new draft) while a housing handle is held; the release must neither crash nor edit.
    // Not a proof: reading the deleted handle is undefined behaviour and passed here before the fix too.
    ComponentCanvas canvas; canvas.resize(640,420);
    ComponentDraft fan=ComponentDraft::fromDefinition(catalog().first()); fan.category="Fans"; fan.positions={{0,0},{1,1.5},{2,0}}; fan.housing=QRectF(-1,-1,4,4); // not collinear: a line counts as a strip
    int edits=0; connect(&canvas,&ComponentCanvas::draftEdited,&canvas,[&]{++edits;});
    canvas.setDraft(fan); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas)); canvas.fit();
    QGraphicsItem* handle=nullptr; for(auto* item:canvas.scene()->items()) if(item->toolTip()=="Scale the housing (keeps its proportions)") handle=item;
    QVERIFY(handle);
    const auto at=canvas.mapFromScene(handle->pos());
    QTest::mousePress(canvas.viewport(),Qt::LeftButton,Qt::NoModifier,at);
    QTest::mouseMove(canvas.viewport(),at+QPoint(30,30));
    auto undone=fan; undone.name="Undone"; canvas.setDraft(undone);
    QTest::mouseRelease(canvas.viewport(),Qt::LeftButton,Qt::NoModifier,at+QPoint(30,30));
    QCOMPARE(edits,0);
}

void EditorTest::importAndMoveKeepData()
{
    // CodeRabbit PR #10 #35/#36: "Add from file…" settles the open draft first and shows what it imported.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("Lib");
    LightingDocument document(catalog(),nullptr,{},folder);
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha"; document.registerComponent(a);
    ComponentEditorPage page(document,catalog()); page.openLibrary("custom.a");
    auto* name=page.findChild<QLineEdit*>("componentName"); name->setText("Alpha draft"); emit name->editingFinished();
    auto replacement=a; replacement.name="Alpha imported"; replacement.positions[0]={0,6};
    const auto file=temporary.filePath("alpha.json"); { QFile out(file); QVERIFY(out.open(QIODevice::WriteOnly)); out.write(QJsonDocument(replacement.toJson()).toJson()); }
    page.pickImportFile=[&]{return file;};
    page.askDuplicate=[](const QString&){return ComponentEditorPage::DuplicateChoice::Replace;};
    page.askUnsaved=[](const QString&){return QMessageBox::Cancel;};
    page.findChild<QPushButton*>("componentAddFromFile")->click();
    QCOMPARE(page.draft().name,QString("Alpha draft")); QCOMPARE(document.customComponents().value("custom.a").name,QString("Alpha"));
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
    page.findChild<QPushButton*>("componentAddFromFile")->click();
    QCOMPARE(document.customComponents().value("custom.a").name,QString("Alpha imported"));
    QCOMPARE(page.draft().name,QString("Alpha imported")); QCOMPARE(page.draft().positions[0],QPointF(0,6)); QVERIFY(!page.isDirty());
    // #38: a move that cannot complete keeps the old folder complete and active.
    QSettings().remove("components/userFolder");
    const auto cleanup=qScopeGuard([]{QSettings().remove("components/userFolder");});
    const auto source=temporary.filePath("Source"), target=temporary.filePath("Target");
    QVERIFY(QDir().mkpath(source)); QVERIFY(QDir().mkpath(target));
    auto b=a; b.id="custom.b"; b.name="Bravo";
    writeComponentFile(source,a); writeComponentFile(source,b);
    const auto clashName=QFileInfo(componentFilePath(source,"custom.b")).fileName();
    auto other=b; other.name="Someone else's b"; { QFile clash(target+"/"+clashName); QVERIFY(clash.open(QIODevice::WriteOnly)); clash.write(QJsonDocument(other.toJson()).toJson()); }
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,source);
    window.confirmMoveComponents=[](const QString&){return true;};
    QVERIFY(!window.setComponentFolder(target));
    QCOMPARE(window.componentFolder(),source);
    QCOMPARE(QDir(source).entryList({"*.json"},QDir::Files).size(),2);
    QCOMPARE(QDir(target).entryList({"*.json"},QDir::Files),QStringList{clashName});
    QVERIFY(window.statusBar()->currentMessage().contains(clashName));
}

void EditorTest::componentFitFramesFarLeds()
{
    // CodeRabbit PR #10 #16: Fit frames LEDs away from the origin instead of only centering on (0,0).
    ComponentCanvas canvas; canvas.resize(640,420);
    // Wider than the view: QGraphicsView clamps centerOn() to the scene, so only a large part shows the bug.
    auto far=ComponentDraft::fromDefinition(catalog().first());
    far.positions={{200,150},{250,150},{300,180}};
    canvas.setDraft(far); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas)); canvas.fit();
    int leds=0;
    for(auto* item:canvas.scene()->items()) if(item->type()==QGraphicsEllipseItem::Type) {
        ++leds; QVERIFY(canvas.viewport()->rect().contains(canvas.mapFromScene(item->pos())));
    }
    QVERIFY(leds>0);
}

void EditorTest::proportionalResizeKeepsAspectAtLimit()
{
    // CodeRabbit PR #10 #5: the shared factor is clamped once, so the 1 px floor cannot change the aspect ratio.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    addEffect(window,EffectKind::Triangle);
    window.document().edit("Wide",[](LightingState& state){auto& shape=state.layers.last();shape.center={320,200};shape.extent={400,40};shape.rotation=0;});
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    const auto layer=window.document().state().layers.last();
    const auto corner=effectTransform(layer).map(QPointF(.5,.5)), pinned=effectTransform(layer).map(QPointF(-.5,-.5));
    const auto to=pinned+QPointF(2,.2);
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(corner).toPoint());
    QTest::mouseMove(canvas,canvas->viewportPoint(to).toPoint());
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(to).toPoint());
    const auto after=window.document().state().layers.last().extent;
    QVERIFY2(std::abs(after.width()/after.height()-10)<.5,qPrintable(QString("%1 x %2").arg(after.width()).arg(after.height())));
    window.document().history()->setClean();
}

void EditorTest::hiddenPlacementLeavesFit()
{
    // CodeRabbit PR #10 #22: Fit frames visible components only; an unplugged far device adds no empty area.
    const auto pixelsPerUnit=[](bool withFar) {
        LightingDocument document(catalog(),nullptr,{});
        document.addComponent("test.strip");
        if(withFar) {
            const auto far=document.addComponent("test.strip");
            document.edit("Far",[&](LightingState& state){for(auto& item:state.placements) if(item.id==far) item.origin={4000,3000};});
        }
        double result=0;
        {
            LightingCanvas canvas(document,LightingCanvas::Context::Layout); canvas.resize(640,420);
            if(withFar) canvas.setDisconnectedPlacements({document.state().placements.last().id},false);
            canvas.show(); if(QTest::qWaitForWindowExposed(&canvas)) { canvas.fitToView(); result=canvas.viewportPoint({100,0}).x()-canvas.viewportPoint({0,0}).x(); }
        }
        document.history()->setClean(); return result;
    };
    const double alone=pixelsPerUnit(false), hidden=pixelsPerUnit(true);
    QVERIFY(alone>0);
    QVERIFY2(std::abs(hidden-alone)<alone*.01,qPrintable(QString("%1 vs %2").arg(hidden).arg(alone)));
}

void EditorTest::quickCreateShowsSavedButNotFitting()
{
    // CodeRabbit PR #10 #37: a saved part that does not fit the header says so where the user can see it.
    const QVariantMap header{{"channelId","JARGB1"}};
    HardwarePicker picker(catalog(),{HeaderChoice{"JARGB_V2_1",header,8,0}},header);
    picker.saveComponent=[](const ComponentDefinition&){return QString("custom.big");};
    auto* list=picker.findChild<QListWidget*>("hardwareProducts");
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("Big bar");
    for(int i=0;i<list->count();++i) if(list->item(i)->text()=="+ Create \"Big bar\"") list->setCurrentRow(i);
    picker.findChild<QSpinBox*>("quickAddresses")->setValue(12);
    picker.findChild<QPushButton*>("quickCreateAttach")->click();
    QVERIFY(picker.result()!=QDialog::Accepted);
    bool shown=false;
    for(auto* label:picker.findChildren<QLabel*>()) shown=shown || (label->isVisibleTo(&picker) && label->text().contains("Saved to your components"));
    QVERIFY(shown);
}

void EditorTest::chaseMotionControls()
{
    // Owner decision 2026-11-30: Chase offers what its renderer uses (intensity, hue rotation, palette loop) and hides
    // what never reaches its band. R53 kept the former controls disabled although the renderer already used them.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    addEffect(window,EffectKind::Chase);
    for(const auto* name:{"intensityMode","animationRate2","cycleRate","colorCycle"})
        QVERIFY2(window.findChild<QWidget*>(name)->isEnabled(),name);
    window.findChild<QDoubleSpinBox*>("animationRate2")->setValue(30);
    window.findChild<QComboBox*>("intensityMode")->setCurrentIndex(3);
    QCOMPARE(window.document().state().layers.last().hueShift,30.0);
    QVERIFY(window.findChild<QWidget*>("animationRate1")->isEnabled());
    QVERIFY(window.findChild<QWidget*>("breathe")->isEnabled());
    auto* tabs=window.findChild<QWidget*>("advancedMotion")->parentWidget();
    QVERIFY(!window.findChild<QWidget*>("advancedMotion")->isVisibleTo(tabs));
    QVERIFY(!window.findChild<QWidget*>("animationRate0")->isVisibleTo(tabs));
    // Copying motion between Chase and other objects leaves their geometric motion alone, in both directions.
    addEffect(window,EffectKind::Circle);
    QVERIFY(window.findChild<QWidget*>("advancedMotion")->isVisibleTo(tabs));
    window.findChild<QDoubleSpinBox*>("driftX")->setValue(80);
    window.findChild<QPushButton*>("applyMotionToAll")->click();
    const auto chase=std::find_if(window.document().state().layers.cbegin(),window.document().state().layers.cend(),[](const auto& layer){return layer.effect==EffectKind::Chase;});
    QVERIFY(chase!=window.document().state().layers.cend());
    QCOMPARE(chase->driftX,0.0); QCOMPARE(chase->hueShift,0.0);
    const auto chaseId=chase->id;
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas"); QVERIFY(canvas);
    canvas->select(chaseId);
    window.findChild<QDoubleSpinBox*>("animationRate2")->setValue(45);
    window.findChild<QPushButton*>("applyMotionToAll")->click();
    for(const auto& layer:window.document().state().layers) if(layer.effect==EffectKind::Circle) { QCOMPARE(layer.driftX,80.0); QCOMPARE(layer.hueShift,45.0); }
    // No frame to drag on the canvas: a Chase layer has no position.
    LightingDocument document(catalog()); document.addLayer(EffectKind::Chase);
    const auto before=document.state().layers.last();
    LightingCanvas bare(document,LightingCanvas::Context::Effects); bare.resize(800,600); bare.show(); QVERIFY(QTest::qWaitForWindowExposed(&bare));
    bare.select(before.id);
    const auto corner=before.center-QPointF(before.extent.width()/2,before.extent.height()/2);
    for(const auto& from:{before.center,corner}) {
        QTest::mousePress(&bare,Qt::LeftButton,Qt::NoModifier,bare.viewportPoint(from).toPoint());
        QTest::mouseMove(&bare,bare.viewportPoint(from+QPointF(60,40)).toPoint());
        QTest::mouseRelease(&bare,Qt::LeftButton,Qt::NoModifier,bare.viewportPoint(from+QPointF(60,40)).toPoint());
        bare.select(before.id);
        QCOMPARE(document.state().layers.last().center,before.center); QCOMPARE(document.state().layers.last().extent,before.extent);
    }
    // Arrow keys neither move a Chase nor add an undo step; another selected object still moves.
    const int steps=document.history()->count();
    QTest::keyClick(&bare,Qt::Key_Right); QCOMPARE(document.history()->count(),steps);
    const auto circle=document.addLayer(EffectKind::Circle); const auto circleX=document.state().layers.last().center.x();
    bare.selectMany({before.id,circle},circle); QTest::keyClick(&bare,Qt::Key_Right,Qt::AltModifier);
    for(const auto& layer:document.state().layers) QCOMPARE(layer.center.x(),layer.id==circle ? circleX+1 : before.center.x());
    window.resize(1450,900); window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1);
    for(const auto* name:{"advancedMotion","colorAnimationSection"}) window.findChild<QWidget*>(name)->findChild<QToolButton*>()->setChecked(true);
    QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/r54-chase-motion.png"));
    window.document().history()->setClean();
}

void EditorTest::identifyWithoutSoftwareStaysLocal()
{
    // CodeRabbit PR #10 #9: Identify on a component without software output flashes the preview only.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto id=window.document().addComponent("test.strip");
    window.findChild<QAction*>("workspaceHardware")->trigger();
    window.findChild<LightingCanvas*>("layoutCanvas")->select(id);
    QSignalSpy requests(&window,&LightingWindow::identifyRequested);
    auto* identify=window.findChild<QPushButton*>("identifyDeviceComponent"); QVERIFY(identify->isEnabled());
    identify->click();
    QCOMPARE(window.document().identifyPlacement(),id);
    QCOMPARE(requests.size(),0);
    window.document().history()->setClean();
}

void EditorTest::vendorProductsShipped()
{
    // Owner decision 2026-11-28: the vendor profiles formerly read from a local SignalRGB install at run time are
    // shipped files now; their hardware.* IDs stay, so placed parts keep resolving. The four "Generic ARGB Fan"
    // profiles were dropped in favour of our generic fans.
    const auto parts=shippedCatalog(); int vendor=0;
    for(const auto& part:parts) {
        // "hardware.<hash>.<size>" are further radiator sizes of a vendor cooler (2026-11-30).
        if(part.id.startsWith("hardware.") && part.id.count('.')==1) ++vendor;
        QVERIFY2(!part.name.startsWith("Generic ARGB Fan") && !part.name.contains("Reverse",Qt::CaseInsensitive),qPrintable(part.name));
    }
    QCOMPARE(vendor,193);
    // The D30 keeps the fan ring the former import built for it.
    const auto d30=parts.value("hardware.46d5089bf8b021e5"); QCOMPARE(d30.positions.size(),15);
    for(const auto& point:d30.positions) QVERIFY(qAbs(QLineF(point,QPointF(1.3,1.3)).length()-1.3)<.0001);
    // A local SignalRGB install no longer adds anything.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto folder=temporary.filePath("VortxEngine/app-9.0.0/Signal-x64/Components"); QVERIFY(QDir().mkpath(folder));
    { QFile out(folder+"/fixture.json"); QVERIFY(out.open(QIODevice::WriteOnly));
      out.write(QJsonDocument(QJsonObject{{"ProductName","Installed fixture"},{"Brand","Test"},{"Type","Fan"},{"LedCount",3},
          {"LedCoordinates",QJsonArray{QJsonArray{0,0},QJsonArray{1,0},QJsonArray{2,0}}},{"LedMapping",QJsonArray{0,1,2}}}).toJson()); }
    const auto previous=qgetenv("LOCALAPPDATA");
    const auto restore=qScopeGuard([previous]{qputenv("LOCALAPPDATA",previous);});
    qputenv("LOCALAPPDATA",QDir::toNativeSeparators(temporary.path()).toLocal8Bit());
    HardwarePicker picker(catalog(),{},{});
    auto* list=picker.findChild<QListWidget*>("hardwareProducts");
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("Installed fixture"); QVERIFY(!list->currentItem());
}

void EditorTest::componentWiringChains()
{
    // Owner critique 2026-11-28: one chain per ring in the accent colour, an arrow after LED 1, no jump
    // arrows between rings; shared-address links only from each ring's first and last LED, hideable,
    // while a hovered or selected LED always shows all its partners.
    ComponentCanvas canvas; canvas.resize(640,420); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    const auto tagged=[&](const char* tag){int count=0; for(auto* item:canvas.scene()->items()) if(item->data(5).toString()==tag) ++count; return count;};
    const auto glacier=shippedCatalog().value("phanteks.glacier-one-360m25g2"); QVERIFY(!glacier.id.isEmpty());
    canvas.setDraft(ComponentDraft::fromDefinition(glacier));
    QCOMPARE(tagged("chain"),3*5+7); QCOMPARE(tagged("arrow"),4); QCOMPARE(tagged("highlight"),0);
    for(auto* item:canvas.scene()->items()) if(auto* line=qgraphicsitem_cast<QGraphicsLineItem*>(item)) QVERIFY(line->pen().style()!=Qt::DashLine);
    const int links=tagged("shared"); QVERIFY2(links>=4 && links<=8,qPrintable(QString::number(links)));
    canvas.setSharedLinksVisible(false); QCOMPARE(tagged("shared"),0); QCOMPARE(tagged("chain"),22);
    // Selecting address 1 on the first fan ring shows its three partners.
    canvas.selectRows({0}); QCOMPARE(tagged("highlight"),3);
    canvas.selectRows({}); QCOMPARE(tagged("highlight"),0);
    canvas.setSharedLinksVisible(true); QCOMPARE(tagged("shared"),links);
    // Unique addresses in scrambled stored order still form one chain in address order.
    ComponentDraft scrambled; scrambled.positions={{1,0},{2,0},{0,1},{3,1},{1,2},{2,2}}; scrambled.mapping={0,1,5,2,4,3};
    canvas.setDraft(scrambled); QCOMPARE(tagged("chain"),5); QCOMPARE(tagged("arrow"),1); QCOMPARE(tagged("shared"),0);
    // The Wire tool keeps its own drawing.
    canvas.setTool(ComponentCanvas::Tool::Wire); QCOMPARE(tagged("arrow"),0);
    // Destroyed with a selected LED and partner lines: the scene's teardown must not reach the canvas.
    { ComponentCanvas selected; selected.setDraft(ComponentDraft::fromDefinition(glacier)); selected.selectRows({0}); QCOMPARE(selected.selectedRows().size(),1); }
}

void EditorTest::toolIconsAreVector()
{
    // Owner decision 2026-11-28: tool icons are Material Symbols SVGs (shapes: our own dot layouts), sharp at
    // 125 % instead of an upscaled 24 px drawing. Every name the code asks for has a resource.
    const QStringList names{"add","add-effect","brush","crop","delete","duplicate","ellipse","eraser","eye","eye-off","fill","fit",
        "fullscreen","gradient","grid","help","layer-back","layer-front","layers","line","mirror-h","mirror-v","move","open","pan",
        "particles","path","pencil","pipette","preview-play","preview-stop","rectangle","redo","rotate","save","save-as","search",
        "select","shape-frame","shape-lshape","shape-matrix","shape-ring","shape-strip","shape-ushape","shapes","sources","undo","wire",
        "zoom-in","zoom-out"};
    studioToolIcon("add"); // registers the icon resources of the static editor library
    for (const auto& name : names) QVERIFY2(QFile::exists(":/icons/" + (name == "mirror-v" ? QString("mirror-h") : name) + ".svg"), qPrintable(name));
    // A 30 px icon (125 %) is drawn at that size, not scaled from 24 px: its ink reaches the 30 px edges' range.
    const auto image = studioToolIcon("search").pixmap(QSize(24, 24), 1.25).toImage(); // a 24 px button at 125 %
    QCOMPARE(image.size(), QSize(30, 30));
    int left = 30, right = -1, top = 30, bottom = -1;
    for (int y = 0; y < 30; ++y) for (int x = 0; x < 30; ++x) if (qAlpha(image.pixel(x, y)) > 64) {
        left = std::min(left, x); right = std::max(right, x); top = std::min(top, y); bottom = std::max(bottom, y); }
    QVERIFY(right > left && bottom > top);
    // Centred: equal margins within a pixel on both axes.
    QVERIFY2(qAbs(left - (29 - right)) <= 1 && qAbs(top - (29 - bottom)) <= 1, qPrintable(QString("%1 %2 %3 %4").arg(left).arg(right).arg(top).arg(bottom)));
}

void EditorTest::searchLensCentered()
{
    // Owner report on R52 (2026-11-29): the lens sat ~5 px below the text at 125 %. The studio QToolButton rule
    // (padding, min-height) also styled the line edit's icon buttons, making them taller than the field.
    HardwarePicker picker(catalog(),{},{},{}); applyStudioStyle(&picker); picker.show();
    QVERIFY(QTest::qWaitForWindowExposed(&picker));
    auto* search=picker.findChild<QLineEdit*>("hardwareSearch"); QVERIFY(search);
    const auto buttons=search->findChildren<QToolButton*>(); QVERIFY(!buttons.isEmpty());
    for (auto* button : buttons) {
        const auto geometry=button->geometry();
        QVERIFY2(search->rect().contains(geometry),qPrintable(QString("%1 in %2 tall").arg(geometry.bottom()).arg(search->height())));
        QVERIFY2(qAbs(geometry.center().y()-search->rect().center().y())<=1,qPrintable(QString::number(geometry.center().y())));
    }
}

void EditorTest::hiddenComponentHasNoTooltip()
{
    // Owner report 2026-11-29: a keyboard the last scan did not find was hidden on the Layout canvas, but hovering
    // its empty spot still showed its name.
    LightingDocument doc(catalog()); doc.addComponent("test.strip");
    LightingCanvas canvas(doc,LightingCanvas::Context::Layout); canvas.resize(900,600); canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    const auto& placement=doc.state().placements.first();
    const auto over=canvas.viewportPoint(doc.componentPoints(placement).value(1)).toPoint(); // the middle LED
    QTest::mouseMove(&canvas,over); QVERIFY(!canvas.toolTip().isEmpty());
    canvas.setDisconnectedPlacements({placement.id},false);
    QTest::mouseMove(&canvas,over+QPoint(1,0)); QCOMPARE(canvas.toolTip(),QString());
}

void EditorTest::componentWiringLegend()
{
    // The "Shared links" switch sits in the legend under the canvas and is remembered (owner 2026-11-28).
    LightingDocument document(shippedCatalog());
    const auto count=[](ComponentEditorPage& page){int n=0; for(auto* item:page.findChild<ComponentCanvas*>()->scene()->items()) if(item->data(5).toString()=="shared") ++n; return n;};
    {
        ComponentEditorPage page(document,shippedCatalog()); page.resize(1400,800); page.show();
        page.openLibrary("phanteks.glacier-one-360m25g2");
        auto* shared=page.findChild<QCheckBox*>("componentSharedLinks"); QVERIFY(shared);
        QVERIFY(shared->isVisibleTo(&page)); QVERIFY(shared->isChecked()); QVERIFY(count(page)>0);
        shared->setChecked(false); QCOMPARE(count(page),0);
        QVERIFY(page.findChild<QLabel*>("componentLegendChain"));
        // Parts without shared addresses have nothing to switch.
        page.openLibrary("test.strip"); QVERIFY(!shared->isVisibleTo(&page));
        // The category list offers the verified categories.
        QVERIFY(page.findChild<QComboBox*>("componentCategory")->findData("Case lighting")>=0);
    }
    ComponentEditorPage again(document,shippedCatalog()); again.openLibrary("phanteks.glacier-one-360m25g2");
    QVERIFY(!again.findChild<QCheckBox*>("componentSharedLinks")->isChecked()); QCOMPARE(count(again),0);
    QSettings().remove("editor/componentSharedLinks");
}

void EditorTest::layoutShowsPhotos()
{
    // Owner 2026-11-29: the Layout canvas drew SVG drawings only, so parts of the new categories (CPU coolers,
    // cases, water blocks ...) showed the generic symbol there. It now draws the owner photo like Devices does;
    // strips keep their strip drawing.
    const auto parts=shippedCatalog();
    const auto render=[](const ComponentDefinition& part,bool layout){
        QImage image(240,240,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
        QPainter painter(&image); const auto body=hardwareBodyBounds(part);
        const double scale=200/std::max({.01,body.width(),body.height()});
        painter.translate(120,120); painter.scale(scale,scale); painter.translate(-body.center());
        if(layout) drawHardwareLayoutArtwork(painter,part); else drawHardwareComponentArtwork(painter,part);
        return image; };
    for(const auto& part:parts) {
        const bool strip=hardwareArtworkCategory(part)=="Strips";
        if(strip) QCOMPARE(render(part,true).convertToFormat(QImage::Format_Alpha8),render(part,false).convertToFormat(QImage::Format_Alpha8)); // same drawing, only darker
        else if(!hardwarePreviewPhoto(part).isNull()) QVERIFY2(render(part,true)!=render(part,false),qPrintable(part.name));
    }
    // Owner 2026-11-29: the one-LED Nanoleaf Panel profile drew its photo 1x1 grid unit small; a light
    // panel with a single address keeps a minimum size, like a one-zone graphics card.
    int panels=0,cases=0; // Each product by itself: a renamed or removed one must fail here instead of checking nothing.
    for(const auto& part:parts) if(part.name=="Nanoleaf Panel") { ++panels;
        const auto body=hardwareBodyBounds(part);
        QVERIFY2(body.width()>=6 && body.height()>=6,qPrintable(QString("%1x%2").arg(body.width()).arg(body.height())));
        QCOMPARE(body.center(),part.positions.first());
    }
    // A case lights only its narrow front strip: the photo grows around it (as in Devices) instead of shrinking
    // into the strip's frame.
    for(const auto& part:parts) if(part.name=="be quiet! Dark Base 701") { ++cases;
        const auto image=render(part,true); const auto body=hardwareBodyBounds(part);
        const double bodyWidth=body.width()*200/std::max({.01,body.width(),body.height()});
        int left=240,right=-1; for(int y=0;y<240;++y) for(int x=0;x<240;++x) if(qAlpha(image.pixel(x,y))>32) { left=std::min(left,x); right=std::max(right,x); }
        QVERIFY2(right-left>3*bodyWidth,qPrintable(QString("ink %1 px, body %2 px").arg(right-left).arg(bodyWidth)));
    }
    QCOMPARE(panels,1); QCOMPARE(cases,1);
}

void EditorTest::centeredPatternsWrapWhileMoving()
{
    // Issue #8: a moving Gradient Pinwheel left the canvas (center offset by speed x time, never wrapped) and
    // only a smooth edge gradient remained. Angle-based patterns now wrap their center like other effects.
    for(const auto kind:{EffectKind::Pinwheel,EffectKind::Spiral,EffectKind::ConicalGradient}) {
        auto l=layer(Qt::cyan); l.effect=kind; l.extent={640,400}; l.center={320,200}; l.repetitions=3;
        l.gradientColors={QColor("#00e0c0"),QColor("#ffe000"),QColor("#ff00a0")};
        for(const double speed:{1.,20.,-35.}) for(const double seconds:{60.,400.,1000.,5000.}) {
            l.driftX=speed; l.driftY=speed/2; const auto image=renderEffect(l,seconds);
            QSet<int> hues; for(int y=0;y<image.height();y+=8)for(int x=0;x<image.width();x+=8)hues.insert(image.pixelColor(x,y).hsvHue()/20);
            // One-turn Conical shows half its colors when its center sits on an edge.
            QVERIFY2(hues.size()>=(kind==EffectKind::ConicalGradient ? 5 : 10),qPrintable(QString("kind %1 speed %2 t %3: %4 hues").arg(int(kind)).arg(speed).arg(seconds).arg(hues.size())));
        }
    }
}

void EditorTest::photosStayDecoded()
{
    // Measured 2026-11-29: the ~23 photos (up to 1 MB each) did not fit Qt's 10 MB pixmap cache, so every Attach
    // dialog decoded them again (~0.4 s). Each photo is decoded once and kept.
    QHash<QString,qint64> first;
    for(const auto& part:shippedCatalog()) { const auto photo=hardwarePreviewPhoto(part); if(!photo.isNull()) first.insert(part.id,photo.cacheKey()); }
    QVERIFY(first.size()>150);
    for(const auto& part:shippedCatalog()) if(first.contains(part.id)) QCOMPARE(hardwarePreviewPhoto(part).cacheKey(),first.value(part.id));
}

void EditorTest::productPhotosByCategory()
{
    // Owner report 2026-11-28: the Corsair water blocks showed the wrong symbol (the GPU block was drawn as a
    // strip by the collinear rule of 3401beb). Owner photos: CPU water block, PC case, mainboard.
    const auto parts=shippedCatalog();
    const auto byName=[&](const QString& name){ for(const auto& part:parts) if(part.name==name) return part; return ComponentDefinition{}; };
    const auto cpu=byName("Corsair Hydro X XC7 RGB PRO CPU Water Block"), gpu=byName("Corsair GPU Water Block");
    const auto housing=byName("be quiet! Dark Base 701"), strip=byName("Lian Li O11 Dynamic Evo Front Strip");
    QVERIFY(!cpu.id.isEmpty() && !gpu.id.isEmpty() && !housing.id.isEmpty() && !strip.id.isEmpty());
    QCOMPARE(hardwareArtworkCategory(gpu),QString("Water blocks")); // a row of LEDs, but not a strip
    QCOMPARE(hardwareArtworkCategory(strip),QString("Strips"));     // case lighting keeps its strip drawing
    const auto image=[](const ComponentDefinition& part){ return hardwarePreviewPhoto(part).toImage(); };
    QVERIFY(!image(cpu).isNull()); QVERIFY(!image(gpu).isNull()); QVERIFY(!image(housing).isNull()); QVERIFY(!image(byName("DeepCool AK400")).isNull()); // CPU air coolers
    // Owner 2026-11-28: RAM accessories show lit RAM, fan frames the fan photo.
    QCOMPARE(image(byName("Thermaltake Pacific R1")),image(byName("ADATA XPG Lancer Blade RGB (8 LEDs)")));
    QCOMPARE(image(byName("EZDIY-FAB ARGB DDR Memory RAM Cooler")),image(byName("ADATA XPG Lancer Blade RGB (8 LEDs)")));
    QCOMPARE(image(byName("Phanteks Halos Lux Digital")),image(byName("Generic Fan (12 LEDs)")));
    // Light panels (owner photo 2026-11-28), also the LC100 whose LEDs sit in one row.
    const auto panel=image(byName("Nanoleaf Panel")); QVERIFY(!panel.isNull());
    QCOMPARE(image(byName("Corsair LC100")),panel); QCOMPARE(image(byName("Misc Hexagon Wall Panel")),panel);
    QVERIFY(!image(byName("Xilence M.2 ARGB Cover")).isNull()); // SSD heatsink (owner photo 2026-11-28)
    // Chair lighting kits show the chair (owner photo 2026-11-28), also when their LEDs sit in one row.
    const auto chair=image(byName("Vertagear RGB Bottom Kit (Underglow)")); QVERIFY(!chair.isNull());
    QCOMPARE(image(byName("Vertagear PL4500 RGB Top Kit (Chair Front and Back)")),chair);
    QCOMPARE(image(byName("Vertagear SL5000 RGB Top Kit (Chair Front and Back)")),chair);
    // Pumps (owner photo 2026-11-28); the Glacier stays an AiO with its own photo.
    const auto pump=image(byName("Corsair Hydro X XD5 RGB Pump/Reservoir Combo")); QVERIFY(!pump.isNull());
    QVERIFY(image(parts.value("phanteks.glacier-one-360m25g2"))!=pump);
    // AOC AGON3 rear ring (owner photo 2026-12-07): its one LED sits in the ring centre of a 3x2.5 housing (owner: smaller than a fan, it has one LED).
    const auto agon=parts.value("monitor.agon3"); QVERIFY(!image(agon).isNull());
    QCOMPARE(hardwareArtworkCategory(agon),QString("Monitors")); QCOMPARE(hardwareBodyBounds(agon).size(),QSizeF(3,2.5));
    QVERIFY(image(cpu)!=image(gpu)); // each water block has its own photo
    QVERIFY(image(gpu)!=image(byName("Gigabyte RTX 5080 AERO OC (logo)")));
    // Mainboards get the mainboard photo; the MSI I/O shield part keeps its I/O shield photo.
    auto board=parts.value("msi.ioshield"); QVERIFY(!board.id.isEmpty());
    auto mainboard=board; mainboard.id="custom.board"; mainboard.name="Some board"; mainboard.category="Motherboards";
    QVERIFY(!image(mainboard).isNull()); QVERIFY(image(mainboard)!=image(board));
}

void EditorTest::verifiedHardwareCategories()
{
    // Owner review 2026-11-28 of a ChatGPT-checked list: cases, cables, shrouds etc. were filed under
    // Other/Strips/Graphics cards.
    const auto parts=shippedCatalog();
    QCOMPARE(hardwareCategory(parts.value("phanteks.nv5mk2.internal-strip")),QString("PSU shrouds"));
    QStringList brands; const ComponentDefinition* strimer=nullptr; const ComponentDefinition* xd5=nullptr; const ComponentDefinition* o11=nullptr;
    for(const auto& part:parts) {
        brands.append(part.manufacturer);
        if(part.name=="Lian Li ATX Strimer Plus") strimer=&part;
        if(part.name=="Corsair Hydro X XD5 RGB Pump/Reservoir Combo") xd5=&part;
        if(part.name=="Lian Li O11 Dynamic Evo Front Strip") o11=&part;
    }
    QVERIFY(strimer && xd5 && o11);
    QCOMPARE(hardwareCategory(*strimer),QString("Strimers")); // own category since 2026-11-29
    // Owner 2026-11-28: the 90-degree ATX adapter belongs with the ATX/GPU streamer cables.
    for(const auto& part:parts) if(part.name=="EZDIY-FAB ATX Connector") QCOMPARE(hardwareCategory(part),QString("Cables"));
    QCOMPARE(hardwareCategory(*xd5),QString("Pumps")); QCOMPARE(xd5->positions.size(),10);
    // A lit case strip keeps its strip drawing although "Case lighting" has no artwork of its own.
    QCOMPARE(hardwareCategory(*o11),QString("Case lighting")); QCOMPARE(hardwareArtworkCategory(*o11),QString("Strips"));
    for(const auto* raw:{"LianLi","CoolerMaster","ThermalTake","MagniumGear"}) QVERIFY2(!brands.contains(raw),raw);
    // The type filter lists the categories present, "Other" last.
    auto listed=parts; auto other=parts.first(); other.id="custom.other"; other.category="Other"; listed.insert(other.id,other);
    HardwarePicker picker(listed,{},{});
    auto* type=picker.findChild<QComboBox*>("hardwareCategory");
    QStringList types; for(int i=0;i<type->count();++i) types.append(type->itemText(i));
    for(const auto* name:{"Cases","Case lighting","PSU shrouds","Cables","CPU coolers","Light towers","SSD heatsinks"})
        QVERIFY2(types.contains(name),name);
    QCOMPARE(types.first(),QString("All types")); QCOMPARE(types.last(),QString("Other"));
}

void EditorTest::builtInsDoNotCountTowardLimit()
{
    // The 256 cap guards definitions from projects and the user's folder (schema 7, "256 definitions per document");
    // shipped built-ins counted against it once the library moved out of projects (2026-11-28).
    auto parts=catalog(); const auto base=parts.first();
    for(int i=0;i<300;++i) { auto part=base; part.id=QString("bulk.%1").arg(i); parts.insert(part.id,part); }
    LightingDocument document(parts);
    for(int i=0;i<256;++i) { auto part=base; part.id=QString("custom.%1").arg(i); document.defineComponent(part); }
    auto extra=base; extra.id="custom.extra";
    QVERIFY_EXCEPTION_THROWN(document.defineComponent(extra),std::invalid_argument);
}

void EditorTest::componentCanvasInteractions()
{
    const auto savedGrid=SnapGrid::load(); auto noSnap=savedGrid; noSnap.enabled=false; noSnap.save();
    const auto restoreGrid=qScopeGuard([savedGrid]{savedGrid.save();});
    ComponentCanvas canvas; canvas.resize(640,420);
    auto draft=ComponentDraft::fromDefinition(catalog().first()); // (0,0) (1,0) (2,0), addresses 2 1 0
    draft.category="Other"; // free placement; strips continue by one tile instead (stripFixedTiles)
    QVector<ComponentDraft> edits; QVector<QVector<int>> orders;
    connect(&canvas,&ComponentCanvas::draftEdited,&canvas,[&](const ComponentDraft& after,const QString&){edits.append(after);draft=after;canvas.setDraft(after);});
    connect(&canvas,&ComponentCanvas::wireOrderFinished,&canvas,[&](const QVector<int>& order){orders.append(order);});
    canvas.setDraft(draft); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.fit(); canvas.zoomBy(1.0/canvas.zoom()); QVERIFY(qAbs(canvas.zoom()-1)<1e-9);
    const auto at=[&](QPointF unit){return canvas.mapFromScene(unit*ComponentCanvas::unit);};
    auto* viewport=canvas.viewport();
    QTest::mouseClick(viewport,Qt::LeftButton,Qt::NoModifier,at({1,3}));
    QCOMPARE(edits.size(),1); QCOMPARE(draft.positions.size(),4); QVERIFY(QLineF(draft.positions.last(),QPointF(1,3)).length()<.05);
    QTest::mouseClick(viewport,Qt::RightButton,Qt::NoModifier,at({0,0}));
    QCOMPARE(draft.positions.size(),3); QCOMPARE(draft.positions.first(),QPointF(1,0));
    edits.clear();
    const auto from=at({1,0}),to=from+QPoint(0,24);
    QTest::mousePress(viewport,Qt::LeftButton,Qt::NoModifier,from);
    for(int step=1;step<=4;++step) {QMouseEvent move(QEvent::MouseMove,QPointF(from+QPoint(0,6*step)),viewport->mapToGlobal(QPointF(from+QPoint(0,6*step))),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(viewport,&move);}
    QTest::mouseRelease(viewport,Qt::LeftButton,Qt::NoModifier,to);
    QCOMPARE(edits.size(),1); QVERIFY(qAbs(draft.positions[0].y()-1)<.05); QVERIFY(qAbs(draft.positions[0].x()-1)<.05);
    // Box selection over everything.
    QTest::mousePress(viewport,Qt::LeftButton,Qt::NoModifier,at({-1,-1}));
    for(int step=1;step<=4;++step) {const auto p=at(QPointF(-1+step,-1+step*1.25));QMouseEvent move(QEvent::MouseMove,QPointF(p),viewport->mapToGlobal(QPointF(p)),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(viewport,&move);}
    QTest::mouseRelease(viewport,Qt::LeftButton,Qt::NoModifier,at({3,4}));
    QCOMPARE(canvas.selectedRows().size(),3); QCOMPARE(edits.size(),1);
    // Zoom at the cursor keeps the scene point under it.
    const QPoint cursor=at({1,0}); const auto before=canvas.mapToScene(cursor);
    QWheelEvent wheel(QPointF(cursor),viewport->mapToGlobal(QPointF(cursor)),QPoint(),QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
    QApplication::sendEvent(viewport,&wheel);
    QVERIFY(canvas.zoom()>1); QVERIFY(QLineF(canvas.mapToScene(cursor),before).length()<=1.0/canvas.zoom()+1e-6);
    // Middle-drag pans without editing.
    const int scroll=canvas.horizontalScrollBar()->value();
    QTest::mousePress(viewport,Qt::MiddleButton,Qt::NoModifier,QPoint(300,200));
    {QMouseEvent move(QEvent::MouseMove,QPointF(200,200),viewport->mapToGlobal(QPointF(200,200)),Qt::NoButton,Qt::MiddleButton,Qt::NoModifier);QApplication::sendEvent(viewport,&move);}
    QTest::mouseRelease(viewport,Qt::MiddleButton,Qt::NoModifier,QPoint(200,200));
    QVERIFY(canvas.horizontalScrollBar()->value()!=scroll); QCOMPARE(edits.size(),1);
    // Wire tool: clicking LEDs reports their addresses in data order.
    canvas.fit(); canvas.setTool(ComponentCanvas::Tool::Wire);
    for(int row:{2,1,0}) QTest::mouseClick(viewport,Qt::LeftButton,Qt::NoModifier,canvas.mapFromScene(draft.positions[row]*ComponentCanvas::unit));
    QCOMPARE(orders.size(),1); QCOMPARE(orders.first(),(QVector<int>{draft.mapping[2],draft.mapping[1],draft.mapping[0]}));
    // Hover text names the LED number and position.
    canvas.setTool(ComponentCanvas::Tool::Select);
    QString tip; for(auto* item:canvas.scene()->items()) if(item->data(0).toInt()==2 && item->type()==QGraphicsEllipseItem::Type) tip=item->toolTip();
    QCOMPARE(tip,QString("LED %1").arg(draft.mapping[2]+1)); // no coordinates (owner review 2026-11-27)
    // Locked instances cannot add, delete or rewire.
    canvas.setLocked(true); canvas.setTool(ComponentCanvas::Tool::Wire); QCOMPARE(canvas.tool(),ComponentCanvas::Tool::Select);
    const int count=edits.size();
    QTest::mouseClick(viewport,Qt::LeftButton,Qt::NoModifier,canvas.mapFromScene(QPointF(9,9)*ComponentCanvas::unit));
    QTest::mouseClick(viewport,Qt::RightButton,Qt::NoModifier,canvas.mapFromScene(draft.positions[0]*ComponentCanvas::unit));
    QCOMPARE(edits.size(),count); QCOMPARE(draft.positions.size(),3);
}

namespace {
// SWAFAN-like: front ring (layer 0), back ring on the same points (layer 1), centre ring (layer 0).
ComponentDraft layeredFan()
{
    ComponentDraft fan; fan.id="custom.swafan"; fan.name="Layered fan";
    for(int ring=0;ring<2;++ring) for(int i=0;i<12;++i) fan.positions.append({6+6*std::cos(i*3.141592653589793/6),6+6*std::sin(i*3.141592653589793/6)});
    for(int i=0;i<6;++i) fan.positions.append({6+2*std::cos(i*3.141592653589793/3),6+2*std::sin(i*3.141592653589793/3)});
    for(int row=0;row<30;++row) { fan.mapping.append(row); fan.layers.append(row>=12 && row<24 ? 1 : 0); }
    return fan;
}
int ledItems(ComponentCanvas& canvas,bool selectableOnly=false)
{
    int count=0;
    for(auto* item:canvas.scene()->items()) if(item->type()==QGraphicsEllipseItem::Type && (!selectableOnly || (item->flags() & QGraphicsItem::ItemIsSelectable))) ++count;
    return count;
}
}

void EditorTest::componentCanvasLayers()
{
    const auto savedGrid=SnapGrid::load(); auto noSnap=savedGrid; noSnap.enabled=false; noSnap.save();
    const auto restoreGrid=qScopeGuard([savedGrid]{savedGrid.save();});
    ComponentCanvas canvas; canvas.resize(640,420);
    auto draft=layeredFan();
    connect(&canvas,&ComponentCanvas::draftEdited,&canvas,[&](const ComponentDraft& after,const QString&){draft=after;canvas.setDraft(after);});
    canvas.setDraft(draft); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    QCOMPARE(canvas.activeLayer(),0); QVERIFY(!canvas.allLayersVisible());
    QCOMPARE(ledItems(canvas),18);
    canvas.setActiveLayer(1); QCOMPARE(ledItems(canvas),12);
    canvas.setAllLayersVisible(true); QCOMPARE(ledItems(canvas),30); QCOMPARE(ledItems(canvas,true),12);
    // Select all reaches only the active layer.
    QSet<int> all; for(int row=0;row<30;++row) all.insert(row);
    canvas.selectRows(all); QCOMPARE(canvas.selectedRows().size(),12);
    for(int row:canvas.selectedRows()) QCOMPARE(draft.layers[row],1);
    // A click on empty canvas adds the LED on the active layer.
    canvas.fit(); canvas.zoomBy(1.0/canvas.zoom());
    QTest::mouseClick(canvas.viewport(),Qt::LeftButton,Qt::NoModifier,canvas.mapFromScene(QPointF(20,20)*ComponentCanvas::unit));
    QCOMPARE(draft.positions.size(),31); QCOMPARE(draft.layers.last(),1);
    // Right-click delete never reaches a dimmed LED of another layer.
    canvas.setActiveLayer(0);
    QTest::mouseClick(canvas.viewport(),Qt::RightButton,Qt::NoModifier,canvas.mapFromScene(QPointF(20,20)*ComponentCanvas::unit));
    QCOMPARE(draft.positions.size(),31);
    // Wiring path: one run per ring, dashed jumps 12->13 and 24->25.
    const auto fan=layeredFan();
    QVector<int> expected; for(int edge=0;edge<29;++edge) expected.append(edge<11 ? 0 : edge==11 ? -1 : edge<23 ? 1 : edge==23 ? -1 : 2);
    QCOMPARE(pathRuns(fan.positions,fan.layers),expected);
    QCOMPARE(pathRuns({{0,0},{1,0},{2,0},{9,0}},{}),(QVector<int>{0,0,-1}));
    QCOMPARE(pathRuns({{0,0},{1,0},{9,0}},{}),(QVector<int>{0,0})); // too few edges for a length jump
    // Path edges are drawn only between visible LEDs: no false 12 -> 25 jump while layer 2 is hidden.
    {
        const auto lines=[&](bool dashedOnly){int count=0; for(auto* item:canvas.scene()->items()) if(auto* line=qgraphicsitem_cast<QGraphicsLineItem*>(item)) if(dashedOnly ? line->pen().style()==Qt::DashLine : item->data(5).toString()=="chain") ++count; return count;};
        draft=layeredFan(); canvas.setDraft(draft); canvas.setTool(ComponentCanvas::Tool::Select);
        canvas.setAllLayersVisible(false); canvas.setActiveLayer(0);
        QCOMPARE(lines(false),16); QCOMPARE(lines(true),0); // 11 front-ring + 5 centre edges
        canvas.setActiveLayer(1); QCOMPARE(lines(false),11); QCOMPARE(lines(true),0);
        // Jumps between rings are not drawn (owner critique 2026-11-28): 29 edges minus the 2 jumps.
        canvas.setAllLayersVisible(true); QCOMPARE(lines(false),27); QCOMPARE(lines(true),0);
    }
    // Wire tool across layers: the pending order survives a layer switch and completes with every address.
    QVector<QVector<int>> orders;
    connect(&canvas,&ComponentCanvas::wireOrderFinished,&canvas,[&](const QVector<int>& order){orders.append(order);});
    draft=layeredFan(); canvas.setDraft(draft); canvas.setAllLayersVisible(false); canvas.setActiveLayer(0); canvas.fit();
    canvas.setTool(ComponentCanvas::Tool::Wire);
    const auto click=[&](int row){QTest::mouseClick(canvas.viewport(),Qt::LeftButton,Qt::NoModifier,canvas.mapFromScene(draft.positions[row]*ComponentCanvas::unit));};
    for(int row=0;row<12;++row) click(row);
    for(int row=24;row<30;++row) click(row);
    QVERIFY(orders.isEmpty());
    canvas.setActiveLayer(1);
    for(int row=12;row<24;++row) click(row);
    QCOMPARE(orders.size(),1); QCOMPARE(orders.first().size(),30);
    QCOMPARE(orders.first().mid(18),(QVector<int>{12,13,14,15,16,17,18,19,20,21,22,23}));
}

void EditorTest::componentEditorPageLibrary()
{
    QTemporaryDir folder; QVERIFY(folder.isValid());
    LightingDocument document(catalog(),nullptr,{},folder.filePath("components"));
    for(const auto& [id,label]:{qMakePair(QString("custom.a"),QString("Alpha")),qMakePair(QString("instance.x"),QString("Copy")),qMakePair(QString("custom.used"),QString("Used"))}) {
        auto definition=catalog().first(); definition.id=id; definition.name=label; document.registerComponent(definition);
    }
    document.addComponent("custom.used");
    ComponentEditorPage page(document,document.installedCatalog());
    QStringList confirmations; page.confirm=[&](const QString& text){confirmations.append(text);return true;};
    page.resize(1400,800); page.openLibrary(); page.show(); QVERIFY(QTest::qWaitForWindowExposed(&page));
    auto* list=page.findChild<QTreeWidget*>("componentList"); QVERIFY(list);
    const auto find=[list](const QString& id)->QTreeWidgetItem* {
        for(QTreeWidgetItemIterator it(list);*it;++it) if((*it)->data(0,Qt::UserRole).toString()==id) return *it;
        return nullptr;
    };
    QCOMPARE(list->topLevelItemCount(),3);
    QCOMPARE(list->topLevelItem(0)->text(0),QString("My components"));
    QCOMPARE(list->topLevelItem(1)->text(0),QString("Device copies (1)"));
    QCOMPARE(list->topLevelItem(2)->text(0),QString("Built-in"));
    QCOMPARE(find("instance.x")->parent(),list->topLevelItem(1));
    QCOMPARE(find("custom.a")->parent(),list->topLevelItem(0));
    QCOMPARE(find("test.strip")->parent(),list->topLevelItem(2));
    auto* save=page.findChild<QPushButton*>("componentSave"); auto* remove=page.findChild<QPushButton*>("componentDelete");
    list->setCurrentItem(find("test.strip"));
    QCOMPARE(save->text(),QString("Make a copy")); QVERIFY(!remove->isEnabled());
    list->setCurrentItem(find("custom.a"));
    QCOMPARE(save->text(),QString("Save")); QVERIFY(remove->isEnabled());
    auto* name=page.findChild<QLineEdit*>("componentName");
    name->setText("Alpha 2"); emit name->editingFinished();
    QVERIFY(page.isDirty());
    save->click();
    QVERIFY(!page.isDirty());
    QCOMPARE(document.customComponents().value("custom.a").name,QString("Alpha 2"));
    QCOMPARE(document.customComponents().size(),3);
    remove->click();
    QCOMPARE(confirmations.size(),1);
    QVERIFY(!document.customComponents().contains("custom.a")); QVERIFY(!find("custom.a"));
    list->setCurrentItem(find("custom.used")); remove->click();
    QVERIFY(document.customComponents().contains("custom.used"));
    QVERIFY(page.findChild<QLabel*>("componentMessage")->text().contains("is used by"));
    QCOMPARE(confirmations.size(),1);
    // A cancelled switch keeps the unsaved draft and the selection.
    name->setText("Changed"); emit name->editingFinished();
    page.askUnsaved=[](const QString&){return QMessageBox::Cancel;};
    list->setCurrentItem(find("instance.x"));
    QCOMPARE(list->currentItem()->data(0,Qt::UserRole).toString(),QString("custom.used"));
    QCOMPARE(name->text(),QString("Changed")); QVERIFY(page.isDirty()); QVERIFY(!page.confirmLeave());
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
    QVERIFY(page.confirmLeave()); QVERIFY(!page.isDirty());
}

void EditorTest::componentHousingFrame()
{
    // Option A (owner decision 2026-11-26): stored housing, LEDs kept inside it, proportional scaling.
    auto fan=catalog().first(); fan.category="Fans"; fan.positions={{0,0},{1,0},{1,1}}; fan.mapping={0,1,2};
    QVERIFY(!fan.toJson().contains("housing"));
    fan.housing=QRectF(-1,-1,3,3);
    const auto restored=ComponentDefinition::fromJson(fan.toJson());
    QCOMPARE(restored.housing,QRectF(-1,-1,3,3));
    QCOMPARE(hardwareBodyBounds(restored),QRectF(-1,-1,3,3));
    for(const auto& bad:{QJsonValue(QJsonArray{0,0,0,1}),QJsonValue(QJsonArray{0,0,1}),QJsonValue("x")}) {
        auto json=fan.toJson(); json["housing"]=bad; QVERIFY_EXCEPTION_THROWN(ComponentDefinition::fromJson(json),std::invalid_argument);
    }
    // Strips keep growing with their LEDs: a stored frame is ignored for them.
    auto strip=fan; strip.category="Strips"; strip.positions={{0,0},{1,0},{2,0}};
    QVERIFY(hardwareBodyBounds(strip)!=strip.housing); QVERIFY(!hardwareHousingFixed(strip));

    ComponentCanvas view; view.resize(640,400); auto draft=ComponentDraft::fromDefinition(fan); view.setDraft(draft);
    connect(&view,&ComponentCanvas::draftEdited,&view,[&](const ComponentDraft& after,const QString&){draft=after;view.setDraft(after);});
    view.show(); QVERIFY(QTest::qWaitForWindowExposed(&view)); view.fit(); view.zoomBy(1.0/view.zoom());
    SnapGrid{false,10}.save();
    const auto drag=[&](QPointF from,QPointF to,Qt::KeyboardModifiers modifiers) {
        const auto a=view.mapFromScene(from*ComponentCanvas::unit),b=view.mapFromScene(to*ComponentCanvas::unit);
        QTest::mousePress(view.viewport(),Qt::LeftButton,modifiers,a); QTest::mouseMove(view.viewport(),b);
        QTest::mouseRelease(view.viewport(),Qt::LeftButton,modifiers,b);
    };
    // Strict: dragging LED 2 far right stops at the housing edge (x = 2).
    drag({1,1},{5,1},Qt::NoModifier);
    QVERIFY(qAbs(draft.positions[2].x()-2)<1e-6); QVERIFY(qAbs(draft.positions[2].y()-1)<.1);
    // Alt places it freely.
    drag({2,1},{4,1},Qt::AltModifier);
    QVERIFY(draft.positions[2].x()>3.5);
    // Scale handle at the bottom-right corner: proportional, the larger change wins.
    drag({2,2},{3,2.5},Qt::NoModifier);
    QCOMPARE(draft.housing.topLeft(),QPointF(-1,-1));
    QVERIFY(qAbs(draft.housing.width()-draft.housing.height())<1e-6); QVERIFY(qAbs(draft.housing.width()-4)<.05);
    // Move handle at the top-left corner shifts the frame without resizing it.
    const auto size=draft.housing.size();
    drag(draft.housing.topLeft(),draft.housing.topLeft()+QPointF(1,0),Qt::NoModifier);
    QCOMPARE(draft.housing.size(),size); QVERIFY(qAbs(draft.housing.left()-0)<.05);
}

void EditorTest::glacierOneProduct()
{
    // Owner hardware test 2026-11-26: 8 addresses; three fan rings share 1-6, the pump ring uses 1-8.
    auto parts=shippedCatalog(); auto copy=parts.first(); copy.id="instance.glacier"; parts.insert(copy.id,copy);
    const auto& products=parts;
    QVERIFY(products.contains("phanteks.glacier-one-360m25g2"));
    const auto aio=products.value("phanteks.glacier-one-360m25g2");
    QCOMPARE(aio.addresses(),8); QCOMPARE(aio.positions.size(),26); QCOMPARE(aio.category,QString("AiO"));
    for(int fan=0;fan<3;++fan) for(int i=0;i<6;++i) QCOMPARE(aio.mapping[fan*6+i],i);
    for(int i=0;i<8;++i) QCOMPARE(aio.mapping[18+i],i);
    // Address 1 at 3 o'clock, address 2 counterclockwise above it (screen y grows downwards).
    QVERIFY(aio.positions[0].x()>1.5 && qAbs(aio.positions[0].y()-1.5)<1e-3); QVERIFY(aio.positions[1].y()<1.5);
    // Owner report 2026-11-30: the points sat beside the fans and the pump of the photo. The housing frame has the
    // photo's shape, so every view draws it there, the pump points lie on its light frame and the
    // fan points just inside the light rings (on them, LED 1 and the next fan's LED 4 would touch and shrink all markers).
    const auto photo=hardwarePreviewPhoto(aio).toImage(); QVERIFY(aio.housing.isValid());
    QVERIFY(qAbs(aio.housing.width()/aio.housing.height()-double(photo.width())/photo.height())<.01);
    for(int row=0;row<26;++row) { const auto point=aio.positions[row];
        QVERIFY(aio.housing.contains(point)); if(row<18) continue;
        const auto at=QPointF((point.x()-aio.housing.x())/aio.housing.width()*photo.width(),(point.y()-aio.housing.y())/aio.housing.height()*photo.height()).toPoint();
        int lit=0; for(int y=-8;y<=8;++y) for(int x=-8;x<=8;++x) if(photo.rect().contains(at+QPoint(x,y))) { const auto c=photo.pixelColor(at+QPoint(x,y)); if(c.alpha()>200 && c.hsvSaturation()>120 && c.value()>150) ++lit; }
        QVERIFY2(lit>20,qPrintable(QString("point %1,%2").arg(point.x()).arg(point.y())));
    }
    { LightingDocument document(shippedCatalog()); document.addComponent(aio.id); LightingCanvas canvas(document,LightingCanvas::Context::Layout);
      canvas.resize(900,640); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas)); canvas.fitToView(); QVERIFY(canvas.grab().save(artifactDirectory()+"/glacier-layout.png")); }
    QVERIFY2(hardwarePreviewLedRadius(aio,{1,1})>3,qPrintable(QString::number(hardwarePreviewLedRadius(aio,{1,1}))));
    HardwarePicker picker(parts,{},{});
    auto* list=picker.findChild<QListWidget*>("hardwareProducts");
    for(int row=0;row<list->count();++row) QVERIFY(!list->item(row)->data(Qt::UserRole).toString().startsWith("instance."));
}

void EditorTest::componentEditorBuiltInReadOnly()
{
    // Owner review 2026-11-26: built-ins looked editable, the LEDs field kept another part's count, and
    // L-Shape then replaced a 16-LED strip with one LED.
    QTemporaryDir folder; QVERIFY(folder.isValid());
    LightingDocument document(catalog(),nullptr,{},folder.filePath("components"));
    auto single=catalog().first(); single.id="custom.single"; single.name="Single";
    single.positions={QPointF(0,0)}; single.mapping={0}; document.registerComponent(single);
    ComponentEditorPage page(document,document.installedCatalog());
    page.resize(1400,800); page.openLibrary("custom.single"); page.show(); QVERIFY(QTest::qWaitForWindowExposed(&page));
    auto* list=page.findChild<QTreeWidget*>("componentList"); auto* count=page.findChild<QSpinBox*>("componentShapeCount");
    const auto find=[list](const QString& id)->QTreeWidgetItem* {
        for(QTreeWidgetItemIterator it(list);*it;++it) if((*it)->data(0,Qt::UserRole).toString()==id) return *it;
        return nullptr;
    };
    QCOMPARE(count->value(),1);
    list->setCurrentItem(find("test.strip"));
    const auto builtIn=page.draft(); QVERIFY(builtIn.positions.size()>1);
    QCOMPARE(count->value(),int(builtIn.positions.size()));
    for(const auto* name:{"componentName","componentShapeLShape","componentShapeCount","componentMirrorH","componentRotate","componentToolWire","componentDeleteLeds"})
        QVERIFY2(!page.findChild<QWidget*>(name)->isEnabled(),name);
    auto* canvas=page.findChild<ComponentCanvas*>("componentCanvas");
    QTest::mouseClick(canvas->viewport(),Qt::LeftButton,Qt::NoModifier,QPoint(8,8));
    QVERIFY(page.draft()==builtIn); QVERIFY(!page.isDirty());
    auto* save=page.findChild<QPushButton*>("componentSave"); QCOMPARE(save->text(),QString("Make a copy"));
    save->click();
    QCOMPARE(save->text(),QString("Save")); QVERIFY(page.findChild<QWidget*>("componentShapeLShape")->isEnabled());
    QVERIFY(page.draft().id!=QString("test.strip")); QVERIFY(document.customComponents().contains(page.draft().id));
    // The same count arranges the existing LEDs and keeps their wiring; it no longer replaces them.
    const auto before=page.draft();
    page.findChild<QPushButton*>("componentShapeLShape")->click();
    QCOMPARE(page.draft().positions.size(),before.positions.size()); QCOMPARE(page.draft().mapping,before.mapping);
    QVERIFY(page.draft().positions!=before.positions);
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
}

void EditorTest::typedCountStaysWithItsPart()
{
    // CodeRabbit PR #10: a count typed for part A kept the field from following part B, so a shape click
    // after a canvas edit replaced B's LEDs and wiring with A's leftover count.
    QTemporaryDir folder; QVERIFY(folder.isValid());
    LightingDocument document(catalog(),nullptr,{},folder.filePath("components"));
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha"; document.registerComponent(a);
    auto b=catalog().first(); b.id="custom.b"; b.name="Beta"; document.registerComponent(b);
    ComponentEditorPage page(document,document.installedCatalog());
    page.resize(1400,800); page.openLibrary("custom.a"); page.show(); QVERIFY(QTest::qWaitForWindowExposed(&page));
    auto* list=page.findChild<QTreeWidget*>("componentList"); auto* count=page.findChild<QSpinBox*>("componentShapeCount");
    count->setValue(7);
    // Selecting rebuilds the list and deletes its items, so find the row first and stop iterating.
    QTreeWidgetItem* beta=nullptr;
    for(QTreeWidgetItemIterator it(list);*it && !beta;++it) if((*it)->data(0,Qt::UserRole).toString()=="custom.b") beta=*it;
    QVERIFY(beta); list->setCurrentItem(beta);
    QCOMPARE(page.draft().id,QString("custom.b"));
    auto* canvas=page.findChild<ComponentCanvas*>("componentCanvas"); canvas->setFocus();
    canvas->selectRows({0}); QTest::keyClick(canvas,Qt::Key_Delete);
    const auto edited=page.draft(); QCOMPARE(edited.positions.size(),b.positions.size()-1);
    QCOMPARE(count->value(),int(edited.positions.size()));
    page.findChild<QPushButton*>("componentShapeLShape")->click();
    QCOMPARE(page.draft().positions.size(),edited.positions.size()); QCOMPARE(page.draft().mapping,edited.mapping);
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
}

void EditorTest::componentEditorPageEditing()
{
    QTemporaryDir folder; QVERIFY(folder.isValid());
    LightingDocument document(catalog(),nullptr,{},folder.filePath("components"));
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha"; document.registerComponent(a);
    ComponentEditorPage page(document,document.installedCatalog());
    page.resize(1400,800); page.openLibrary("custom.a"); page.show();
    QVERIFY(QTest::qWaitForWindowActive(&page));
    auto* canvas=page.findChild<ComponentCanvas*>("componentCanvas"); canvas->setFocus();
    const auto key=[&](Qt::Key k,Qt::KeyboardModifiers m=Qt::NoModifier){QTest::keyClick(canvas,k,m);};
    QCOMPARE(page.draft().positions.size(),3);
    page.findChild<QSpinBox*>("componentShapeCount")->setValue(12);
    page.findChild<QPushButton*>("componentShapeRing")->click();
    QCOMPARE(page.draft().positions.size(),12);
    key(Qt::Key_Z,Qt::ControlModifier); QCOMPARE(page.draft().positions.size(),3);
    key(Qt::Key_Y,Qt::ControlModifier); QCOMPARE(page.draft().positions.size(),12);
    const auto ring=page.draft().mapping;
    page.findChild<QPushButton*>("componentPresetClockwise")->click();
    QVERIFY(page.draft().mapping!=ring);
    key(Qt::Key_Z,Qt::ControlModifier); QCOMPARE(page.draft().mapping,ring);
    // The address field mirrors the selection (owner review 2026-11-26).
    auto* addressField=page.findChild<QSpinBox*>("componentAddress"); auto* assignAddress=page.findChild<QPushButton*>("componentAssignAddress");
    canvas->selectRows({}); QVERIFY(!addressField->isEnabled()); QVERIFY(!assignAddress->isEnabled());
    canvas->selectRows({4}); QCOMPARE(addressField->value(),page.draft().mapping[4]+1); QVERIFY(assignAddress->isEnabled());
    canvas->selectRows({0,1});
    QCOMPARE(addressField->value(),0); QCOMPARE(addressField->text(),QString("mixed")); QVERIFY(!assignAddress->isEnabled());
    // Typed like a user: the selection must survive typing, or Assign hits the wrong LEDs (double ring).
    addressField->setFocus(); QTest::keyClick(addressField,Qt::Key_A,Qt::ControlModifier); QTest::keyClicks(addressField,"1");
    QCOMPARE(addressField->value(),1); QVERIFY(assignAddress->isEnabled()); QCOMPARE(canvas->selectedRows(),(QSet<int>{0,1}));
    assignAddress->click();
    QCOMPARE(page.draft().mapping[0],0); QCOMPARE(page.draft().mapping[1],0);
    QCOMPARE(page.findChild<QLabel*>("componentStatusLeds")->text(),QString("12 LEDs · 11 addresses"));
    key(Qt::Key_A,Qt::ControlModifier); key(Qt::Key_Delete);
    QCOMPARE(page.draft().positions.size(),0);
    key(Qt::Key_Z,Qt::ControlModifier); QCOMPARE(page.draft().positions.size(),12);
    canvas->selectRows({0}); const auto first=page.draft().positions[0];
    key(Qt::Key_M); QVERIFY(page.draft().positions[0]==first); // mirroring one point about itself changes nothing
    canvas->selectRows({}); key(Qt::Key_M); QVERIFY(page.draft().positions[0]!=first);
    key(Qt::Key_D); QCOMPARE(page.draft().positions.size(),12); // nothing selected, nothing duplicated
    canvas->selectRows({0}); key(Qt::Key_D); QCOMPARE(page.draft().positions.size(),13);
    key(Qt::Key_W); QVERIFY(page.findChild<QToolButton*>("componentToolWire")->isChecked()); QCOMPARE(canvas->tool(),ComponentCanvas::Tool::Wire);
    key(Qt::Key_Escape); QVERIFY(page.findChild<QToolButton*>("componentToolSelect")->isChecked());
    auto* grid=page.findChild<QToolButton*>("componentGridToggle"); const bool gridOn=grid->isChecked();
    key(Qt::Key_G); QCOMPARE(grid->isChecked(),!gridOn);
    const double zoom=canvas->zoom(); key(Qt::Key_Plus); QVERIFY(canvas->zoom()>zoom);
    QVERIFY(page.findChild<QLabel*>("componentStatusZoom")->text().startsWith("zoom "));
    QVERIFY(!page.findChild<QLabel*>("componentStatusHint")->text().isEmpty());
    page.findChild<QPushButton*>("componentClearAll")->click();
    QCOMPARE(page.draft().positions.size(),0);
    page.findChild<QToolButton*>("componentHelp")->click();
    auto* help=page.findChild<QWidget*>("componentHelpOverlay"); QVERIFY(help); QVERIFY(help->isVisible());
    const auto helpText=help->findChild<QLabel*>()->text();
    for(const auto* shortcut:{"Ctrl+Z","Ctrl+Y","Ctrl+A","Del","Esc","Middle-drag","Right-click"}) QVERIFY2(helpText.contains(shortcut),shortcut);
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
}

void EditorTest::componentEditorPageLayers()
{
    QTemporaryDir folder; QVERIFY(folder.isValid());
    LightingDocument document(catalog(),nullptr,{},folder.filePath("components"));
    auto fan=layeredFan().toDefinition(); fan.id="custom.fan"; document.registerComponent(fan);
    auto single=catalog().first(); single.id="custom.single"; single.name="Single"; document.registerComponent(single);
    ComponentEditorPage page(document,document.installedCatalog());
    page.resize(1400,800); page.openLibrary("custom.fan"); page.show();
    QVERIFY(QTest::qWaitForWindowActive(&page));
    auto* canvas=page.findChild<ComponentCanvas*>("componentCanvas"); canvas->setFocus();
    const auto key=[&](Qt::Key k,Qt::KeyboardModifiers m=Qt::NoModifier){QTest::keyClick(canvas,k,m);};
    auto* label=page.findChild<QLabel*>("componentLayerLabel"); QVERIFY(label);
    auto* back=page.findChild<QToolButton*>("componentLayerBack"); auto* front=page.findChild<QToolButton*>("componentLayerFront");
    auto* view=page.findChild<QToolButton*>("componentLayerView"); QVERIFY(back && front && view);
    QCOMPARE(label->text(),QString("1/2")); QVERIFY(back->isEnabled()); QVERIFY(!front->isEnabled());
    key(Qt::Key_PageUp); QCOMPARE(label->text(),QString("2/2")); QCOMPARE(canvas->activeLayer(),1); QVERIFY(!back->isEnabled());
    key(Qt::Key_PageDown); QCOMPARE(canvas->activeLayer(),0); front->click(); QCOMPARE(canvas->activeLayer(),0);
    back->click(); QCOMPARE(canvas->activeLayer(),1);
    view->click(); QVERIFY(canvas->allLayersVisible()); view->click(); QVERIFY(!canvas->allLayersVisible());
    // Moving LEDs between layers is an edit; changing the visible layer is not.
    canvas->selectRows({12});
    key(Qt::Key_PageUp,Qt::ControlModifier);
    QCOMPARE(page.draft().layers[12],2); QCOMPARE(label->text(),QString("3/3")); QCOMPARE(canvas->activeLayer(),2);
    key(Qt::Key_Z,Qt::ControlModifier); QCOMPARE(page.draft().layers[12],1); QCOMPARE(label->text(),QString("2/2"));
    canvas->setActiveLayer(1); canvas->selectRows({13});
    key(Qt::Key_PageDown,Qt::ControlModifier); QCOMPARE(page.draft().layers[13],0); QCOMPARE(canvas->activeLayer(),0);
    // LAYERS section moves the selection to a chosen (or new) layer.
    canvas->selectRows({0,1});
    auto* target=page.findChild<QSpinBox*>("componentMoveLayer"); QVERIFY(target); QCOMPARE(target->maximum(),3);
    target->setValue(3); page.findChild<QPushButton*>("componentMoveLayerApply")->click();
    QCOMPARE(page.draft().layers[0],2); QCOMPARE(page.draft().layers[1],2); QCOMPARE(label->text(),QString("3/3"));
    // Deleting every LED of the active layer clamps the view to an existing layer.
    canvas->selectRows({0,1}); key(Qt::Key_Delete);
    QCOMPARE(page.draft().layerCount(),2); QCOMPARE(label->text(),QString("2/2")); QCOMPARE(canvas->activeLayer(),1);
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
    page.openLibrary("custom.single");
    QCOMPARE(label->text(),QString("1/1")); QVERIFY(!back->isEnabled()); QVERIFY(!front->isEnabled()); QVERIFY(!view->isEnabled());
    QCOMPARE(canvas->activeLayer(),0);
    page.findChild<QToolButton*>("componentHelp")->click();
    const auto helpText=page.findChild<QWidget*>("componentHelpOverlay")->findChild<QLabel*>()->text();
    for(const auto* shortcut:{"PgUp","PgDn","Ctrl+PgUp","Ctrl+PgDn"}) QVERIFY2(helpText.contains(shortcut),shortcut);
    // Wire mode tells how to reach LEDs behind the active layer.
    page.openLibrary("custom.fan"); canvas->setFocus(); key(Qt::Key_W);
    QVERIFY(page.findChild<QLabel*>("componentStatusHint")->text().contains("PgUp"));
    key(Qt::Key_Escape);
    // Saving drops empty layers in the open draft too.
    canvas->setActiveLayer(0); canvas->selectRows({0}); target->setValue(3); page.findChild<QPushButton*>("componentMoveLayerApply")->click();
    canvas->setActiveLayer(1); {QSet<int> back; for(int row=12;row<24;++row) back.insert(row); canvas->selectRows(back);}
    target->setValue(1); page.findChild<QPushButton*>("componentMoveLayerApply")->click();
    QCOMPARE(page.draft().layerCount(),3); // layer 2 is empty now
    page.findChild<QPushButton*>("componentSave")->click();
    QCOMPARE(page.draft().layerCount(),2); QCOMPARE(page.draft().layers[0],1); QVERIFY(!page.isDirty());
    QCOMPARE(label->text().section('/',1),QString("2"));
    // Review Focus 5: arrangement-only placements keep layer moves on Apply (library-backed document).
    const auto placement=document.addComponent("custom.fan");
    page.openInstance(placement,true); canvas->setFocus();
    for(auto* item:canvas->scene()->items()) QVERIFY(item->toolTip()!="Scale the housing (keeps its proportions)"); // CodeRabbit PR #10 #34
    canvas->setActiveLayer(0); canvas->selectRows({1});
    key(Qt::Key_PageUp,Qt::ControlModifier); QCOMPARE(page.draft().layers[1],1);
    page.findChild<QPushButton*>("componentSave")->click();
    QString placed; for(const auto& item:document.state().placements) if(item.id==placement) placed=item.componentId;
    QCOMPARE(document.catalog().value(placed).layers.value(1),1);
}

void EditorTest::componentEditorInstanceMode()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    window.resize(1400,900); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* pages=window.findChild<QStackedWidget*>("applicationPages");
    auto* open=window.findChild<QPushButton*>("openComponentEditor"); QVERIFY(open);
    QCOMPARE(open->text(),QString("Component Editor"));
    open->click();
    auto* page=window.findChild<ComponentEditorPage*>("componentEditorPage"); QVERIFY(page);
    QCOMPARE(pages->currentWidget(),page);
    QVERIFY(page->findChild<QTreeWidget*>("componentList")->isVisible());
    page->findChild<QPushButton*>("componentBack")->click();
    QVERIFY(pages->currentWidget()!=page);
    // Instance mode: editing a placed component applies a variant to that placement only.
    const auto id=window.document().addComponent("test.strip");
    auto* layout=window.findChild<LightingCanvas*>("layoutCanvas");
    window.findChild<QTabWidget*>("lightingViews")->setCurrentIndex(0);
    auto* navigatorDock=window.findChild<QDockWidget*>("layersDock"); auto* inspectorDock=window.findChild<QDockWidget*>("propertiesDock");
    auto* drawingTools=window.findChild<QToolBar*>("effectTools");
    QVERIFY(navigatorDock->isVisible() && inspectorDock->isVisible() && drawingTools->isVisible());
    layout->select(id);
    window.findChild<QPushButton*>("editLayoutLeds")->click();
    QCOMPARE(pages->currentWidget(),page);
    QVERIFY(!page->findChild<QTreeWidget*>("componentList")->isVisible());
    // The editor takes the full window whatever area opened it (owner review 2026-11-26), and no area
    // reads as current while it is open (it showed Devices when opened from Layout).
    QVERIFY(!window.findChild<QAction*>("workspaceHardware")->isChecked());
    QVERIFY(!window.findChild<QAction*>("workspaceLayout")->isChecked());
    QVERIFY(!navigatorDock->isVisible()); QVERIFY(!inspectorDock->isVisible()); QVERIFY(!drawingTools->isVisible());
    QVERIFY(!window.findChild<QToolBar*>("drawingOptions")->isVisible());
    {   // Full window and a properties column that fits its content: no sideways scrolling.
        QCoreApplication::processEvents(); QCOMPARE(page->width(),window.width());
        auto* properties=page->findChild<QScrollArea*>("componentProperties");
        QVERIFY(!properties->horizontalScrollBar()->isVisible());
        QVERIFY2(properties->widget()->width()<=properties->viewport()->width(),"properties content is clipped");
    }
    page->findChild<QPushButton*>("componentBack")->click();
    QVERIFY(navigatorDock->isVisible() && inspectorDock->isVisible() && drawingTools->isVisible()); // choices kept
    window.findChild<QPushButton*>("editLayoutLeds")->click(); QCOMPARE(pages->currentWidget(),page);
    {   // The help overlay is opaque over the canvas (it was unreadable, owner review 2026-11-26).
        page->findChild<QToolButton*>("componentHelp")->click();
        auto* help=page->findChild<QWidget*>("componentHelpOverlay"); QVERIFY(help->isVisible());
        const auto pixel=help->grab().toImage().pixelColor(10,help->height()-10);
        QCOMPARE(pixel.name(),studioThemeColor("@panel").name());
        page->findChild<QToolButton*>("componentHelp")->click(); QVERIFY(!help->isVisible());
    }
    // Moving the mouse must not resize the status labels: a wider "grid" text squeezed the
    // word-wrapped message onto two lines and the whole canvas jumped (owner report R38).
    {
        auto* pageCanvas=page->findChild<ComponentCanvas*>("componentCanvas");
        auto* grid=page->findChild<QLabel*>("componentStatusGrid"); auto* zoom=page->findChild<QLabel*>("componentStatusZoom");
        emit pageCanvas->cursorMoved(QPointF(1.9,0.7)); emit pageCanvas->zoomChanged(8.14); QCoreApplication::processEvents();
        const auto gridWidth=grid->width(), zoomWidth=zoom->width();
        emit pageCanvas->cursorMoved(QPointF(-123.4,-567.8)); emit pageCanvas->zoomChanged(12.5); QCoreApplication::processEvents();
        QCOMPARE(grid->width(),gridWidth); QCOMPARE(zoom->width(),zoomWidth);
    }
    auto* apply=page->findChild<QPushButton*>("componentSave");
    QCOMPARE(apply->text(),QString("Apply"));
    QVERIFY(page->findChild<QPushButton*>("componentShapeRing")->isEnabled());
    page->findChild<QToolButton*>("componentRotate")->click(); QVERIFY(page->isDirty());
    apply->click();
    const auto placed=window.document().state().placements.first();
    QVERIFY(placed.componentId!="test.strip");
    QCOMPARE(window.document().catalog().value(placed.componentId).mapping,catalog().first().mapping);
    QVERIFY(!page->isDirty());
    // Inside the main window the page's keys win over menu shortcuts (Undo, Redo, Select all, Delete).
    {
        auto* pageCanvas=page->findChild<ComponentCanvas*>("componentCanvas");
        window.activateWindow(); QVERIFY(QTest::qWaitForWindowActive(&window)); pageCanvas->setFocus();
        const auto historyIndex=window.document().history()->index();
        page->findChild<QToolButton*>("componentRotate")->click(); QVERIFY(page->isDirty());
        QTest::keyClick(pageCanvas,Qt::Key_Z,Qt::ControlModifier);
        QVERIFY(!page->isDirty()); QCOMPARE(window.document().history()->index(),historyIndex);
        QTest::keyClick(pageCanvas,Qt::Key_Y,Qt::ControlModifier); QVERIFY(page->isDirty());
        QTest::keyClick(pageCanvas,Qt::Key_Z,Qt::ControlModifier); QVERIFY(!page->isDirty());
        QTest::keyClick(pageCanvas,Qt::Key_A,Qt::ControlModifier);
        QCOMPARE(pageCanvas->selectedRows().size(),int(page->draft().positions.size()));
        QTest::keyClick(pageCanvas,Qt::Key_Delete); QVERIFY(page->draft().positions.isEmpty());
        QTest::keyClick(pageCanvas,Qt::Key_Z,Qt::ControlModifier); QVERIFY(!page->isDirty());
        QCOMPARE(window.document().history()->index(),historyIndex);
    }
    // Review Focus 5: leaving through the workspace navigation asks about unsaved edits first.
    page->findChild<QToolButton*>("componentRotate")->click(); QVERIFY(page->isDirty());
    page->askUnsaved=[](const QString&){return QMessageBox::Cancel;};
    window.findChild<QAction*>("workspaceEffects")->trigger(); QCOMPARE(pages->currentWidget(),page);
    window.findChild<QAction*>("workspaceHardware")->trigger(); QCOMPARE(pages->currentWidget(),page);
    page->askUnsaved=[](const QString&){return QMessageBox::Discard;};
    window.findChild<QAction*>("workspaceEffects")->trigger(); QVERIFY(pages->currentWidget()!=page);
    // Review Focus 3: protocol slots lock count and wiring; Apply keeps mapping and reserved slots.
    const auto vulcan=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.Roccat Vulcan 100_120 Aimo.2b8d3549.json");
    window.document().defineComponent(vulcan);
    const auto keyboard=window.document().addComponent(vulcan.id);
    layout->select(keyboard);
    window.findChild<QPushButton*>("editLayoutLeds")->click();
    QCOMPARE(pages->currentWidget(),page);
    for(const auto* name:{"componentShapeCount","componentAssignAddress","componentClearAll","componentToolWire","componentDeleteLeds","componentDuplicate"})
        QVERIFY2(!page->findChild<QWidget*>(name)->isEnabled(),name);
    // Shapes rearrange locked parts; the count field shows the real LED count (owner request 2026-11-26).
    QVERIFY(page->findChild<QPushButton*>("componentShapeRing")->isEnabled());
    QCOMPARE(page->findChild<QSpinBox*>("componentShapeCount")->value(),int(page->draft().positions.size()));
    page->findChild<QToolButton*>("componentMirrorH")->click(); QVERIFY(page->isDirty());
    apply->click();
    QString keyboardId;
    for(const auto& placement:window.document().state().placements) if(placement.id==keyboard) keyboardId=placement.componentId;
    QVERIFY(keyboardId!=vulcan.id);
    QCOMPARE(window.document().catalog().value(keyboardId).mapping,vulcan.mapping);
    QCOMPARE(window.document().catalog().value(keyboardId).nonPhysicalSlots,vulcan.nonPhysicalSlots);
    // Fixed connectors only allow arranging the existing LEDs.
    page->openInstance(id,true);
    {
        const auto before=page->draft();
        page->findChild<QPushButton*>("componentShapeRing")->click();
        QCOMPARE(page->draft().positions.size(),before.positions.size()); QCOMPARE(page->draft().mapping,before.mapping);
        QVERIFY(page->draft().positions!=before.positions); QVERIFY(page->isDirty());
        // The window's Undo/Redo act on the open draft, not on the project (owner review 2026-11-26).
        QCOMPARE(pages->currentWidget(),page);
        auto* history=window.document().history(); const int index=history->index(); const auto shaped=page->draft();
        window.findChild<QAction*>("editUndo")->trigger();
        QVERIFY(page->draft()==before); QCOMPARE(history->index(),index);
        window.findChild<QAction*>("editRedo")->trigger(); QVERIFY(page->draft()==shaped);
    }
    QVERIFY(page->findChild<QToolButton*>("componentRotate")->isEnabled());
    QVERIFY(!window.findChild<QWidget*>("customComponentLibrary"));
    QVERIFY(!window.findChild<QWidget*>("componentLab"));
    QCoreApplication::processEvents(); // grab after the main window relayout, or hidden docks still leave gaps
    QVERIFY(window.grab().save(artifactDirectory()+"/component-editor-instance.png"));
    page->askUnsaved=[](const QString&){return QMessageBox::Discard;};
    window.document().history()->setClean();
}

void EditorTest::componentAuthoring()
{
    LightingDocument document(catalog());
    auto definition = catalog().first(); definition.id = "custom.strip"; definition.name = "Custom strip";
    document.defineComponent(definition);
    const auto placement = document.addComponent(definition.id);
    auto changed = definition; changed.positions[1] = {4, 2}; changed.mapping = {0, 2, 1};
    document.defineComponent(changed, true);
    QCOMPARE(document.componentPoints(document.state().placements[0])[1], QPointF(160, 120));
    document.history()->undo(); QCOMPARE(document.catalog()[definition.id].positions[1], QPointF(1, 0));
    document.history()->redo();
    const int before = document.history()->index();
    QVERIFY_EXCEPTION_THROWN(document.defineComponent(definition), std::invalid_argument);
    auto invalid = changed; invalid.mapping = {0, 0, 2};
    QVERIFY_EXCEPTION_THROWN(document.defineComponent(invalid, true), std::invalid_argument);
    QCOMPARE(document.history()->index(), before);
    QTemporaryDir directory;
    const auto file = directory.filePath("portable.lighting.json"); document.save(file);
    LightingDocument loaded({}); loaded.load(file);
    QCOMPARE(loaded.catalog()[definition.id].positions, changed.positions);
    QCOMPARE(loaded.state().placements[0].id, placement);
    auto installed = catalog(); installed[definition.id] = definition;
    LightingDocument differentInstallation(installed); differentInstallation.load(file);
    QCOMPARE(differentInstallation.catalog()[definition.id].positions, changed.positions);

    const auto importedFile = directory.filePath("component.json");
    QFile input(importedFile); QVERIFY(input.open(QIODevice::WriteOnly));
    auto imported = definition; imported.id = "imported.strip";
    input.write(QJsonDocument(imported.toJson()).toJson()); input.close();
    loaded.importComponent(importedFile); QVERIFY(QFile::remove(importedFile));
    QVERIFY(loaded.catalog().contains(imported.id));
    loaded.history()->undo(); QVERIFY(!loaded.catalog().contains(imported.id));
    loaded.history()->redo(); QVERIFY(loaded.catalog().contains(imported.id));
    loaded.save(file); LightingDocument roundTrip({}); roundTrip.load(file);
    QVERIFY(roundTrip.catalog().contains(imported.id));
    QVERIFY_EXCEPTION_THROWN(loaded.importComponent(importedFile), std::invalid_argument);
    QFile project(file); QVERIFY(project.open(QIODevice::ReadOnly));
    auto root = QJsonDocument::fromJson(project.readAll()).object(); project.close();
    auto components = root.value("components").toArray(); components.append(components[0]);
    root.insert("components", components);
    QVERIFY(project.open(QIODevice::WriteOnly)); project.write(QJsonDocument(root).toJson()); project.close();
    const auto history = loaded.history()->index();
    QVERIFY_EXCEPTION_THROWN(loaded.load(file), std::invalid_argument);
    QCOMPARE(loaded.history()->index(), history); QVERIFY(loaded.catalog().contains(imported.id));

    // Schema 6 projects still resolve their definitions from the original installed catalog.
    root.remove("components"); root.remove("assignments"); root.insert("schemaVersion", 6); root.insert("placements", QJsonArray{});
    QVERIFY(project.open(QIODevice::WriteOnly)); project.write(QJsonDocument(root).toJson()); project.close();
    loaded.load(file); QVERIFY(loaded.catalog().isEmpty());
}

void EditorTest::keyboardLedPresentation()
{
    const auto definition=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.Roccat Vulcan 100_120 Aimo.2b8d3549.json");
    QCOMPARE(definition.nonPhysicalSlots.size(),39); QVERIFY(!definition.nonPhysicalSlots.contains(0));
    auto legacy=definition.toJson(); legacy.remove("nonPhysicalSlots");
    QCOMPARE(ComponentDefinition::fromJson(legacy).nonPhysicalSlots,definition.nonPhysicalSlots);
    ComponentCanvas view; view.resize(1000,620); view.setDraft(ComponentDraft::fromDefinition(definition)); view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view)); view.fit(); QCoreApplication::processEvents();
    QVector<QGraphicsEllipseItem*> dots;
    for (auto* item:view.scene()->items()) if (item->type()==QGraphicsEllipseItem::Type) {
        auto* dot=static_cast<QGraphicsEllipseItem*>(item); dots.append(dot);
        QCOMPARE(dot->childItems().size(),1);
        auto* text=dot->childItems().first();
        QVERIFY(QLineF(text->mapRectToParent(text->boundingRect()).center(),QPointF()).length()<.001);
        QVERIFY(dot->rect().contains(text->mapRectToParent(text->boundingRect())));
    }
    QCOMPARE(dots.size(),105);
    for(int i=0;i<dots.size();++i) for(int j=i+1;j<dots.size();++j)
        QVERIFY(!dots[i]->deviceTransform(view.viewportTransform()).mapRect(dots[i]->boundingRect()).intersects(
            dots[j]->deviceTransform(view.viewportTransform()).mapRect(dots[j]->boundingRect())));
    QCOMPARE(view.draft().positions,definition.positions);
    QVERIFY(view.grab().save(artifactDirectory()+"/vulcan-led-arrangement.png"));
    auto fan=catalog().first(); fan.positions.clear();fan.mapping.clear();
    for(int i=0;i<6;++i) {
        const double angle=i*2*3.141592653589793/6;
        fan.positions.append({std::sin(angle),std::cos(angle)});fan.mapping.append(i);
    }
    // Almost equal axis values in circular layouts must not shrink all markers to subpixels.
    fan.positions[2].rx()+=.000001;
    ComponentCanvas fanView; fanView.resize(640,420); fanView.setDraft(ComponentDraft::fromDefinition(fan)); fanView.show();
    QVERIFY(QTest::qWaitForWindowExposed(&fanView)); fanView.fit(); QCoreApplication::processEvents();
    int visible=0;
    for(auto* item:fanView.scene()->items())if(item->type()==QGraphicsEllipseItem::Type) {
        const auto rect=item->deviceTransform(fanView.viewportTransform()).mapRect(item->boundingRect());
        QVERIFY(rect.width()>=24);QVERIFY(rect.width()<=28);++visible;
    }
    QCOMPARE(visible,6);
    QVERIFY(fanView.grab().save(artifactDirectory()+"/fan-led-arrangement.png"));
}

void EditorTest::componentEditor()
{
    // Documentation screenshots; behavior is covered by componentDraft/Canvas/EditorPage tests.
    QTemporaryDir folder; QVERIFY(folder.isValid());
    LightingDocument document(catalog(),nullptr,{},folder.filePath("components"));
    auto fan=catalog().first(); fan.id="custom.fan"; fan.name="My fan"; document.registerComponent(fan);
    ComponentEditorPage page(document,document.installedCatalog());
    page.resize(1500,860); page.openLibrary("custom.fan"); page.show(); QVERIFY(QTest::qWaitForWindowExposed(&page));
    page.findChild<QSpinBox*>("componentShapeCount")->setValue(12);
    page.findChild<QPushButton*>("componentShapeRing")->click();
    QCOMPARE(page.draft().positions.size(),12);
    QVERIFY(page.grab().save(artifactDirectory()+"/component-editor.png"));
    page.findChild<QToolButton*>("componentToolWire")->click();
    QVERIFY(page.grab().save(artifactDirectory()+"/component-editor-wiring.png"));
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
}

void EditorTest::placementTransforms()
{
    LightingDocument document(catalog());
    const auto id = document.addComponent("test.strip");
    document.edit("Transform", [](LightingState& state) {
        auto& placement = state.placements[0];
        placement.origin = {100, 100}; placement.scale = {2, 0.5}; placement.rotation = 90;
    });
    auto points = document.componentPoints(document.state().placements[0]);
    QVERIFY(QLineF(points[1], QPointF(100, 140)).length() < 0.001);
    QImage frame(LightingDocument::canvasSize(), QImage::Format_RGB32); frame.fill(Qt::black);
    frame.setPixelColor(100, 140, Qt::red);
    QCOMPARE(document.sampleComponents(frame)[id][1], QColor(Qt::red));
    QTemporaryDir directory;
    const auto file = directory.filePath("transform.lighting.json"); document.save(file);
    LightingDocument loaded(catalog()); loaded.load(file);
    QCOMPARE(loaded.state().placements[0].scale, QSizeF(2, 0.5));
    QCOMPARE(loaded.state().placements[0].rotation, 90.0);
    const auto index = document.history()->index();
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid scale", [](LightingState& state) {
        state.placements[0].scale.setWidth(0);
    }), std::invalid_argument);
    QCOMPARE(document.history()->index(), index);
    document.history()->undo();
    QCOMPARE(document.state().placements[0].scale, QSizeF(1, 1));
    document.history()->redo();
    QCOMPARE(document.state().placements[0].scale, QSizeF(2, 0.5));

    QFile input(file); QVERIFY(input.open(QIODevice::ReadOnly));
    auto root = QJsonDocument::fromJson(input.readAll()).object(); input.close();
    root.remove("components"); root.remove("assignments");
    auto placements = root.value("placements").toArray();
    auto placement = placements[0].toObject();
    for (int version = 1; version <= 5; ++version) {
        root.insert("schemaVersion", version);
        QVERIFY(input.open(QIODevice::WriteOnly)); input.write(QJsonDocument(root).toJson()); input.close();
        QVERIFY_EXCEPTION_THROWN(loaded.load(file), std::invalid_argument);
    }
    placement.remove("locked");placement.remove("scaleX"); placement.remove("scaleY"); placement.remove("rotation");
    placements[0] = placement; root.insert("placements", placements);
    // Empty layers keep this geometry-only fixture valid for every legacy schema.
    for (int version = 1; version <= 5; ++version) {
        root.insert("schemaVersion", version);
        QVERIFY(input.open(QIODevice::WriteOnly)); input.write(QJsonDocument(root).toJson()); input.close();
        loaded.load(file);
        QCOMPARE(loaded.state().placements[0].scale, QSizeF(1, 1));
        QCOMPARE(loaded.state().placements[0].rotation, 0.0);
    }
    LightingWindow window(catalog(), [] { return QVector<ProfileCandidate>{}; });
    const auto selected = window.document().addComponent("test.strip");
    auto* canvas = window.findChild<LightingCanvas*>("layoutCanvas"); canvas->select(selected);
    auto* scale = window.findChild<QDoubleSpinBox*>("placement2");
    QVERIFY(scale->isEnabled()); scale->setValue(150);
    QCOMPARE(window.document().state().placements[0].scale.width(), 1.5);
    window.document().history()->undo(); QCOMPARE(scale->value(), 100.0);
    canvas->select({}); QVERIFY(!scale->isEnabled());
}

void EditorTest::componentSampling()
{
    LightingDocument document(catalog());
    const auto first = document.addComponent("test.strip");
    const auto second = document.addComponent("test.strip");
    document.edit("Position components", [](LightingState& state) {
        state.placements[0].origin = {40.5, 30};
        state.placements[1].origin = {20, 30};
    });
    QImage frame(LightingDocument::canvasSize(), QImage::Format_ARGB32);
    frame.fill(Qt::transparent);
    frame.setPixelColor(40, 30, QColor(200, 100, 50, 128));
    frame.setPixelColor(60, 30, Qt::green);
    frame.setPixelColor(80, 30, Qt::blue);
    const auto sampled = document.sampleComponents(frame);
    QCOMPARE(sampled.size(), 2);
    QCOMPARE(sampled[first][0], QColor(Qt::blue));
    QCOMPARE(sampled[first][1], QColor(Qt::green));
    QCOMPARE(sampled[first][2], QColor(100, 50, 25));
    QCOMPARE(sampled[second][2], QColor(Qt::black));
    QCOMPARE(sampled[second][1], QColor(100, 50, 25));
    QCOMPARE(document.componentPoints(document.state().placements[0])[1], QPointF(60.5, 30));
    QVERIFY_EXCEPTION_THROWN(document.sampleComponents(QImage()), std::invalid_argument);
    auto invalidCatalog = catalog(); invalidCatalog["test.strip"].mapping = {0, 0, 2};
    LightingDocument invalid(invalidCatalog); invalid.addComponent("test.strip");
    QVERIFY_EXCEPTION_THROWN(invalid.sampleComponents(frame), std::invalid_argument);
    invalidCatalog["test.strip"].mapping = {0};
    LightingDocument mismatched(invalidCatalog); mismatched.addComponent("test.strip");
    QVERIFY_EXCEPTION_THROWN(mismatched.sampleComponents(frame), std::invalid_argument);
    document.edit("Off canvas", [](LightingState& state) {
        state.placements[0].origin = {640, 400};
        state.placements[1].origin = {1e100, -1e100};
    });
    for (const auto& colors : document.sampleComponents(frame))
        for (const auto& color : colors) QCOMPARE(color, QColor(Qt::black));
    document.history()->undo();
    QCOMPARE(document.sampleComponents(frame)[first], sampled[first]);
}

void EditorTest::rgbaAndMask()
{
    LightingState state;
    QCOMPARE(LightingDocument::render(state).pixelColor(10, 10).alpha(), 0);
    auto red = layer(QColor(255, 0, 0, 128));
    red.transparency = 50;
    red.mask.fill(128);
    state.layers = {red};
    auto pixel = LightingDocument::render(state).pixelColor(10, 10);
    QVERIFY(std::abs(pixel.alpha() - 32) <= 1);
    QCOMPARE(pixel.red(), 255);
    state.layers[0].mask.fill(0);
    QCOMPARE(LightingDocument::render(state).pixelColor(10, 10).alpha(), 0);
    state.layers[0].maskEnabled = false;
    QVERIFY(std::abs(LightingDocument::render(state).pixelColor(10, 10).alpha() - 64) <= 1);
    state.layers[0].visible = false;
    QCOMPARE(LightingDocument::render(state).pixelColor(10, 10).alpha(), 0);
}

void EditorTest::blending()
{
    const QVector<LayerBlend> modes{LayerBlend::Normal, LayerBlend::Multiply, LayerBlend::Screen, LayerBlend::Overlay};
    const QVector<int> expected{128, 64, 192, 128};
    for (int i = 0; i < modes.size(); ++i) {
        auto gray = layer(QColor(128, 128, 128)); gray.blend = modes[i];
        LightingState state; state.layers = {gray};
        // Transparent backdrop must not turn Multiply into opaque black.
        QCOMPARE(LightingDocument::render(state).pixelColor(5, 5), gray.color);
        state.layers = {layer(QColor(128, 128, 128)), gray};
        QVERIFY(std::abs(LightingDocument::render(state).pixelColor(5, 5).red() - expected[i]) <= 1);
    }
    const QVector<QColor> asymmetric{QColor(192,96,32),QColor(48,60,28),QColor(208,196,228),QColor(96,137,201)};
    for(int i=0;i<modes.size();++i) {
        auto top=layer(QColor(192,96,32)); top.blend=modes[i];
        LightingState pair; pair.layers={layer(QColor(64,160,224)),top};
        const auto pixel=LightingDocument::render(pair).pixelColor(10,10);
        for(int channel=0;channel<3;++channel) {
            const auto channelValue=[channel](QColor color) { return channel==0 ? color.red() : channel==1 ? color.green() : color.blue(); };
            QVERIFY(std::abs(channelValue(pixel)-channelValue(asymmetric[i]))<=1);
        }
        pair.layers[1].transparency=50; pair.layers[1].mask.fill(128);
        const auto partial=LightingDocument::render(pair).pixelColor(10,10);
        QVERIFY(std::abs(partial.red()-qRound(64*.75+asymmetric[i].red()*.25))<=2);
    }
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    addEffect(window,EffectKind::StaticColor); addEffect(window,EffectKind::StaticColor);
    window.document().edit("Distinct blend colors",[](auto& state) { state.layers[0].color=QColor(64,160,224); state.layers[1].color=QColor(192,96,32); });
    auto* selector=window.findChild<QComboBox*>("layerBlendMode"); QVERIFY(selector);
    for(int i=0;i<modes.size();++i) {
        selector->setCurrentIndex(i); QCOMPARE(window.document().state().layers[1].blend,modes[i]);
        const auto pixel=window.document().render().pixelColor(10,10);
        QVERIFY(std::abs(pixel.red()-asymmetric[i].red())<=1);
    }
    window.document().history()->setClean();
    LightingState state; state.layers = {layer(Qt::blue), layer(Qt::red)};
    QCOMPARE(LightingDocument::render(state).pixelColor(5, 5), QColor(Qt::red));
    state.layers[1].mask.fill(128);
    const auto mixed = LightingDocument::render(state).pixelColor(5, 5);
    QVERIFY(std::abs(mixed.red() - 128) <= 1);
    QVERIFY(std::abs(mixed.blue() - 127) <= 1);
}

void EditorTest::softPaintingAndGradient()
{
    auto mask = LightingDocument::whiteMask();
    LightingDocument::paintMask(mask, {100.5, 100.5}, {150.5, 100.5}, 20, 0, 1, 0);
    QCOMPARE(mask.constScanLine(100)[125], uchar(0));
    QVERIFY(mask.constScanLine(110)[125] > 100 && mask.constScanLine(110)[125] < 150);
    QCOMPARE(mask.constScanLine(130)[125], uchar(255));
    LightingDocument::gradientMask(mask, {0.5, 0.5}, {255.5, 0.5});
    QCOMPARE(mask.constScanLine(0)[0], uchar(0));
    QCOMPARE(mask.constScanLine(0)[128], uchar(128));
    QCOMPARE(mask.constScanLine(0)[255], uchar(255));
    auto original = mask;
    LightingDocument::gradientMask(mask, {10, 10}, {10, 10});
    QCOMPARE(mask, original);
    QVERIFY_EXCEPTION_THROWN(LightingDocument::paintMask(mask, {}, {}, 0, 0, 1, 0), std::invalid_argument);
    LightingDocument::paintMask(mask, {-10, -10}, {2, 2}, 10, 1, 0.5, 255);
    QVERIFY(mask.constScanLine(2)[2] > original.constScanLine(2)[2]);
}

void EditorTest::independentMasksAndUndo()
{
    LightingDocument document(catalog());
    const auto id = document.addLayer();
    document.edit("Duplicate", [&](LightingState& state) {
        auto copy = state.layers[0]; copy.id = QUuid::createUuid(); state.layers.append(copy);
    });
    document.edit("Paint copied mask", [](LightingState& state) { state.layers[1].mask.fill(0); });
    QCOMPARE(document.state().layers[0].id, id);
    QCOMPARE(document.state().layers[0].mask.constScanLine(0)[0], uchar(255));
    QCOMPARE(document.state().layers[1].mask.constScanLine(0)[0], uchar(0));
    document.history()->undo();
    QCOMPARE(document.state().layers[1].mask.constScanLine(0)[0], uchar(255));
    document.history()->redo();
    QCOMPARE(document.state().layers[1].mask.constScanLine(0)[0], uchar(0));
}

void EditorTest::invalidEditsAreAtomic()
{
    LightingDocument document(catalog()); document.addLayer();
    const auto count = document.history()->count();
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid", [](LightingState& state) { state.layers[0].transparency = 101; }), std::invalid_argument);
    QVERIFY_EXCEPTION_THROWN(document.addComponent("missing"), std::invalid_argument);
    QVERIFY_EXCEPTION_THROWN(document.edit("Duplicate identity", [](LightingState& state) { state.layers.append(state.layers[0]); }), std::invalid_argument);
    QCOMPARE(document.history()->count(), count);
    QCOMPARE(document.state().layers[0].transparency, 0);
    QCOMPARE(document.state().placements.size(), 0);
}

void EditorTest::separateEditingContexts()
{
    LightingWindow window(catalog(), [] { return QVector<ProfileCandidate>{}; });
    const auto placement = window.document().addComponent("test.strip");
    const auto effect = window.document().addLayer();
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tabs = window.findChild<QTabWidget*>("lightingViews");
    auto* layout = window.findChild<LightingCanvas*>("layoutCanvas");
    auto* effects = window.findChild<LightingCanvas*>("effectsCanvas");
    QCOMPARE(tabs->count(), 3);
    tabs->setCurrentIndex(0);
    QVERIFY(layout->isVisible()); QVERIFY(!effects->isVisible());
    layout->select(placement);
    QTest::keyClick(layout, Qt::Key_Right);
    QCOMPARE(window.document().state().placements[0].origin, QPointF(81, 80));
    QCOMPARE(window.document().state().layers[0].mask.constScanLine(200)[320], uchar(255));
    QDir().mkpath(artifactDirectory());
    QVERIFY(window.grab().save(artifactDirectory() + "/editor-layout.png"));
    tabs->setCurrentIndex(1);
    QVERIFY(!layout->isVisible()); QVERIFY(effects->isVisible());
    auto* tree = window.findChild<QTreeWidget*>("effectLayers");
    auto* item = tree->topLevelItem(0);
    const auto row = tree->visualItemRect(item);
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier,
        QPoint(tree->header()->sectionPosition(2) + 15, row.center().y()));
    QCOMPARE(effects->selection(), effect);
    // Target the asserted raster pixel, rather than assuming a large brush covers the widget midpoint.
    const auto center = effects->viewportPoint({320.5,200.5}).toPoint();
    QTest::mousePress(effects, Qt::LeftButton, Qt::NoModifier, center);
    QTest::mouseRelease(effects, Qt::LeftButton, Qt::NoModifier, center);
    QVERIFY(window.document().state().layers[0].mask.constScanLine(200)[320] < 20);
    QCOMPARE(window.document().state().placements[0].origin, QPointF(81, 80));
    const auto point = layout->canvasPoint({layout->width() / 2.0, layout->height() / 2.0});
    tabs->setCurrentIndex(0); tabs->setCurrentIndex(1);
    QCOMPARE(layout->canvasPoint({layout->width() / 2.0, layout->height() / 2.0}), point);
    auto* slider = window.findChild<QSlider*>("layerTransparency");
    slider->setValue(50);
    QCOMPARE(window.document().state().layers[0].transparency, 50);
    window.document().history()->undo();
    QCOMPARE(slider->value(), 100);
    QVERIFY(window.grab().save(artifactDirectory() + "/editor-effects.png"));
    window.document().history()->setClean();
    window.close();
}

void EditorTest::explicitDiscovery()
{
    int scans=0; bool connected=true; auto profile=channelProfile(); profile.channels[0].maxLeds=64;
    LightingWindow window(shippedCatalog(),[&] {
        ++scans; if(!connected) return QVector<ProfileCandidate>{};
        ProfileCandidate candidate; candidate.profileId=profile.id; candidate.device.path="exact-test-path";
        return QVector<ProfileCandidate>{candidate,candidate};
    },nullptr,{profile});
    window.show(); QCoreApplication::processEvents(); QCOMPARE(scans,1);
    auto* tree=window.findChild<QTreeWidget*>("layoutComponents"); QCOMPARE(tree->topLevelItemCount(),1); QCOMPARE(tree->topLevelItem(0)->childCount(),3);
    tree->setCurrentItem(tree->topLevelItem(0)->child(0));
    auto attach=[&](const QString& query,int quantity) {
        bool attached=false;
        // Owned by this attempt: cancelled if the click opens nothing, and the dialog is closed when a step fails.
        QTimer discover; discover.setSingleShot(true);
        connect(&discover,&QTimer::timeout,&window,[&] {
            const auto close=qScopeGuard(rejectModal);
            auto* dialog=dynamic_cast<HardwarePicker*>(QApplication::activeModalWidget()); QVERIFY(dialog);
            dialog->findChild<QLineEdit*>("hardwareSearch")->setText(query);
            dialog->findChild<QSpinBox*>("hardwareQuantity")->setValue(64);
            auto* ok=dialog->findChild<QPushButton*>("confirmAddHardware"); QVERIFY(!ok->isEnabled());
            dialog->findChild<QSpinBox*>("hardwareQuantity")->setValue(quantity); QVERIFY(ok->isEnabled());
            if(query.contains("Fan")) {
                auto* search=dialog->findChild<QLineEdit*>("hardwareSearch"); search->clear(); dialog->findChild<QListWidget*>("hardwareProducts")->setCurrentRow(0); QCoreApplication::processEvents();
                QVERIFY(dialog->grab().save(artifactDirectory()+"/hardware-picker.png")); search->setText(query);
            }
            ok->click(); attached=dialog->result()==QDialog::Accepted;
        });
        discover.start(0); window.findChild<QPushButton*>("addHeaderComponents")->click(); QVERIFY(attached);
    };
    attach("Generic Fan (8 LEDs)",2); attach("Generic Strip (8 LEDs)",1);
    QCOMPARE(window.document().state().placements.size(),3); QCOMPARE(window.document().state().assignments.size(),1);
    QCOMPARE(window.document().state().assignments[0].endpoint,QString("exact-test-path"));
    for(const auto& placement:window.document().state().placements)
        for(const auto& point:window.document().componentPoints(placement)) QVERIFY(QRectF(0,0,640,400).contains(point));
    QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(),3);
    tree->setCurrentItem(tree->topLevelItem(0)->child(0)->child(2));
    window.findChild<QPushButton*>("removeComponent")->click();
    QCOMPARE(window.document().state().placements.size(),2);
    QCOMPARE(window.document().state().assignments[0].placements.size(),2);
    window.document().history()->undo(); QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(),3);
    tree->setCurrentItem(tree->topLevelItem(0)->child(0)->child(0));
    tree->setCurrentItem(tree->topLevelItem(0)->child(0));
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");
    const auto old=window.document().state().placements; QTest::keyClick(canvas,Qt::Key_Right);
    for(int i=0;i<3;++i) QCOMPARE(window.document().state().placements[i].origin,old[i].origin+QPointF(1,0));
    window.document().history()->undo();
    const auto start=canvas->viewportPoint(window.document().componentPoints(old[0])[0]).toPoint();
    const auto end=start+QPoint(20,15);
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,start);
    QTest::mouseMove(canvas,end); QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,end);
    const auto moved=window.document().state().placements;
    const auto delta=moved[0].origin-old[0].origin; QVERIFY(!delta.isNull());
    QCOMPARE(canvas->selection(),old[0].id);
    for(int i=1;i<3;++i) QCOMPARE(moved[i].origin,old[i].origin);
    window.document().history()->undo(); window.document().history()->undo(); window.document().history()->undo();
    QVERIFY(window.document().state().placements.isEmpty()); QVERIFY(window.document().state().assignments.isEmpty());
    window.document().history()->redo(); window.document().history()->redo(); QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(),3);
    QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/header-layout.png"));
    window.resize(1440,900);
    addEffect(window,EffectKind::LinearGradient);
    window.document().edit("Studio preview",[](auto& state) {
        auto& gradient=state.layers.last(); gradient.name="Warm to cool"; gradient.gradientColors={QColor("#ff665c"),QColor("#ffd16b"),QColor("#6397ff")}; gradient.gradientPositions={0,.35,1}; gradient.driftX=25;
    });
    window.findChild<QPushButton*>("newLayer")->click();
    auto* effects=window.findChild<LightingCanvas*>("effectsCanvas"); window.findChild<QPushButton*>("ellipseTool")->click();
    const auto a=effects->viewportPoint({280,130}).toPoint(), b=effects->viewportPoint({410,260}).toPoint();
    QTest::mousePress(effects,Qt::LeftButton,Qt::NoModifier,a); QTest::mouseMove(effects,b); QTest::mouseRelease(effects,Qt::LeftButton,Qt::NoModifier,b);
    auto* layerTree=window.findChild<QTreeWidget*>("effectLayers"); layerTree->setCurrentItem(layerTree->topLevelItem(1));
    window.findChild<QPushButton*>("gradientTool")->click();
    auto* stops=window.findChild<ColorListEditor*>("gradientColors");
    auto* bar=stops->findChild<QWidget*>("colorStopBar");
    const auto position=stops->positions()[1]; const auto from=QPoint(qRound(12+position*(bar->width()-24)),47), to=QPoint(qRound(12+.45*(bar->width()-24)),47);
    const int history=window.document().history()->count();
    QTest::mousePress(bar,Qt::LeftButton,Qt::NoModifier,from); QTest::mouseMove(bar,to); QTest::mouseRelease(bar,Qt::LeftButton,Qt::NoModifier,to);
    QCOMPARE(window.document().history()->count(),history+1); QVERIFY(std::abs(window.document().state().layers[0].gradientPositions[1]-.45)<.02);
    window.document().history()->undo(); QVERIFY(std::abs(window.document().state().layers[0].gradientPositions[1]-.35)<.001);
    auto* play=window.findChild<QPushButton*>("playPreview"); play->setChecked(true);
    QTRY_VERIFY(window.previewSeconds()>0); QCoreApplication::processEvents();
    QVERIFY(!window.findChild<LightingCanvas*>("hardwareLivePreview")->isVisible());window.findChild<QAction*>("splitHardwarePreview")->setChecked(true);QVERIFY(window.findChild<LightingCanvas*>("hardwareLivePreview")->isVisible());
    QVERIFY(window.grab().save(artifactDirectory()+"/studio-workspace.png"));
    play->setChecked(false);
    connected=false;
    window.findChild<QPushButton*>("refreshHeaders")->click(); QCOMPARE(scans,2);
    QCOMPARE(tree->topLevelItemCount(),1); QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(),3);
    QCOMPARE(tree->topLevelItem(0)->child(0)->text(1),QString("Offline"));
    window.document().history()->setClean();
}

void EditorTest::documentPersistence()
{
    QTemporaryDir directory;
    const auto path = directory.filePath("project.lighting.json");
    LightingDocument document(catalog());
    const auto id = document.addLayer();
    document.addComponent("test.strip");
    document.edit("Gradient", [](LightingState& state) {
        state.layers[0].transparency = 35;
        state.layers[0].blend = LayerBlend::Overlay;
        LightingDocument::gradientMask(state.layers[0].mask, {0, 0}, {640, 0});
    });
    const auto expected = document.render();
    document.save(path);
    QVERIFY(document.history()->isClean());
    LightingDocument loaded(catalog()); loaded.load(path);
    QCOMPARE(loaded.render(), expected);
    QCOMPARE(loaded.state().layers[0].id, id);
    QCOMPARE(loaded.state().placements[0].id, document.state().placements[0].id);
    QCOMPARE(loaded.state().layers[0].mask, document.state().layers[0].mask);
    QVERIFY(loaded.history()->isClean());
    QCOMPARE(loaded.history()->count(), 0);

    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    auto json = QJsonDocument::fromJson(file.readAll()).object(); file.close();
    auto placements = json.value("placements").toArray();
    auto invalid = placements[0].toObject(); invalid.insert("componentId", "missing");
    placements[0] = invalid; json.insert("placements", placements);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate)); file.write(QJsonDocument(json).toJson()); file.close();
    QVERIFY_EXCEPTION_THROWN(loaded.load(path), std::invalid_argument);
    QCOMPARE(loaded.render(), expected);
    QVERIFY(loaded.history()->isClean());
    loaded.addLayer();
    QVERIFY_EXCEPTION_THROWN(loaded.save(directory.filePath("missing/project.json")), std::runtime_error);
    QVERIFY(!loaded.history()->isClean());

    json.insert("placements", QJsonArray{});
    auto layers = json.value("layers").toArray();
    auto badLayer = layers[0].toObject(); badLayer.insert("maskPng", "bad-base64!");
    layers[0] = badLayer; json.insert("layers", layers);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate)); file.write(QJsonDocument(json).toJson()); file.close();
    const auto before = loaded.history()->count();
    QVERIFY_EXCEPTION_THROWN(loaded.load(path), std::invalid_argument);
    QCOMPARE(loaded.history()->count(), before);
}

void EditorTest::layerPanelOperations()
{
    LightingWindow window(catalog(), [] { return QVector<ProfileCandidate>{}; });
    auto click = [&](const QString& text) {
        for (auto* button : window.findChildren<QPushButton*>())
            if (button->text() == text) { button->click(); return; }
        QFAIL("Missing layer action");
    };
    addEffect(window);
    auto* tree = window.findChild<QTreeWidget*>("effectLayers");
    tree->topLevelItem(0)->setText(0, "Red wash");
    QTRY_COMPARE(window.document().state().layers[0].name, QString("Red wash"));
    tree->topLevelItem(0)->setCheckState(0, Qt::Unchecked);
    QTRY_VERIFY(!window.document().state().layers[0].visible);
    click("Duplicate selection");
    QCOMPARE(window.document().state().layers.size(), 2);
    QCOMPARE(window.document().state().layers[1].name, QString("Red wash copy"));
    QVERIFY(window.document().state().layers[1].id != window.document().state().layers[0].id);
    click("Hide entire target");
    QCOMPARE(window.document().state().layers[0].mask.constScanLine(0)[0], uchar(255));
    QCOMPARE(window.document().state().layers[1].mask.constScanLine(0)[0], uchar(0));
    click("Delete selection");
    QCOMPARE(window.document().state().layers.size(), 1);
    window.document().history()->undo();
    QCOMPARE(window.document().state().layers.size(), 2);
    QCOMPARE(tree->topLevelItemCount(), 2);
    window.document().history()->setClean();
}

void EditorTest::gradientAndShapeRendering()
{
    auto effect = layer(Qt::red);
    effect.secondaryColor = Qt::blue;
    effect.effect = EffectKind::LinearGradient;
    effect.extent = {640, 400};
    auto image = renderEffect(effect);
    QVERIFY(image.pixelColor(0, 200).red() > 253);
    QVERIFY(image.pixelColor(639, 200).blue() > 253);
    QVERIFY(std::abs(image.pixelColor(320, 200).red() - 128) <= 1);
    effect.rotation = 90;
    image = renderEffect(effect);
    QCOMPARE(image.pixelColor(10, 200), image.pixelColor(600, 200));
    QVERIFY(image.pixelColor(320, 0).red() > image.pixelColor(320, 399).red());
    effect.rotation = 0;
    effect.effect = EffectKind::RadialGradient;
    image = renderEffect(effect);
    QVERIFY(image.pixelColor(320, 200).red() > 253);
    QVERIFY(image.pixelColor(639, 399).blue() > 253);
    effect.effect = EffectKind::ConicalGradient;
    image = renderEffect(effect);
    QVERIFY(image.pixelColor(600, 200).red() > 253);
    QVERIFY(std::abs(image.pixelColor(320, 380).blue() - 64) <= 1);
    effect.effect = EffectKind::Stripes;
    effect.repetitions = 4;
    image = renderEffect(effect);
    QCOMPARE(image.pixelColor(10, 200), QColor(Qt::red));
    QCOMPARE(image.pixelColor(90, 200), QColor(Qt::blue));
    effect.effect = EffectKind::Waves;
    image = renderEffect(effect);
    QVERIFY(image.pixelColor(0, 200).red() > 253);
    QVERIFY(image.pixelColor(80, 200).blue() > 253);
    effect.secondaryColor = QColor(0, 0, 255, 0);
    effect.effect = EffectKind::LinearGradient;
    image = renderEffect(effect);
    const auto faded = image.pixelColor(320, 200);
    QVERIFY(std::abs(faded.alpha() - 127) <= 1);
    QCOMPARE(faded.red(), 255); QCOMPARE(faded.blue(), 0);

    for (const auto& definition : effectDefinitions()) {
        if (!isShape(definition.kind)) continue;
        effect.effect = definition.kind;
        effect.extent = {100, 60}; effect.center = {100, 100};
        image = renderEffect(effect);
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        int visible = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) visible += image.pixelColor(x, y).alpha() > 0;
        QVERIFY2(visible > 100, qPrintable(definition.label));
    }
    effect.effect = EffectKind::Circle;
    image = renderEffect(effect);
    QCOMPARE(image.pixelColor(140, 100).alpha(), 255);
    effect.rotation = 90;
    QCOMPARE(renderEffect(effect).pixelColor(140, 100).alpha(), 0);
    effect.rotation = 0; effect.effect = EffectKind::Ring;
    QCOMPARE(renderEffect(effect).pixelColor(100, 100).alpha(), 0);
    LightingState state; state.layers = {effect}; state.layers[0].mask.fill(0);
    QCOMPARE(LightingDocument::render(state).pixelColor(140, 100).alpha(), 0);
    effect.extent.setWidth(0);
    QVERIFY_EXCEPTION_THROWN(renderEffect(effect), std::invalid_argument);
}

void EditorTest::patternAuthoringRegressions()
{
    // Sample either side of a wave-period boundary, with a deliberately non-closing two-color palette.
    for(auto kind:{EffectKind::SineWave,EffectKind::Dna}) {
        auto wave=layer(Qt::red);wave.effect=kind;wave.extent={640,400};wave.repetitions=1;
        wave.patternSpeed=0;wave.patternWidth=.23;wave.patternAmplitude=.14;wave.secondaryColor=Qt::blue;
        const auto seam=renderEffect(wave);
        const auto left=seam.pixelColor(638,200),right=seam.pixelColor(0,200);
        QVERIFY(std::abs(left.red()-right.red())<15);QVERIFY(std::abs(left.blue()-right.blue())<15);
        wave.spin=45;
        for(int angle=0;angle<360;angle+=45) {
            const auto rotated=renderEffect(wave,angle/45.);
            int colored=0;
            for(int y=0;y<400;y+=4)for(int x=0;x<640;x+=4) colored+=rotated.pixelColor(x,y).red()>30;
            QVERIFY2(colored>100,"Wave must stay visible through a full rotation");
        }
    }

    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.resize(1600,960);window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    window.findChild<QPushButton*>("newLayer")->click();
    window.document().edit("Hidden masked parent",[](auto& state){state.layers.first().mask.fill(0);state.layers.first().visible=false;});
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");
    QSignalSpy frames(&window,&LightingWindow::previewFrameChanged);
    for(auto kind:{EffectKind::SineWave,EffectKind::Dna}) {
        window.findChild<QAction*>("create_"+effectDefinition(kind).id)->trigger();
        QVERIFY(window.document().state().layers.last().parentId.isNull());
        QCOMPARE(tree->topLevelItemCount(),window.document().state().layers.size());
        auto* repeats=window.findChild<QDoubleSpinBox*>("effectRepetitions");QVERIFY(repeats);
        QSlider* slider=nullptr;
        for(auto* candidate:window.findChildren<QSlider*>())if(candidate->property("numericField").value<QObject*>()==repeats)slider=candidate;
        QVERIFY(slider);slider->setValue(80);QVERIFY(window.document().state().layers.last().repetitions!=4);
        window.document().history()->undo();QCOMPARE(repeats->value(),4.);
        window.findChild<QDoubleSpinBox*>("previewTime")->setValue(17.3);
        window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1);
        frames.clear();window.findChild<QDoubleSpinBox*>("animationRate0")->setValue(17);
        QCOMPARE(window.document().state().layers.last().spin,17.);QVERIFY(!frames.isEmpty());
        const auto frame=qvariant_cast<QImage>(frames.last()[0]);int colored=0;
        for(int y=0;y<frame.height();y+=4)for(int x=0;x<frame.width();x+=4) {
            auto color=frame.pixelColor(x,y);colored+=color.red()>30 || color.green()>30;
        }
        QVERIFY2(colored>100,"Changing rotation in Motion must retain the visible composition");
        QCoreApplication::processEvents();
        QVERIFY(window.grab().save(artifactDirectory()+"/"+effectDefinition(kind).id+"-motion-rotation.png"));
        window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(0);
    }
    auto* snap=window.findChild<QSpinBox*>("paletteSnapPercent");QVERIFY(snap);QVERIFY(snap->toolTip().contains("100 steps"));
    window.document().history()->setClean();
}

void EditorTest::extendedEffectsAndMultizone()
{
    QTemporaryDir temporary;QImage gallery(640,456,QImage::Format_ARGB32_Premultiplied);gallery.fill(QColor("#10131b"));
    QPainter painter(&gallery);painter.setPen(Qt::white);int index=0;
    for(auto kind:{EffectKind::Voronoi,EffectKind::Fireplace,EffectKind::Radar,EffectKind::Fireworks}) {
        LightingDocument document(catalog());document.addLayer(kind);
        document.edit("Extended controls",[](auto& state){auto& source=state.layers.last();source.patternSeed=71;source.patternSites=20;source.patternDistance=2;source.patternDetail=3;source.patternHeight=.7;});
        const auto source=document.state().layers.last();const auto frame=renderEffect(source,.37);
        QCOMPARE(frame,renderEffect(source,.37));QVERIFY(frame!=renderEffect(source,1.7));
        auto frozen=source;frozen.patternSpeed=0;frozen.particleSpeed=0;
        QCOMPARE(renderEffect(frozen,0),renderEffect(frozen,10));
        if(kind==EffectKind::Voronoi || kind==EffectKind::Fireplace) {
            auto changed=source;changed.patternSeed+=1;QVERIFY(frame!=renderEffect(changed,.37));
        }
        if(kind==EffectKind::Voronoi) {auto changed=source;changed.patternDistance=0;QVERIFY(frame!=renderEffect(changed,.37));}
        const auto path=temporary.filePath(effectDefinition(kind).id+".json");document.save(path);
        LightingDocument loaded(catalog());loaded.load(path);QCOMPARE(loaded.render(.37),document.render(.37));
        auto invalid=source;invalid.patternSites=3.5;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
        invalid=source;invalid.patternDistance=3;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
        invalid=source;invalid.patternHeight=0;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
        QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));auto json=QJsonDocument::fromJson(file.readAll()).object();file.close();
        json["schemaVersion"]=16;QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));file.write(QJsonDocument(json).toJson());file.close();
        QVERIFY_EXCEPTION_THROWN(loaded.load(path),std::invalid_argument);QCOMPARE(loaded.render(.37),document.render(.37));
        painter.drawText((index%2)*320+8,(index/2)*228+20,effectDefinition(kind).label);
        painter.drawImage(QRect((index%2)*320,(index/2)*228+28,320,200),frame);++index;
        QElapsedTimer elapsed;elapsed.start();for(int i=0;i<3;++i)renderEffect(source,.4+i*.1);
        qInfo()<<effectDefinition(kind).label<<"warm render mean ms:"<<elapsed.elapsed()/3.;
    }
    painter.end();QVERIFY(gallery.save(artifactDirectory()+"/extended-effects.png"));

    LightingDocument zones(catalog());const auto root=zones.addMultizoneLayer();QCOMPARE(zones.history()->count(),1);
    QCOMPARE(zones.state().layers.size(),5);for(int i=1;i<5;++i)QCOMPARE(zones.state().layers[i].parentId,root);
    const auto before=zones.render(.37);zones.history()->undo();QVERIFY(zones.state().layers.isEmpty());zones.history()->redo();QCOMPARE(zones.render(.37),before);
    zones.edit("Edit first region",[](auto& state){state.layers[1].gradientColors={Qt::red,Qt::yellow,Qt::black};});
    const auto changed=zones.render(.37);QVERIFY(changed.copy(0,0,320,200)!=before.copy(0,0,320,200));
    QCOMPARE(changed.copy(320,0,320,400),before.copy(320,0,320,400));QCOMPARE(changed.copy(0,200,640,200),before.copy(0,200,640,200));
    zones.save(temporary.filePath("zones.json"));LightingDocument restored(catalog());restored.load(temporary.filePath("zones.json"));QCOMPARE(restored.render(.37),changed);
    LightingDocument limited(catalog());for(int i=0;i<59;++i)limited.addEmptyLayer();limited.addMultizoneLayer();QCOMPARE(limited.state().layers.size(),64);
    const int history=limited.history()->count();QVERIFY_EXCEPTION_THROWN(limited.addMultizoneLayer(),std::invalid_argument);QCOMPARE(limited.state().layers.size(),64);QCOMPARE(limited.history()->count(),history);

    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.resize(1600,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("playPreview")->setChecked(false);
    window.findChild<QAction*>("create_voronoi")->trigger();auto* metric=window.findChild<QComboBox*>("patternDistanceMode");QVERIFY(metric);QVERIFY(!metric->isHidden());
    metric->setCurrentIndex(1);QCOMPARE(window.document().state().layers.last().patternDistance,1.);window.document().history()->undo();QCOMPARE(metric->currentIndex(),0);
    auto* rate=window.findChild<QDoubleSpinBox*>("patternSpeed");rate->setValue(.15);
    for(auto* action:rate->actions())if(action->text()=="Reset to default")action->trigger();
    QCOMPARE(window.document().state().layers.last().patternSpeed,.1);
    window.findChild<QDoubleSpinBox*>("patternSeed")->setValue(71);QCOMPARE(window.document().state().layers.last().patternSeed,71.);
    window.findChild<QAction*>("create_fireplace")->trigger();auto* height=window.findChild<QDoubleSpinBox*>("patternHeight");QVERIFY(height);QVERIFY(!height->isHidden());QVERIFY(height->suffix().isEmpty());
    height->setValue(.65);QCOMPARE(window.document().state().layers.last().patternHeight,.65);
    window.findChild<QAction*>("create_fireworks")->trigger();QVERIFY(window.document().state().layers.last().parentId.isNull());QVERIFY(!window.findChild<QWidget*>("particleParameters")->isHidden());
    auto* count=window.findChild<QDoubleSpinBox*>("particleCount");count->setValue(80);
    for(auto* action:count->actions())if(action->text()=="Reset to default")action->trigger();
    QCOMPARE(window.document().state().layers.last().particleCount,320.);
    window.findChild<QAction*>("create_multizone")->trigger();
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");auto* item=tree->currentItem();QVERIFY(item);QCOMPARE(item->childCount(),4);
    tree->setCurrentItem(item->child(1));window.findChild<QDoubleSpinBox*>("previewTime")->setValue(.37);QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/multizone-editor.png"));window.document().history()->setClean();

    // Real schema-16 files have none of the schema-17 keys, even on the original pattern types.
    LightingDocument legacy(catalog());legacy.addLayer(EffectKind::Spiral);const auto path=temporary.filePath("schema16.json");legacy.save(path);
    QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));auto json=QJsonDocument::fromJson(file.readAll()).object();file.close();json["schemaVersion"]=16;
    auto layers=json["layers"].toArray();auto source=layers[0].toObject();auto advanced=source["advanced"].toObject();
    for(const auto& parameter:advancedParameters())if(parameter.schemaVersion>16)advanced.remove(parameter.id);
    source["advanced"]=advanced;layers[0]=source;json["layers"]=layers;
    QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));file.write(QJsonDocument(json).toJson());file.close();
    restored.load(path);QCOMPARE(restored.render(.37),legacy.render(.37));
}

void EditorTest::continuousGesturePreview()
{
    SnapGrid{false,10}.save();LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    window.resize(1440,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");auto* play=window.findChild<QPushButton*>("playPreview");
    for(auto kind:{EffectKind::Ripples,EffectKind::Plasma,EffectKind::Kaleidoscope,EffectKind::Dna,EffectKind::Visor,EffectKind::Voronoi,EffectKind::Fireworks,EffectKind::Lightning}) {
        window.findChild<QAction*>("create_"+effectDefinition(kind).id)->trigger();
        const auto original=window.document().state().layers.last();canvas->setTool(LightingCanvas::Tool::Move);QCoreApplication::processEvents();canvas->fitToView();QCOMPARE(canvas->selection(),original.id);play->setChecked(true);
        const auto anchor=isParticle(kind) ? effectTransform(original,window.previewSeconds()).map(QPointF(-.5,.5)) : original.center;
        const auto from=canvas->viewportPoint(anchor).toPoint(),to=from+QPoint(20,12);
        QVERIFY2(canvas->contentRect().contains(from),qPrintable(effectDefinition(kind).label));
        QSignalSpy gestures(canvas,&LightingCanvas::effectGestureStarted);
        QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,from);QVERIFY(play->isChecked());QVERIFY2(!gestures.isEmpty(),qPrintable(effectDefinition(kind).label));
        const auto before=window.previewSeconds();QTRY_VERIFY(window.previewSeconds()>before);
        QTest::mouseMove(canvas,to);QVERIFY(play->isChecked());
        QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,to);
        QVERIFY(play->isChecked());QVERIFY2((window.document().state().layers.last().center!=original.center || window.document().state().layers.last().extent!=original.extent),qPrintable(effectDefinition(kind).label));
        window.document().history()->undo();QCOMPARE(window.document().state().layers.last().center,original.center);
    }
    play->setChecked(false);const auto held=window.previewSeconds();const auto center=window.document().state().layers.last().center;
    const auto point=canvas->viewportPoint(effectTransform(window.document().state().layers.last(),held).map(QPointF(-.5,.5))).toPoint();QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,point);
    QTest::mouseMove(canvas,point+QPoint(12,8));QTest::qWait(70);QCOMPARE(window.previewSeconds(),held);
    QTest::keyClick(canvas,Qt::Key_Escape);QVERIFY(!play->isChecked());QCOMPARE(window.document().state().layers.last().center,center);
    window.document().history()->setClean();
}

void EditorTest::recordedWindowArtworkStartup()
{
    QTemporaryDir dir;QSettings settings(dir.filePath("recorded.ini"),QSettings::IniFormat);
    // Owner's pre-banner Qt state reproduces the startup layout; fixture contains no project or hardware data.
    const auto folder=QString(TEST_COMPONENT_DIR)+"/../tests/editor/fixtures/";
    for(const auto& entry:QVector<QPair<QString,QString>>{{"window/state","pre-banner-window-state.bin"},{"window/geometry","pre-banner-window-geometry.bin"}}) {
        QFile file(folder+entry.second);QVERIFY(file.open(QIODevice::ReadOnly));settings.setValue(entry.first,file.readAll());
    }
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    AppSession session(window,settings,dir.filePath("recovery.json"));session.restore([]{return false;});
    window.findChild<QAction*>("workspaceLayout")->trigger();window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(!window.findChild<QToolBar*>("artworkToolbar"));
    QTRY_VERIFY(window.findChild<QLabel*>("studioBrand")->isVisible());
    QVERIFY(window.findChild<LightingCanvas*>("layoutCanvas")->isVisible());
    QTest::qWait(50);
    QVERIFY(window.grab().save(artifactDirectory()+"/recorded-startup.png"));
}

void EditorTest::firstRunArtworkStartup()
{
    QTemporaryDir dir;QSettings settings(dir.filePath("empty.ini"),QSettings::IniFormat);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    AppSession session(window,settings,dir.filePath("recovery.json"));session.restore([]{return false;});
    window.findChild<QAction*>("workspaceLayout")->trigger();window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(!window.findChild<QToolBar*>("artworkToolbar"));
    QTRY_VERIFY(window.findChild<QLabel*>("studioBrand")->isVisible());
    QVERIFY(window.findChild<LightingCanvas*>("layoutCanvas")->isVisible());
}

void EditorTest::sessionRestoresWorkspaceTab()
{
    // First start keeps the window's default tab; a later start returns to the tab open at close.
    QTemporaryDir dir;QSettings settings(dir.filePath("tab.ini"),QSettings::IniFormat);
    {
        LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
        auto* tabs=window.findChild<QTabWidget*>("lightingViews");const int initial=tabs->currentIndex();
        AppSession session(window,settings,dir.filePath("recovery.json"));session.restore([]{return false;});
        QCOMPARE(tabs->currentIndex(),initial);
        tabs->setCurrentIndex(1);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QVERIFY(window.close());
    }
    QCOMPARE(settings.value("window/workspace").toInt(),1);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    AppSession session(window,settings,dir.filePath("recovery.json"));session.restore([]{return false;});
    QCOMPARE(window.findChild<QTabWidget*>("lightingViews")->currentIndex(),1);
    // Also with a project to restore: loading it switched to Effects and lost the saved tab (CodeRabbit PR #10).
    {LightingDocument document(catalog());document.save(dir.filePath("saved.lighting.json"));}
    settings.setValue("project/path",dir.filePath("saved.lighting.json"));settings.setValue("window/workspace",2);
    {
        LightingWindow loaded(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
        AppSession reopened(loaded,settings,dir.filePath("recovery.json"));reopened.restore([]{return false;});
        QCOMPARE(loaded.projectFile(),dir.filePath("saved.lighting.json"));
        QCOMPARE(loaded.findChild<QTabWidget*>("lightingViews")->currentIndex(),2);
    }
    settings.remove("project/path");
    settings.setValue("window/workspace",99);
    LightingWindow invalid(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    const int fallback=invalid.findChild<QTabWidget*>("lightingViews")->currentIndex();
    AppSession guarded(invalid,settings,dir.filePath("recovery.json"));guarded.restore([]{return false;});
    QCOMPARE(invalid.findChild<QTabWidget*>("lightingViews")->currentIndex(),fallback);
}

void EditorTest::hotplugRescansHardware()
{
    // Owner report 2026-11-28: the keyboard, unplugged and switched to its 2.4 GHz dongle, stayed on the canvas
    // because only start-up and "Scan hardware" scanned. A device change now rescans once, after a short pause.
    QSettings().remove("editor/disconnectedDevices");
    const auto profile=channelProfile(); bool keyboard=true; int scans=0;
    LightingWindow window(catalog(),[&] {
        ++scans; QVector<ProfileCandidate> result;
        for(const auto* path:{"fake://board","fake://keyboard"}) {
            if(QString(path)=="fake://keyboard" && !keyboard) continue;
            ProfileCandidate candidate; candidate.profileId=profile.id; candidate.device.path=path; result.append(candidate);
        }
        return result;
    },nullptr,{profile});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window)); QTRY_COMPARE(window.discoveredHardware().size(),2);
    const auto board=window.document().addComponent("test.strip"), keys=window.document().addComponent("test.strip");
    window.document().edit("Attach",[&](LightingState& state) {
        ChannelAssignment one; one.endpoint="fake://board"; one.profileId=profile.id; one.channelId="Direct"; one.placements={board};
        auto two=one; two.id=QUuid::createUuid(); two.endpoint="fake://keyboard"; two.placements={keys};
        state.assignments={one,two};
    });
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");
    const auto visible=[&]{ canvas->selectMany({board,keys},board); return canvas->selections(); };
    QCOMPARE(visible(),QSet<QUuid>({board,keys}));
    const int before=scans;
    // Unplugging fires several device notifications; they become one scan.
    keyboard=false; window.hardwareChanged(); window.hardwareChanged(); window.hardwareChanged();
    QTRY_COMPARE_WITH_TIMEOUT(scans,before+1,5000); QCOMPARE(window.discoveredHardware().size(),1);
    QCOMPARE(visible(),QSet<QUuid>({board}));
    keyboard=true; window.hardwareChanged();
    QTRY_COMPARE_WITH_TIMEOUT(scans,before+2,5000); QCOMPARE(visible(),QSet<QUuid>({board,keys}));
    QCOMPARE(window.document().state().placements.size(),2);
    window.document().history()->setClean();
    // Offline planning (nothing scanned yet) is left alone.
    int offlineScans=0;
    LightingWindow offline(catalog(),[&]{ ++offlineScans; return QVector<ProfileCandidate>{}; },nullptr,{profile},false);
    offline.hardwareChanged(); QTest::qWait(2000); QCOMPARE(offlineScans,0);
}

// Owner decision 2026-11-30: the same device at another USB port keeps its setup when the match is unambiguous.
void EditorTest::devicesPreviewNeedsNoCanvas()
{
    // Measured 2026-11-30: the editor computed the whole canvas 60 times a second on Devices, where only LED colors show.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{channelProfile()});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window)); window.findChild<QPushButton*>("playPreview")->setChecked(false);
    window.document().addLayer(EffectKind::Pinwheel); const auto part=window.document().addComponent("test.strip");
    ChannelAssignment a;a.profileId="test.device";a.endpoint="test";a.channelId="Direct";a.software=true;a.placements={part};window.document().assignChannel(a);
    window.findChild<QAction*>("splitHardwarePreview")->setChecked(false);
    auto* time=window.findChild<QDoubleSpinBox*>("previewTime");
    window.setPreviewFrameNeeded(false); // the service owns output, nobody reads the frame
    window.findChild<QAction*>("workspaceHardware")->trigger(); QCoreApplication::processEvents();
    window.findChild<LightingCanvas*>("layoutCanvas")->select(part); time->setValue(3); const auto key=window.previewFrame().cacheKey();
    time->setValue(4); QCOMPARE(window.previewFrame().cacheKey(),key); // not rendered again
    QVERIFY(!window.findChild<QLabel*>("deviceComponentPreview")->pixmap().isNull());
    // Visible canvases and a reader of the frame get a current one.
    window.findChild<QAction*>("workspaceLayout")->trigger(); QCoreApplication::processEvents();
    QCOMPARE(window.previewFrame(),window.document().render(4));
    window.findChild<QAction*>("workspaceHardware")->trigger(); QCoreApplication::processEvents(); window.setPreviewFrameNeeded(true); time->setValue(5);
    QCOMPARE(window.previewFrame(),window.document().render(5));
    window.document().history()->setClean();
}
void EditorTest::previewRunsAtThirtyFrames()
{
    // R60 rendered up to 60 frames a second on several threads, 229-247 % of a core; LEDs get at most 30.
#ifdef Q_OS_WIN
    // Windows 11 gives a process without a visible window only its 15.6 ms timer tick, so the 16 ms timer of a drag ran at 36
    // frames. Offscreen there is no visible window: opt out (PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION off).
    using SetInformation=int(__stdcall*)(void*,int,void*,unsigned long);
    quint32 throttling[3]{1,4,0}; // version, control mask, state mask
    if(const auto set=reinterpret_cast<SetInformation>(QLibrary::resolve("kernel32","SetProcessInformation")))
        set(reinterpret_cast<void*>(qintptr(-1)),4,throttling,sizeof(throttling)); // this process, ProcessPowerThrottling
#endif
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{channelProfile()});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window)); window.document().addLayer(EffectKind::Circle);
    window.findChild<QAction*>("workspaceEffects")->trigger(); auto* play=window.findChild<QPushButton*>("playPreview"); play->setChecked(false);
    int frames=0; connect(&window,&LightingWindow::previewFrameChanged,&window,[&]{++frames;});
    // An earlier test may have pressed without releasing; Qt keeps that button state for the whole process.
    QTest::mouseRelease(&window,Qt::LeftButton); QCOMPARE(QGuiApplication::mouseButtons(),Qt::MouseButtons(Qt::NoButton));
    const auto measure=[&]{ frames=0; QElapsedTimer timer; timer.start(); QTest::qWait(2000); return frames*1000.0/timer.elapsed(); };
    play->setChecked(true); const double idle=measure(); QVERIFY2(idle>20 && idle<32,qPrintable(QString::number(idle)));
    // While something is dragged the preview follows the hand.
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas"); const auto at=canvas->rect().center();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,at); const double drag=measure(); QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,at);
    QVERIFY2(drag>idle+8,qPrintable(QString("%1 vs %2").arg(drag).arg(idle)));
    const double after=measure(); QVERIFY2(after<32,qPrintable(QString::number(after)));
    play->setChecked(false); window.document().history()->setClean();
}
void EditorTest::threadedRasterIsIdentical()
{
    // Rows are computed on several threads; the single-point path runs on one and must see the same pixels.
    QVector<QPoint> all; for(int y=0;y<400;++y) all.append({(y*37)%640,y});
    for(const auto kind:{EffectKind::Pinwheel,EffectKind::Plasma,EffectKind::Voronoi,EffectKind::Fireplace}) {
        auto l=layer(Qt::cyan); l.effect=kind; l.center={320,200}; l.extent={640,400}; l.gradientColors={Qt::red,Qt::green,Qt::blue};
        for(int repeat=0;repeat<3;++repeat) { const auto raster=renderEffect(l,1.5+repeat),points=renderEffectPoints(l,all,1.5+repeat);
            for(int i=0;i<all.size();++i) QCOMPARE(points.pixel(i,0),raster.pixel(all[i])); }
    }
}
void EditorTest::cornerCursorOnWideParts()
{
    // Owner report 2026-11-30: corners of a wide part showed a horizontal arrow, taken from the line to its centre.
    LightingDocument document(catalog()); const auto id=document.addComponent("test.strip");
    document.edit("Wide",[](auto& state){state.placements[0].origin={120,200};state.placements[0].scale={4,1};});
    LightingCanvas canvas(document,LightingCanvas::Context::Layout); canvas.resize(1000,700); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    for(const double rotation:{0.,90.,45.}) {
        document.edit("Turn",[&](auto& state){state.placements[0].rotation=rotation;});
        canvas.fitToView(); canvas.select(id); canvas.repaint();
        const auto frame=frameOf(canvas,document.state().placements[0],document.catalog()["test.strip"]);
        QList<Qt::CursorShape> expected{Qt::SizeFDiagCursor,Qt::SizeBDiagCursor,Qt::SizeFDiagCursor,Qt::SizeBDiagCursor};
        if(rotation==90) expected={Qt::SizeBDiagCursor,Qt::SizeFDiagCursor,Qt::SizeBDiagCursor,Qt::SizeFDiagCursor};
        if(rotation==45) expected={Qt::SizeVerCursor,Qt::SizeHorCursor,Qt::SizeVerCursor,Qt::SizeHorCursor};
        for(int corner=0;corner<4;++corner) {
            // Sent directly: the offscreen pointer may already rest there after another test, and then no move is delivered.
            const auto at=canvas.viewportPoint(frame[corner]).toPoint();
            QMouseEvent move(QEvent::MouseMove,at,canvas.mapToGlobal(at),Qt::NoButton,Qt::NoButton,Qt::NoModifier); QApplication::sendEvent(&canvas,&move);
            QVERIFY2(canvas.cursor().shape()==expected[corner],qPrintable(QString("%1 deg, corner %2: %3").arg(rotation).arg(corner).arg(int(canvas.cursor().shape()))));
        }
    }
    document.history()->setClean();
}
void EditorTest::rotateGripStartsWhereItsCursorShows()
{
    // CodeRabbit PR #10: the rotate cursor appeared within 12 px of the grip, the press needed 10 px.
    LightingDocument document(catalog()); const auto layer=document.addLayer(EffectKind::Rectangle);
    document.edit("Frame",[](auto& state){auto& l=state.layers[0];l.center={320,220};l.extent={200,120};});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects); canvas.resize(1000,700); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.fitToView(); canvas.select(layer); canvas.repaint();
    const auto top=canvas.viewportPoint({320,160}); const auto grip=top-QPointF(0,24); // 24 px above the frame
    const auto press=(grip-QPointF(0,11)).toPoint();
    QMouseEvent move(QEvent::MouseMove,press,canvas.mapToGlobal(press),Qt::NoButton,Qt::NoButton,Qt::NoModifier); QApplication::sendEvent(&canvas,&move);
    QVERIFY(canvas.cursor().shape()==Qt::BitmapCursor || canvas.cursor().shape()==Qt::CustomCursor); // the rotate cursor
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::AltModifier,press); QTest::mouseMove(&canvas,press+QPoint(40,20)); QTest::mouseMove(&canvas,press+QPoint(80,40));
    QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::AltModifier,press+QPoint(80,40));
    QVERIFY(qAbs(document.state().layers[0].rotation)>5);
    document.history()->setClean();
}
void EditorTest::moveRefusesTakenComponentIds()
{
    QSettings().remove("components/userFolder");
    const auto cleanup=qScopeGuard([]{QSettings().remove("components/userFolder");});
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto source=temporary.filePath("Source"), target=temporary.filePath("Target");
    QVERIFY(QDir().mkpath(source)); QVERIFY(QDir().mkpath(target));
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha"; writeComponentFile(source,a);
    // CodeRabbit PR #10: the ID is already defined there by a file of another name, so one of the two would be ignored.
    auto taken=a; taken.name="Someone else's"; taken.positions[0]={0,9};
    { QFile out(target+"/0 other.json"); QVERIFY(out.open(QIODevice::WriteOnly)); out.write(QJsonDocument(taken.toJson()).toJson()); }
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,source);
    window.confirmMoveComponents=[](const QString&){return true;};
    QVERIFY(!window.setComponentFolder(target));
    QCOMPARE(window.componentFolder(),source); QVERIFY(!componentFilePath(source,"custom.a").isEmpty());
    QCOMPARE(QDir(target).entryList({"*.json"},QDir::Files),QStringList{"0 other.json"});
    QVERIFY2(window.statusBar()->currentMessage().contains("0 other.json"),qPrintable(window.statusBar()->currentMessage()));
    QVERIFY(QFile::remove(target+"/0 other.json"));
#ifdef Q_OS_WIN
    // Another program holds a source open: the move succeeds, the file stays and is named.
    QFile held(componentFilePath(source,"custom.a")); const auto heldName=QFileInfo(held.fileName()).fileName(); QVERIFY(held.open(QIODevice::ReadOnly));
    QVERIFY(window.setComponentFolder(target));
    QVERIFY(QFileInfo::exists(held.fileName())); QVERIFY(window.document().customComponents().contains("custom.a"));
    QVERIFY2(window.statusBar()->currentMessage().contains(heldName),qPrintable(window.statusBar()->currentMessage()));
    held.close(); QCOMPARE(QDir(source).entryList(QDir::Files),QStringList{heldName}); // nothing half-moved left behind
#else
    // Elsewhere an open file can be deleted, so nothing stays behind.
    QVERIFY(window.setComponentFolder(target)); QVERIFY(window.document().customComponents().contains("custom.a"));
    QVERIFY(QDir(source).entryList(QDir::Files).isEmpty());
#endif
}
void EditorTest::libraryWritesCheckTheFilesThemselves()
{
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    // CodeRabbit PR #10: "Remove copies..." trusted the cache, which a rewrite of equal size and time does not refresh.
    const auto library=temporary.filePath("Lib"); QVERIFY(QDir().mkpath(library));
    auto copy=catalog().first(); copy.id="custom.copy"; copy.name="Copy"; copy.baseId="test.strip"; const auto path=writeComponentFile(library,copy);
    LightingDocument document(catalog(),nullptr,{},library);
    QCOMPARE(document.placementCopiesInLibrary(),QStringList{"custom.copy"});
    QFile file(path); QVERIFY(file.open(QIODevice::ReadWrite)); const auto time=file.fileTime(QFileDevice::FileModificationTime); const auto size=file.size();
    auto product=copy; product.baseId.clear(); auto bytes=QJsonDocument(product.toJson()).toJson(); QVERIFY(bytes.size()<size); bytes+=QByteArray(size-bytes.size(),'\n');
    QVERIFY(file.resize(0)); QVERIFY(file.seek(0)); QCOMPARE(file.write(bytes),size); QVERIFY(file.flush()); QVERIFY(file.setFileTime(time,QFileDevice::FileModificationTime)); file.close();
    QCOMPARE(document.removePlacementCopies({"custom.copy"}),0); QVERIFY(QFileInfo::exists(path));
    // CodeRabbit PR #10: 256 own parts plus a changed built-in saved fine but could not be opened again.
    LightingDocument full(catalog()); auto own=catalog().first();
    for(int i=0;i<256;++i) { own.id=QString("custom.own%1").arg(i); own.name=own.id; full.defineComponent(own); }
    const auto project=temporary.filePath("full.lighting.json"); full.save(project);
    { LightingDocument reopened(catalog()); reopened.load(project); QCOMPARE(reopened.customComponents().size(),256); }
    QFile before(project); QVERIFY(before.open(QIODevice::ReadOnly)); const auto saved=before.readAll(); before.close();
    auto changed=catalog().first(); changed.positions[0]+=QPointF(0,5); full.defineComponent(changed,true);
    QVERIFY_EXCEPTION_THROWN(full.save(project),std::invalid_argument);
    QVERIFY(before.open(QIODevice::ReadOnly)); QCOMPARE(before.readAll(),saved);
}
void EditorTest::moveToolGrabsParticles()
{
    // Between its particles a particle effect could not be dragged: the press started a selection rectangle.
    LightingDocument document(catalog()); const auto layer=document.addLayer(EffectKind::Rain);
    document.edit("Frame",[](auto& state){auto& l=state.layers[0];l.center={320,200};l.extent={300,200};l.particleCount=1;});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects); canvas.resize(1000,700); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.fitToView(); canvas.setPreviewFrame(document.render(),0); canvas.select({}); canvas.repaint();
    QPointF empty; const auto image=document.render();
    for(int x=200;x<440 && empty.isNull();x+=7) for(int y=120;y<280;y+=7) if(image.pixelColor(x,y).alpha()==0 || image.pixelColor(x,y)==QColor(Qt::black)) { empty={double(x),double(y)}; break; }
    QVERIFY(!empty.isNull());
    const auto drag=[&](QPointF from,QPointF by) {
        const auto a=canvas.viewportPoint(from).toPoint(),b=canvas.viewportPoint(from+by).toPoint();
        QTest::mousePress(&canvas,Qt::LeftButton,Qt::AltModifier,a); QTest::mouseMove(&canvas,(a+b)/2); QTest::mouseMove(&canvas,b); QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::AltModifier,b); };
    drag(empty,{40,25});
    QCOMPARE(canvas.selection(),layer);
    QVERIFY2(QLineF(document.state().layers[0].center,QPointF(360,225)).length()<2,qPrintable(QString("%1,%2").arg(document.state().layers[0].center.x()).arg(document.state().layers[0].center.y())));
    // Outside its frame nothing is grabbed, and a visible shape below keeps priority over the empty frame.
    canvas.select({}); drag({20,20},{10,10}); QVERIFY(QLineF(document.state().layers[0].center,QPointF(360,225)).length()<2);
    document.history()->setClean();
}
void EditorTest::portChangeKeepsSetup()
{
    const auto profile=channelProfile();QStringList paths{"fake://one"};
    LightingWindow window(catalog(),[&paths,profile] {
        QVector<ProfileCandidate> result;for(const auto& path:paths){ProfileCandidate candidate;candidate.profileId=profile.id;candidate.device.path=path;result.append(candidate);}return result;
    },nullptr,{profile});
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QTRY_COMPARE(window.discoveredHardware().size(),1);
    const auto part=window.document().addComponent("test.strip"),other=window.document().addComponent("test.strip");
    window.document().edit("Attach",[&](LightingState& state) {
        ChannelAssignment one;one.endpoint="fake://one";one.profileId=profile.id;one.channelId="Direct";one.software=true;one.placements={part};one.timeOffset=3;
        auto planned=one;planned.id=QUuid::createUuid();planned.endpoint="offline:"+profile.id;planned.placements={other};state.assignments={one,planned};
    });
    auto* refresh=window.findChild<QPushButton*>("refreshHeaders");
    paths={"fake://two"};refresh->click();
    QCOMPARE(window.document().state().assignments.size(),2);
    QCOMPARE(window.document().state().assignments[0].endpoint,QString("fake://two"));
    QCOMPARE(window.document().state().assignments[0].placements,QVector<QUuid>{part});QCOMPARE(window.document().state().assignments[0].timeOffset,3.);
    QCOMPARE(window.document().state().assignments[1].endpoint,"offline:"+profile.id); // Planning is never adopted.
    QVERIFY(window.statusBar()->currentMessage().contains("setup was kept"));
    window.document().history()->undo();QCOMPARE(window.document().state().assignments[0].endpoint,QString("fake://one"));
    // Two new ones: ask, change nothing. Unplugged only: change nothing.
    paths={"fake://two","fake://three"};refresh->click();
    QCOMPARE(window.document().state().assignments[0].endpoint,QString("fake://one"));QVERIFY(window.statusBar()->currentMessage().contains("Assign to another device"));
    paths={};refresh->click();QCOMPARE(window.document().state().assignments[0].endpoint,QString("fake://one"));
    window.document().history()->setClean();
}
void EditorTest::removeAbsentDevice()
try {
    LightingDocument document(catalog(),nullptr,{channelProfile()});
    const auto a=document.addComponent("test.strip"),b=document.addComponent("test.strip"),c=document.addComponent("test.strip");
    const auto layer=document.addLayer(EffectKind::Circle);
    ChannelAssignment old;old.endpoint="old";old.profileId="test.device";old.channelId="Direct";old.software=true;old.placements={b,a};
    document.assignChannel(old);auto fresh=old;fresh.id=QUuid::createUuid();fresh.endpoint="new";fresh.placements={c};document.assignChannel(fresh);
    const auto oldId=document.state().assignments[0].id;
    document.edit("Target",[&](LightingState& state){for(auto& l:state.layers)if(l.id==layer){l.allChannels=false;l.channelTargets={oldId};}});
    // Reassign: order and targets move over, the default setup at the new endpoint goes.
    document.reassignDevice("old","new","test.device");
    QCOMPARE(document.state().assignments.size(),1);QCOMPARE(document.state().assignments[0].endpoint,QString("new"));
    QCOMPARE(document.state().assignments[0].placements,(QVector<QUuid>{b,a}));QCOMPARE(document.state().placements.size(),2);
    QCOMPARE(document.state().layers[0].channelTargets.size(),1);
    document.history()->undo();QCOMPARE(document.state().assignments.size(),2);
    // Nothing to hand on: the target keeps its setup and no undo step appears (CodeRabbit PR #10).
    const int steps=document.history()->index();
    QVERIFY(!document.reassignDevice("gone","new","test.device"));
    QCOMPARE(document.state().assignments.size(),2);QCOMPARE(document.state().placements.size(),3);QCOMPARE(document.history()->index(),steps);
    document.removeDevice("old","test.device");
    QCOMPARE(document.state().assignments.size(),1);QCOMPARE(document.state().placements.size(),1);QCOMPARE(document.state().placements[0].id,c);
    QVERIFY(document.state().layers[0].channelTargets.isEmpty());
    document.history()->undo();QCOMPARE(document.state().placements.size(),3);document.history()->setClean();
} catch(const std::exception& error) { QFAIL(error.what()); }
void EditorTest::disconnectedDevicesHidden()
{
    QSettings().remove("editor/disconnectedDevices");
    const auto profile=channelProfile();bool found=true;
    LightingWindow window(catalog(),[&found,profile] {
        QVector<ProfileCandidate> result;if(!found)return result;
        ProfileCandidate candidate;candidate.profileId=profile.id;candidate.device.path="fake://one";result.append(candidate);return result;
    },nullptr,{profile});
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QTRY_COMPARE(window.discoveredHardware().size(),1);
    const auto present=window.document().addComponent("test.strip"),absent=window.document().addComponent("test.strip");
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");canvas->selectMany({present,absent},absent);
    window.document().edit("Attach",[&](LightingState& state) {
        ChannelAssignment online;online.endpoint="fake://one";online.profileId=profile.id;online.channelId="Direct";online.placements={present};
        auto offline=online;offline.id=QUuid::createUuid();offline.endpoint="fake://unplugged";offline.placements={absent};
        state.assignments={online,offline};
    });
    // Default: hidden, and the selection made while it was still present drops it.
    QCOMPARE(canvas->selections(),QSet<QUuid>({present}));QCOMPARE(canvas->selection(),present);
    canvas->selectMany({present,absent},present);QCOMPARE(canvas->selections(),QSet<QUuid>({present}));
    // Dim: still drawn, still not selectable.
    QSettings().setValue("editor/disconnectedDevices","dim");window.findChild<QPushButton*>("refreshHeaders")->click();
    canvas->selectMany({present,absent},present);QCOMPARE(canvas->selections(),QSet<QUuid>({present}));
    // No scan result (offline planning): everything shows and is selectable again.
    found=false;window.findChild<QPushButton*>("refreshHeaders")->click();QVERIFY(window.discoveredHardware().isEmpty());
    canvas->selectMany({present,absent},present);QCOMPARE(canvas->selections(),QSet<QUuid>({present,absent}));
    // The project keeps both devices whatever the canvas shows.
    QCOMPARE(window.document().state().placements.size(),2);
    QSettings().remove("editor/disconnectedDevices");window.document().history()->setClean();
}

// Untested profiles (owner decision 2026-12-03): detected only after opt-in with a confirmed warning, or when the
// project already uses the device; the dialog warns only about newly enabled ones.
void EditorTest::untestedHardwareNeedsOptIn()
{
    QSettings().remove(untestedHardwareSetting);
    const auto cleanup=qScopeGuard([]{QSettings().remove(untestedHardwareSetting);});
    auto profile=channelProfile();profile.untested=true;profile.name="MSI TEST BOARD";
    // An I/O shield is attached automatically on tested boards; on an untested one it must wait for the user.
    ChannelProfile shield;shield.id="IOShield";shield.maxLeds=6;shield.direct=true;shield.address={{"componentId","test.strip"}};
    profile.channels.append(shield);
    {
        auto control=profile;control.untested=false;
        LightingWindow window(catalog(),[control] {
            ProfileCandidate candidate;candidate.profileId=control.id;candidate.device.path="fake://board";return QVector<ProfileCandidate>{candidate};
        },nullptr,{control});
        window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.findChild<QPushButton*>("refreshHeaders")->click();QCOMPARE(window.document().state().assignments.size(),1);
        window.document().history()->setClean();
    }
    auto tested=channelProfile();tested.id="tested.board";tested.name="MSI TESTED BOARD";
    QVERIFY(DeviceProfile::fromJson([] { auto json=QJsonDocument::fromJson(R"({"schemaVersion":1,"id":"a","driverId":"d","name":"n","untested":true,
        "match":{"vendorId":1,"productId":2},"channels":[{"id":"c","maxLeds":1,"direct":true,"nativeModes":[],"address":{}}]})").object(); return json; }()).untested);
    QCOMPARE(profileManufacturer(profile),QString("MSI"));QCOMPARE(profileModel(profile),QString("TEST BOARD"));
    QCOMPARE(profileCategory(profile),QString("Controllers"));
    LightingWindow window(catalog(),[profile] {
        ProfileCandidate candidate;candidate.profileId=profile.id;candidate.device.path="fake://board";return QVector<ProfileCandidate>{candidate};
    },nullptr,{profile,tested});
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* refresh=window.findChild<QPushButton*>("refreshHeaders");
    refresh->click();QVERIFY(window.discoveredHardware().isEmpty());
    // The dialog lists only the untested profile; declining the warning stores nothing.
    UntestedHardwareDialog dialog(window.document().profiles(),{});
    auto* list=dialog.findChild<QListWidget*>("untestedProfiles");
    QListWidgetItem* row=nullptr;for(int i=0;i<list->count();++i) if(list->item(i)->data(Qt::UserRole).toString()==profile.id) row=list->item(i);
    QVERIFY(row);for(int i=0;i<list->count();++i) QVERIFY(list->item(i)->data(Qt::UserRole).toString()!=tested.id);
    row->setCheckState(Qt::Checked);
    QStringList asked;dialog.confirm=[&asked](const QStringList& names) { asked=names; return false; };
    dialog.accept();QCOMPARE(dialog.result(),int(QDialog::Rejected));QCOMPARE(asked,QStringList{"MSI TEST BOARD"});
    // Two separate warnings: declining the second one stores nothing either.
    QStringList askedAgain;dialog.confirm=[](const QStringList&) { return true; };
    dialog.confirmAgain=[&askedAgain](const QStringList& names) { askedAgain=names; return false; };
    dialog.accept();QCOMPARE(dialog.result(),int(QDialog::Rejected));QCOMPARE(askedAgain,QStringList{"MSI TEST BOARD"});
    dialog.confirmAgain=[](const QStringList&) { return true; };
    dialog.accept();QCOMPARE(dialog.result(),int(QDialog::Accepted));QCOMPARE(dialog.enabled(),QSet<QString>{profile.id});
    // Already enabled: no second warning.
    UntestedHardwareDialog again(window.document().profiles(),{profile.id});bool warned=false;
    again.confirm=again.confirmAgain=[&warned](const QStringList&) { warned=true; return false; };
    again.accept();QVERIFY(!warned);QCOMPARE(again.result(),int(QDialog::Accepted));
    QSettings().setValue(untestedHardwareSetting,QStringList{profile.id});
    refresh->click();QCOMPARE(window.discoveredHardware().size(),1);QVERIFY(window.document().state().assignments.isEmpty());
    {
        // An untested standalone device has no parts to attach: after the opt-in it is placed like a tested one.
        DeviceProfile device;device.id="untested.device";device.name="Test monitor";device.driverId="lighting.auxiliary";device.untested=true;
        ChannelProfile light;light.id="Light";light.maxLeds=6;light.direct=true;light.address={{"componentId","test.strip"}};
        device.channels={light};
        LightingWindow standalone(catalog(),[] {
            ProfileCandidate candidate;candidate.profileId="untested.device";candidate.device.path="fake://monitor";return QVector<ProfileCandidate>{candidate};
        },nullptr,{device});
        standalone.show();QVERIFY(QTest::qWaitForWindowExposed(&standalone));
        auto* rescan=standalone.findChild<QPushButton*>("refreshHeaders");
        QSettings().setValue(untestedHardwareSetting,QStringList{profile.id});
        rescan->click();QVERIFY(standalone.document().state().assignments.isEmpty());
        QSettings().setValue(untestedHardwareSetting,QStringList{profile.id,device.id});
        rescan->click();QCOMPARE(standalone.discoveredHardware().size(),1);
        QVERIFY2(standalone.document().state().assignments.size()==1,qPrintable(standalone.statusBar()->currentMessage()));
        QSettings().setValue(untestedHardwareSetting,QStringList{profile.id});
        standalone.document().history()->setClean();
    }
    // Turned off again, but the project uses the board: it stays detected.
    window.document().edit("Attach",[&](LightingState& state) {
        ChannelAssignment assignment;assignment.endpoint="fake://board";assignment.profileId=profile.id;assignment.channelId="Direct";
        assignment.software=false;assignment.native.id="steady";state.assignments={assignment};
    });
    QSettings().remove(untestedHardwareSetting);
    refresh->click();QCOMPARE(window.discoveredHardware().size(),1);
    window.document().history()->setClean();
}

void EditorTest::missingDeviceAssistantReadsOnly()
{
    // Stage 0 of docs/ANALYSIS_ASSISTANT_PLAN.md: classification, descriptors only for the chosen device, report
    // without paths and without the items the user removed.
    const auto vendorDefined=[](quint16 vid,quint16 pid,int page,const QString& name) {
        SurveyInterface item; item.vendorId=vid; item.productId=pid; item.usagePage=page; item.usage=1; item.interfaceNumber=0;
        item.product=name; item.path="fake://secret/"+name; return item;
    };
    HardwareSurvey survey; survey.boardManufacturer="Micro-Star International Co., Ltd."; survey.boardModel="MAG TEST (MS-0000)";
    survey.interfaces={vendorDefined(1,2,0xFF00,"Untested ctl"),vendorDefined(0x1234,0x5678,0x59,"Lamp strip"),
        vendorDefined(0x0C45,0x8009,0xFF13,"Opt-in keyboard"),vendorDefined(0x3333,0x4444,0xFF00,"Unknown ctl"),
        vendorDefined(0x5555,0x6666,1,"Plain mouse")};
    survey.interfaces[4].manufacturer="(Standardsystemgeräte)"; survey.interfaces[3].manufacturer="ACME";
    const auto devices=surveyDevices(survey);
    QCOMPARE(devices.size(),5); // no usage-page filter: the Razer Basilisk V3 lights over page 0x0C
    QVERIFY(std::any_of(devices.cbegin(),devices.cend(),[](const SurveyDevice& d){return d.name=="Plain mouse";})); // placeholder dropped
    QVERIFY(std::any_of(devices.cbegin(),devices.cend(),[](const SurveyDevice& d){return d.name=="ACME Unknown ctl";}));
    const auto byName=[&](const QString& name) { return &*std::find_if(devices.cbegin(),devices.cend(),[&](const SurveyDevice& d){return d.name==name;}); };
    auto untested=channelProfile(); untested.id="untested.ctl"; untested.name="Untested ctl profile"; untested.untested=true;
    untested.match=QJsonObject{{"vendorId",1},{"productId",2}};
    auto optIn=channelProfile(); optIn.id="optin"; optIn.name="Opt-in profile"; optIn.match=QJsonObject{{"vendorId",0x0C45},{"productId",0x8009}};
    auto board=channelProfile(); board.id="board"; board.name="Board profile"; board.untested=true;
    board.match=QJsonObject{{"vendorId",9},{"productId",9},{"boardModel","mag test (ms-0000)"}};
    const auto hidden=[](const DeviceProfile&) { return false; };
    QCOMPARE(classifyMissingDevice(byName("Untested ctl"),survey,{untested},hidden,{}).finding,AssistantFinding::Untested);
    QCOMPARE(classifyMissingDevice(byName("Untested ctl"),survey,{untested},[](const DeviceProfile&){return true;},{}).finding,AssistantFinding::Supported);
    QCOMPARE(classifyMissingDevice(byName("Opt-in keyboard"),survey,{untested},hidden,{optIn}).finding,AssistantFinding::SettingOptIn);
    QCOMPARE(classifyMissingDevice(byName("Lamp strip"),survey,{untested},hidden,{optIn}).finding,AssistantFinding::DynamicLighting);
    QCOMPARE(classifyMissingDevice(byName("ACME Unknown ctl"),survey,{untested},hidden,{optIn}).finding,AssistantFinding::Unknown);
    QCOMPARE(classifyMissingDevice(nullptr,survey,{untested},hidden,{}).finding,AssistantFinding::Unknown);
    // A WinUSB profile matches the device Windows lists by its HID interface (AOC AGON, 2026-12-06).
    auto winusb=channelProfile(); winusb.id="winusb"; winusb.untested=true;
    winusb.match=QJsonObject{{"transport","winusb"},{"vendorId",0x3333},{"productId",0x4444}};
    QCOMPARE(classifyMissingDevice(byName("ACME Unknown ctl"),survey,{winusb},hidden,{}).finding,AssistantFinding::Untested);
    QCOMPARE(classifyMissingDevice(nullptr,survey,{untested,board},hidden,{}).finding,AssistantFinding::Untested);
    // A board profile without a model name (msi.mystic185) fits through the board's own USB ID.
    auto byUsb=board; byUsb.match=QJsonObject{{"vendorId",1},{"productId",2},{"boardManufacturer","Micro-Star International Co., Ltd."}};
    QCOMPARE(profileCategory(byUsb),QString("Motherboards"));
    QCOMPARE(classifyMissingDevice(nullptr,survey,{byUsb},hidden,{}).finding,AssistantFinding::Untested);
    byUsb.match["productId"]=3; QCOMPARE(classifyMissingDevice(nullptr,survey,{byUsb},hidden,{}).finding,AssistantFinding::Unknown);

    QStringList read;
    MissingDeviceAssistant assistant(survey,{untested},hidden,{optIn});
    assistant.readDescriptor=[&read](const QString& path) { read.append(path); return QByteArray::fromHex("0600ff0901"); };
    bool openedUntested=false; assistant.openUntestedHardware=[&] { openedUntested=true; };
    auto* next=assistant.findChild<QPushButton*>("assistantNext"); auto* list=assistant.findChild<QListWidget*>("assistantDevices");
    next->click(); QVERIFY(!next->isEnabled()); // nothing chosen yet
    QVERIFY(read.isEmpty());
    const auto selectRow=[&](const QString& prefix) { for(int i=0;i<list->count();++i) if(list->item(i)->text().startsWith(prefix)) list->setCurrentRow(i); };
    selectRow("ACME Unknown ctl"); next->click();
    QCOMPARE(read,QStringList{"fake://secret/Unknown ctl"}); // only the chosen device
    QVERIFY(!assistant.findChild<QPushButton*>("assistantShortcut")->isVisible());
    auto* items=assistant.findChild<QListWidget*>("assistantReportItems");
    for(int i=0;i<items->count();++i) if(items->item(i)->data(Qt::UserRole)=="otherDevices") items->item(i)->setCheckState(Qt::Unchecked);
    QTemporaryDir dir; const auto file=dir.filePath("report.json");
    QString suggested; assistant.chooseReportFile=[&](const QString& name) { suggested=name; return file; };
    next->click(); QCOMPARE(assistant.result(),int(QDialog::Accepted)); QVERIFY(suggested.endsWith(".json"));
    QFile saved(file); QVERIFY(saved.open(QIODevice::ReadOnly)); const auto bytes=saved.readAll();
    const auto json=QJsonDocument::fromJson(bytes).object();
    QVERIFY(!json.contains("otherDevices")); QVERIFY(json.contains("board"));
    QCOMPARE(json.value("device").toObject().value("vendorId").toString(),QString("0x3333"));
    QCOMPARE(json.value("device").toObject().value("interfaces").toArray().at(0).toObject().value("reportDescriptor").toString(),QString("06 00 ff 09 01"));
    QVERIFY(!bytes.contains("fake://")); // no device path (it carries instance IDs)

    MissingDeviceAssistant shortcut(survey,{untested},hidden,{});
    shortcut.openUntestedHardware=[&] { openedUntested=true; };
    auto* list2=shortcut.findChild<QListWidget*>("assistantDevices");
    shortcut.findChild<QPushButton*>("assistantNext")->click();
    for(int i=0;i<list2->count();++i) if(list2->item(i)->text().startsWith("Untested ctl")) list2->setCurrentRow(i);
    shortcut.findChild<QPushButton*>("assistantNext")->click();
    shortcut.show(); auto* jump=shortcut.findChild<QPushButton*>("assistantShortcut"); QVERIFY(jump->isVisible());
    jump->click(); QVERIFY(openedUntested); QCOMPARE(shortcut.result(),int(QDialog::Accepted));

    // Devices without HID (2026-12-27): graphics cards, memory and other USB devices, with OpenRGB's names for the ID.
    const auto inventory=[](InventoryDevice::Bus bus,quint16 vid,quint16 pid,const QString& name,quint16 subVid=0,quint16 subPid=0) {
        return InventoryDevice{bus,vid,pid,subVid,subPid,name};
    };
    using Bus=InventoryDevice::Bus;
    HardwareSurvey system; system.boardManufacturer="Gigabyte"; system.boardModel="B TEST";
    system.interfaces={vendorDefined(0x1B1C,0x0C10,0xFF00,"Commander")};
    system.inventory={inventory(Bus::Usb,0x1B1C,0x0C10,"Commander PRO"),inventory(Bus::Usb,0x0BDA,0x9210,"Drive"),
        inventory(Bus::Pci,0x10DE,0x2C02,"RTX 5080",0x1458,0x4179),inventory(Bus::Memory,0,0,"ADATA AX5U"),inventory(Bus::Memory,0,0,"ADATA AX5U"),
        inventory(Bus::Usb,0x0B05,0x1866,"Two names"),inventory(Bus::Pci,0x1B1C,0x0C10,"Same numbers",1,1)};
    const auto all=surveyDevices(system); QCOMPARE(all.size(),6); // the HID row and its USB entry are one device, equal modules too
    const auto row=[&](const QString& name) { return &*std::find_if(all.cbegin(),all.cend(),[&](const SurveyDevice& d){return d.name==name;}); };
    QCOMPARE(row("Commander")->interfaces.size(),1); QCOMPARE(row("RTX 5080")->ids(),QString("10DE:2C02/1458:4179"));
    QCOMPARE(knownModels(*row("Commander")),QStringList{"Corsair Commander Pro"});
    QCOMPARE(knownModels(*row("Two names")),(QStringList{"ASUS Aura Core","ASUS ROG Strix SCAR 17"}));
    QVERIFY(knownModels(*row("Same numbers")).isEmpty()); // USB numbers on the PCI bus are another device
    const auto known=classifyMissingDevice(row("Commander"),system,{},hidden,{});
    QCOMPARE(known.finding,AssistantFinding::KnownElsewhere); QVERIFY(assistantFindingText(known,false).contains("Corsair Commander Pro"));
    QCOMPARE(classifyMissingDevice(row("Drive"),system,{},hidden,{}).finding,AssistantFinding::Unknown);
    auto card=channelProfile(); card.id="card"; card.match=QJsonObject{{"transport","nvapi"},{"endpoint","nvapi://10de:2c02/1458:4179"},{"vendorId",0x10DE},{"productId",0x2C02}};
    auto memory=channelProfile(); memory.id="ram"; memory.match=QJsonObject{{"transport","pawnio"},{"endpoint","pawnio://amd-piix4/0/0x71"},{"vendorId",0x1022},{"productId",0x790B}};
    const auto usable=[](const DeviceProfile&) { return true; };
    QCOMPARE(classifyMissingDevice(row("RTX 5080"),system,{card},usable,{},{"card"}).finding,AssistantFinding::Supported);
    QCOMPARE(classifyMissingDevice(row("RTX 5080"),system,{card},usable,{}).finding,AssistantFinding::NotReached); // Linux
    QCOMPARE(classifyMissingDevice(row("ADATA AX5U"),system,{memory},usable,{},{"ram"}).finding,AssistantFinding::Supported);
    QCOMPARE(classifyMissingDevice(row("ADATA AX5U"),system,{memory},usable,{}).finding,AssistantFinding::Unknown);
    const auto gpuReport=QJsonDocument(assistantReport(system,row("RTX 5080"),{},{})).toJson();
    QVERIFY(gpuReport.contains("Gigabyte GeForce RTX 5080 Aero OC") && gpuReport.contains("\"0x4179\"") && !gpuReport.contains("fake://"));

    // The unasked notice: silent for unknown drives, memory and everything a usable profile covers.
    const auto noticed=[&](const QVector<DeviceProfile>& loaded,const std::function<bool(const DeviceProfile&)>& detectable,const QVector<DeviceProfile>& optional={}) {
        QStringList names; for(const auto& d:noticeableDevices(system,loaded,detectable,optional,{})) names.append(d.name);
        return names;
    };
    QCOMPARE(noticed({},usable),(QStringList{"Commander","RTX 5080","Two names"}));
    auto commander=channelProfile(); commander.id="commander"; commander.match=QJsonObject{{"vendorId",0x1B1C},{"productId",0x0C10},{"usagePage",0xFF42},{"interfaceNumber",7}};
    QCOMPARE(noticed({commander,card},usable),QStringList{"Two names"}); // usage page and interface do not matter here
    commander.match["boardManufacturer"]="Gigabyte"; commander.match["boardModel"]="Another board";
    QCOMPARE(noticed({commander,card},usable),(QStringList{"Commander","Two names"})); // same controller, board without a profile
    auto drive=channelProfile(); drive.id="drive"; drive.untested=true; drive.match=QJsonObject{{"vendorId",0x0BDA},{"productId",0x9210}};
    QVERIFY(noticed({drive},hidden).contains("Drive")); QVERIFY(noticed({},usable,{drive}).contains("Drive")); QVERIFY(!noticed({drive},usable).contains("Drive"));

    QSettings().remove(hiddenHardwareNotices);
    {
        bool fail=false;
        LightingWindow shown(catalog(),[&fail] { if(fail) throw std::runtime_error("scan failed"); return QVector<ProfileCandidate>{}; },nullptr,{},false);
        shown.hardwareInventory=[&] { auto copy=system; copy.interfaces.clear(); return copy; };
        auto* notice=shown.findChild<QWidget*>("unknownHardwareNotice"); auto* scan=shown.findChild<QPushButton*>("refreshHeaders");
        QVERIFY(notice->isHidden()); fail=true; scan->click(); QVERIFY(!notice->isHidden()); // also after a failed scan
        const auto text=shown.findChild<QLabel*>("unknownHardwareText")->text(); QVERIFY2(text.endsWith("Commander PRO (1B1C:0C10), RTX 5080 (10DE:2C02/1458:4179), Two names (0B05:1866)"),qPrintable(text));
        fail=false; scan->click(); QVERIFY(!shown.statusBar()->currentMessage().contains("See Devices")); // said only when a device newly appears
        shown.findChild<QPushButton*>("unknownHardwareHide")->click(); QVERIFY(notice->isHidden());
        scan->click(); QVERIFY(notice->isHidden());
        system.inventory.append(inventory(Bus::Usb,0x048D,0x8297,"New controller"));
        scan->click(); QVERIFY(!notice->isHidden()); QVERIFY(shown.statusBar()->currentMessage().contains("See Devices"));
    }
    LightingWindow restarted(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{},false); // hidden devices stay hidden
    system.inventory.removeLast(); restarted.hardwareInventory=[&] { return system; };
    restarted.findChild<QPushButton*>("refreshHeaders")->click(); QVERIFY(restarted.findChild<QWidget*>("unknownHardwareNotice")->isHidden());
    QSettings().remove(hiddenHardwareNotices);
    MissingDeviceAssistant chosen(system,{},usable,{}); chosen.selectDevice("pci:10DE:2C02/1458:4179");
    QVERIFY(chosen.findChild<QListWidget*>("assistantDevices")->currentItem()->text().startsWith("RTX 5080"));
    QVERIFY(chosen.findChild<QPushButton*>("assistantNext")->isEnabled());

    // Devices: the entry point is the primary action while no controller is found.
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{});
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QPushButton*>("refreshHeaders")->click();
    QVERIFY(window.findChild<QPushButton*>("missingDevice")->property("primary").toBool());
}

void EditorTest::panelsSurviveMinimizeAndClose()
{
    // Owner report 2026-11-24: navigator and inspector were saved as hidden without a user action.
    // Minimizing hid the docks and was recorded as the user's choice; window and tab changes must not be.
    QTemporaryDir dir;QSettings settings(dir.filePath("panels.ini"),QSettings::IniFormat);
    const QVariantMap shown{{"navigator",true},{"inspector",true}};
    {
        LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);window.resize(1400,900);
        AppSession restore(window,settings,dir.filePath("recovery.json"));restore.restore([]{return false;});
        window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* tabs=window.findChild<QTabWidget*>("lightingViews");
        const auto unchanged=[&]{QCoreApplication::processEvents();return window.workspacePanelPreferences()==shown;};
        tabs->setCurrentIndex(1);QVERIFY(unchanged());
        window.hide();QVERIFY(unchanged());window.show();QVERIFY(unchanged());
        window.showMinimized();QVERIFY(unchanged());window.showNormal();QVERIFY(unchanged());
        tabs->setCurrentIndex(2);QVERIFY(unchanged());window.showMaximized();QVERIFY(unchanged());
        tabs->setCurrentIndex(1);window.showMinimized();QVERIFY(unchanged());
        QVERIFY(window.close()); // Closing while minimized, as from the tray or the taskbar.
    }
    QCOMPARE(settings.value("window/panels").toMap(),shown);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);window.resize(1400,900);
    AppSession restore(window,settings,dir.filePath("recovery.json"));restore.restore([]{return false;});
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    QCOMPARE(window.findChild<QTabWidget*>("lightingViews")->currentIndex(),1);
    // The offscreen screen is 800 px wide; a restored maximized window would enter compact mode.
    window.showNormal();window.resize(1400,900);QCoreApplication::processEvents();
    QVERIFY(window.findChild<QDockWidget*>("layersDock")->isVisible());QVERIFY(window.findChild<QDockWidget*>("propertiesDock")->isVisible());
}

void EditorTest::legacyArtworkToolbarRestore()
{
    LightingWindow previous(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    // Recreate the removed toolbar in the fixture; current windows deliberately do not own one.
    auto* oldArtwork=new QToolBar("Brand artwork",&previous);oldArtwork->setObjectName("artworkToolbar");
    oldArtwork->setFixedHeight(400);
    previous.insertToolBar(previous.findChild<QToolBar*>("workspaceNavigation"),oldArtwork);
    previous.insertToolBarBreak(previous.findChild<QToolBar*>("workspaceNavigation"));
    const auto legacy=previous.saveState(5);
    LightingWindow restored(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    QVERIFY(restored.restoreState(legacy,5));restored.restoreWorkspacePanelPreferences({});
    restored.resize(1440,960);restored.show();QVERIFY(QTest::qWaitForWindowExposed(&restored));QCoreApplication::processEvents();
    QVERIFY(!restored.findChild<QToolBar*>("artworkToolbar"));
    auto* navigation=restored.findChild<QToolBar*>("workspaceNavigation");QVERIFY(navigation);
    QVERIFY(navigation->isVisible());QVERIFY(restored.findChild<QLabel*>("studioBrand")->isVisible());
    auto* canvas=restored.findChild<LightingCanvas*>("layoutCanvas");QVERIFY(canvas);
    QVERIFY(canvas->isVisible());QVERIFY(canvas->height()>restored.height()/2);
    // A round trip must not resurrect the removed banner or reserve its old 400px row.
    const auto roundTrip=restored.saveState(5);QVERIFY(restored.restoreState(roundTrip,5));
    QCoreApplication::processEvents();QVERIFY(canvas->height()>restored.height()/2);
    QVERIFY(restored.grab().save(artifactDirectory()+"/refined-legacy-toolbar.png"));
}

void EditorTest::proceduralSourceControls()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.resize(1440,1000);window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    for(auto kind:{EffectKind::Plasma,EffectKind::Kaleidoscope}) {
        window.findChild<QAction*>("create_"+effectDefinition(kind).id)->trigger();
        for(const auto* id:{"patternFrequency","patternContrast","patternWarp"}) {
            auto* control=window.findChild<QDoubleSpinBox*>(id);QVERIFY(control);QVERIFY(!control->isHidden());
            const auto before=window.document().render(.37);const auto old=control->value();control->setValue(QString(id)=="patternWarp" ? .7 : 2.3);
            QVERIFY(window.document().render(.37)!=before);window.document().history()->undo();QCOMPARE(control->value(),old);window.document().history()->redo();
        }
        QCoreApplication::processEvents();QTest::qWait(30);
        QVERIFY(window.grab().save(artifactDirectory()+"/refined-"+effectDefinition(kind).id+".png"));
    }
    window.findChild<QAction*>("create_dna")->trigger();
    auto* width=window.findChild<QDoubleSpinBox*>("patternWavelength");QVERIFY(!width->isHidden());
    const auto before=window.document().render(.37);width->setValue(2);QCOMPARE(width->text(),QString("200"));QVERIFY(window.document().render(.37)!=before);
    auto* amplitude=window.findChild<QDoubleSpinBox*>("patternAmplitude");QCOMPARE(amplitude->maximum(),.45);
    QCoreApplication::processEvents();QTest::qWait(30);QVERIFY(window.grab().save(artifactDirectory()+"/refined-dna.png"));
    window.findChild<QAction*>("create_visor")->trigger();auto* band=window.findChild<QDoubleSpinBox*>("patternWidth");QCOMPARE(band->maximum(),.5);band->setValue(.5);
    QTemporaryDir dir;const auto path=dir.filePath("spatial.json");window.document().save(path);
    LightingDocument loaded(catalog());loaded.load(path);QCOMPARE(loaded.render(.37),window.document().render(.37));
    // Old files do not require new keys or accidentally inherit UI changes from the current document.
    QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));auto json=QJsonDocument::fromJson(file.readAll()).object();file.close();json["schemaVersion"]=21;
    QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));file.write(QJsonDocument(json).toJson());file.close();loaded.load(path);
    for(const auto& source:loaded.state().layers){QCOMPARE(source.patternFrequency,1.);QCOMPARE(source.patternContrast,1.);QCOMPARE(source.patternWarp,0.);QCOMPARE(source.patternWavelength,1.);}
    auto invalid=window.document().state().layers.last();invalid.patternFrequency=4.1;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
    invalid.patternFrequency=1;invalid.patternWavelength=0;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
    QVERIFY(!window.findChild<QWidget*>("studioArtworkBanner"));
    QVERIFY(window.grab().save(artifactDirectory()+"/refined-background.png"));
    window.document().history()->setClean();
}

void EditorTest::effectReferenceGallery()
{
    QImage sheet(1280,520,QImage::Format_ARGB32_Premultiplied);sheet.fill(QColor("#06101e"));QPainter painter(&sheet);
    int row=0;
    for(auto kind:{EffectKind::Lightning,EffectKind::Fireworks}) {
        EffectLayer source;source.effect=kind;source.extent={440,350};source.particleCount=kind==EffectKind::Lightning ? 1 : 240;source.particleSize=2;
        source.gradientColors=kind==EffectKind::Lightning ? QVector<QColor>{QColor("#568bff"),Qt::white} : QVector<QColor>{QColor("#ff6114"),QColor("#ffd470"),Qt::white};
        for(int i=0;i<4;++i) {
            const double seconds=kind==EffectKind::Lightning ? .05+i*.16 : .9+i*.42;
            const auto frame=renderEffect(source,seconds);QCOMPARE(frame,renderEffect(source,seconds));
            painter.setPen(Qt::white);painter.drawText(i*320+8,row*260+18,effectDefinition(kind).label+QString(" t=%1").arg(seconds));
            painter.drawImage(QRect(i*320,row*260+24,320,228),frame);
        }
        ++row;
    }
    painter.end();QVERIFY(sheet.save(artifactDirectory()+"/lightning-fireworks-reference.png"));
}

void EditorTest::expandedPatternLimits()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    for(const auto& definition:effectDefinitions())if(isPattern(definition.kind) && canCreateEffect(definition.kind)) {
        window.findChild<QAction*>("create_"+definition.id)->trigger();
        auto* rate=window.findChild<QDoubleSpinBox*>("patternSpeed");
        auto* repeats=window.findChild<QDoubleSpinBox*>("effectRepetitions");
        QCOMPARE(rate->minimum(),-10.);QCOMPARE(rate->maximum(),10.);QCOMPARE(repeats->maximum(),64.);
        rate->setValue(10);repeats->setValue(64);
        QCOMPARE(window.document().state().layers.last().patternSpeed,10.);
        QCOMPARE(window.document().state().layers.last().repetitions,64);
        window.document().history()->undo();QCOMPARE(repeats->value(),4.);
        window.document().history()->redo();QCOMPARE(repeats->value(),64.);
        rate->setValue(-10);QCOMPARE(window.document().state().layers.last().patternSpeed,-10.);
    }
    QTemporaryDir dir;const auto path=dir.filePath("expanded.json");window.document().save(path);
    LightingDocument loaded(catalog());loaded.load(path);
    for(const auto& source:loaded.state().layers){QCOMPARE(source.patternSpeed,-10.);QCOMPARE(source.repetitions,64);}
    auto ripple=layer(Qt::cyan);ripple.effect=EffectKind::Ripples;ripple.patternSpeed=10;ripple.repetitions=64;
    QVERIFY(renderEffect(ripple,.013)!=renderEffect(ripple,.029));
    ripple.patternSpeed=10.1;QVERIFY_EXCEPTION_THROWN(validateEffect(ripple),std::invalid_argument);
    ripple.patternSpeed=10;ripple.repetitions=65;QVERIFY_EXCEPTION_THROWN(validateEffect(ripple),std::invalid_argument);
    window.resize(1440,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QAction*>("create_"+effectDefinition(EffectKind::Ripples).id)->trigger();
    window.findChild<QDoubleSpinBox*>("effectRepetitions")->setValue(64);
    auto* rate=window.findChild<QDoubleSpinBox*>("patternSpeed");rate->setValue(10);
    auto* inspector=window.findChild<QTabWidget*>("layerInspectorTabs");inspector->setCurrentIndex(0);QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/ice-ripples-repetitions.png"));
    inspector->setCurrentIndex(1);QCoreApplication::processEvents();QCOMPARE(rate->text(),QString("600"));
    QVERIFY(window.grab().save(artifactDirectory()+"/ice-ripples-speed.png"));
    window.document().history()->setClean();
}

void EditorTest::nativePatterns()
{
    QTemporaryDir temporary;
    QImage gallery(960,1140,QImage::Format_ARGB32_Premultiplied); gallery.fill(QColor("#10131b"));
    QPainter painter(&gallery); painter.setPen(Qt::white);
    int index=0;
    for(const auto& definition:effectDefinitions()) if(isPattern(definition.kind)) {
        LightingDocument document(catalog()); document.addLayer(definition.kind);
        document.edit("Pattern controls",[](auto& state) {
            auto& source=state.layers.last();source.patternSpeed=.4;source.patternWidth=.04;
            source.patternAmplitude=.3;source.patternCells=8;source.fillOrder=2;
            source.gradientPositions.clear();
            for(int i=0;i<source.gradientColors.size();++i)source.gradientPositions.append(i==1 && source.gradientColors.size()==3 ? .4 : i/double(source.gradientColors.size()-1));
        });
        const auto source=document.state().layers.last();
        const auto first=renderEffect(source,.37),later=renderEffect(source,.91);
        QVERIFY2(first!=later,qPrintable(definition.label));
        QCOMPARE(first,renderEffect(source,.37)); // Rendering does not depend on frame history.
        auto frozen=source;frozen.patternSpeed=0;
        QCOMPARE(renderEffect(frozen,.37),renderEffect(frozen,2));
        auto reverse=source;reverse.patternSpeed=-source.patternSpeed;
        // Flame noise scrolls continuously; the geometric patterns repeat after one loop.
        if(definition.kind!=EffectKind::Fireplace && definition.kind!=EffectKind::Aurora) QCOMPARE(renderEffect(source,.37),renderEffect(reverse,1/source.patternSpeed-.37));
        const auto path=temporary.filePath(definition.id+".lighting.json");document.save(path);
        LightingDocument loaded(catalog());loaded.load(path);
        QCOMPARE(loaded.render(.37),document.render(.37));
        const auto restored=loaded.state().layers.last();
        QCOMPARE(restored.patternSpeed,.4);QCOMPARE(restored.patternWidth,.04);
        QCOMPARE(restored.patternAmplitude,.3);QCOMPARE(restored.patternCells,8.);QCOMPARE(restored.fillOrder,2.);
        auto invalid=source;invalid.patternCells=3.5;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
        invalid=source;invalid.patternWidth=0;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
        invalid=source;invalid.patternSpeed=std::numeric_limits<double>::quiet_NaN();QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
        invalid=source;invalid.fillOrder=3;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
        QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));auto json=QJsonDocument::fromJson(file.readAll()).object();file.close();
        json["schemaVersion"]=15;QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));file.write(QJsonDocument(json).toJson());file.close();
        QVERIFY_EXCEPTION_THROWN(loaded.load(path),std::invalid_argument);QCOMPARE(loaded.render(.37),document.render(.37));
        painter.drawText((index%3)*320+8,(index/3)*228+20,definition.label);
        painter.drawImage(QRect((index%3)*320,(index/3)*228+28,320,200),first);
        ++index;
    }
    QCOMPARE(index,15);painter.end();QVERIFY(gallery.save(artifactDirectory()+"/native-patterns.png"));

    // A four-by-four grid distinguishes row, snake and inward-spiral visitation.
    auto fill=layer(Qt::red);fill.effect=EffectKind::PixelFill;fill.extent={640,400};fill.patternCells=4;fill.patternSpeed=1;
    fill.gradientColors={Qt::red,Qt::white,Qt::black};
    fill.fillOrder=0;auto rows=renderEffect(fill,5.5/16);QVERIFY(rows.pixelColor(80,150)!=QColor(Qt::black));QCOMPARE(rows.pixelColor(560,150),QColor(Qt::black));
    fill.fillOrder=1;auto snake=renderEffect(fill,5.5/16);QCOMPARE(snake.pixelColor(80,150),QColor(Qt::black));QVERIFY(snake.pixelColor(560,150)!=QColor(Qt::black));
    fill.fillOrder=2;auto spiral=renderEffect(fill,5.5/16);QVERIFY(spiral.pixelColor(560,250)!=QColor(Qt::black));QCOMPARE(spiral.pixelColor(240,150),QColor(Qt::black));
    fill.patternCells=3;QVERIFY(!renderEffect(fill,.9).isNull()); // Odd grids include the final center cell.

    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.resize(1600,960);window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    for(const auto& definition:effectDefinitions()) if(isPattern(definition.kind) && canCreateEffect(definition.kind)) {
        auto* action=window.findChild<QAction*>("create_"+definition.id);QVERIFY(action);action->trigger();
        QCOMPARE(window.document().state().layers.last().effect,definition.kind);
        QVERIFY(!window.findChild<QWidget*>("patternParameters")->isHidden());
        auto* rate=window.findChild<QDoubleSpinBox*>("patternSpeed");QVERIFY(rate);QVERIFY(!rate->isHidden());
        const double maximumRate=10;
        QCOMPARE(rate->property("sliderMinimum").toDouble(),-maximumRate);
        QCOMPARE(rate->property("sliderMaximum").toDouble(),maximumRate);
        QCOMPARE(rate->maximum(),maximumRate);QVERIFY(rate->suffix().isEmpty());
        QVERIFY(window.findChildren<QLabel*>("parameterLimits").isEmpty());
        rate->setValue(-.1);QCOMPARE(window.document().state().layers.last().patternSpeed,-.1);
        const double defaultRate=definition.patternSpeed;
        window.document().history()->undo();QCOMPARE(rate->value(),defaultRate);
        window.document().edit("Legacy high rate",[](auto& state){state.layers.last().patternSpeed=5;});
        QCOMPARE(rate->value(),5.);QCOMPARE(rate->property("sliderMaximum").toDouble(),maximumRate);
        const auto revision=window.document().revision();
        window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1);
        QCOMPARE(window.document().revision(),revision);QCOMPARE(rate->value(),5.);
        QSlider* rateSlider=nullptr;
        for(auto* candidate:window.findChildren<QSlider*>())if(candidate->property("numericField").value<QObject*>()==rate)rateSlider=candidate;
        QVERIFY(rateSlider);rateSlider->setValue(900);
        QVERIFY(std::abs(window.document().state().layers.last().patternSpeed)<=maximumRate);
        window.document().history()->undo();QCOMPARE(rate->value(),5.);
        window.document().history()->undo();QCOMPARE(rate->value(),defaultRate);
        window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(0);
        auto* order=window.findChild<QComboBox*>("patternFillOrder");QVERIFY(order);
        QCOMPARE(order->isHidden(),definition.kind!=EffectKind::PixelFill);
        if(definition.kind==EffectKind::PixelFill) {
            order->setCurrentIndex(2);QCOMPARE(window.document().state().layers.last().fillOrder,2.);
            window.document().history()->undo();QCOMPARE(order->currentIndex(),0);
            QCoreApplication::processEvents();
            for(auto* ancestor=order->parentWidget();ancestor;ancestor=ancestor->parentWidget())
                if(auto* scroll=qobject_cast<QScrollArea*>(ancestor)) {scroll->ensureWidgetVisible(order);break;}
            QCoreApplication::processEvents();
            QVERIFY(window.grab().save(artifactDirectory()+"/native-pattern-controls.png"));
        }
    }
    window.document().history()->setClean();

    LightingDocument legacy(catalog());legacy.addLayer(EffectKind::LinearGradient);
    const auto path=temporary.filePath("legacy.json");legacy.save(path);QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));
    auto json=QJsonDocument::fromJson(file.readAll()).object();file.close();json["schemaVersion"]=15;
    auto layers=json["layers"].toArray();auto source=layers[0].toObject();auto advanced=source["advanced"].toObject();
    for(const auto& parameter:advancedParameters()) if(parameter.schemaVersion>=16) advanced.remove(parameter.id);
    source["advanced"]=advanced;layers[0]=source;json["layers"]=layers;
    QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));file.write(QJsonDocument(json).toJson());file.close();
    LightingDocument loaded(catalog());loaded.load(path);QCOMPARE(loaded.render(),legacy.render());
}

void EditorTest::effectPersistenceAndLegacy()
{
    QTemporaryDir directory;
    const auto path = directory.filePath("effects.json");
    LightingDocument document(catalog());
    for (const auto& definition : effectDefinitions()) if(definition.kind!=EffectKind::Paint && definition.kind!=EffectKind::Rectangle && definition.kind!=EffectKind::Chase && !isPattern(definition.kind)) document.addLayer(definition.kind);
    document.edit("Set gradient colors", [](LightingState& state) {
        state.layers[1].color = Qt::red; state.layers[1].secondaryColor = Qt::blue;
        for (auto& layer : state.layers) if (isParticle(layer.effect)) { layer.visible = false; layer.particleGlow = 0; } // glow needs schema 27
        state.layers[1].rotation = 35; state.layers[1].center = {200, 100};
    });
    document.save(path);
    LightingDocument loaded(catalog()); loaded.load(path);
    QCOMPARE(loaded.render(), document.render());
    for (int i = 0; i < document.state().layers.size(); ++i) {
        QCOMPARE(loaded.state().layers[i].effect, document.state().layers[i].effect);
        QCOMPARE(loaded.state().layers[i].extent, document.state().layers[i].extent);
        QCOMPARE(loaded.state().layers[i].center, document.state().layers[i].center);
        QCOMPARE(loaded.state().layers[i].rotation, document.state().layers[i].rotation);
        QCOMPARE(loaded.state().layers[i].secondaryColor, document.state().layers[i].secondaryColor);
        QCOMPARE(loaded.state().layers[i].repetitions, document.state().layers[i].repetitions);
    }
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    auto root = QJsonDocument::fromJson(file.readAll()).object(); file.close();
    QCOMPARE(root.value("schemaVersion").toInt(), 22);
    // Published schema 2 has explicit effects but no image fields or Image type.
    auto version2 = root; version2.remove("components"); version2.remove("assignments"); QJsonArray version2Layers;
    for (const auto& item : root.value("layers").toArray()) {
        auto value = item.toObject();
        if (value.value("effect").toObject().value("type").toString() == "image" || isParticle(effectDefinition(value.value("effect").toObject().value("type").toString()).kind)) continue;
        if(value.value("effect").toObject().value("type").toString()=="rectangle")continue;
        value.remove("targets");value.remove("locked");value.remove("parentId");value.remove("container"); value.remove("gradientColors"); value.remove("gradientPositions"); value.remove("advanced"); value.remove("animation"); value.remove("imagePng"); value.remove("imageFill"); version2Layers.append(value);
    }
    version2.insert("schemaVersion", 2); version2.insert("layers", version2Layers);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(version2).toJson()); file.close();
    loaded.load(path); QCOMPARE(loaded.render(), document.render());
    auto version3 = root; version3.remove("components"); version3.remove("assignments"); QJsonArray version3Layers;
    for (const auto& item : root.value("layers").toArray()) {
        auto value = item.toObject(); if (isParticle(effectDefinition(value.value("effect").toObject().value("type").toString()).kind)) continue;
        if(value.value("effect").toObject().value("type").toString()=="rectangle")continue;
        value.remove("targets");value.remove("locked");value.remove("parentId");value.remove("container"); value.remove("gradientColors"); value.remove("gradientPositions"); value.remove("advanced"); value.remove("animation"); version3Layers.append(value);
    }
    version3.insert("schemaVersion", 3); version3.insert("layers", version3Layers);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(version3).toJson()); file.close(); loaded.load(path);
    QCOMPARE(loaded.render(), document.render());
    auto version4=root; version4.remove("components"); version4.remove("assignments"); QJsonArray version4Layers;
    for (const auto& item : root.value("layers").toArray()) {
        auto value=item.toObject(); if (isParticle(effectDefinition(value.value("effect").toObject().value("type").toString()).kind)) continue;
        if(value.value("effect").toObject().value("type").toString()=="rectangle")continue;
        value.remove("targets");value.remove("locked");value.remove("parentId");value.remove("container"); value.remove("gradientColors"); value.remove("gradientPositions"); value.remove("advanced"); version4Layers.append(value);
    }
    version4.insert("schemaVersion",4); version4.insert("layers",version4Layers);
    QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));
    file.write(QJsonDocument(version4).toJson()); file.close(); loaded.load(path);
    QCOMPARE(loaded.render(),document.render());
    document.save(path);
    loaded.load(path);
    auto layers = root.value("layers").toArray();
    auto json = layers[1].toObject(); auto parameters = json.value("effect").toObject();
    parameters.insert("type", "future-unsupported-effect"); json.insert("effect", parameters);
    layers[1] = json; root.insert("layers", layers);
    auto write = [&] {
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate)); file.write(QJsonDocument(root).toJson()); file.close();
    };
    write();
    const auto before = loaded.render();
    QVERIFY_EXCEPTION_THROWN(loaded.load(path), std::invalid_argument);
    QCOMPARE(loaded.render(), before);
    parameters.insert("type", "linear"); parameters.insert("width", -1);
    json.insert("effect", parameters); layers[1] = json; root.insert("layers", layers); write();
    QVERIFY_EXCEPTION_THROWN(loaded.load(path), std::invalid_argument);
    QCOMPARE(loaded.render(), before);

    // The previous published editor wrote schema 1 with implicit Static Color.
    auto legacy = layers[0].toObject(); legacy.remove("targets");legacy.remove("locked");legacy.remove("parentId");legacy.remove("container"); legacy.remove("gradientColors"); legacy.remove("gradientPositions"); legacy.remove("advanced"); legacy.remove("animation"); legacy.remove("effect"); legacy.remove("imagePng"); legacy.remove("imageFill");
    root.remove("components"); root.remove("assignments");
    root.insert("schemaVersion", 1); root.insert("layers", QJsonArray{legacy}); write();
    loaded.load(path);
    QCOMPARE(loaded.state().layers.size(), 1);
    QCOMPARE(loaded.state().layers[0].effect, EffectKind::StaticColor);
    QCOMPARE(loaded.render().pixelColor(10, 10), QColor(Qt::white));
}

void EditorTest::effectControls()
{
    LightingWindow window(catalog(), [] { return QVector<ProfileCandidate>{}; });
    addEffect(window,EffectKind::Star);
    QCOMPARE(window.document().state().layers[0].effect, EffectKind::Star);
    auto* width = window.findChild<QDoubleSpinBox*>("effectGeometry2"); width->setValue(150);
    QCOMPARE(window.document().state().layers[0].extent.width(), 150.0);
    window.document().history()->undo(); QCOMPARE(width->value(), 240.0);
    QVERIFY(!window.findChild<QComboBox*>("selectedEffectType"));
    window.findChild<QAction*>("create_radial")->trigger();
    QCOMPARE(window.document().state().layers[0].effect,EffectKind::Star);
    QCOMPARE(window.document().state().layers.last().effect,EffectKind::RadialGradient);
    window.document().history()->undo();
    // Set up a background fixture; source replacement is deliberately not an inspector action.
    window.document().edit("Preview background",[](auto& state){state.layers[0].effect=EffectKind::RadialGradient;state.layers[0].name="Radial Gradient";});
    QCOMPARE(window.document().state().layers[0].mask.constScanLine(0)[0], uchar(255));
    window.document().edit("Preview colors", [](LightingState& state) {
        state.layers[0].color = QColor("#ffb347"); state.layers[0].secondaryColor = QColor("#242c78");
        state.layers[0].extent = {640, 400};
    });
    addEffect(window,EffectKind::Star);
    window.document().edit("Preview shape", [](LightingState& state) {
        state.layers[1].color = QColor("#ff409e"); state.layers[1].rotation = 20;
        state.layers[1].transparency = 30;
    });
    window.findChild<QTabWidget*>("lightingViews")->setCurrentIndex(1);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.grab().save(artifactDirectory() + "/editor-gradient-shape.png"));
    window.document().history()->setClean();
}

void EditorTest::rotationGripReachableOnTop()
{
    // Owner report 2026-12-07: a portrait image fills the canvas height; in the fitted view its rotation grip lay in the
    // header band, where the canvas took no clicks. The grip stays on top like everywhere else (a grip that moved below
    // the frame confused the owner): the fitted view leaves room for it, and in the header band it takes clicks.
    QTemporaryDir directory; const auto source=directory.filePath("portrait.png");
    QImage pixels(830,1200,QImage::Format_RGB32); pixels.fill(Qt::darkCyan); QVERIFY(pixels.save(source));
    LightingDocument document(catalog()); const auto id=document.importImage(source);
    QCOMPARE(document.state().layers[0].extent.height(),400.0);
    // Colors of an uncommitted state (GPU gestures) match those of the same committed state.
    document.addComponent("test.strip");
    QCOMPARE(document.previewComponentColors(1.5,document.state()),document.previewComponentColors(1.5));
    LightingCanvas canvas(document,LightingCanvas::Context::Effects); canvas.resize(1400,700); canvas.show(); QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.fitToView(); canvas.select(id);
    const auto turn=[&]() {
        const auto& layer=document.state().layers[0];
        const auto centre=canvas.viewportPoint(layer.center), from=canvas.viewportPoint({layer.center.x(),layer.center.y()-layer.extent.height()/2})-QPointF(0,24);
        const double r=QLineF(centre,from).length(); const auto to=centre+QPointF(r,0); // a quarter turn to the right side
        QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from.toPoint());
        QTest::mouseMove(&canvas,(centre+QPointF(r*.7,-r*.7)).toPoint());
        QTest::mouseMove(&canvas,to.toPoint()); QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,to.toPoint());
        const double turned=document.state().layers[0].rotation;
        document.edit("back",[](auto& state){ state.layers[0].rotation=0; }); canvas.select(id);
        return std::pair{from.y(),turned};
    };
    const auto [fitted,first]=turn();
    QVERIFY2(fitted>=48,qPrintable(QString::number(fitted))); // the fitted view keeps the grip out of the header band
    QVERIFY2(qAbs(first)>45,qPrintable(QString::number(first)));
    // Raised so far that the grip lies in the header band: still drawn there and still grabbed.
    const double unit=canvas.viewportPoint({0,1}).y()-canvas.viewportPoint({0,0}).y();
    document.edit("raise",[&](auto& state){ state.layers[0].center.ry()=200+(60-canvas.viewportPoint({0,0}).y())/unit; }); canvas.select(id);
    const auto [header,second]=turn();
    QVERIFY2(header<48 && header>12,qPrintable(QString::number(header)));
    QVERIFY2(qAbs(second)>45,qPrintable(QString::number(second)));
}

void EditorTest::imageImportAndCrop()
{
    QTemporaryDir directory;
    const auto source = directory.filePath("source.png"), project = directory.filePath("image.json");
    QImage pixels(200, 100, QImage::Format_ARGB32); pixels.fill(QColor(255, 0, 0, 128));
    QVERIFY(pixels.save(source));
    LightingDocument document(catalog());
    const auto id = document.importImage(source);
    QCOMPARE(document.state().layers[0].id, id);
    QCOMPARE(document.state().layers[0].extent, QSizeF(640, 320)); // the image's 2:1, fitted into 640x400 (owner 2026-12-03)
    QCOMPARE(document.render().pixelColor(320, 10).alpha(), 0);
    QCOMPARE(document.render().pixelColor(320, 200).alpha(), 128);
    // Fill matters once the frame no longer has the image's ratio (a free Shift resize).
    document.edit("Crop", [](auto& state) { state.layers[0].extent = LightingDocument::canvasSize(); state.layers[0].imageFill = true; });
    QCOMPARE(document.render().pixelColor(320, 10).alpha(), 128);
    document.save(project);
    QVERIFY(QFile::remove(source));
    LightingDocument loaded(catalog()); loaded.load(project);
    QCOMPARE(loaded.render(), document.render());
    document.history()->undo();
    QCOMPARE(document.render().pixelColor(320, 10).alpha(), 0);
    const auto count = document.history()->count();
    QVERIFY_EXCEPTION_THROWN(document.importImage(source), std::invalid_argument);
    QCOMPARE(document.history()->count(), count);
    QImage huge(4097, 1, QImage::Format_RGB32); huge.fill(Qt::white); QVERIFY(huge.save(source));
    QVERIFY_EXCEPTION_THROWN(document.importImage(source), std::invalid_argument);
    QCOMPARE(document.state().layers.size(), 1);
    for (const auto& format : {"JPEG", "BMP", "WEBP"}) {
#ifndef Q_OS_WIN
        // The Windows build requires the WebP plugin (CMakeLists.txt); a Linux Qt may lack its image formats package.
        if (!QImageWriter::supportedImageFormats().contains(QByteArray(format).toLower())) { qWarning() << format << "not tested: no Qt plugin"; continue; }
#endif
        const auto path = directory.filePath(QString("fixture.") + format);
        QVERIFY(pixels.save(path, format));
        document.importImage(path);
    }
    const auto gif = directory.filePath("fixture.gif");
    QFile gifFile(gif); QVERIFY(gifFile.open(QIODevice::WriteOnly));
    gifFile.write(QByteArray::fromBase64("R0lGODlhAQABAIAAAAAAAP///ywAAAAAAQABAAACAUwAOw==")); gifFile.close();
    document.importImage(gif);
    QCOMPARE(document.state().layers.last().image.size(), QSize(1,1));
    QCOMPARE(document.state().layers.last().extent, QSizeF(400,400));
    QImage portrait(100, 150, QImage::Format_RGB32); portrait.fill(Qt::white); QVERIFY(portrait.save(source));
    document.importImage(source); QCOMPARE(document.state().layers.last().extent, QSizeF(400*100/150.0,400));
    QImage line(4096, 1, QImage::Format_RGB32); line.fill(Qt::white); QVERIFY(line.save(source));
    document.importImage(source); QCOMPARE(document.state().layers.last().extent, QSizeF(640,1)); // never below 1
    document.render(); // the clamped frame stays renderable
    QFile broken(project); QVERIFY(broken.open(QIODevice::ReadOnly));
    auto root = QJsonDocument::fromJson(broken.readAll()).object(); broken.close();
    auto layers = root.value("layers").toArray(); auto entry = layers[0].toObject();
    entry.insert("imagePng", "broken"); layers[0] = entry; root.insert("layers", layers);
    QVERIFY(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
    broken.write(QJsonDocument(root).toJson()); broken.close();
    const auto before = loaded.render();
    QVERIFY_EXCEPTION_THROWN(loaded.load(project), std::invalid_argument);
    QCOMPARE(loaded.render(), before);
    LightingWindow window(catalog(), [] { return QVector<ProfileCandidate>{}; });
    window.document().importImage(directory.filePath("fixture.BMP"));
    auto* tree = window.findChild<QTreeWidget*>("effectLayers");
    tree->setCurrentItem(tree->topLevelItem(0));
    auto* fit = window.findChild<QComboBox*>("imageFit"); fit->setCurrentIndex(1);
    QVERIFY(window.document().state().layers[0].imageFill);
    window.document().history()->undo(); QCOMPARE(fit->currentIndex(), 0);
    window.findChild<QTabWidget*>("lightingViews")->setCurrentIndex(1);
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.grab().save(artifactDirectory() + "/editor-image.png"));
    window.document().history()->setClean();
}

void EditorTest::animationPreview()
{
    auto effect = layer(Qt::red); effect.hueShift = 120; effect.pulse = 1;
    QCOMPARE(renderEffect(effect, 0).pixelColor(100,100), QColor(Qt::red));
    QCOMPARE(renderEffect(effect, 0.5).pixelColor(100,100).alpha(), 0);
    QVERIFY(renderEffect(effect, 1).pixelColor(100,100).green() > 253);
    effect.hueShift = 0; effect.pulse = 0; effect.effect = EffectKind::Circle;
    effect.center = {100,100}; effect.extent = {100,40}; effect.spin = 90;
    QCOMPARE(renderEffect(effect, 0).pixelColor(140,100).alpha(), 255);
    QCOMPARE(renderEffect(effect, 1).pixelColor(140,100).alpha(), 0);
    QVERIFY_EXCEPTION_THROWN(renderEffect(effect, -1), std::invalid_argument);
    QTemporaryDir dir; const auto path = dir.filePath("motion.json");
    LightingWindow window(catalog(), [] { return QVector<ProfileCandidate>{}; });
    window.document().addLayer();
    auto* tree = window.findChild<QTreeWidget*>("effectLayers"); tree->setCurrentItem(tree->topLevelItem(0));
    auto* spin = window.findChild<QDoubleSpinBox*>("animationRate1"); spin->setValue(1);
    QCOMPARE(window.document().state().layers[0].pulse, 1.0);
    window.document().save(path);
    LightingDocument loaded(catalog()); loaded.load(path);
    QCOMPARE(loaded.state().layers[0].pulse, 1.0);
    QCOMPARE(loaded.render(0.5).pixelColor(320,200).alpha(), 0);
    const auto count = window.document().history()->count();
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    auto* time = window.findChild<QDoubleSpinBox*>("previewTime"); time->setValue(0.5);
    auto* play = window.findChild<QPushButton*>("playPreview"); play->setChecked(true);
    QTRY_VERIFY(time->value() > 0.5); play->setChecked(false);
    QCOMPARE(window.document().history()->count(), count); QVERIFY(window.document().history()->isClean());
    play->setChecked(true);
    window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(2);
    QVERIFY(play->isChecked()); // Mask inspection preserves playback under the revised interaction contract.
    window.document().edit("Mask", [](auto& state) { state.layers[0].mask.fill(0); });
    QCOMPARE(window.document().render(0.25).pixelColor(320,200).alpha(), 0);
    window.document().history()->undo();
    window.document().edit("Invalid rate", [](auto& state) { state.layers[0].spin = 90; });
    QVERIFY_EXCEPTION_THROWN(window.document().edit("Invalid rate", [](auto& state) { state.layers[0].pulse = -1; }), std::invalid_argument);
    window.document().history()->undo(); window.document().history()->setClean();
}

void EditorTest::distinctiveParticleSources()
{
    QTemporaryDir dir;QImage gallery(960,684,QImage::Format_ARGB32_Premultiplied);gallery.fill(QColor("#10131b"));QPainter painter(&gallery);
    int tile=0;
    for(auto kind:{EffectKind::Burst,EffectKind::Lightning,EffectKind::Starfield}) {
        LightingDocument document(catalog());document.addLayer(kind);
        document.edit("Particle palette",[](auto& state){auto& source=state.layers.last();source.gradientColors={Qt::red,Qt::green,Qt::blue};source.gradientPositions={0,.2,1};});
        const auto source=document.state().layers.last();const auto frame=renderEffect(source,.37);
        QCOMPARE(frame,renderEffect(source,.37));QVERIFY(frame!=renderEffect(source,1.7));
        auto frozen=source;frozen.particleSpeed=0;QCOMPARE(renderEffect(frozen,0),renderEffect(frozen,10));
        auto recolored=source;recolored.gradientColors={Qt::yellow,Qt::cyan,Qt::magenta};QVERIFY(frame!=renderEffect(recolored,.37));
        const auto path=dir.filePath(effectDefinition(kind).id+".json");document.save(path);LightingDocument restored(catalog());restored.load(path);QCOMPARE(restored.render(.37),document.render(.37));
        if(kind!=EffectKind::Burst) {
            QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));auto old=QJsonDocument::fromJson(file.readAll()).object();file.close();old["schemaVersion"]=19;
            QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));file.write(QJsonDocument(old).toJson());file.close();QVERIFY_EXCEPTION_THROWN(restored.load(path),std::invalid_argument);QCOMPARE(restored.render(.37),document.render(.37));
        }
        painter.setPen(Qt::white);painter.drawText((tile%3)*320+8,20,effectDefinition(kind).label);painter.drawImage(QRect((tile%3)*320,28,320,200),frame);++tile;
        painter.drawImage(QRect(((tile-1)%3)*320,256,320,200),renderEffect(source,.8));painter.drawImage(QRect(((tile-1)%3)*320,484,320,200),renderEffect(source,1.7));
    }
    painter.end();QVERIFY(gallery.save(artifactDirectory()+"/distinctive-particles.png"));
    auto burst=layer(Qt::red);burst.effect=EffectKind::Burst;burst.extent={640,400};burst.particleCount=24;burst.particleSize=2;burst.secondaryColor=Qt::red;
    const auto dots=renderEffect(burst,.8);QByteArray visited(dots.width()*dots.height(),0);int roundSprites=0;
    for(int y=0;y<dots.height();++y)for(int x=0;x<dots.width();++x) {
        const int index=y*dots.width()+x;if(visited[index] || qAlpha(dots.pixel(x,y))<16)continue;
        QVector<QPoint> pending{{x,y}};visited[index]=1;QRect bounds(x,y,1,1);
        for(int head=0;head<pending.size();++head)for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx) {
            const auto next=pending[head]+QPoint(dx,dy);if(!dots.rect().contains(next))continue;const int n=next.y()*dots.width()+next.x();
            if(visited[n] || qAlpha(dots.pixel(next))<16)continue;visited[n]=1;pending.append(next);bounds=bounds.united(QRect(next,QSize(1,1)));
        }
        if(bounds.width()<=8 && bounds.height()<=8)++roundSprites;
    }
    QVERIFY(roundSprites>=12);
    burst.particleCount=200;
    const auto meanRadius=[&](double time) {
        const auto frame=renderEffect(burst,time);double radius=0,weight=0;
        for(int y=0;y<frame.height();++y)for(int x=0;x<frame.width();++x) {
            const double alpha=qAlpha(frame.pixel(x,y));
            radius+=alpha*std::hypot((x+.5-burst.center.x())/burst.extent.width(),(y+.5-burst.center.y())/burst.extent.height());weight+=alpha;
        }
        return radius/std::max(1.0,weight);
    };
    QVERIFY(meanRadius(.8)>meanRadius(0)+.06); // A finite cohort expands; permanently occupied radial spokes do not.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.resize(1440,960);addEffect(window,EffectKind::Burst);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(!window.findChild<QComboBox*>("selectedEffectType"));QVERIFY(!window.findChild<QAction*>("create_aurora"));
    auto* palette=window.findChild<ColorListEditor*>("gradientColors");QVERIFY(palette->isVisible());QVERIFY(window.findChild<QLabel*>("particlePaletteLabel")->isVisible());
    const auto before=window.document().render(.37);auto* hex=palette->findChild<ColorEditor*>("selectedStopColor")->findChild<QLineEdit*>("rgbHex");hex->setFocus();hex->selectAll();QTest::keyClicks(hex,"#21FF00");QTest::keyClick(hex,Qt::Key_Return);
    QCOMPARE(window.document().state().layers.last().gradientColors.first(),QColor("#21FF00"));QVERIFY(before!=window.document().render(.37));window.document().history()->undo();QCOMPARE(window.document().render(.37),before);
    for(auto kind:{EffectKind::Lightning,EffectKind::Starfield}) {window.findChild<QAction*>("create_"+effectDefinition(kind).id)->trigger();QCOMPARE(window.document().state().layers.last().effect,kind);QVERIFY(window.document().state().layers.last().parentId.isNull());}
    window.findChild<QAction*>("create_burst")->trigger();window.findChild<QDoubleSpinBox*>("previewTime")->setValue(.8);QVERIFY(window.grab().save(artifactDirectory()+"/particle-burst-editor.png"));
    auto invalid=window.document().state().layers.last();invalid.effect=EffectKind::Lightning;invalid.particleCount=13;QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
    window.document().history()->setClean();
}

void EditorTest::advancedEffects()
{
    auto effect = layer(Qt::red); effect.effect = EffectKind::Circle;
    effect.center = {100,100}; effect.extent = {40,40}; effect.driftX=100;
    QCOMPARE(renderEffect(effect,1).pixelColor(200,100), QColor(Qt::red));
    QCOMPARE(renderEffect(effect,1).pixelColor(100,100).alpha(),0);
    effect.driftX=0; effect.zoom=50;
    QCOMPARE(renderEffect(effect,0.25).pixelColor(125,100).alpha(),255);
    effect.zoom=0; effect.breathe=1;
    QVERIFY(renderEffect(effect,0.5).pixelColor(100,100).alpha()<10);
    effect.breathe=0; effect.cycleRate=1; effect.colorCycle={Qt::red,Qt::blue};
    QCOMPARE(renderEffect(effect,0.5).pixelColor(100,100),QColor(Qt::blue));
    effect.colorCycle={Qt::red,Qt::green,Qt::blue}; effect.colorCyclePositions={0,.75,1};
    QCOMPARE(renderEffect(effect,.5).pixelColor(100,100),QColor(Qt::green));
    QCOMPARE(renderEffect(effect,1.5).pixelColor(100,100),QColor(Qt::green));
    effect.colorCyclePositions={.1,.75,.9};
    QVERIFY(renderEffect(effect,0).pixelColor(100,100)!=QColor(Qt::red));
    effect.colorCyclePositions.clear();
    effect.cycleRate=0; effect.warp=20;
    QVERIFY(renderEffect(effect,0.25)!=renderEffect(effect,0)); effect.warp=0;
    effect.driftX=100; effect.trails=1;
    QVERIFY(renderEffect(effect,1).pixelColor(150,100).alpha()>0);
    for (auto kind : {EffectKind::Rain,EffectKind::Orbit,EffectKind::Fireflies,EffectKind::Burst}) {
        effect.effect=kind; effect.driftX=0; effect.trails=0; effect.particleCount=400;
        effect.extent={640,400}; effect.center={320,200};
        const auto first=renderEffect(effect,1);
        QCOMPARE(first,renderEffect(effect,1)); QVERIFY(first!=renderEffect(effect,2));
        effect.particleSeed+=1; QVERIFY(first!=renderEffect(effect,1));
    }
    effect.trails=1;
    LightingState benchmarkState; benchmarkState.layers={effect};
    QElapsedTimer benchmark; benchmark.start();
    for (int i=0;i<8;++i) LightingDocument::render(benchmarkState,1+i/30.0);
    qInfo() << "400 particles with trails, composed mean frame ms:" << benchmark.elapsed()/8.0;
    QTemporaryDir dir; LightingDocument document(catalog()); document.addLayer();
    document.edit("Advanced",[&](auto& state) { effect.id=state.layers[0].id; state.layers[0]=effect; });
    const auto path=dir.filePath("advanced.json"); document.save(path);
    LightingDocument loaded(catalog()); loaded.load(path); QCOMPARE(loaded.render(1),document.render(1));
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
    auto root=QJsonDocument::fromJson(file.readAll()).object(); file.close();
    auto layers=root.value("layers").toArray(); auto entry=layers[0].toObject(); auto advanced=entry.value("advanced").toObject();
    advanced.insert("particleCount",401); entry.insert("advanced",advanced); layers[0]=entry; root.insert("layers",layers);
    QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate)); file.write(QJsonDocument(root).toJson()); file.close();
    const auto before=loaded.render(1); QVERIFY_EXCEPTION_THROWN(loaded.load(path),std::invalid_argument);
    QCOMPARE(loaded.render(1),before);
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid",[](auto& state) { state.layers[0].particleCount=401; }),std::invalid_argument);
    document.edit("Linked",[](auto& state) {
        auto& layer=state.layers[0]; layer.effect=EffectKind::StaticColor; layer.maskLinked=true;
        layer.mask.fill(0); layer.mask.scanLine(100)[100]=255;
    });
    document.edit("Move",[](auto& state) { state.layers[0].center += QPointF(20,0); });
    QCOMPARE(document.state().layers[0].mask.constScanLine(100)[120],uchar(255));
    document.history()->undo(); QCOMPARE(document.state().layers[0].mask.constScanLine(100)[100],uchar(255));
    document.edit("Linked drift",[](auto& state) { state.layers[0].driftX=20; });
    QCOMPARE(document.render(1).pixelColor(120,100).alpha(),255);
    document.edit("Linked warp",[](auto& state) { state.layers[0].warp=20; });
    QCOMPARE(document.render(1.25).pixelColor(145,100).alpha(),255);
}

void EditorTest::expandingLayoutAndFullscreen()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{channelProfile()});
    const auto id=window.document().addComponent("test.strip");
    window.document().edit("Expanded layout",[](auto& state){state.placements[0].origin={-200,500};});
    // Independently calculated: LED centers -200,-180,-160 at y=500, with 12px margin -> -212,0 852x512,
    // then padded to the 640:400 raster aspect: height 852/1.6=532.5, 10.25 above and below.
    QCOMPARE(window.document().layoutBounds(),QRectF(-212,-10.25,852,532.5));
    const QRectF bounds(-212,-10.25,852,532.5);
    QImage frame(LightingDocument::canvasSize(),QImage::Format_ARGB32);frame.fill(Qt::black);
    frame.setPixelColor(9,383,Qt::red);frame.setPixelColor(24,383,Qt::green);frame.setPixelColor(39,383,Qt::blue); // y=(500+10.25)/532.5*400
    const QVector<QColor> expected{Qt::blue,Qt::green,Qt::red}; // Wire order 2,1,0.
    QCOMPARE(window.document().sampleComponents(frame)[id],expected);
    ChannelAssignment assignment;assignment.endpoint="test";assignment.profileId="test.device";assignment.channelId="Direct";assignment.software=true;assignment.placements={id};
    window.document().assignChannel(assignment);
    QCOMPARE(window.document().sampleChannels(frame)[assignment.id],expected);
    auto preview=window.document().state().placements;preview[0].origin={900,-100};
    QCOMPARE(window.document().layoutBounds(&preview),QRectF(0,-153.5,952,595)); // 0,-112 952x512 padded to height 952/1.6
    QImage draftFrame(frame.size(),frame.format());draftFrame.fill(Qt::black);
    draftFrame.setPixelColor(605,35,Qt::red);draftFrame.setPixelColor(618,35,Qt::green);draftFrame.setPixelColor(631,35,Qt::blue); // y=(-100+153.5)/595*400
    QCOMPARE(window.document().sampleChannels(draftFrame,0,&preview)[assignment.id],expected);
    QImage white(frame.size(),frame.format());white.fill(Qt::white);
    const auto previewColors=window.document().sampleComponents(white,&preview).value(id);
    for(const auto& color:previewColors)QCOMPARE(color,QColor(Qt::white));
    QCOMPARE(window.document().state().placements[0].origin,QPointF(-200,500));
    QTemporaryDir directory;const auto file=directory.filePath("layout.json");window.document().save(file);
    LightingDocument restored(catalog(),nullptr,{channelProfile()});restored.load(file);QCOMPARE(restored.layoutBounds(),bounds);
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* play=window.findChild<QPushButton*>("playPreview");play->setChecked(false);QCOMPARE(play->text(),QString("Play"));QCOMPARE(play->accessibleName(),QString("Play preview"));
    QTest::mouseClick(play,Qt::LeftButton);QCOMPARE(play->text(),QString("Stop"));QCOMPARE(play->accessibleName(),QString("Stop preview"));play->setChecked(false);
    QVERIFY(window.findChild<QLabel*>("toolbarOutputStatus")->isVisible());
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");canvas->fitToView();
    auto* originalParent=canvas->parentWidget();auto* fullscreen=canvas->findChild<QPushButton*>("canvasFullscreenButton");
    const auto fullscreenPosition=fullscreen->pos();
    canvas->zoomBy(4);canvas->repaint();
    QVERIFY(canvas->findChild<QScrollBar*>("canvasVerticalScroll")->isVisible());
    QCOMPARE(fullscreen->pos(),fullscreenPosition); // Header controls must not follow scrollbar gutters.
    canvas->fitToView();canvas->repaint();QCOMPARE(fullscreen->pos(),fullscreenPosition);
    QTest::mouseClick(fullscreen,Qt::LeftButton);
    auto* host=window.findChild<QDialog*>("canvasFullscreen");QVERIFY(host);QTRY_VERIFY(host->isFullScreen());
    QCOMPARE(canvas->window(),host);QVERIFY(canvas->isVisible());
    QTRY_VERIFY(canvas->height()>host->height()*.8);
    QVERIFY(host->grab().save(artifactDirectory()+"/layout-fullscreen.png"));
    auto* fullPlay=host->findChild<QPushButton*>("fullscreenCanvasPlayback");QVERIFY(fullPlay);QTest::mouseClick(fullPlay,Qt::LeftButton);QVERIFY(play->isChecked());play->setChecked(false);
    auto* fullOutput=host->findChild<QLabel*>("fullscreenOutputStatus");QVERIFY(fullOutput);QVERIFY(fullOutput->isVisible());
    QVERIFY(fullOutput->height()<64);QVERIFY(fullPlay->mapTo(host,QPoint()).y()<64);
    window.setOutputState("Running");QCOMPARE(fullOutput->text(),QString("Devices: Running"));
    canvas->zoomBy(4);canvas->repaint();QVERIFY(host->grab().save(artifactDirectory()+"/layout-fullscreen-overflow.png"));
    QTest::keyClick(canvas,Qt::Key_Escape);QTRY_COMPARE(canvas->parentWidget(),originalParent);QVERIFY(canvas->isVisible());
    canvas->zoomBy(4);canvas->repaint(); // Navigation is available only when the fitted content overflows.
    const auto before=canvas->canvasPoint(QPointF(canvas->width()/2.,canvas->height()/2.));
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,QPoint(canvas->width()-176,canvas->height()-110));
    QVERIFY(QLineF(before,canvas->canvasPoint(QPointF(canvas->width()/2.,canvas->height()/2.))).length()>10);
    QVERIFY(window.grab().save(artifactDirectory()+"/layout-expanding.png"));
    window.document().history()->setClean();
}

void EditorTest::canvasScrollbars()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    window.document().addComponent("test.strip");window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");canvas->fitToView();
    auto* horizontal=canvas->findChild<QScrollBar*>("canvasHorizontalScroll");
    auto* vertical=canvas->findChild<QScrollBar*>("canvasVerticalScroll");
    canvas->repaint();QVERIFY(!horizontal->isVisible());QVERIFY(!vertical->isVisible());
    canvas->zoomBy(1); // A manual camera stops automatic fit, so content can overflow into scrollbars.
    window.document().edit("Move outside canvas",[](auto& state){state.placements[0].origin={1800,-1200};});
    canvas->repaint();QVERIFY(horizontal->isVisible());QVERIFY(vertical->isVisible());
    horizontal->setValue(horizontal->maximum());vertical->setValue(vertical->maximum());canvas->repaint();
    // Navigation includes the model label (abbreviated when necessary) as well as the LED world edge.
    // The body starts at 1790; text needs its measured width and 12px label padding.
    auto captionFont=canvas->font();captionFont.setPointSizeF(std::max(7.,captionFont.pointSizeF()*.75));const QFontMetrics captionMetrics(captionFont);
    const auto abbreviated=captionMetrics.elidedText("Generic Test strip",Qt::ElideRight,100);
    // The effect area keeps the 640:400 aspect, so its padded right edge can lie beyond the LEDs.
    const double rightEdge=std::max(window.document().layoutBounds().right(),1790.+captionMetrics.horizontalAdvance(abbreviated)+8.);
    QVERIFY(qAbs(canvas->viewportPoint({rightEdge,400}).x()-(canvas->width()-16-vertical->width()))<=1.0);
    canvas->select(window.document().state().placements[0].id);canvas->repaint();horizontal->setValue(horizontal->maximum());canvas->repaint();
    const double fullRightEdge=rightEdge; // Selection never changes the caption size or anchor.
    QVERIFY(qAbs(canvas->viewportPoint({fullRightEdge,400}).x()-(canvas->width()-16-vertical->width()))<=1.0);
    canvas->select({});canvas->repaint();horizontal->setValue(horizontal->maximum());canvas->repaint();
    QVERIFY2(qAbs(canvas->viewportPoint({1852,400}).y()-(canvas->height()-16-horizontal->height()))<=1.0,
        qPrintable(QString("bottom=%1 viewport=%2 hbar=%3 v=%4/%5 units/world=%6")
        .arg(canvas->viewportPoint({1852,400}).y()).arg(canvas->height()).arg(horizontal->height()).arg(vertical->value()).arg(vertical->maximum()).arg(window.document().layoutBounds().height())));
    horizontal->setValue(horizontal->minimum());vertical->setValue(vertical->minimum());canvas->repaint();
    // Scrolled to the start: the padded effect area's top-left sits at the content corner.
    const auto topLeft=window.document().layoutBounds().topLeft();
    QVERIFY(qAbs(canvas->viewportPoint(topLeft).x()-16)<=1.0);QVERIFY(qAbs(canvas->viewportPoint(topLeft).y()-48)<=1.0);
    vertical->setValue(vertical->maximum()/2);canvas->repaint();
    const auto old=canvas->canvasPoint(QPointF(100,100));
    horizontal->setValue(horizontal->maximum());vertical->setValue(vertical->minimum());canvas->repaint();
    const auto moved=canvas->canvasPoint(QPointF(100,100));QVERIFY(moved.x()>old.x());QVERIFY(moved.y()<old.y());
    const auto bounds=window.document().layoutBounds();
    QVERIFY(qAbs(canvas->canvasPoint(QPointF(16,48)).y()-bounds.top())<3);
    // Minimap lives above/left of the scrollbar intersection, in the lower-right corner.
    const QPoint mapPoint(canvas->width()-176-vertical->width(),canvas->height()-110-horizontal->height());
    const auto before=canvas->canvasPoint(QPointF(100,100));QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,mapPoint);canvas->repaint();
    QVERIFY(QLineF(before,canvas->canvasPoint(QPointF(100,100))).length()>10);
    const int value=horizontal->value();QVERIFY(value<horizontal->maximum());
    QVERIFY(window.grab().save(artifactDirectory()+"/layout-navigation-overflow.png"));
    window.document().edit("Move back",[](auto& state){state.placements[0].origin={80,80};});
    canvas->fitToView();canvas->repaint();QVERIFY(!horizontal->isVisible());QVERIFY(!vertical->isVisible());
    QVERIFY(window.grab().save(artifactDirectory()+"/layout-scrollbars.png"));
    window.document().history()->setClean();
}

void EditorTest::invalidCanvasZoom_data()
{
    QTest::addColumn<double>("factor");
    QTest::newRow("zero")<<0.;QTest::newRow("negative")<<-1.;
    QTest::newRow("nan")<<std::numeric_limits<double>::quiet_NaN();
    QTest::newRow("positive-infinity")<<std::numeric_limits<double>::infinity();
    QTest::newRow("negative-infinity")<<-std::numeric_limits<double>::infinity();
}
void EditorTest::invalidCanvasZoom()
{
    QFETCH(double,factor);LightingDocument document(catalog());LightingCanvas canvas(document,LightingCanvas::Context::Layout);
    const auto before=canvas.viewportPoint({100,100});canvas.zoomBy(factor);
    QCOMPARE(canvas.viewportPoint({100,100}),before); // Invalid input must leave a usable view unchanged.
}
void EditorTest::canvasZoomLimits()
{
    for(const auto pair:QVector<QPair<double,double>>{{.0001,.001},{.001,.001},{1,1},{4,4},{5,4}}) {
        LightingDocument document(catalog());LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.zoomBy(pair.first);
        QVERIFY(qAbs(canvas.viewportPoint({100,0}).x()-canvas.viewportPoint({0,0}).x()-pair.second*100)<1e-8);
    }
}
void EditorTest::invalidLayoutGeometry()
{
    auto components=catalog();components["test.strip"].positions[0].setX(std::numeric_limits<double>::max());
    LightingDocument overflow(components);const int history=overflow.history()->index();
    QVERIFY_EXCEPTION_THROWN(overflow.addComponent("test.strip"),std::invalid_argument);
    QCOMPARE(overflow.history()->index(),history);QVERIFY(overflow.state().placements.isEmpty());
}
void EditorTest::invalidDraftSampling_data()
{
    QTest::addColumn<double>("value");
    QTest::newRow("nan")<<std::numeric_limits<double>::quiet_NaN();
    QTest::newRow("infinity")<<std::numeric_limits<double>::infinity();
    QTest::newRow("negative-infinity")<<-std::numeric_limits<double>::infinity();
    QTest::newRow("overflow")<<std::numeric_limits<double>::max();
}
void EditorTest::invalidDraftSampling()
{
    QFETCH(double,value);LightingDocument document(catalog());document.addComponent("test.strip");
    const auto before=document.state().placements;const int history=document.history()->index();
    auto draft=before;draft[0].origin.setX(value);
    QImage frame(640,400,QImage::Format_ARGB32);frame.fill(Qt::white);
    QVERIFY_EXCEPTION_THROWN(document.sampleComponents(frame,&draft),std::invalid_argument);
    QCOMPARE(document.state().placements[0].origin,before[0].origin);QCOMPARE(document.history()->index(),history);
}
void EditorTest::scrollbarMouseInteraction()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });window.document().addComponent("test.strip");
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");canvas->fitToView();canvas->zoomBy(1);
    window.document().edit("Overflow on both axes",[](auto& state){state.placements[0].origin={1800,-1200};});canvas->repaint();
    for(auto* bar:canvas->findChildren<QScrollBar*>()) {
        QVERIFY(bar->isVisible());QVERIFY(bar->isEnabled());
        QCOMPARE(canvas->childAt(bar->geometry().center()),static_cast<QWidget*>(bar));
        bar->setValue(bar->maximum()/2);canvas->repaint();
        QStyleOptionSlider option;option.initFrom(bar);option.orientation=bar->orientation();
        option.minimum=bar->minimum();option.maximum=bar->maximum();option.sliderPosition=bar->sliderPosition();option.sliderValue=bar->value();option.pageStep=bar->pageStep();
        const auto thumb=bar->style()->subControlRect(QStyle::CC_ScrollBar,&option,QStyle::SC_ScrollBarSlider,bar);
        QVERIFY(thumb.isValid());const int before=bar->value();const auto view=canvas->canvasPoint(QPointF(100,100));
        const QPoint from=thumb.center(),to=from+(bar->orientation()==Qt::Horizontal ? QPoint(40,0) : QPoint(0,40));
        QTest::mousePress(bar,Qt::LeftButton,Qt::NoModifier,from);QTest::mouseMove(bar,to);QTest::mouseRelease(bar,Qt::LeftButton,Qt::NoModifier,to);canvas->repaint();
        QVERIFY2(bar->value()>before,"Dragging the native scrollbar thumb must move it, not only setValue()");
        const auto after=canvas->canvasPoint(QPointF(100,100));
        QVERIFY(bar->orientation()==Qt::Horizontal ? after.x()>view.x() : after.y()>view.y());
    }
    QVERIFY(window.grab().save(artifactDirectory()+"/scrollbar-mouse-audit.png"));
    window.document().history()->setClean();
}

void EditorTest::scrollbarExactFit_data()
{
    QTest::addColumn<QSize>("size");QTest::addColumn<bool>("horizontal");QTest::addColumn<bool>("vertical");
    QTest::newRow("exact")<<QSize(672,464)<<false<<false;
    QTest::newRow("one-pixel-spare")<<QSize(673,465)<<false<<false;
    QTest::newRow("horizontal-overflow-causes-vertical")<<QSize(671,464)<<true<<true;
    QTest::newRow("vertical-overflow-causes-horizontal")<<QSize(672,463)<<true<<true;
    QTest::newRow("horizontal-only")<<QSize(639,1000)<<true<<false;
    QTest::newRow("vertical-only")<<QSize(1000,399)<<false<<true;
}
void EditorTest::scrollbarExactFit()
{
    QFETCH(QSize,size);QFETCH(bool,horizontal);QFETCH(bool,vertical);
    LightingDocument document(catalog());document.addComponent("test.strip");
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(size);canvas.zoomBy(1);
    canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.repaint();
    QCOMPARE(canvas.findChild<QScrollBar*>("canvasHorizontalScroll")->isVisible(),horizontal);
    QCOMPARE(canvas.findChild<QScrollBar*>("canvasVerticalScroll")->isVisible(),vertical);
    document.history()->setClean();
}

void EditorTest::triangleAfterCrop()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    QVERIFY(!window.findChild<QDoubleSpinBox*>("previewTime")->isVisible());
    window.findChild<QCheckBox*>("cropTool")->setChecked(true);
    addEffect(window,EffectKind::Triangle);
    QVERIFY(!window.findChild<QCheckBox*>("cropTool")->isChecked());
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    const auto drag=[&](QPointF from,QPointF to) {
        QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(from).toPoint());
        QTest::mouseMove(canvas,canvas->viewportPoint(to).toPoint());
        QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(to).toPoint());
    };
    drag({320,200},{350,220});
    QVERIFY(QLineF(window.document().state().layers.last().center,QPointF(350,220)).length()<2);
    const auto before=window.document().state().layers.last();
    const auto corner=effectTransform(before).map(QPointF(.5,.5));drag(corner,corner+QPointF(30,30));
    QVERIFY(window.document().state().layers.last().extent.width()>before.extent.width());
    window.document().history()->undo();QCOMPARE(window.document().state().layers.last().extent,before.extent);
    // Corner resize: the opposite corner stays fixed and the aspect ratio is kept; Shift frees the
    // aspect, Alt scales about the center. The release event carries the modifier of the final step.
    const auto resize=[&](QPointF to,Qt::KeyboardModifiers modifiers) {
        QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(corner).toPoint());
        QTest::mouseMove(canvas,canvas->viewportPoint(to).toPoint());
        QTest::mouseRelease(canvas,Qt::LeftButton,modifiers,canvas->viewportPoint(to).toPoint());
        const auto after=window.document().state().layers.last();window.document().history()->undo();return after;
    };
    const auto pinned=effectTransform(before).map(QPointF(-.5,-.5));const double aspect=before.extent.width()/before.extent.height();
    auto after=resize(corner+QPointF(40,10),Qt::NoModifier);
    QVERIFY(QLineF(effectTransform(after).map(QPointF(-.5,-.5)),pinned).length()<1.5);
    QVERIFY(std::abs(after.extent.width()/after.extent.height()-aspect)<.02);QVERIFY(after.extent.width()>before.extent.width());
    after=resize(corner+QPointF(40,0),Qt::ShiftModifier);
    QVERIFY(QLineF(effectTransform(after).map(QPointF(-.5,-.5)),pinned).length()<1.5);
    QVERIFY(after.extent.width()>before.extent.width()+30);QVERIFY(std::abs(after.extent.height()-before.extent.height())<1.5);
    after=resize(corner+QPointF(20,20),Qt::AltModifier);
    QVERIFY(QLineF(after.center,before.center).length()<1.5);QVERIFY(after.extent.width()>before.extent.width()+30);
    // CodeRabbit PR #10: crossing only the pinned corner's x while the height drives the scale must not flip the box.
    after=resize(QPointF(pinned.x()-2,corner.y()),Qt::NoModifier);
    QVERIFY(QLineF(effectTransform(after).map(QPointF(-.5,-.5)),pinned).length()<1.5); // the anchor stays put (CodeRabbit PR #10)
    QVERIFY2(after.center.x()>pinned.x(),qPrintable(QString("center %1 left of the pinned corner %2").arg(after.center.x()).arg(pinned.x())));
    // CodeRabbit PR #10: crossing the anti-diagonal through the pinned corner flipped the box by its full width.
    {const double w=before.extent.width(),h=before.extent.height();
     const auto above=resize(pinned+QPointF(-.30*w,.34*h),Qt::NoModifier),below=resize(pinned+QPointF(-.34*w,.30*h),Qt::NoModifier);
     QVERIFY2(QLineF(above.center,below.center).length()<.1*std::hypot(w,h),qPrintable(QString("jump %1").arg(QLineF(above.center,below.center).length())));
     // Both axes past the anchor still flip, and the size shrinks to zero on the way instead of jumping.
     const auto near=resize(pinned+QPointF(-.04*w,.04*h),Qt::NoModifier);QVERIFY(near.extent.width()<.1*w);
     const auto flipped=resize(pinned-QPointF(.4*w,.4*h),Qt::NoModifier);QVERIFY(flipped.center.x()<pinned.x());QVERIFY(flipped.center.y()<pinned.y());
     const auto wide=resize(pinned-QPointF(.6*w,.1*h),Qt::NoModifier);QVERIFY2(std::abs(wide.extent.width()-.6*w)<.05*w,qPrintable(QString("%1 of %2").arg(wide.extent.width()).arg(w)));}
    window.document().edit("Animated triangle",[](auto& state){auto& shape=state.layers.last();shape.driftX=180;shape.spin=20;shape.zoom=10;});
    window.findChild<QDoubleSpinBox*>("previewTime")->setValue(1.0);
    const auto animated=window.document().state().layers.last();
    const auto shown=effectTransform(animated,1).map(QPointF());
    drag(shown,shown+QPointF(-20,-20));
    QVERIFY(QLineF(window.document().state().layers.last().center,animated.center-QPointF(20,20)).length()<2);
    QCOMPARE(window.findChild<QDoubleSpinBox*>("previewTime")->value(),1.0);
    window.document().history()->setClean();
}

void EditorTest::canvasTransformsAndCrop()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    window.document().addLayer(EffectKind::Circle);
    auto* tree=window.findChild<QTreeWidget*>("effectLayers"); tree->setCurrentItem(tree->topLevelItem(0));
    window.findChild<QTabWidget*>("lightingViews")->setCurrentIndex(1);
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    const auto center=canvas->viewportPoint({320,200}).toPoint();
    const auto count=window.document().history()->count();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,center);
    QTest::mouseMove(canvas,canvas->viewportPoint({350,210}).toPoint()); QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({350,210}).toPoint());
    QVERIFY(QLineF(window.document().state().layers[0].center,QPointF(350,210)).length()<1.5);
    QCOMPARE(window.document().history()->count(),count+1); window.document().history()->undo();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,center);
    QTest::mouseMove(canvas,center+QPoint(50,0)); QTest::keyClick(canvas,Qt::Key_Escape);
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,center+QPoint(50,0));
    QCOMPARE(window.document().state().layers[0].center,QPointF(320,200));
    const auto rotate=canvas->viewportPoint({320,56}).toPoint();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,rotate);
    QTest::mouseMove(canvas,canvas->viewportPoint({464,200}).toPoint()); QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({464,200}).toPoint());
    QVERIFY(std::abs(window.document().state().layers[0].rotation-90)<1); window.document().history()->undo();
    const auto corner=canvas->viewportPoint({440,320}).toPoint();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,corner);
    const auto pinned=effectTransform(window.document().state().layers[0]).map(QPointF(-.5,-.5));
    QTest::mouseMove(canvas,corner+QPoint(30,30)); QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,corner+QPoint(30,30));
    // Corner resize keeps the opposite corner fixed instead of growing symmetrically about the center.
    QVERIFY(window.document().state().layers[0].extent.width()>260);
    QVERIFY(QLineF(effectTransform(window.document().state().layers[0]).map(QPointF(-.5,-.5)),pinned).length()<1.5); window.document().history()->undo();
    QTemporaryDir dir; const auto imagePath=dir.filePath("crop.png");
    QImage pixels(200,100,QImage::Format_ARGB32); pixels.fill(Qt::red);
    for (int y=0;y<100;++y) for (int x=100;x<200;++x) pixels.setPixelColor(x,y,Qt::blue);
    QVERIFY(pixels.save(imagePath)); window.document().importImage(imagePath);
    tree->setCurrentItem(tree->topLevelItem(0));
    window.findChild<QCheckBox*>("cropTool")->setChecked(true);
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({325,120}).toPoint());
    QTest::mouseMove(canvas,canvas->viewportPoint({520,280}).toPoint());
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({520,280}).toPoint());
    QCOMPARE(window.document().state().layers.last().crop,QRectF(0,0,1,1));
    QTest::keyClick(canvas,Qt::Key_Return);
    QVERIFY(window.document().state().layers.last().crop.width()<0.5);
    QCOMPARE(window.document().render().pixelColor(420,200),QColor(Qt::blue));
    window.document().history()->undo(); QCOMPARE(window.document().state().layers.last().crop,QRectF(0,0,1,1));
    auto* cropWidth=window.findChild<QDoubleSpinBox*>("imageCrop2");
    cropWidth->setValue(0.5); auto* cropLeft=window.findChild<QDoubleSpinBox*>("imageCrop0"); cropLeft->setValue(0.8);
    QCOMPARE(window.document().state().layers.last().crop.x(),0.0); // Rejected without escaping a Qt slot.
    QCOMPARE(window.findChild<ColorListEditor*>("colorCycle")->colors().size(),3);
    window.document().history()->setClean();
    QVERIFY(window.grab().save(artifactDirectory()+"/editor-transform.png"));
}

void EditorTest::advancedControls()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    addEffect(window,EffectKind::Orbit);
    window.findChild<QDoubleSpinBox*>("particleCount")->setValue(400);
    QCOMPARE(window.document().state().layers[0].particleCount,200.0); // New input uses the practical range.
    window.document().edit("Legacy particle count",[](auto& state){state.layers[0].particleCount=400;});
    QCOMPARE(window.findChild<QDoubleSpinBox*>("particleCount")->value(),400.);
    QCOMPARE(window.findChild<QDoubleSpinBox*>("particleCount")->property("sliderMaximum").toDouble(),200.);
    window.document().history()->undo();
    QVERIFY(!window.findChild<QCheckBox*>("cropTool")->isEnabled());
    window.findChild<QDoubleSpinBox*>("particleSeed")->setValue(42);
    QCOMPARE(window.document().state().layers[0].particleSeed,42.0);
    window.document().history()->undo(); QCOMPARE(window.findChild<QDoubleSpinBox*>("particleSeed")->value(),1.0);
    window.findChild<QCheckBox*>("maskLinked")->setChecked(true);
    QVERIFY(window.document().state().layers[0].maskLinked);
    window.findChild<QDoubleSpinBox*>("trails")->setValue(0.5);
    QCOMPARE(window.document().state().layers[0].trails,0.5);
    window.document().edit("Preview appearance",[](auto& state) {
        auto& layer=state.layers[0]; layer.color=QColor("#ffc857"); layer.secondaryColor=QColor("#e652a0");
        layer.center={320,200}; layer.extent={540,340}; layer.particleSize=2;
    });
    window.findChild<QDoubleSpinBox*>("previewTime")->setValue(1.25);
    window.findChild<QTabWidget*>("lightingViews")->setCurrentIndex(1);
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.grab().save(artifactDirectory()+"/editor-particles.png"));
    window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1); QCoreApplication::processEvents();
    for(const auto& id:{"particleCount","particleSpeed","particleSize"}) {
        auto* control=window.findChild<QDoubleSpinBox*>(id);QVERIFY(!control->isVisible());window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(0);QCoreApplication::processEvents();QVERIFY(control->isVisible());
        if(QGuiApplication::platformName()!="offscreen") QVERIFY2(!control->visibleRegion().isEmpty(),id);
        window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1);QCoreApplication::processEvents();
    }
    QVERIFY(!window.findChild<QDoubleSpinBox*>("particleSeed")->isVisible());
    QVERIFY(window.grab().save(artifactDirectory()+"/editor-motion.png"));
    window.document().history()->setClean();
}

void EditorTest::snapGridBoundaries()
{
    const SnapGrid grid{true,10};
    QCOMPARE(grid.snap(QPointF(14.99,-14.99)),QPointF(10,-10));
    QCOMPARE(grid.snap(QPointF(15,-15)),QPointF(20,-20));
    QCOMPARE(grid.snap(QPointF(0,-0.01)),QPointF(0,0));
    QCOMPARE((SnapGrid{false,10}.snap(13.25)),13.25);
    QCOMPARE((SnapGrid{true,.1}.snap(std::numeric_limits<double>::max())),std::numeric_limits<double>::max());
    for(double spacing:{0.,-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})
        QCOMPARE((SnapGrid{true,spacing}.snap(13.25)),13.25);
    QVERIFY(std::isnan(grid.snap(std::numeric_limits<double>::quiet_NaN())));
    QSettings settings;
    for(const QVariant value:{QVariant("garbage"),QVariant(-1),QVariant(0),QVariant(101),QVariant(std::numeric_limits<double>::infinity())}) {
        settings.setValue("editor/gridSpacing",value);QCOMPARE(SnapGrid::load().spacing,10.);
    }
    for(int value:{1,100}) { settings.setValue("editor/gridSpacing",value);QCOMPARE(SnapGrid::load().spacing,double(value)); }
    QImage image(100,100,QImage::Format_ARGB32);image.fill(Qt::black);QPainter painter(&image);
    grid.paint(painter,QRectF(1e100,1e100,1e90,1e90),.001); // Huge coordinates must not hang the grid painter.
}

void EditorTest::snapLayoutGroup()
{
    SnapGrid{true,10}.save();
    LightingDocument document(catalog(),nullptr,{channelProfile()});
    const auto first=document.addComponent("test.strip"),second=document.addComponent("test.strip");
    document.edit("Fixture",[&](auto& state){state.placements[0].origin={103,103};state.placements[1].origin={137,156};});
    ChannelAssignment group;group.id=QUuid::createUuid();group.channelId="Direct";group.profileId="test.device";group.endpoint="test";
    group.placements={first,second};group.software=true;document.assignChannel(group);
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(900,600);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.select(group.id);
    const auto before=document.history()->count();
    // A selected group's empty interior starts a group move without selecting a member.
    const auto from=canvas.viewportPoint({123,140}).toPoint();
    const auto to=canvas.viewportPoint({150,162}).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseMove(&canvas,to);QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,to);
    QCOMPARE(document.state().placements[0].origin,QPointF(130,130));
    QCOMPARE(document.state().placements[1].origin,QPointF(164,183));
    QCOMPARE(document.history()->count(),before+1);
    document.history()->undo();QCOMPARE(document.state().placements[0].origin,QPointF(103,103));
    canvas.select(first);QTest::keyClick(&canvas,Qt::Key_Left);
    QCOMPARE(document.state().placements[0].origin,QPointF(90,100));
    QCOMPARE(document.state().placements[1].origin,QPointF(137,156));
    QTest::keyClick(&canvas,Qt::Key_Left,Qt::AltModifier);
    QCOMPARE(document.state().placements[0].origin,QPointF(89,100));
    QTest::keyClick(&canvas,Qt::Key_Right,Qt::ShiftModifier);
    QCOMPARE(document.state().placements[0].origin,QPointF(190,100));
}

void EditorTest::snapEffectAndGradient()
{
    SnapGrid{true,10}.save();
    LightingDocument document(catalog());const auto id=document.addLayer(EffectKind::Triangle);
    document.edit("Fixture",[&](auto& state){state.layers[0].center={303,203};state.layers[0].extent={100,100};});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(900,600);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.select(id);
    auto from=canvas.viewportPoint({303,203}).toPoint(),to=canvas.viewportPoint({330,227}).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,to); // Release-only displacement is not lost.
    QCOMPARE(document.state().layers[0].center,QPointF(330,230));
    document.history()->undo();QCOMPARE(document.state().layers[0].center,QPointF(303,203));
    canvas.zoomBy(1.5);from=canvas.viewportPoint({303,203}).toPoint();to=canvas.viewportPoint({332,226}).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::AltModifier,from);
    QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::AltModifier,to);
    QVERIFY(std::abs(document.state().layers[0].center.x()-332)<1);
    QVERIFY(std::abs(document.state().layers[0].center.y()-226)<1);
    document.history()->undo();
    from=canvas.viewportPoint({253,153}).toPoint();to=canvas.viewportPoint({247,147}).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,to);
    // The dragged corner snaps to (250,150) while the opposite corner stays at (353,253).
    QCOMPARE(document.state().layers[0].center,QPointF(301.5,201.5));
    QCOMPARE(document.state().layers[0].extent,QSizeF(103,103));
    document.history()->undo();
    canvas.setTool(LightingCanvas::Tool::Gradient);
    from=canvas.viewportPoint({253,154}).toPoint();to=canvas.viewportPoint({347,247}).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseMove(&canvas,to);QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,to);
    QCOMPARE(document.state().layers.size(),2);QVERIFY(!document.state().layers[0].gradientFill);
    const auto& effect=document.state().layers.last();QCOMPARE(effect.effect,EffectKind::LinearGradient);
    QVERIFY(QLineF(effectTransform(effect).map(QPointF(-.5,0)),QPointF(250,150)).length()<.001);
    QVERIFY(QLineF(effectTransform(effect).map(QPointF(.5,0)),QPointF(350,250)).length()<.001);
}

void EditorTest::snapLayoutPositions_data()
{
    QTest::addColumn<double>("zoom");QTest::addColumn<QPointF>("target");QTest::addColumn<QPointF>("expected");
    QTest::addColumn<bool>("bypass");
    QTest::newRow("negative-half-zoom")<<.5<<QPointF(-32,-22)<<QPointF(-30,-20)<<false;
    QTest::newRow("negative-double-zoom")<<2.<<QPointF(-32,-22)<<QPointF(-30,-20)<<false;
    QTest::newRow("positive-half-zoom")<<.5<<QPointF(132,122)<<QPointF(130,120)<<false;
    QTest::newRow("positive-double-zoom")<<2.<<QPointF(132,122)<<QPointF(130,120)<<false;
    QTest::newRow("alt-free")<<1.<<QPointF(132,122)<<QPointF(132,122)<<true;
}

void EditorTest::snapLayoutPositions()
{
    QFETCH(double,zoom);QFETCH(QPointF,target);QFETCH(QPointF,expected);QFETCH(bool,bypass);
    SnapGrid{true,10}.save();LightingDocument document(catalog());const auto id=document.addComponent("test.strip");
    document.edit("Fixture",[](auto& state){state.placements[0].origin={100,100};});
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(900,600);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.zoomBy(zoom);canvas.select(id);canvas.repaint();
    canvas.findChild<QScrollBar*>("canvasHorizontalScroll")->setValue(0);
    canvas.findChild<QScrollBar*>("canvasVerticalScroll")->setValue(0);canvas.repaint();
    const auto from=canvas.viewportPoint({100,100}),to=canvas.viewportPoint(target);
    const auto modifiers=bypass ? Qt::AltModifier : Qt::NoModifier;
    // Deliver exact world-derived coordinates, including off-viewport positions, without OS cursor rounding.
    QMouseEvent press(QEvent::MouseButtonPress,from,canvas.mapToGlobal(from.toPoint()),Qt::LeftButton,Qt::LeftButton,modifiers);
    QApplication::sendEvent(&canvas,&press);
    QMouseEvent release(QEvent::MouseButtonRelease,to,canvas.mapToGlobal(to.toPoint()),Qt::LeftButton,Qt::NoButton,modifiers);
    QApplication::sendEvent(&canvas,&release);
    QVERIFY(QLineF(document.state().placements[0].origin,expected).length()<.0001);
}

void EditorTest::snapLedArrangement()
{
    SnapGrid{true,10}.save();
    auto component=catalog().first();component.positions={{0,0},{3.25,0},{7,0}};
    ComponentCanvas view; view.resize(640,400); auto draft=ComponentDraft::fromDefinition(component); view.setDraft(draft);
    connect(&view,&ComponentCanvas::draftEdited,&view,[&](const ComponentDraft& after,const QString&){draft=after;view.setDraft(after);});
    view.show();QVERIFY(QTest::qWaitForWindowExposed(&view)); view.fit(); view.zoomBy(1.0/view.zoom());
    QTest::mouseClick(view.viewport(),Qt::LeftButton,Qt::NoModifier,view.mapFromScene({78,0}));
    QCOMPARE(draft.positions,component.positions); // Selecting an off-grid LED must not move it.
    auto from=view.mapFromScene({0,0}),to=view.mapFromScene({19,17});
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseMove(view.viewport(),to);QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,to);
    // 24 scene units = one component unit. The editor snaps to quarter units whatever the Layout
    // spacing (owner review 2026-11-26: half units were coarser than strip LED pitch).
    QCOMPARE(draft.positions[0],QPointF(.75,.75));
    QCOMPARE(draft.positions[1],QPointF(3.25,0));
    QCOMPARE(draft.mapping,component.mapping);
}

void EditorTest::ledSmartGuides()
{
    // Owner report 2026-12-20: in the Component Editor LEDs snapped to the grid only, and only on release.
    SnapGrid{true,10}.save();
    auto component=catalog().first();component.category="Other";component.positions={{0,0},{3.1,2.1},{7.3,5.4}};
    ComponentCanvas view; view.resize(640,400); auto draft=ComponentDraft::fromDefinition(component); draft.housing={}; view.setSmartGuides(true); view.setDraft(draft); int edits=0;
    connect(&view,&ComponentCanvas::draftEdited,&view,[&](const ComponentDraft& after,const QString&){draft=after;++edits;view.setDraft(after);});
    view.show();QVERIFY(QTest::qWaitForWindowExposed(&view)); view.fit(); view.zoomBy(2/view.zoom());
    const auto item=[&](int row)->QGraphicsItem* { for(auto* led:view.scene()->items())if(led->type()==QGraphicsEllipseItem::Type && led->data(0).toInt()==row)return led; return nullptr; };
    const auto drag=[&](QPointF from,QPointF to,Qt::KeyboardModifiers modifiers=Qt::NoModifier) {
        const auto start=view.mapFromScene(from*ComponentCanvas::unit),end=view.mapFromScene(to*ComponentCanvas::unit);
        QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,start);
        QMouseEvent move(QEvent::MouseMove,QPointF(end),view.viewport()->mapToGlobal(QPointF(end)),Qt::NoButton,Qt::LeftButton,modifiers);
        QApplication::sendEvent(view.viewport(),&move);
    };
    const auto release=[&](QPointF to,Qt::KeyboardModifiers modifiers=Qt::NoModifier){QTest::mouseRelease(view.viewport(),Qt::LeftButton,modifiers,view.mapFromScene(to*ComponentCanvas::unit));};
    const auto near=[](QPointF a,QPointF b){return QLineF(a,b).length()<1e-6;};
    // A click that slips by two pixels only selects.
    drag({3.1,2.1},{3.14,2.1});release({3.14,2.1});QCOMPARE(edits,0);QCOMPARE(view.selectedRows(),QSet<int>{1});
    // In line with LED 2 in x, on the grid in y; already while the button is held.
    drag({0,0},{3.06,.95}); QVERIFY(near(item(0)->pos()/ComponentCanvas::unit,{3.1,1}));
    QVERIFY(view.grab().save(artifactDirectory()+"/led-smart-guides.png"));
    release({3.06,.95}); QCOMPARE(edits,1); QVERIFY(near(draft.positions[0],{3.1,1}));
    // Alt places freely.
    drag({3.1,1},{5.05,2.15},Qt::AltModifier);release({5.05,2.15},Qt::AltModifier);
    QVERIFY(QLineF(draft.positions[0],{5.05,2.15}).length()<.05);QVERIFY(std::abs(draft.positions[0].y()-2.1)>1e-3);
    // A selection follows the grabbed LED, not the lowest row, and keeps its form.
    draft.positions={{0,0},{1.07,.93},{7.3,5.4}};view.setDraft(draft);view.selectRows({0,1});
    drag({1.07,.93},{4.4,5.36});release({4.4,5.36});
    QVERIFY(near(draft.positions[1],{4.5,5.4}));QVERIFY(near(draft.positions[1]-draft.positions[0],{1.07,.93}));
    // An edit from elsewhere (undo) ends the held drag.
    edits=0;drag({7.3,5.4},{6,4});view.setDraft(draft);release({6,4});QCOMPARE(edits,0);
    // The menu switch reaches the canvas, which is built on first use and also takes a switch set before that.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});
    auto* guides=window.findChild<QAction*>("smartGuides");QVERIFY(guides->isChecked());guides->setChecked(false);
    window.findChild<QPushButton*>("openComponentEditor")->click();
    auto* pageCanvas=window.findChild<ComponentCanvas*>("componentCanvas");QVERIFY(pageCanvas);QVERIFY(!pageCanvas->smartGuides());
    guides->setChecked(true);QVERIFY(pageCanvas->smartGuides());
    // Switched off: grid only.
    view.setSmartGuides(false);draft.positions={{0,0},{3.1,2.1},{7.3,5.4}};view.setDraft(draft);
    drag({0,0},{3.06,.95});release({3.06,.95});QVERIFY(near(draft.positions[0],{3,1}));
}

void EditorTest::dragCycleColors()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});
    window.document().addLayer(EffectKind::LinearGradient);
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    auto* editor=window.findChild<ColorListEditor*>("colorCycle");
    // Exercise document refresh and history connections; colors must not reorder during a drag.
    editor->setParent(nullptr); editor->resize(600,350); editor->show();
    QVERIFY(QTest::qWaitForWindowExposed(editor));
    auto* strip=editor->findChild<QWidget*>("colorStopBar");
    auto drag=[&](int index,double target) {
        const QPoint from(12+qRound(editor->positions()[index]*(strip->width()-24)),47);
        const QPoint to(12+qRound(target*(strip->width()-24)),47);
        QTest::mousePress(strip,Qt::LeftButton,Qt::NoModifier,from);
        QTest::mouseMove(strip,to); QTest::mouseRelease(strip,Qt::LeftButton,Qt::NoModifier,to);
        QVERIFY(std::abs(editor->positions()[index]-target)<.005);
        QCOMPARE(window.document().state().layers.last().colorCyclePositions,editor->positions());
    };
    const auto original=editor->colors(); const int count=window.document().history()->count();
    drag(1,.7);
    QCOMPARE(editor->colors(),original);
    QCOMPARE(window.document().history()->count(),count+1);
    window.document().history()->undo(); QCOMPARE(editor->positions()[1],.5);
    editor->findChild<QPushButton*>("addColorStop")->click();
    const auto addedColors=editor->colors(); drag(1,.3); QCOMPARE(editor->colors(),addedColors);
    QTemporaryDir temporary; const auto path=temporary.filePath("cycle.lighting.json");
    window.document().save(path); LightingDocument loaded(catalog()); loaded.load(path);
    QCOMPARE(loaded.state().layers.last().colorCyclePositions,editor->positions());
    auto invalid=loaded.state().layers.last(); invalid.colorCyclePositions={0,1};
    QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
    invalid.colorCyclePositions={0,.5,.4,1};
    QVERIFY_EXCEPTION_THROWN(validateEffect(invalid),std::invalid_argument);
    delete editor;
}

void EditorTest::snapPaletteStops()
{
    QSettings().setValue("editor/paletteSnapPercent",10);
    SnapGrid{true,10}.save();
    ColorListEditor editor(2,10);editor.setGradientMode();editor.setColors({Qt::red,Qt::green,Qt::blue});editor.resize(600,350);editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));auto* strip=editor.findChild<QWidget*>("colorStopBar");
    const QPoint from(12+(strip->width()-24)/2,47),to(12+qRound((strip->width()-24)*.36),47);
    QTest::mousePress(strip,Qt::LeftButton,Qt::NoModifier,from);QTest::mouseRelease(strip,Qt::LeftButton,Qt::NoModifier,to);
    QVERIFY(std::abs(editor.positions()[1]-.4)<.0001);
    QTest::mousePress(strip,Qt::LeftButton,Qt::AltModifier,QPoint(12+qRound((strip->width()-24)*.4),47));
    QTest::mouseRelease(strip,Qt::LeftButton,Qt::AltModifier,to);
    QVERIFY(std::abs(editor.positions()[1]-.36)<.005);
}

void EditorTest::snapControls()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});
    auto* action=window.findChild<QAction*>("snapToGrid");auto* size=window.findChild<QSpinBox*>("gridSpacing");
    QVERIFY(action);QVERIFY(size);QCOMPARE(size->minimum(),1);QCOMPARE(size->maximum(),100);
    action->setChecked(true);size->setValue(20);QVERIFY(SnapGrid::load().enabled);QCOMPARE(SnapGrid::load().spacing,20.);
    window.document().addComponent("test.strip");window.document().addLayer(EffectKind::LinearGradient);
    window.findChild<QPushButton*>("playPreview")->setChecked(false);
    window.resize(1600,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.grab().save(artifactDirectory()+"/snap-grid-workspace.png"));
    ComponentCanvas leds; leds.resize(640,400); leds.setDraft(ComponentDraft::fromDefinition(catalog().first())); leds.show();
    QVERIFY(QTest::qWaitForWindowExposed(&leds)); leds.fit();
    QVERIFY(leds.grab().save(artifactDirectory()+"/snap-grid-leds.png"));
    action->setChecked(false);QVERIFY(!SnapGrid::load().enabled);
    window.document().history()->setClean();
}

QTEST_MAIN(EditorTest)


void EditorTest::hardwareIdentityAndSave()
{
    auto c=catalog().first(); c.name="M25 Gen2 120 #1";
    QCOMPARE(hardwareName(c,4),QString("Phanteks M25 Gen2 120 #4"));
    c.name="Glacier One M25 Gen2 / pump"; QCOMPARE(hardwareManufacturer(c),QString("Phanteks"));
    c.name="Handmade strip";c.id="custom.strip";QCOMPARE(hardwareManufacturer(c),QString("Generic"));
    c.manufacturer="Fixture brand";c.category="Strips";
    const auto restored=ComponentDefinition::fromJson(c.toJson()); QCOMPARE(restored.manufacturer,c.manufacturer);QCOMPARE(restored.category,c.category);QCOMPARE(restored.mapping,c.mapping);
    for(const auto& value:{QJsonValue(17),QJsonValue(""),QJsonValue(QString(161,'x'))}) {
        auto invalid=c.toJson();invalid["manufacturer"]=value;QVERIFY_EXCEPTION_THROWN(ComponentDefinition::fromJson(invalid),std::invalid_argument);
    }
    ComponentDefinition d30;d30.id="hardware.old-d30";d30.name="Phanteks D30-120";
    const QVector<int> oldX{2,1,1,0,0,0,0,0,0,0,0,0,1,1,2};
    for(int i=0;i<15;++i) {d30.positions.append({oldX[i]*3.0/14,i*3.0/14});d30.mapping.append(14-i);}
    const auto ring=ComponentDefinition::fromJson(d30.toJson());QCOMPARE(ring.mapping,d30.mapping);
    for(const auto& point:ring.positions) QVERIFY(qAbs(QLineF(point,QPointF(1.3,1.3)).length()-1.3)<.0001);
    d30.positions[0]+={.01,0};QCOMPARE(ComponentDefinition::fromJson(d30.toJson()).positions,d30.positions);
    HardwarePicker picker(shippedCatalog(),{},{});
    auto* category=picker.findChild<QComboBox*>("hardwareCategory");
    for(const auto* text:{"Fans","Strips","Mice","Keyboards","AiO","Pumps","RAM","Graphics cards"}) QVERIFY(category->findText(text)>=0);
    QVERIFY(picker.findChild<QComboBox*>("hardwareManufacturer")->findText("Phanteks")>=0);
    auto* products=picker.findChild<QListWidget*>("hardwareProducts");
    for(int i=0;i<products->count();++i) QVERIFY(!products->item(i)->text().contains("Reverse",Qt::CaseInsensitive));
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("NV5 MKII");
    QVERIFY(products->currentItem() && !products->currentItem()->isHidden());
    const auto nv5=picker.component();
    QCOMPARE(nv5.addresses(),16);QCOMPARE(hardwareCategory(nv5),QString("PSU shrouds"));QCOMPARE(hardwareManufacturer(nv5),QString("Phanteks"));
    QTemporaryDir directory;LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});
    window.document().addComponent("test.strip");
    const auto first=directory.filePath("first.lighting.json"), second=directory.filePath("second.lighting.json");
    window.saveProject(first);QCOMPARE(window.projectFile(),first);
    QFile file(first);QVERIFY(file.open(QIODevice::ReadOnly));const auto original=file.readAll();file.close();
    window.document().addPaintLayer();window.saveProject(second);QCOMPARE(window.projectFile(),second);
    QCOMPARE(window.findChild<QLabel*>("currentProjectName")->toolTip(),second);
    window.document().addPaintLayer();window.findChild<QAction*>("saveProject")->trigger();
    LightingDocument loaded(catalog());loaded.load(second);QCOMPARE(loaded.state().layers.size(),2);
    QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),original);
    QVERIFY_EXCEPTION_THROWN(window.saveProject(directory.filePath("missing/fail.json")),std::runtime_error);
    QCOMPARE(window.projectFile(),second);QVERIFY_EXCEPTION_THROWN(window.saveProject(""),std::invalid_argument);
    window.document().history()->setClean();
}
void EditorTest::workspaceNavigation()
{
    LightingDocument document(catalog());const auto id=document.addComponent("test.strip");
    document.edit("Fixture",[](auto& state){state.placements[0].origin={200,180};});
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(900,640);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(id);canvas.fitToView();canvas.repaint();
    auto* horizontal=canvas.findChild<QScrollBar*>("canvasHorizontalScroll");auto* vertical=canvas.findChild<QScrollBar*>("canvasVerticalScroll");
    QVERIFY(!horizontal->isVisible());QVERIFY(!vertical->isVisible());
    const auto fitted=canvas.canvasPoint({450,300});
    QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,{canvas.width()-176,canvas.height()-110});
    QCOMPARE(canvas.canvasPoint({450,300}),fitted);canvas.select(id);
    // Bottom-right resize keeps the opposite corner fixed rather than expanding symmetrically.
    const auto frame=frameOf(canvas,document.state().placements[0],document.catalog()["test.strip"]);
    const auto anchor=canvas.viewportPoint(frame[0]);
    const auto from=canvas.viewportPoint(frame[2]).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from);QTest::mouseMove(&canvas,from+QPoint(70,30));QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,from+QPoint(70,30));
    const auto placed=document.state().placements[0];QVERIFY(placed.scale.width()>1);
    const auto fixed=placed.origin+(frame[0]-QPointF(200,180))*placed.scale.width();
    QVERIFY(QLineF(canvas.viewportPoint(fixed),anchor).length()<2);
    document.history()->undo();QCOMPARE(document.state().placements[0].origin,QPointF(200,180));
    canvas.zoomBy(3);canvas.repaint();QVERIFY(horizontal->isVisible());QVERIFY(vertical->isVisible());
    horizontal->setValue(0);vertical->setValue(0);canvas.repaint();
    QCOMPARE(qRound(canvas.viewportPoint({0,0}).x()),16);QCOMPARE(qRound(canvas.viewportPoint({0,0}).y()),48);
    horizontal->setValue(horizontal->maximum());vertical->setValue(vertical->maximum());canvas.repaint();
    QVERIFY(qAbs(canvas.viewportPoint({640,400}).x()-(canvas.width()-16-vertical->width()))<=1);
    QVERIFY(qAbs(canvas.viewportPoint({640,400}).y()-(canvas.height()-16-horizontal->height()))<=1);
    canvas.fitToView();canvas.repaint();canvas.setAutoScrollSpeed(0);
    auto start=canvas.viewportPoint({200,180}).toPoint(), edge=QPoint(canvas.width()-18,canvas.height()/2);
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,start);QTest::mouseMove(&canvas,edge);
    const auto stopped=canvas.canvasPoint({450,300});QTest::qWait(70);QCOMPARE(canvas.canvasPoint({450,300}),stopped);
    canvas.setAutoScrollSpeed(720);QTest::qWait(100);QVERIFY(canvas.canvasPoint({450,300}).x()>stopped.x()+5);
    QTest::keyClick(&canvas,Qt::Key_Escape);const auto cancelled=canvas.canvasPoint({450,300});QTest::qWait(60);QCOMPARE(canvas.canvasPoint({450,300}),cancelled);
    for(double invalid:{-1.,4001.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}) canvas.setAutoScrollSpeed(invalid);
}

void EditorTest::edgeScrolling_data()
{
    QTest::addColumn<QPoint>("direction");
    QTest::newRow("left")<<QPoint(-1,0);QTest::newRow("right")<<QPoint(1,0);
    QTest::newRow("top")<<QPoint(0,-1);QTest::newRow("bottom")<<QPoint(0,1);
}
void EditorTest::edgeScrolling()
{
    QFETCH(QPoint,direction);
    LightingDocument document(catalog());const auto id=document.addComponent("test.strip");
    document.edit("Center fixture",[](auto& state){state.placements[0].origin={300,200};});
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(900,640);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.select(id);canvas.repaint();
    const QPoint edge(direction.x()<0 ? 17 : direction.x()>0 ? 883 : 450,direction.y()<0 ? 49 : direction.y()>0 ? 623 : 320);
    const auto from=canvas.viewportPoint({300,200}).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,from);QTest::mouseMove(&canvas,edge);
    const auto before=canvas.canvasPoint({450,320});QTest::qWait(120);
    const auto delta=canvas.canvasPoint({450,320})-before;
    QVERIFY(QPointF::dotProduct(delta,QPointF(direction))>10);
    // Invalid speeds retain the previous working speed, rather than reversing or poisoning the camera.
    for(double invalid:{-1.,4001.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}) canvas.setAutoScrollSpeed(invalid);
    const auto valid=canvas.canvasPoint({450,320});QTest::qWait(80);
    QVERIFY(QPointF::dotProduct(canvas.canvasPoint({450,320})-valid,QPointF(direction))>5);
    QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,edge);canvas.repaint();
    auto* bar=canvas.findChild<QScrollBar*>(direction.x() ? "canvasHorizontalScroll" : "canvasVerticalScroll");QVERIFY(bar->isVisible());
    QVERIFY(document.history()->canUndo());document.history()->undo();QCOMPARE(document.state().placements[0].origin,QPointF(300,200));
}

void EditorTest::anchoredResize_data()
{
    QTest::addColumn<int>("corner");QTest::addColumn<double>("factor");
    for(int i=0;i<4;++i) { QTest::newRow(qPrintable(QString("grow-%1").arg(i)))<<i<<1.5; QTest::newRow(qPrintable(QString("shrink-%1").arg(i)))<<i<<.6; }
}
void EditorTest::anchoredResize()
{
    QFETCH(int,corner);QFETCH(double,factor);
    LightingDocument document(catalog());const auto id=document.addComponent("test.strip");
    document.edit("Resize fixture",[](auto& state){state.placements[0].origin={200,180};});
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(900,640);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.select(id);canvas.repaint();
    const auto corners=frameOf(canvas,document.state().placements[0],document.catalog()["test.strip"]);
    const auto fixed=corners[(corner+2)%4],from=corners[corner],to=fixed+(from-fixed)*factor;
    const auto a=canvas.viewportPoint(from),b=canvas.viewportPoint(to);
    QMouseEvent press(QEvent::MouseButtonPress,a,canvas.mapToGlobal(a.toPoint()),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(&canvas,&press);
    QMouseEvent release(QEvent::MouseButtonRelease,b,canvas.mapToGlobal(b.toPoint()),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(&canvas,&release);
    const auto placed=document.state().placements[0];QVERIFY(qAbs(placed.scale.width()-factor)<.0001);
    QVERIFY(QLineF(placed.origin+(fixed-QPointF(200,180))*factor,fixed).length()<.0001);
    document.history()->undo();QCOMPARE(document.state().placements[0].origin,QPointF(200,180));
}

void EditorTest::effectsOverflowNavigation()
{
    LightingDocument document(catalog());document.addLayer(EffectKind::Circle);
    document.edit("Oversized animated source",[](auto& state){auto& effect=state.layers[0];effect.extent={1800,1400};effect.spin=20;});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(900,640);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.repaint();
    auto* horizontal=canvas.findChild<QScrollBar*>("canvasHorizontalScroll");auto* vertical=canvas.findChild<QScrollBar*>("canvasVerticalScroll");
    QVERIFY(!horizontal->isVisible());QVERIFY(!vertical->isVisible());
    const auto camera=canvas.canvasPoint({450,320});QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,{canvas.width()-176,canvas.height()-110});QCOMPARE(canvas.canvasPoint({450,320}),camera);
    canvas.zoomBy(3);canvas.repaint();QVERIFY(horizontal->isVisible());QVERIFY(vertical->isVisible());
    canvas.fitToView();canvas.repaint();QVERIFY(!horizontal->isVisible());QVERIFY(!vertical->isVisible());
}

void EditorTest::protectedGroupLabels()
{
    LightingDocument document(catalog(),nullptr,{channelProfile()});const auto id=document.addComponent("test.strip");
    document.edit("At origin",[](auto& state){state.placements[0].origin={0,0};});
    ChannelAssignment assignment;assignment.profileId="test.device";assignment.endpoint="test";assignment.channelId="Direct";assignment.software=true;assignment.placements={id};document.assignChannel(assignment);
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(900,640);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.repaint();
    const auto image=canvas.grab().toImage();
    // QPixmap::grab uses physical pixels on high-DPI Windows monitors; widget coordinates stay logical.
    const auto pixel=[&](QPoint point){return image.pixelColor((QPointF(point)*image.devicePixelRatio()).toPoint());};
    int tab=0,covered=0;
    for(int y=0;y<canvas.height();++y)for(int x=0;x<canvas.width();++x)if(pixel({x,y})==QColor("#1a2130"))++(y<48 ? covered : tab);
    QVERIFY2(tab>200 && !covered,qPrintable(QString("%1 / %2").arg(tab).arg(covered)));
    QCOMPARE(pixel({150,45}),QColor("#06101E"));
}

void EditorTest::eraserPlayback_data()
{
    QTest::addColumn<int>("kind");QTest::addColumn<bool>("running");QTest::addColumn<bool>("mask");
    QTest::newRow("paint-stopped")<<int(EffectKind::Paint)<<false<<false;
    QTest::newRow("shape-stopped")<<int(EffectKind::Circle)<<false<<false;
    QTest::newRow("gradient-running")<<int(EffectKind::LinearGradient)<<true<<false;
    QTest::newRow("shape-running")<<int(EffectKind::Circle)<<true<<false;
    QTest::newRow("explicit-mask-running")<<int(EffectKind::Circle)<<true<<true;
}
void EditorTest::eraserPlayback()
{
    QFETCH(int,kind);QFETCH(bool,running);QFETCH(bool,mask);
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    addEffect(window,EffectKind::LinearGradient);addEffect(window,EffectKind(kind));
    window.document().edit("Opaque source",[](auto& state){auto& top=state.layers.last();if(top.effect==EffectKind::Paint){top.image=QImage(640,400,QImage::Format_ARGB32_Premultiplied);top.image.fill(Qt::white);}});
    const auto before=window.document().state().layers.last();
    window.findChild<QPushButton*>("eraserTool")->click();window.findChild<QDoubleSpinBox*>("brushDiameter")->setValue(40);
    if(mask) window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(2);
    auto* play=window.findChild<QPushButton*>("playPreview");play->setChecked(running);
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");const auto point=canvas->viewportPoint({320,200}).toPoint();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,point);QCOMPARE(play->isChecked(),running);QTest::mouseMove(canvas,point+QPoint(20,0));QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,point+QPoint(20,0));
    QCOMPARE(window.document().state().layers.size(),2);QVERIFY(play->isEnabled());QCOMPARE(play->isChecked(),running);
    const auto after=window.document().state().layers.last();
    if(kind==int(EffectKind::Paint) && !mask) QCOMPARE(after.image.pixelColor(320,200).alpha(),0);
    else QVERIFY(after.mask.constScanLine(200)[320]<32);
    window.document().history()->undo();const auto restored=window.document().state().layers.last();QCOMPARE(restored.mask,before.mask);QCOMPARE(restored.image,before.image);
    window.document().history()->redo();QVERIFY(play->isEnabled());
    play->setChecked(false);QTest::mouseClick(play,Qt::LeftButton);QVERIFY(play->isChecked());
    const auto seconds=window.previewSeconds();QTRY_VERIFY(window.previewSeconds()>seconds);
    window.document().history()->setClean();
}
void EditorTest::layerEyesAndStroke()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));addEffect(window,EffectKind::Circle);
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");const auto row=tree->visualItemRect(tree->topLevelItem(0));
    QTest::mouseClick(tree->viewport(),Qt::LeftButton,Qt::NoModifier,{row.left()+10,row.center().y()});
    QTRY_VERIFY(!window.document().state().layers[0].visible);
    tree->setFocus();QTest::keyClick(tree,Qt::Key_Space);QTRY_VERIFY(window.document().state().layers[0].visible);
    window.document().history()->undo();QVERIFY(!window.document().state().layers[0].visible);window.document().history()->redo();
    QVERIFY(studioToolIcon("eye").pixmap(24,24).toImage()!=studioToolIcon("eye-off").pixmap(24,24).toImage());
    window.findChild<QPushButton*>("pencilTool")->click();auto* size=window.findChild<QDoubleSpinBox*>("brushDiameter");auto* slider=window.findChild<QSlider*>("brushSizeSlider");
    QTRY_VERIFY2(slider->isVisible(),qPrintable(QString("tool=%1 toolbar=%2 rowHidden=%3 width=%4 action=%5").arg(int(window.findChild<LightingCanvas*>("effectsCanvas")->tool())).arg(window.findChild<QToolBar*>("drawingOptions")->isVisible()).arg(slider->parentWidget()->isHidden()).arg(window.width()).arg(window.findChild<QAction*>("strokeSizeAction")->isVisible())));QCOMPARE(slider->property("numericField").value<QObject*>(),size);
    slider->setValue(slider->minimum());QCOMPARE(size->value(),1.);slider->setValue(slider->maximum());QCOMPARE(size->value(),320.);
    size->setValue(40);QVERIFY(qAbs(slider->value()-122)<=1);
    window.findChild<QPushButton*>("eraserTool")->click();QTRY_VERIFY(slider->isVisible());QCOMPARE(size->value(),40.);
    size->setValue(-1);QCOMPARE(size->value(),1.);size->setValue(1000);QCOMPARE(size->value(),320.);
    QVERIFY(window.grab().save(artifactDirectory()+"/layer-eyes-stroke.png"));
    // Empty eraser gestures do not create a layer or leave a running canvas paused.
    window.findChild<QPushButton*>("deleteLayer")->click();auto* play=window.findChild<QPushButton*>("playPreview");play->setChecked(true);
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());QVERIFY(play->isChecked());QVERIFY(window.document().state().layers.isEmpty());
    window.document().history()->setClean();
}
void EditorTest::deleteSelections()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};},nullptr,{channelProfile()});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    addEffect(window,EffectKind::Circle);addEffect(window,EffectKind::Star);
    auto* effects=window.findChild<LightingCanvas*>("effectsCanvas");auto* layers=window.findChild<QTreeWidget*>("effectLayers");
    effects->setFocus();QTest::keyClick(effects,Qt::Key_Delete);QCOMPARE(window.document().state().layers.size(),1);QCOMPARE(window.document().state().layers[0].effect,EffectKind::Circle);
    window.document().history()->undo();QCOMPARE(window.document().state().layers.size(),2);
    layers->setCurrentItem(layers->topLevelItem(0));layers->setFocus();QTest::keyClick(layers,Qt::Key_Delete);QCOMPARE(window.document().state().layers.size(),1);window.document().history()->undo();
    auto* size=window.findChild<QDoubleSpinBox*>("brushDiameter");window.findChild<QPushButton*>("pencilTool")->click();size->setFocus();QTest::keyClick(size,Qt::Key_Delete);QCOMPARE(window.document().state().layers.size(),2);
    auto* item=layers->topLevelItem(0);layers->editItem(item,0);auto* edit=layers->findChild<QLineEdit*>();QVERIFY(edit);edit->setText("ABC");edit->setCursorPosition(1);edit->setFocus();QTest::keyClick(edit,Qt::Key_Delete);QCOMPARE(edit->text(),QString("AC"));QCOMPARE(window.document().state().layers.size(),2);QTest::keyClick(edit,Qt::Key_Escape);
    const auto first=window.document().addComponent("test.strip"),second=window.document().addComponent("test.strip");
    ChannelAssignment assignment;assignment.endpoint="test";assignment.profileId="test.device";assignment.channelId="Direct";assignment.software=true;assignment.placements={first,second};window.document().assignChannel(assignment);
    window.document().edit("Target group",[&](auto& state){state.layers[0].allChannels=false;state.layers[0].channelTargets={assignment.id};});
    window.findChild<QAction*>("workspaceLayout")->trigger();auto* layout=window.findChild<LightingCanvas*>("layoutCanvas");layout->select(first);layout->setFocus();
    QTest::keyClick(layout,Qt::Key_Delete);QCOMPARE(window.document().state().placements.size(),1);QCOMPARE(window.document().state().assignments[0].placements,QVector<QUuid>({second}));window.document().history()->undo();
    layout->select(assignment.id);const int index=window.document().history()->index();QTest::keyClick(layout,Qt::Key_Delete);QCOMPARE(window.document().history()->index(),index+1);QVERIFY(window.document().state().placements.isEmpty());QVERIFY(window.document().state().assignments.isEmpty());QVERIFY(window.document().state().layers[0].channelTargets.isEmpty());
    window.document().history()->undo();QCOMPARE(window.document().state().placements.size(),2);QCOMPARE(window.document().state().layers[0].channelTargets,QVector<QUuid>({assignment.id}));
    window.findChild<QAction*>("workspaceHardware")->trigger();auto* hardware=window.findChild<QTreeView*>("hardwareComponents");
    const auto componentIndex=hardware->model()->index(0,0,hardware->model()->index(0,0,hardware->model()->index(0,0)));QVERIFY(componentIndex.isValid());hardware->setCurrentIndex(componentIndex);hardware->setFocus();QTest::keyClick(hardware,Qt::Key_Delete);QCOMPARE(window.document().state().placements.size(),1);window.document().history()->undo();
    window.findChild<QAction*>("workspaceLayout")->trigger();layout->setFocus();
    layout->select({});const auto noSelection=window.document().history()->index();QTest::keyClick(layout,Qt::Key_Delete);QCOMPARE(window.document().history()->index(),noSelection);
    layout->select(second);QTest::mouseClick(layout->findChild<QPushButton*>("canvasFullscreenButton"),Qt::LeftButton);QTest::keyClick(layout,Qt::Key_Delete);QCOMPARE(window.document().state().placements.size(),1);QTest::keyClick(layout,Qt::Key_Escape);
    window.document().history()->undo();window.document().history()->setClean();
}

void EditorTest::initialMaskBrushSize()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));addEffect(window,EffectKind::Circle);
    window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(2);
    auto* slider=window.findChild<QSlider*>("brushSizeSlider");QTRY_VERIFY(slider->isVisible());
    QCOMPARE(window.findChild<QDoubleSpinBox*>("brushDiameter")->value(),6.);
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());
    const auto mask=window.document().state().layers.last().mask;QVERIFY(mask.constScanLine(200)[320]<32);QCOMPARE(mask.constScanLine(200)[330],uchar(255));
    window.document().history()->setClean();
}

void EditorTest::disabledControlsLookDisabled()
{
    // Disabled controls looked active, so the owner took locked editor sections for a defect (2026-11-26).
    // Compare the brightest text pixel of an enabled and a disabled control of each kind.
    QWidget window;applyStudioStyle(&window);window.resize(420,200);
    QPushButton on("Matrix",&window),off("Matrix",&window),primaryOn("Apply",&window),primaryOff("Apply",&window);
    primaryOn.setProperty("primary",true);primaryOff.setProperty("primary",true);
    QLineEdit fieldOn("12",&window),fieldOff("12",&window);
    on.setGeometry(10,10,120,32);off.setGeometry(150,10,120,32);primaryOn.setGeometry(10,60,120,32);primaryOff.setGeometry(150,60,120,32);
    fieldOn.setGeometry(10,110,120,30);fieldOff.setGeometry(150,110,120,30);
    for(auto* control:std::initializer_list<QWidget*>{&off,&primaryOff,&fieldOff})control->setEnabled(false);
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QTest::mouseMove(&window,{410,190});QCoreApplication::processEvents();
    const auto brightest=[](QWidget& widget){
        // Inside the frame only: the enabled primary border alone could otherwise pass (CodeRabbit PR #10).
        const auto image=widget.grab().toImage();int best=0;const auto inner=image.rect().adjusted(4,4,-4,-4);
        for(int y=inner.top();y<=inner.bottom();++y)for(int x=inner.left();x<=inner.right();++x)best=std::max(best,qGray(image.pixel(x,y)));
        return best;
    };
    for(auto pair:{std::pair<QWidget*,QWidget*>{&on,&off},{&primaryOn,&primaryOff},{&fieldOn,&fieldOff}})
        QVERIFY2(brightest(*pair.first)-brightest(*pair.second)>=60,qPrintable(pair.first->metaObject()->className()));
}

void EditorTest::scrollbarAppearance()
{
    QWidget window;applyStudioStyle(&window);window.resize(240,260);
    QScrollBar horizontal(Qt::Horizontal,&window),vertical(Qt::Vertical,&window);
    horizontal.setGeometry(20,20,180,14);vertical.setGeometry(20,60,14,180);
    for(auto* bar:{&horizontal,&vertical}) {bar->setRange(0,100);bar->setPageStep(20);bar->setValue(50);}
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QTest::mouseMove(&window,{230,10});QCoreApplication::processEvents();
    for(auto* bar:{&horizontal,&vertical}) {
        QStyleOptionSlider option;option.initFrom(bar);option.orientation=bar->orientation();option.rect=bar->rect();option.minimum=0;option.maximum=100;option.sliderPosition=50;option.sliderValue=50;option.pageStep=20;
        const auto handle=bar->style()->subControlRect(QStyle::CC_ScrollBar,&option,QStyle::SC_ScrollBarSlider,bar);
        const auto image=bar->grab().toImage();const auto pixel=[&](QPoint point){return image.pixelColor((QPointF(point)*image.devicePixelRatio()).toPoint());};
        QVERIFY(!handle.isEmpty());QCOMPARE(pixel(handle.center()),QColor("#AEC6D6"));
        // Check both track regions: native page rendering must not leave a patterned or differently colored rail.
        QCOMPARE(pixel(bar->orientation()==Qt::Horizontal ? QPoint(5,7) : QPoint(7,5)),QColor("#0D1D30"));
        QCOMPARE(pixel(bar->orientation()==Qt::Horizontal ? QPoint(174,7) : QPoint(7,174)),QColor("#0D1D30"));
    }
    QVERIFY(window.grab().save(artifactDirectory()+"/scrollbar-contrast.png"));
}
void EditorTest::effectPreviewDivider()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.document().addComponent("test.strip");window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));addEffect(window,EffectKind::LinearGradient);
    auto* effects=window.findChild<LightingCanvas*>("effectsCanvas");auto* layout=window.findChild<LightingCanvas*>("layoutCanvas");
    auto* fullscreen=effects->findChild<QPushButton*>("canvasFullscreenButton");QVERIFY(!fullscreen->isVisible());fullscreen->click();QVERIFY(!window.findChild<QDialog*>("canvasFullscreen"));
    window.resize(1500,940);QCoreApplication::processEvents();QVERIFY(!fullscreen->isVisible());QVERIFY(!layout->findChild<QPushButton*>("canvasFullscreenButton")->isHidden());
    window.findChild<QAction*>("splitHardwarePreview")->setChecked(true);QCoreApplication::processEvents();
    auto* splitter=window.findChild<QSplitter*>("effectWorkspace");auto* handle=splitter->handle(1);QVERIFY(handle->isVisible());QVERIFY(handle->height()>=14);QCOMPARE(handle->cursor().shape(),Qt::SplitVCursor);QVERIFY(!handle->toolTip().isEmpty());
    const auto before=splitter->sizes();const QPoint start(handle->width()-22,handle->height()/2);
    QTest::mousePress(handle,Qt::LeftButton,Qt::NoModifier,start);QTest::mouseMove(handle,start+QPoint(0,-60));QTest::mouseRelease(handle,Qt::LeftButton,Qt::NoModifier,start+QPoint(0,-60));
    const auto after=splitter->sizes();QVERIFY(after[0]<before[0]);QVERIFY(after[1]>before[1]);
    QVERIFY(window.findChild<QWidget*>("effectTools")->isVisible());QVERIFY(window.findChild<QWidget*>("drawingOptions")->isVisible());
    // Both extremes must collapse one pane, with the divider still available to restore it.
    for(int y:{-10000,10000}) {
        const auto point=handle->rect().center();
        QTest::mousePress(handle,Qt::LeftButton,Qt::NoModifier,point);QTest::mouseMove(handle,{point.x(),y});QTest::mouseRelease(handle,Qt::LeftButton,Qt::NoModifier,{point.x(),y});
        const auto sizes=splitter->sizes();QCOMPARE(sizes[y<0 ? 0 : 1],0);QVERIFY(sizes[y<0 ? 1 : 0]>0);QVERIFY(handle->isVisible());
        const auto restore=handle->rect().center();const int delta=y<0 ? 350 : -350;
        QTest::mousePress(handle,Qt::LeftButton,Qt::NoModifier,restore);QTest::mouseMove(handle,restore+QPoint(0,delta));QTest::mouseRelease(handle,Qt::LeftButton,Qt::NoModifier,restore+QPoint(0,delta));
        QVERIFY(splitter->sizes()[0]>0);QVERIFY(splitter->sizes()[1]>0);
    }
    auto* saveAs=window.findChild<QAction*>("saveProjectAs");QVERIFY(saveAs);QVERIFY(!saveAs->icon().isNull());
    QVERIFY(saveAs->icon().pixmap(24,24).toImage()!=studioToolIcon("save").pixmap(24,24).toImage());
    splitter->setSizes({500,200});QVERIFY(window.grab().save(artifactDirectory()+"/effects-preview-divider.png"));window.document().history()->setClean();
}

void EditorTest::sharedCanvasExtent()
{
    LightingDocument document(catalog());document.addComponent("test.strip");document.addLayer(EffectKind::LinearGradient);
    LightingCanvas effects(document,LightingCanvas::Context::Effects),hardware(document,LightingCanvas::Context::Layout);
    hardware.setPreviewOnly();effects.resize(1000,700);hardware.resize(1000,700);effects.show();hardware.show();
    QVERIFY(QTest::qWaitForWindowExposed(&effects));QVERIFY(QTest::qWaitForWindowExposed(&hardware));
    QImage frame(640,400,QImage::Format_ARGB32);
    for(int y=0;y<400;++y)for(int x=0;x<640;++x)frame.setPixelColor(x,y,QColor(x*255/639,y*255/399,80));
    // Grow to the right/bottom and left/top, then shrink again. Canonical raster and project data stay intact.
    for(const auto origin:{QPointF(1200,600),QPointF(-500,-300),QPointF(100,100)}) {
        document.edit("Move hardware",[&](auto& state){state.placements[0].origin=origin;});
        effects.fitToView();hardware.fitToView();effects.setPreviewFrame(frame,1);hardware.setPreviewFrame(frame,1);
        QCoreApplication::processEvents();const auto bounds=document.layoutBounds();
        const auto top=effects.viewportPoint({0,0}),bottom=effects.viewportPoint({640,400});
        QVERIFY(std::abs((bottom.x()-top.x())/(bottom.y()-top.y())-bounds.width()/bounds.height())<.00001);
        const auto effectImage=effects.grab().toImage(),hardwareImage=hardware.grab().toImage();
        for(const auto fraction:{QPointF(.25,.25),QPointF(.7,.65)}) {
            const QPointF raster(fraction.x()*640,fraction.y()*400);
            const auto a=effects.viewportPoint(raster);
            const auto b=hardware.viewportPoint(bounds.topLeft()+QPointF(fraction.x()*bounds.width(),fraction.y()*bounds.height()));
            QVERIFY(QLineF(effects.canvasPoint(a),raster).length()<.00001);
            const auto colorA=effectImage.pixelColor((a*effectImage.devicePixelRatio()).toPoint());
            const auto colorB=hardwareImage.pixelColor((b*hardwareImage.devicePixelRatio()).toPoint());
            QVERIFY(std::abs(colorA.red()-colorB.red())<=2);QVERIFY(std::abs(colorA.green()-colorB.green())<=2);
        }
        effects.zoomBy(4);effects.grab();
        QVERIFY(effects.findChild<QScrollBar*>("canvasHorizontalScroll")->isVisible());
        QVERIFY(effects.findChild<QScrollBar*>("canvasVerticalScroll")->isVisible());
    }
}

void EditorTest::maskPlaybackAndInventory()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));addEffect(window,EffectKind::Circle);
    auto* playing=window.findChild<QPushButton*>("playPreview");playing->setChecked(true);
    window.findChild<QPushButton*>("fillTool")->click();
    window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(2);
    QVERIFY(playing->isChecked());auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");QCOMPARE(canvas->tool(),LightingCanvas::Tool::Pencil);
    const auto time=window.previewSeconds();QTRY_VERIFY(window.previewSeconds()>time);
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());
    QVERIFY(window.document().state().layers.last().mask.constScanLine(200)[320]<32);QVERIFY(playing->isChecked());
    window.document().history()->undo();QCOMPARE(window.document().state().layers.last().mask.constScanLine(200)[320],uchar(255));
    auto c=catalog().first();c.id="test.x700";c.name="X700 Black";c.manufacturer="Example";
    auto white=c;white.id="test.x700.white";white.name="X700 White";
    QCOMPARE(hardwareName(c),QString("Example X700"));QCOMPARE(hardwareName(c),hardwareName(white));
    ComponentCatalog products{{c.id,c},{white.id,white}};
    HardwarePicker picker(products,{},{});auto* list=picker.findChild<QListWidget*>("hardwareProducts");QVERIFY(list);
    int variants=0,imported=0;for(int i=0;i<list->count();++i) {auto* item=list->item(i);if(item->text()=="Example X700")++variants;if(item->data(Qt::UserRole).toString().startsWith("hardware."))++imported;}
    QCOMPARE(variants,1);qInfo("Installed SignalRGB definitions visible after filtering/deduplication: %d",imported);
    // Same model name with different wiring must remain a separate choice.
    white.mapping={0,1,2};products[white.id]=white;HardwarePicker different(products,{},{});
    variants=0;for(auto* item:different.findChild<QListWidget*>("hardwareProducts")->findItems("Example X700",Qt::MatchExactly))++variants;
    QCOMPARE(variants,2);window.document().history()->setClean();
}

void EditorTest::stableMinimapAnchor()
{
    LightingDocument document(catalog());document.addLayer(EffectKind::StaticColor);
    LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(800,700);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    const int gutter=canvas.style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    const QPoint anchor(canvas.width()-16-gutter-188,canvas.height()-16-gutter-122);
    for(double zoom:{1.2,2.0,.5}) {
        canvas.zoomBy(zoom);const auto image=canvas.grab().toImage();
        QVERIFY(canvas.findChild<QScrollBar*>("canvasHorizontalScroll")->isVisible());
        const auto sample=(QPointF(anchor+QPoint(30,0))*image.devicePixelRatio()).toPoint();
        bool borderAtAnchor=false;
        for(int dy=-1;dy<=1;++dy)borderAtAnchor |= image.pixelColor(sample+QPoint(0,dy))==QColor("#596981");
        QVERIFY2(borderAtAnchor,"Minimap border must stay at the anchor within one raster pixel at fractional DPI");
        QCOMPARE(canvas.findChild<QScrollBar*>("canvasVerticalScroll")->isVisible(),zoom==2.0);
    }
}

void EditorTest::detailedHardwareArtwork()
{
    auto fan=catalog().first();fan.category="Fans";fan.positions={{0,0},{3,0},{1.5,2.7},{999,999}};fan.mapping={0,1,2,3};fan.nonPhysicalSlots={3};
    const auto original=fan.toJson();const auto body=hardwareBodyBounds(fan);
    QCOMPARE(body.width(),body.height());QVERIFY(body.contains({0,0}));QVERIFY(body.contains({3,0}));QVERIFY(body.right()<10);QCOMPARE(fan.toJson(),original);
    // Devices redraws the photo every preview frame: one bounded decode, then cache hits.
    const auto photo=hardwarePreviewPhoto(fan);
    QVERIFY(!photo.isNull());QVERIFY(photo.width()*photo.height()<=512*512);
    QCOMPARE(hardwarePreviewPhoto(fan).cacheKey(),photo.cacheKey());
    // The square transparent canvas of the _fv sources is cropped, so a wide keyboard stays wide.
    auto keyboard=fan;keyboard.category="Keyboards";const auto keys=hardwarePreviewPhoto(keyboard);
    QVERIFY(!keys.isNull());QVERIFY2(keys.width()>2*keys.height(),"keyboard photo must be cropped to its visible part");
    // Strips are stitched from the photo per LED: a 30-LED strip spans its LEDs, not the photo's 11.
    auto strip=fan;strip.category="Strips";strip.positions.clear();strip.mapping.clear();strip.nonPhysicalSlots.clear();
    for(int i=0;i<30;++i){strip.positions.append({double(i),0});strip.mapping.append(i);}
    {QImage image(1000,100,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);
     {QPainter painter(&image);painter.translate(20,50);painter.scale(30,30);drawHardwareEditorArtwork(painter,strip);}
     QVERIFY(image.pixelColor(20+29*30,50).alpha()>0);QVERIFY(image.pixelColor(20+15*30,50).alpha()>0);
     QCOMPARE(image.pixelColor(20+29*30+60,50).alpha(),0);QVERIFY(image.save(artifactDirectory()+"/editor-photo-strip.png"));}
    // Cables: photo spans the whole body, connectors included.
    auto cable=strip;cable.category="Cables";QVERIFY(!hardwarePreviewPhoto(cable).isNull());
    {const auto body=hardwareBodyBounds(cable);QImage image(1000,100,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);
     {QPainter painter(&image);painter.translate(20,50);painter.scale(30,30);drawHardwareEditorArtwork(painter,cable);}
     for(const double x:{body.left()+.05,body.center().x(),body.right()-.05})
     {int alpha=0;for(int y=0;y<100;++y)alpha=qMax(alpha,image.pixelColor(int(20+x*30),y).alpha());
         QVERIFY2(alpha>0,"cable photo must cover connectors and sleeve");}
     QVERIFY(image.save(artifactDirectory()+"/editor-photo-cable.png"));}
    QSet<QByteArray> images;
    for(const auto& category:QStringList{"Strips","RAM","Graphics cards","Keyboards","Mice","Pumps","AiO","Motherboards","Other"}) {
        QImage image(240,180,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);
        {QPainter painter(&image);drawHardwareArtwork(painter,category,QRectF(10,10,220,160));}
        int pixels=0;for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x)if(image.pixelColor(x,y).alpha())++pixels;
        QVERIFY2(pixels>500,qPrintable(category));images.insert(QByteArray(reinterpret_cast<const char*>(image.constBits()),image.sizeInBytes()));
        QVERIFY(image.save(artifactDirectory()+"/hardware-"+QString(category).replace(" ","-")+".png"));
    }
    QCOMPARE(images.size(),9); // fans have no drawing of their own, only the photo
    // Presentation must never change the LED coordinates, permutation or project serialization.
    LightingDocument document({{fan.id,fan}});document.addComponent(fan.id);const auto before=document.componentPoints(document.state().placements[0]);
    LightingCanvas layout(document,LightingCanvas::Context::Layout);layout.resize(900,650);layout.show();QVERIFY(QTest::qWaitForWindowExposed(&layout));layout.grab();
    QCOMPARE(document.componentPoints(document.state().placements[0]),before);QCOMPARE(document.catalog()[fan.id].toJson(),original);
    ComponentCanvas editor; editor.resize(640,420); editor.setDraft(ComponentDraft::fromDefinition(fan)); editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor)); editor.fit(); QCoreApplication::processEvents();
    auto* scene=editor.scene();int leds=0;
    for(auto* item:scene->items())if(item->type()==QGraphicsEllipseItem::Type) {++leds;QVERIFY(!item->childItems().isEmpty());}
    QCOMPARE(leds,3);QCOMPARE(editor.draft().mapping,fan.mapping);QCOMPARE(editor.draft().positions,fan.positions);
    QVERIFY(editor.grab().save(artifactDirectory()+"/detailed-fan-led-editor.png"));document.history()->setClean();
}

void EditorTest::layoutPresentationFixes()
{
    auto glacier=catalog().first();glacier.name="Glacier One 360M25 G2 / pump";glacier.category="Pumps";
    QCOMPARE(hardwareCategory(glacier),QString("AiO"));
    QVERIFY(hardwareName(glacier).endsWith("/ AiO"));
    auto strip=catalog().first();strip.name="Very long strip model description outside the body";
    auto dense=strip;dense.id="dense.strip";dense.positions={{0,0},{.5,0},{1,0},{1.5,0},{2,0}};dense.mapping={0,1,2,3,4};
    const auto raster=[](const ComponentDefinition& c) {
        QImage image(500,100,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);
        QPainter p(&image);p.translate(40,50);p.scale(200,200);drawHardwareComponentArtwork(p,c);return image;
    };
    QVERIFY(raster(strip)!=raster(dense));
    QVERIFY(raster(strip).save(artifactDirectory()+"/strip-three-leds.png"));
    QVERIFY(raster(dense).save(artifactDirectory()+"/strip-five-leds.png"));
    LightingDocument document({{strip.id,strip}});const auto id=document.addComponent(strip.id);
    document.edit("Rotate fixture",[](auto& state){state.placements[0].origin={250,180};state.placements[0].rotation=90;});
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);canvas.resize(900,650);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(id);canvas.grab();
    const auto image=canvas.grab().toImage();
    // At 90 degrees the grip is right of the body; the same location must also accept rotation input.
    const auto frame=frameOf(canvas,document.state().placements[0],strip);
    const auto side=(canvas.viewportPoint(frame[0])+canvas.viewportPoint(frame[1]))/2;
    const auto grip=side+QPointF(24,0);
    QVERIFY(image.pixelColor((grip*image.devicePixelRatio()).toPoint()).lightnessF()>.8);
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::AltModifier,grip.toPoint());
    QTest::mouseMove(&canvas,canvas.viewportPoint({250,239}).toPoint());
    QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::AltModifier,canvas.viewportPoint({250,239}).toPoint());
    QVERIFY(std::abs(std::abs(document.state().placements[0].rotation)-180)<3);
    document.history()->undo();QCOMPARE(document.state().placements[0].rotation,90.);
    // Exercise cached names after edits/undo, including a duplicate becoming unique again.
    const auto firstName=document.componentName(document.state().placements[0]);
    document.addComponent(strip.id);QVERIFY(document.componentName(document.state().placements[0]).endsWith(" #1"));
    document.history()->undo();QCOMPARE(document.componentName(document.state().placements[0]),firstName);
    canvas.grab().save(artifactDirectory()+"/layout-rotated-grip-label.png");
    QElapsedTimer clock;clock.start();for(int i=0;i<30;++i)canvas.grab();
    qInfo("Layout 30 warm frames: %lld ms",clock.elapsed());
    document.history()->setClean();
}

void EditorTest::denseHardwareArtwork()
{
    ComponentDefinition strimer;strimer.id="fixture.strimer";strimer.name="Lian Li GPU Strimer Plus";strimer.category="Strips";
    for(int i=0;i<27;++i){strimer.positions.append({3.*i/26,0});strimer.mapping.append(i);}
    QCOMPARE(hardwareCategory(strimer),QString("Strimers"));QCOMPARE(hardwareArtworkCategory(strimer),QString("Cables"));
    auto duplicatedBrand=strimer;duplicatedBrand.manufacturer="LianLi";duplicatedBrand.name="LianLi Lian Li GPU Strimer Plus";
    QCOMPARE(hardwareName(duplicatedBrand),QString("Lian Li GPU Strimer Plus"));
    auto legacy=strimer;legacy.category="Graphics cards";QCOMPARE(hardwareCategory(legacy),QString("Strimers"));
    QVERIFY(hardwarePreviewLedRadius(strimer,{1,1})<1.);
    for(const auto scale:{QSizeF(.1,.1),QSizeF(1,1),QSizeF(5,.2)})
        QVERIFY(hardwarePreviewLedRadius(strimer,scale)*2.3<60.*scale.width()/26.);
    auto reserved=strimer;reserved.positions.append({0.000001,0});reserved.mapping.append(27);reserved.nonPhysicalSlots={27};
    QCOMPARE(hardwarePreviewLedRadius(reserved,{1,1}),hardwarePreviewLedRadius(strimer,{1,1}));
    auto duplicate=strimer;duplicate.positions.append(duplicate.positions.first());duplicate.mapping.append(27);
    QCOMPARE(hardwarePreviewLedRadius(duplicate,{1,1}),hardwarePreviewLedRadius(strimer,{1,1}));
    auto large=strimer;large.positions.clear();large.mapping.clear();
    for(int i=0;i<65535;++i){large.positions.append({i*.001,0});large.mapping.append(i);}
    QVERIFY(hardwarePreviewLedRadius(large,{1,1})<.01);
    QVector<ComponentDefinition> fixtures;
    for(const auto& category:QStringList{"Fans","Strips","Cables","RAM","Graphics cards","Keyboards","Mice","Pumps","AiO","Motherboards","Other"}) {
        auto c=strimer;c.id="fixture."+category;c.category=category;c.name=category=="Cables" ? strimer.name : category;
        if(category=="Fans" || category=="Pumps" || category=="AiO") {
            c.positions.clear();c.mapping.clear();
            for(int i=0;i<16;++i){const double a=i*6.283185307179586/16;c.positions.append({1.5+1.5*std::cos(a),1.5+1.5*std::sin(a)});c.mapping.append(i);}
        } else if(category=="Graphics cards" || category=="Motherboards" || category=="Other") {c.positions={{0,0}};c.mapping={0};}
        else if(category=="Keyboards")c=loadComponentCatalog(TEST_COMPONENT_DIR)["peripheral.vulcan"];
        else if(category=="Mice")c=loadComponentCatalog(TEST_COMPONENT_DIR)["peripheral.basilisk"];
        fixtures.append(c);
    }
    QImage sheet(1200,1200,QImage::Format_ARGB32_Premultiplied);sheet.fill(QColor("#17191f"));QPainter gallery(&sheet);
    for(int index=0;index<fixtures.size();++index) {
        const auto& c=fixtures[index];const auto original=c.toJson();const auto bounds=hardwareBodyBounds(c);
        const double radius=hardwarePreviewLedRadius(c,{1,1})/20;
        for(int i=0;i<c.positions.size();++i)for(int j=i+1;j<c.positions.size();++j) {
            if(c.nonPhysicalSlots.contains(c.mapping[i]) || c.nonPhysicalSlots.contains(c.mapping[j]))continue;
            const double distance=QLineF(c.positions[i],c.positions[j]).length();
            if(distance>0)QVERIFY2(radius*2.3<distance,qPrintable(c.name));
        }
        const double scale=std::min(340./bounds.width(),220./bounds.height());
        QImage tile(400,300,QImage::Format_ARGB32_Premultiplied);tile.fill(QColor("#17191f"));
        { QPainter p(&tile);p.setRenderHint(QPainter::Antialiasing);p.translate(200,135);p.scale(scale,scale);p.translate(-bounds.center());
          drawHardwareComponentArtwork(p,c); }
        // Enough real SVG artwork must survive the LED overlay, including the 27 tightly packed Strimer addresses.
        const auto artwork=tile;
        { QPainter p(&tile);p.setRenderHint(QPainter::Antialiasing);p.translate(200,135);p.scale(scale,scale);p.translate(-bounds.center());
          p.setBrush(Qt::yellow);p.setPen(QPen(Qt::white,radius*.2));
          for(int i=0;i<c.positions.size();++i)if(!c.nonPhysicalSlots.contains(c.mapping[i]))p.drawEllipse(c.positions[i],radius,radius); }
        int remaining=0;
        for(int y=0;y<260;++y)for(int x=0;x<400;++x)if(artwork.pixelColor(x,y)==QColor("#92a2ba") && tile.pixel(x,y)==artwork.pixel(x,y))++remaining;
        QVERIFY2(remaining>20,qPrintable(c.name));QCOMPARE(c.toJson(),original);
        {QPainter p(&tile);p.setPen(Qt::white);p.drawText(QRect(10,265,380,30),Qt::AlignCenter,hardwareName(c));}
        gallery.drawImage((index%3)*400,(index/3)*300,tile);
    }
    gallery.end();QVERIFY(sheet.save(artifactDirectory()+"/all-hardware-led-visibility.png"));
    for(const auto* file:{"strip","strip-led","cable","ram","gpu","keyboard","mouse","pump","aio","motherboard","other"}) {
        QSvgRenderer svg(QString(":/hardware/%1.svg").arg(file));QVERIFY2(svg.isValid(),file);
    }
    LightingDocument doc({{strimer.id,strimer}});const auto id=doc.addComponent(strimer.id);
    doc.edit("Center dense strip",[](auto& state){state.placements[0].origin={290,200};});
    LightingCanvas canvas(doc,LightingCanvas::Context::Layout);canvas.resize(900,600);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(id);canvas.zoomBy(2);
    const auto before=doc.componentPoints(doc.state().placements[0]);
    QVERIFY(canvas.grab().save(artifactDirectory()+"/strimer-layout-svg.png"));
    QCOMPARE(doc.componentPoints(doc.state().placements[0]),before);doc.history()->setClean();
}

void EditorTest::iceStudioChrome()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});addEffect(window,EffectKind::LinearGradient);
    window.document().addComponent("test.strip");
    window.document().edit("Ice screenshot fixture",[](auto& state){auto& source=state.layers.last();source.color=QColor("#1766B5");source.secondaryColor=QColor("#54DCEE");});
    window.resize(1440,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1);
    auto* section=window.findChild<QWidget*>("colorAnimationSection")->findChild<QToolButton*>();section->setChecked(true);
    window.findChild<QWidget*>("advancedMotion")->findChild<QToolButton*>()->setChecked(true);
    window.findChild<LightingCanvas*>("effectsCanvas")->setFocus();QCoreApplication::processEvents();
    auto* header=window.findChild<QToolBar*>("workspaceNavigation");QVERIFY(header->property("studioHeader").toBool());QVERIFY(header->height()>=56);
    QVERIFY(window.findChild<QToolBar*>("historyToolbar")->property("studioHeader").toBool());
    const auto image=section->grab().toImage();const auto pixel=[&](QPoint point){return image.pixelColor((QPointF(point)*image.devicePixelRatio()).toPoint());};
    QCOMPARE(pixel({section->width()/2,4}),QColor("#122A40"));QCOMPARE(pixel({section->width()-2,2}).alpha(),0);
    QCOMPARE(pixel({12,1}),QColor("#45DDF5"));
    const auto sheet=window.styleSheet();
    QVERIFY(sheet.contains("background: #06101E"));QVERIFY(sheet.contains("background: #0D1D30"));
    QVERIFY(sheet.contains("border-color: #45DDF5"));QVERIFY(!sheet.contains("@accent"));
    const auto headerImage=header->grab().toImage();
    bool accentRule=false;
    for(int y=headerImage.height()-4;y<headerImage.height();++y)
        for(int x=0;x<headerImage.width();++x)accentRule|=headerImage.pixelColor(x,y)==QColor("#45DDF5");
    QVERIFY2(accentRule,"Header must retain its cyan accent rule at fractional display scales");
    auto* preview=window.findChild<QToolBar*>("previewToolbar");
    window.removeToolBarBreak(preview);window.resize(2200,960);QCoreApplication::processEvents();
    QCOMPARE(preview->mapTo(&window,QPoint{}).y(),header->mapTo(&window,QPoint{}).y());
    const auto inlineImage=preview->grab().toImage();bool inlineRule=false;
    const int sampleX=qRound((preview->width()-6)*inlineImage.devicePixelRatio());
    for(int y=inlineImage.height()-4;y<inlineImage.height();++y)inlineRule|=inlineImage.pixelColor(sampleX,y)==QColor("#45DDF5");
    QVERIFY2(inlineRule,"Restored inline preview controls must continue the header accent");
    QVERIFY(window.grab().save(artifactDirectory()+"/ice-inline-header.png"));
    window.insertToolBarBreak(preview);window.resize(1440,960);QCoreApplication::processEvents();
    const auto frame=window.document().render(.37);const auto points=window.document().componentPoints(window.document().state().placements.value(0));
    applyStudioStyle(&window);QCoreApplication::processEvents();
    QCOMPARE(window.document().render(.37),frame);
    QCOMPARE(window.document().componentPoints(window.document().state().placements.value(0)),points);
    QCOMPARE(section->accessibleName(),QString("Color animation"));QCOMPARE(section->text(),QString("COLOR ANIMATION"));
    const auto revision=window.document().revision();QVERIFY(window.grab().save(artifactDirectory()+"/ice-studio-editor.png"));
    window.resize(980,760);QCoreApplication::processEvents();QVERIFY(window.grab().save(artifactDirectory()+"/ice-studio-compact.png"));
    QCOMPARE(window.document().render(.37),frame);
    QCOMPARE(window.document().revision(),revision);window.document().history()->setClean();
}

void EditorTest::colorAnimationAlignment()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});addEffect(window,EffectKind::LinearGradient);
    window.resize(1440,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1);
    window.findChild<QWidget*>("advancedMotion")->findChild<QToolButton*>()->setChecked(true);
    window.findChild<QWidget*>("colorAnimationSection")->findChild<QToolButton*>()->setChecked(true);
    QCoreApplication::processEvents();
    QVERIFY(!window.findChild<QCheckBox*>("enableColorCycle"));
    auto* rate=window.findChild<QDoubleSpinBox*>("cycleRate");auto* hue=window.findChild<QDoubleSpinBox*>("animationRate2");
    auto* reference=window.findChild<QDoubleSpinBox*>("driftX");
    QCOMPARE(rate->mapTo(&window,QPoint{}).x(),reference->mapTo(&window,QPoint{}).x());
    QCOMPARE(hue->mapTo(&window,QPoint{}).x(),reference->mapTo(&window,QPoint{}).x());
    auto* colors=window.findChild<ColorListEditor*>("colorCycle");auto* add=colors->findChild<QPushButton*>("addColorStop");
    QCOMPARE(add->mapTo(&window,QPoint{}).x(),window.findChild<QWidget*>("colorAnimationControls")->mapTo(&window,QPoint{}).x());
    auto* swatch=colors->findChild<ColorEditor*>("selectedStopColor");auto* picker=swatch->findChild<QPushButton*>();auto* hex=swatch->findChild<QLineEdit*>("rgbHex");
    QCOMPARE(picker->mapTo(&window,QPoint{}).x(),add->mapTo(&window,QPoint{}).x());
    QVERIFY(hex->mapTo(&window,QPoint{}).x()-picker->mapTo(&window,QPoint{}).x()<=picker->width()+8);
    auto* play=window.findChild<QPushButton*>("playPreview");play->setChecked(false);rate->setValue(.25);QVERIFY(play->isChecked());
    QCOMPARE(window.document().state().layers.last().cycleRate,.25);
    hue->setValue(30);rate->setValue(0);QCOMPARE(window.document().state().layers.last().cycleRate,0.);QCOMPARE(window.document().state().layers.last().hueShift,30.);
    window.document().history()->undo();QCOMPARE(window.document().state().layers.last().cycleRate,.25);
    play->setChecked(false);QVERIFY(window.windowTitle().contains("GS-06"));
    for(auto* parent=colors->parentWidget();parent;parent=parent->parentWidget())if(auto* scroll=qobject_cast<QScrollArea*>(parent)){scroll->ensureWidgetVisible(add);break;}
    QCoreApplication::processEvents();QVERIFY(window.grab().save(artifactDirectory()+"/color-animation-aligned.png"));
    bool pathShown=false;QTimer::singleShot(0,&window,[&]{if(auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())){auto* path=dialog->findChild<QLabel*>("runningExecutablePath");pathShown=path && path->text()==QCoreApplication::applicationFilePath();QVERIFY(dialog->grab().save(artifactDirectory()+"/ice-about.png"));dialog->reject();}});
    window.findChild<QAction*>("aboutLightingStudio")->trigger();QVERIFY(pathShown);window.document().history()->setClean();
}

void EditorTest::creativeWorkspaceNavigation()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});addEffect(window,EffectKind::LinearGradient);
    window.resize(1440,900);window.show();window.activateWindow();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    auto* navigator=window.findChild<QDockWidget*>("layersDock");
    auto* inspector=window.findChild<QDockWidget*>("propertiesDock");
    auto* next=window.findChild<QAction*>("focusNextPanel");auto* previous=window.findChild<QAction*>("focusPreviousPanel");
    QCOMPARE(next->shortcut(),QKeySequence(Qt::Key_F6));QCOMPARE(previous->shortcut(),QKeySequence(Qt::SHIFT|Qt::Key_F6));
    const auto revision=window.document().revision();
    auto* inspectorTabs=window.findChild<QTabWidget*>("layerInspectorTabs");inspectorTabs->setCurrentIndex(1);
    window.findChild<QWidget*>("advancedMotion")->findChild<QToolButton*>()->setChecked(true);QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/gaming-studio-motion.png"));
    inspectorTabs->setCurrentIndex(0);
    canvas->setFocus();QTRY_COMPARE(QApplication::focusWidget(),static_cast<QWidget*>(canvas));
    QTest::keyClick(canvas,Qt::Key_F6);QTRY_VERIFY(inspector->isAncestorOf(QApplication::focusWidget()));
    next->trigger();QTRY_VERIFY(navigator->isAncestorOf(QApplication::focusWidget()));
    next->trigger();QTRY_COMPARE(QApplication::focusWidget(),static_cast<QWidget*>(canvas));
    QTest::keyClick(canvas,Qt::Key_F6,Qt::ShiftModifier);QTRY_VERIFY(navigator->isAncestorOf(QApplication::focusWidget()));
    window.findChild<QAction*>("toggleInspector")->trigger();QVERIFY(!inspector->isVisible());
    canvas->setFocus();next->trigger();QTRY_VERIFY(navigator->isAncestorOf(QApplication::focusWidget()));
    QCOMPARE(window.document().revision(),revision);
    window.findChild<QAction*>("toggleInspector")->trigger();
    auto* toolsMenu=window.findChild<QMenu*>("drawingToolsMenu");QVERIFY(toolsMenu);
    QVERIFY(QMetaObject::invokeMethod(toolsMenu,"aboutToShow"));
    auto* pencil=window.findChild<QAction*>("choose_pencilTool");QVERIFY(pencil && pencil->isEnabled());pencil->trigger();
    QCOMPARE(canvas->tool(),LightingCanvas::Tool::Pencil);QVERIFY(pencil->isChecked());pencil->trigger();
    QCOMPARE(canvas->tool(),LightingCanvas::Tool::Pencil);QVERIFY(pencil->isChecked());
    auto* playback=window.findChild<QPushButton*>("playPreview");const bool running=playback->isChecked();
    window.findChild<QAction*>("togglePreviewPlayback")->trigger();QCOMPARE(playback->isChecked(),!running);
    auto* scope=window.findChild<QMenu*>("previewOutputMenu");QVERIFY(QMetaObject::invokeMethod(scope,"aboutToShow"));
    QCOMPARE(scope->actions().size(),window.findChild<QComboBox*>("previewChannel")->count());
    window.findChild<QAction*>("workspaceHardware")->trigger();QVERIFY(!next->isEnabled());QVERIFY(!previous->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(toolsMenu,"aboutToShow"));QVERIFY(!pencil->isEnabled());
    window.document().history()->setClean();
}

void EditorTest::gamingWorkspace()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.document().addComponent("test.strip");addEffect(window,EffectKind::LinearGradient);
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");auto* inspector=window.findChild<QDockWidget*>("propertiesDock");
    auto* navigator=window.findChild<QDockWidget*>("layersDock");QVERIFY(inspector->isVisible());QVERIFY(navigator->isVisible());
    auto* output=window.findChild<QLabel*>("toolbarOutputStatus");auto* play=window.findChild<QPushButton*>("playPreview");
    window.setOutputState("Running");QVERIFY(output->isVisible());QVERIFY(output->text().contains("Running"));
    auto* panels=window.findChild<QToolButton*>("workspacePanels");const auto control=panels->grab().toImage();
    const auto colorAt=[&](QPoint p){return control.pixelColor((QPointF(p)*control.devicePixelRatio()).toPoint());};
    const auto luminance=[](QColor color) {
        const auto channel=[](double value){return value<=.04045 ? value/12.92 : std::pow((value+.055)/1.055,2.4);};
        return .2126*channel(color.redF())+.7152*channel(color.greenF())+.0722*channel(color.blueF());
    };
    const auto edge=luminance(colorAt({panels->width()/2,0})),fill=luminance(colorAt({6,panels->height()/2}));
    QVERIFY((std::max(edge,fill)+.05)/(std::min(edge,fill)+.05)>=3.);
    play->setChecked(true);play->setChecked(false);QCOMPARE(output->text(),QString("Devices: Running"));
    QCOMPARE(window.findChild<QLabel*>("previewPlaybackStatus")->text(),QString("Preview: stopped"));
    window.resize(1000,720);QCoreApplication::processEvents();QVERIFY(!inspector->isVisible());QVERIFY(canvas->width()>window.width()/2);
    auto* preview=window.findChild<QToolBar*>("previewToolbar");auto* navigation=window.findChild<QToolBar*>("workspaceNavigation");
    QVERIFY(preview->geometry().top()>navigation->geometry().top());QVERIFY(output->isVisible());
    QVERIFY(window.grab().save(artifactDirectory()+"/gaming-compact.png"));
    window.findChild<QAction*>("toggleInspector")->trigger();QVERIFY(inspector->isVisible());
    window.findChild<QAction*>("workspaceHardware")->trigger();QVERIFY(!navigator->isVisible());QVERIFY(!inspector->isVisible());
    QVERIFY(window.findChild<QLabel*>("hardwareEmptyState")->isVisible());QVERIFY(output->isVisible());
    window.findChild<QAction*>("workspaceEffects")->trigger();QVERIFY(inspector->isVisible());
    window.resize(1440,900);QCoreApplication::processEvents();QVERIFY(inspector->isVisible());
    window.hide();window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QVERIFY(inspector->isVisible());
    window.findChild<QAction*>("toggleInspector")->trigger();QVERIFY(!inspector->isVisible());
    window.findChild<QAction*>("workspaceLayout")->trigger();QVERIFY(!inspector->isVisible());
    window.findChild<QAction*>("resetWorkspace")->trigger();QVERIFY(inspector->isVisible());QVERIFY(navigator->isVisible());
    window.findChild<QAction*>("toggleNavigator")->trigger();QVERIFY(!navigator->isVisible());
    window.findChild<QAction*>("toggleNavigator")->trigger();QVERIFY(navigator->isVisible());
    window.findChild<QAction*>("workspaceEffects")->trigger();
    QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/gaming-effects.png"));
    window.setOutputState("Stopped");window.findChild<QAction*>("workspaceHardware")->trigger();QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/gaming-hardware-offline.png"));
    window.document().history()->setClean();
}

void EditorTest::layerModeAndOrder()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    const auto bottom=window.document().addLayer(EffectKind::StaticColor),middle=window.document().addLayer(EffectKind::LinearGradient),top=window.document().addLayer(EffectKind::Circle);
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");tree->setCurrentItem(tree->topLevelItem(1));
    window.findChild<QPushButton*>("moveLayerUpButton")->click();
    QCOMPARE(window.document().state().layers[2].id,middle);QVERIFY(!window.findChild<QAction*>("moveLayerUp")->isEnabled());
    window.document().history()->undo();QCOMPARE(window.document().state().layers[1].id,middle);
    tree->setFocus();QTest::keyClick(tree,Qt::Key_PageDown,Qt::ControlModifier);
    QCOMPARE(window.document().state().layers[0].id,middle);window.document().history()->undo();
    QCOMPARE(window.document().state().layers[0].id,bottom);QCOMPARE(window.document().state().layers[2].id,top);
    auto* tabs=window.findChild<QTabWidget*>("layerInspectorTabs");tabs->setCurrentIndex(2);
    QVERIFY(window.findChild<QLabel*>("layerEditingContext")->text().contains("mask visibility"));
    tabs->setCurrentIndex(0);QCOMPARE(tabs->tabText(0),QString("Source"));
    QVERIFY(window.findChild<QLabel*>("layerEditingContext")->text().contains("effect source"));
    window.findChild<QAction*>("workspaceLayout")->trigger();QVERIFY(!window.findChild<QAction*>("moveLayerDown")->isEnabled());
    window.document().history()->setClean();
}

void EditorTest::fixedComponentLabels()
{
    auto c=catalog().first();c.name="A deliberately long lighting component model description";
    LightingDocument doc({{c.id,c}});const auto first=doc.addComponent(c.id),second=doc.addComponent(c.id);
    doc.edit("Adjacent fixtures",[](auto& state){state.placements[0].origin={80,80};state.placements[1].origin={110,80};});
    LightingCanvas canvas(doc,LightingCanvas::Context::Layout);canvas.resize(900,650);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    const auto camera=canvas.viewportPoint({80,80});const auto hidden=canvas.grab().toImage();
    QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({75,102}).toPoint());QVERIFY(canvas.selection().isNull());
    canvas.setShowLabels(true);const auto visible=canvas.grab().toImage();QCOMPARE(canvas.viewportPoint({80,80}),camera);QVERIFY(hidden!=visible);
    QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({75,102}).toPoint());QCOMPARE(canvas.selection(),first);
    QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({155,102}).toPoint());QCOMPARE(canvas.selection(),second);
    // A nearby housing must never push this caption down from its fixed anchor.
    doc.edit("Crowd caption",[](auto& state){state.placements[0].origin={110,100};});canvas.select({});canvas.grab();
    QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({155,102}).toPoint());QCOMPARE(canvas.selection(),second);
    const auto hoverPosition=canvas.viewportPoint(doc.componentPoints(doc.state().placements[1]).first());
    QMouseEvent hover(QEvent::MouseMove,hoverPosition,canvas.mapToGlobal(hoverPosition.toPoint()),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(&canvas,&hover);QVERIFY(canvas.toolTip().contains(c.name));
    QVERIFY(canvas.grab().save(artifactDirectory()+"/fixed-small-component-labels.png"));doc.history()->setClean();
}

void EditorTest::labelRevealControls()
{
    LightingWindow window(catalog(),[] {return QVector<ProfileCandidate>{};});window.document().addComponent("test.strip");window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");auto* eye=window.findChild<QAction*>("showComponentLabels");
    QVERIFY(eye);QVERIFY(!eye->icon().isNull());QVERIFY(!eye->isChecked());QVERIFY(!canvas->showLabels());
    const auto revision=window.document().revision();const auto camera=canvas->viewportPoint({80,80});
    canvas->setFocus();QTest::keyPress(canvas,Qt::Key_L);QVERIFY(canvas->showLabels());QVERIFY(!eye->isChecked());
    QVERIFY(!QSettings().value("editor/showComponentLabels").toBool());canvas->grab();QCOMPARE(canvas->viewportPoint({80,80}),camera);
    QKeyEvent repeat(QEvent::KeyRelease,Qt::Key_L,Qt::NoModifier,QString{},true);QApplication::sendEvent(canvas,&repeat);QVERIFY(canvas->showLabels());
    auto* inventory=window.findChild<QTreeWidget*>("layoutComponents");inventory->setFocus();QCoreApplication::processEvents();QVERIFY(canvas->showLabels());
    QTest::keyRelease(inventory,Qt::Key_L);QVERIFY(!canvas->showLabels());
    eye->setChecked(true);QVERIFY(canvas->showLabels());QVERIFY(QSettings().value("editor/showComponentLabels").toBool());
    { LightingWindow restored(catalog(),[] {return QVector<ProfileCandidate>{};});QVERIFY(restored.findChild<LightingCanvas*>("layoutCanvas")->showLabels()); }
    QTest::keyPress(canvas,Qt::Key_L);QTest::keyRelease(canvas,Qt::Key_L);QVERIFY(canvas->showLabels());eye->setChecked(false);
    QLineEdit editor(&window);canvas->setFocus();QTest::keyPress(canvas,Qt::Key_L);QVERIFY(canvas->showLabels());
    editor.show();editor.setFocus();QCoreApplication::processEvents();QVERIFY(!canvas->showLabels());QTest::keyRelease(&editor,Qt::Key_L);QTest::keyClick(&editor,Qt::Key_L);
    QCOMPARE(editor.text().toLower(),QString("l"));QVERIFY(!canvas->showLabels());editor.hide();
    canvas->setFocus();QTest::keyPress(canvas,Qt::Key_L);QVERIFY(canvas->showLabels());
    QEvent deactivate(QEvent::WindowDeactivate);QApplication::sendEvent(&window,&deactivate);QVERIFY(!canvas->showLabels());QTest::keyRelease(canvas,Qt::Key_L);
    canvas->setFocus();QTest::keyPress(canvas,Qt::Key_L);window.hide();QVERIFY(!canvas->showLabels());window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    canvas->setFocus();QTest::keyPress(canvas,Qt::Key_L);window.findChild<QAction*>("workspaceEffects")->trigger();QVERIFY(!canvas->showLabels());QVERIFY(eye->isEnabled());
    window.document().addLayer();auto* effects=window.findChild<LightingCanvas*>("effectsCanvas");QTest::keyRelease(effects,Qt::Key_L);
    window.activateWindow();effects->setFocus();QCoreApplication::processEvents();QTest::keyClick(effects,Qt::Key_I);
    QTRY_COMPARE(effects->tool(),LightingCanvas::Tool::Line);
    window.findChild<QAction*>("workspaceLayout")->trigger();QVERIFY(eye->isEnabled());
    canvas->findChild<QPushButton*>("canvasFullscreenButton")->click();auto* host=window.findChild<QDialog*>("canvasFullscreen");QVERIFY(host);QTRY_VERIFY(host->isVisible());
    host->activateWindow();QCoreApplication::processEvents();canvas->setFocus();QTest::keyPress(canvas,Qt::Key_L);QVERIFY(canvas->showLabels());
    QTest::keyRelease(host,Qt::Key_L);QVERIFY(!canvas->showLabels());host->reject();
    QCOMPARE(window.document().revision(),revision+1); // Only adding the effect changed the document.
    window.document().history()->setClean();
}

void EditorTest::hardwarePreviewProjection()
{
    auto component=catalog().first();component.positions.append({999,999});component.mapping.append(3);component.nonPhysicalSlots={3};
    LightingDocument doc({{component.id,component}});doc.addComponent("test.strip");const auto revision=doc.revision();
    LightingCanvas preview(doc,LightingCanvas::Context::Layout);preview.setPreviewOnly();preview.resize(900,260);preview.show();QVERIFY(QTest::qWaitForWindowExposed(&preview));
    QImage frame(640,400,QImage::Format_ARGB32);for(int y=0;y<400;++y)for(int x=0;x<640;++x)frame.setPixelColor(x,y,QColor(x*255/639,y*255/399,80));
    preview.setPreviewFrame(frame,0);const double full=QLineF(preview.viewportPoint({80,80}),preview.viewportPoint({120,80})).length();
    preview.fitToView();const auto image=preview.grab().toImage();
    QVERIFY(std::abs(QLineF(preview.viewportPoint({80,80}),preview.viewportPoint({120,80})).length()-full)<.001);
    for(const auto point:{QPointF(80,80),QPointF(100,80),QPointF(120,80)}) {
        const auto pixel=image.pixelColor((preview.viewportPoint(point)*image.devicePixelRatio()).toPoint());QCOMPARE(pixel,frame.pixelColor(point.toPoint()));
        QVERIFY(QLineF(preview.canvasPoint(preview.viewportPoint(point)),point).length()<.00001);
    }
    QCOMPARE(doc.revision(),revision);QVERIFY(image.save(artifactDirectory()+"/gaming-focused-hardware.png"));
    preview.fitToView();QVERIFY(std::abs(QLineF(preview.viewportPoint({80,80}),preview.viewportPoint({120,80})).length()-full)<.001);
    doc.history()->setClean();
}

void EditorTest::deviceArtworkAlignment()
{
    auto strip=catalog().first();strip.id="fixture.d30-line";strip.name="Phanteks Phantek D30-120";strip.positions.clear();strip.mapping.clear();
    for(int i=0;i<15;++i){strip.positions.append({i*4./14,0});strip.mapping.append(i);}
    QCOMPARE(hardwareCategory(strip),QString("Fans"));QCOMPARE(hardwareArtworkCategory(strip),QString("Strips"));
    QVERIFY(hardwareBodyBounds(strip).height()<.4);QVERIFY(hardwareBodyBounds(strip).width()>4);
    QCOMPARE(hardwareName(strip),QString("Phanteks D30-120"));
    auto diagonal=strip;for(auto& point:diagonal.positions)point={point.x(),point.x()};QCOMPARE(hardwareArtworkCategory(diagonal),QString("Strips"));
    auto ring=strip;ring.positions[7].ry()+=.01;QCOMPARE(hardwareArtworkCategory(ring),QString("Fans"));
    auto apex=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.SteelSeries Apex 3.1f50acf8.json");
    auto vulcan=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.Roccat Vulcan 100_120 Aimo.2b8d3549.json");
    auto mouse=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.mouse.Razer Basilisk V3.cc1b8a2c.json");
    // Legacy projects bake rotation/anisotropic scaling into positions; never rewrite them to fit an icon.
    for(auto& point:mouse.positions)point={-point.y()*1.3,point.x()*1.2};
    for(auto& point:vulcan.positions)point={point.x()*2.4-6.9,point.y()*1.85-1.15};
    ComponentCatalog components{{strip.id,strip},{apex.id,apex},{vulcan.id,vulcan},{mouse.id,mouse}};
    auto profile=channelProfile();profile.channels.clear();
    for(const auto& name:QStringList{"Strip","Vulcan","Basilisk","SteelSeriesApex3"}) {ChannelProfile channel;channel.id=name;channel.maxLeds=200;channel.direct=true;profile.channels.append(channel);}
    LightingDocument document(components,nullptr,{profile});
    const auto stripId=document.addComponent(strip.id),vulcanId=document.addComponent(vulcan.id),mouseId=document.addComponent(mouse.id),apexId=document.addComponent(apex.id);
    document.edit("Reproduce imported artwork",[&](auto& state){
        state.placements[0].origin={60,70};state.placements[0].scale={4,4};
        state.placements[1].origin={570,100};state.placements[1].rotation=.85;
        state.placements[2].origin={850,100};state.placements[2].rotation=90.88;
        state.placements[3].origin={400,290};state.placements[3].scale={3.5,3.5};
    });
    const QVector<QUuid> ids{stripId,vulcanId,mouseId,apexId};
    for(int i=0;i<ids.size();++i){ChannelAssignment assignment;assignment.profileId=profile.id;assignment.endpoint="fixture";assignment.channelId=profile.channels[i].id;assignment.software=true;assignment.placements={ids[i]};document.assignChannel(assignment);}
    document.addLayer(EffectKind::StaticColor);
    const auto before=document.state().components;QVector<QVector<QPointF>> points;for(const auto& placement:document.state().placements)points.append(document.componentPoints(placement));
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);applyStudioStyle(&canvas);canvas.resize(1400,800);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(apexId);canvas.fitToView();canvas.repaint();
    QVERIFY(canvas.grab().save(artifactDirectory()+"/device-artwork-alignment.png"));
    for(int i=0;i<points.size();++i)QCOMPARE(document.componentPoints(document.state().placements[i]),points[i]);
    for(auto it=before.begin();it!=before.end();++it)QCOMPARE(document.catalog()[it.key()].toJson(),it->toJson());
    // The visible housing's bottom-right corner must be covered by the resize handles, not outside them.
    const auto& placement=document.state().placements[3];QTransform transform;transform.translate(400,290);transform.scale(70,70);
    const auto housing=transform.mapRect(hardwareBodyBounds(apex));
    QVERIFY(housing.height()>100);const auto corner=housing.bottomRight()+QPointF(5,5);
    const auto start=canvas.viewportPoint(corner).toPoint();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,start);QTest::mouseMove(&canvas,start+QPoint(45,25));QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,start+QPoint(45,25));
    QVERIFY(document.state().placements[3].scale.width()>3.5);document.history()->undo();
    QCOMPARE(document.state().placements[3].scale,QSizeF(3.5,3.5));document.history()->setClean();
}

void EditorTest::singleZoneGpuArtwork()
{
    const auto gpu=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.graphics-card.Gigabyte RTX 5080 AERO OC (logo).0e199a50.json");
    QCOMPARE(hardwareCategory(gpu),QString("Graphics cards"));const auto bounds=hardwareBodyBounds(gpu);
    QVERIFY(bounds.width()>=6);QVERIFY(bounds.height()>=2.8);QCOMPARE(bounds.center(),QPointF(0,0));
    LightingDocument document({{gpu.id,gpu}});document.addComponent(gpu.id);
    const auto before=document.componentPoints(document.state().placements[0]);
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);applyStudioStyle(&canvas);canvas.resize(900,650);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();
    const auto image=canvas.grab().toImage();int outlines=0;
    const auto center=canvas.viewportPoint({80,80});
    for(int y=qRound(center.y()-30);y<qRound(center.y()+30);++y)for(int x=qRound(center.x()-65);x<qRound(center.x()+65);++x) {
        const auto color=image.pixelColor((QPointF(x,y)*image.devicePixelRatio()).toPoint());
        // Owner 2026-11-29: Layout shows the GPU photo (colored fans) instead of the grey SVG outline; muted since
        // 2026-11-30 (40 % brightness, 1/5 of the saturation).
        if(color.hsvSaturation()>20 && color.value()>60)++outlines;
    }
    QVERIFY2(outlines>100,qPrintable(QString::number(outlines)));QCOMPARE(document.componentPoints(document.state().placements[0]),before);
    QVERIFY(canvas.grab().save(artifactDirectory()+"/single-zone-aero.png"));document.history()->setClean();
}

void EditorTest::modelLabelsAndFullsizeKeyboard()
{
    auto vulcan=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.Roccat Vulcan 100_120 Aimo.2b8d3549.json");
    auto apex=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.SteelSeries Apex 3.1f50acf8.json");
    auto other=vulcan;other.id="custom.vulcan";other.name="Roccat Vulcan 100/120 AIMO #9";
    LightingDocument document({{vulcan.id,vulcan},{apex.id,apex},{other.id,other}});
    const auto first=document.addComponent(vulcan.id);QCOMPARE(document.componentName(document.state().placements[0]),QString("Roccat Vulcan 100/120 AIMO"));
    document.addComponent(apex.id);QCOMPARE(document.componentName(document.state().placements[1]),QString("SteelSeries Apex 3"));
    document.addComponent(other.id);QCOMPARE(document.componentName(document.state().placements[0]),QString("Roccat Vulcan 100/120 AIMO #1"));QCOMPARE(document.componentName(document.state().placements[2]),QString("Roccat Vulcan 100/120 AIMO #2"));
    document.history()->undo();QCOMPARE(document.componentName(document.state().placements[0]),QString("Roccat Vulcan 100/120 AIMO"));
    for(const auto& placement:document.state().placements)QCOMPARE(placement.rotation,0.);
    const auto picture=[](const ComponentDefinition& component){
        QImage image(810,270,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);
        QPainter painter(&image);const auto bounds=hardwareBodyBounds(component);
        painter.scale(810/bounds.width(),270/bounds.height());painter.translate(-bounds.topLeft());
        drawHardwareComponentArtwork(painter,component);return image;
    };
    const auto a=picture(vulcan),b=picture(apex);int difference=0;
    for(int y=0;y<a.height();++y)for(int x=0;x<a.width();++x)if(a.pixel(x,y)!=b.pixel(x,y))++difference;
    QVERIFY2(difference<100,"Fullsize models must render the same keyboard artwork after normalizing size");
    document.edit("Separate keyboards",[](auto& state){state.placements[0].origin={80,100};state.placements[0].scale={3,3};state.placements[1].origin={80,270};state.placements[1].scale={3,3};});
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);applyStudioStyle(&canvas);canvas.resize(1200,800);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.select(first);canvas.setShowLabels(true);
    QVERIFY(canvas.grab().save(artifactDirectory()+"/fullsize-model-labels.png"));document.history()->setClean();
}

void EditorTest::dedicatedDeviceIsNotAChain()
{
    const auto apex=loadComponentDefinition(QString(TEST_COMPONENT_DIR)+"/hardware.keyboard.SteelSeries Apex 3.1f50acf8.json");
    const auto profile=DeviceProfile::load(QString(TEST_COMPONENT_DIR)+"/../profiles/apex3-161a.json");
    ProfileCandidate candidate;candidate.profileId=profile.id;candidate.device.path="fixture://apex";
    LightingWindow window({{apex.id,apex}},[candidate]{return QVector<ProfileCandidate>{candidate};},nullptr,{profile});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* tree=window.findChild<QTreeWidget*>("layoutComponents");QTRY_COMPARE(tree->topLevelItemCount(),1);
    auto* device=tree->topLevelItem(0);QCOMPARE(device->childCount(),0);QCOMPARE(device->text(0),QString("SteelSeries Apex 3"));
    QCOMPARE(window.document().state().assignments.size(),1);QCOMPARE(window.document().state().placements.size(),1);
    QCOMPARE(device->data(0,Qt::UserRole).toUuid(),window.document().state().placements[0].id);
    QCOMPARE(window.document().state().placements[0].rotation,0.);
    QTest::mouseClick(tree->viewport(),Qt::LeftButton,Qt::NoModifier,tree->visualItemRect(device).center());QTRY_COMPARE(window.findChild<LightingCanvas*>("layoutCanvas")->selection(),window.document().state().placements[0].id);
    bool rotation=false,oldName=false;for(auto* label:window.findChildren<QLabel*>()){rotation|=label->text()=="Rotation";oldName|=label->text()=="Rotation deg";}
    QVERIFY(rotation);QVERIFY(!oldName);
    auto* settings=window.findChild<QPushButton*>("headerSettings");QCOMPARE(settings->text(),QString("Connector settings..."));
    bool seen=false,appendVisible=true,removeEnabled=true;QTimer::singleShot(0,[&] {
        if(auto* dialog=dynamic_cast<ChannelEditor*>(QApplication::activeModalWidget())) {
            seen=true;appendVisible=dialog->findChild<QPushButton*>("appendInstance")->isVisible();
            removeEnabled=dialog->findChild<QPushButton*>("removeInstance")->isEnabled();dialog->reject();
        }
    });
    settings->click();QVERIFY(seen);QVERIFY(!appendVisible);QVERIFY(!removeEnabled);window.document().history()->setClean();
}

void EditorTest::fixedDeviceSettings_data()
{
    QTest::addColumn<QString>("profileFile");QTest::addColumn<QString>("channelId");
    QTest::newRow("keyboard")<<QString("apex3-161a.json")<<QString("SteelSeriesApex3");
    QTest::newRow("mouse")<<QString("basilisk-0099.json")<<QString("RazerBasiliskV3");
    QTest::newRow("ram")<<QString("xpg-ram-71.json")<<QString("XpgRam1");
    QTest::newRow("gpu")<<QString("gigabyte-aero-5080.json")<<QString("GigabyteAero5080");
    QTest::newRow("integrated-zone")<<QString("msi-mpg-b850-edge-ti-wifi.json")<<QString("IOShield");
}
void EditorTest::savedLayoutKeepsLogoRightAndEffectAspect()
{
    // Owner report 2026-11-14: a restored window layout kept the logo on the left.
    QTemporaryDir dir;QSettings settings(dir.filePath("saved.ini"),QSettings::IniFormat);
    const auto logoAtRight=[](LightingWindow& window) {
        auto* logo=window.findChild<QLabel*>("studioBrand");auto* row=window.findChild<QToolBar*>("workspaceNavigation");
        return logo->isVisible() && logo->mapTo(row,QPoint(logo->width(),0)).x()>row->width()-80;
    };
    {
        LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
        AppSession session(window,settings,dir.filePath("recovery.json"));session.restore([]{return false;});
        window.resize(1440,900);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QTRY_VERIFY(logoAtRight(window));
        settings.setValue("window/state",window.saveState(6));settings.setValue("window/geometry",window.saveGeometry());settings.sync();
    }
    LightingWindow restored(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false);
    AppSession session(restored,settings,dir.filePath("recovery.json"));session.restore([]{return false;});
    restored.show();QVERIFY(QTest::qWaitForWindowExposed(&restored));QTRY_VERIFY(logoAtRight(restored));
    // The effect area keeps the 640:400 aspect and covers every housing, however components are placed.
    LightingDocument document(catalog());const auto far=document.addComponent("test.strip");
    document.edit("Far",[&](LightingState& state){for(auto& placement:state.placements)if(placement.id==far){placement.origin={1500,90};placement.scale={4,4};}});
    const auto bounds=document.layoutBounds();QVERIFY(qAbs(bounds.width()/bounds.height()-1.6)<1e-9);
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);
    for(const auto& placement:document.state().placements) for(const auto& point:document.componentPoints(placement)) QVERIFY(bounds.contains(point));
    restored.document().history()->setClean();
}

void EditorTest::sliderWheelStepsOneUnit()
{
    // Owner report 2026-11-14: one wheel notch on a slider jumped 3-4 units.
    auto* field=new ParameterSpinBox;field->setRange(-500,500);field->setValue(10);auto* row=sliderField(field);row->show(); // row owns field
    auto& value=*field;
    auto* slider=row->findChild<QSlider*>();QVERIFY(slider);
    const auto wheel=[slider](int delta) {
        QWheelEvent event(QPointF(5,5),slider->mapToGlobal(QPointF(5,5)),QPoint(),QPoint(0,delta),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(slider,&event);
    };
    wheel(120);QCOMPARE(value.value(),11.);wheel(-120);wheel(-120);QCOMPARE(value.value(),9.);
    wheel(60);QCOMPARE(value.value(),9.);wheel(60);QCOMPARE(value.value(),10.); // High-resolution wheels accumulate.
    delete row;
}

void EditorTest::outputLedCount()
{
    // The header summary counts output positions, so shared outputs are not counted twice.
    ComponentDefinition fan; fan.id="test.fan"; fan.name="Test fan"; fan.category="Fans";
    for(int i=0;i<6;++i){const double angle=i*3.14159265358979/3;fan.positions.append({1.27*std::sin(angle),-1.27*std::cos(angle)});fan.mapping.append(i);}
    DeviceProfile profile=channelProfile(); profile.channels[0].maxLeds=120;
    LightingDocument document({{fan.id,fan}},nullptr,{profile});
    QVector<QUuid> fans; for(int i=0;i<3;++i) fans.append(document.addComponent(fan.id));
    ChannelAssignment assignment; assignment.endpoint="fake://one"; assignment.profileId=profile.id; assignment.channelId="Direct";
    assignment.software=true; assignment.placements=fans;
    QCOMPARE(document.outputLedsUsed(assignment),18);
    for(const auto& id:fans) assignment.starts.insert(id,1);
    QCOMPARE(document.outputLedsUsed(assignment),6);
}

void EditorTest::componentLibraryMigration()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const auto library=folder.filePath("components");
    auto builtins=catalog();
    auto custom=builtins.first();
    custom.id="custom.strip";
    custom.name="Strip";
    LightingDocument editor(builtins,nullptr,{},library);
    QCOMPARE(editor.registerComponent(custom),custom.id);

    LightingDocument legacy(builtins);
    const auto original=custom;
    custom.positions[1]={4,2};
    legacy.defineComponent(custom);
    const auto id=legacy.addComponent(custom.id);
    QFile old(folder.filePath("legacy.lighting.json"));
    legacy.save(old.fileName());
    QVERIFY(old.open(QIODevice::ReadOnly));
    const auto bytes=old.readAll();
    old.close();
    editor.load(old.fileName());
    const auto variant=editor.state().placements.first().componentId;
    QVERIFY(variant!=original.id);
    QCOMPARE(editor.catalog().value(variant).positions,custom.positions);
    QCOMPARE(editor.customComponents().value(original.id).positions,original.positions);
    editor.load(old.fileName());
    QCOMPARE(editor.state().placements.first().componentId,variant);
    QCOMPARE(editor.customComponents().size(),2);
    QVERIFY(old.open(QIODevice::ReadOnly));
    QCOMPARE(old.readAll(),bytes);

    QFile saved(folder.filePath("references.lighting.json"));
    editor.save(saved.fileName());
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const auto project=QJsonDocument::fromJson(saved.readAll()).object();
    QCOMPARE(project.value("schemaVersion").toInt(),25);
    QVERIFY(!project.contains("components"));
    QCOMPARE(project.value("placements").toArray().first().toObject().value("componentId").toString(),variant);
    LightingDocument reopened(builtins,nullptr,{},library);
    reopened.load(saved.fileName());
    QCOMPARE(reopened.state().placements.first().id,id);
    QCOMPARE(reopened.catalog().value(variant).positions,custom.positions);
    LightingDocument missing(builtins);
    try { missing.load(saved.fileName()); QFAIL("Missing component accepted"); }
    catch (const MissingComponents& error) { QCOMPARE(error.ids,QStringList{variant}); }
    QVERIFY(missing.state().placements.isEmpty());
}

void EditorTest::connectorEditsAndChase()
{
    auto profile=channelProfile();
    profile.channels[0].maxLeds=9;
    auto other=profile.channels[0];
    other.id="Other";
    profile.channels.append(other);
    LightingDocument doc(catalog(),nullptr,{profile});
    const auto instance=doc.addComponent("test.strip");
    ChannelAssignment a;
    a.profileId=profile.id;
    a.channelId=profile.channels[0].id;
    a.endpoint="fake";
    a.software=true;
    a.placements={instance};
    doc.assignChannel(a);
    const auto copy=doc.duplicateComponent(instance);
    const auto third=doc.duplicateComponent(instance);
    QVERIFY(copy!=instance);
    QCOMPARE(doc.availableAddresses(doc.state().assignments.first()),0);
    QVERIFY_EXCEPTION_THROWN(doc.duplicateComponent(instance),std::invalid_argument);
    QCOMPARE(doc.state().placements.size(),3);
    auto b=a;
    b.id=QUuid::createUuid();
    b.channelId=other.id;
    b.placements.clear();
    doc.moveComponent(copy,b);
    QCOMPARE(doc.state().assignments.last().placements,QVector<QUuid>{copy});
    doc.history()->undo();
    QCOMPARE(doc.state().assignments.size(),1);
    QCOMPARE(doc.state().assignments.first().placements.size(),3);
    doc.removeComponents({third});
    QCOMPARE(doc.state().placements.size(),2);
    doc.history()->undo();
    QCOMPARE(doc.state().placements.size(),3);

    doc.addLayer(EffectKind::StaticColor);
    doc.addLayer(EffectKind::Chase);
    doc.edit("Configure chase",[](auto& state) {
        state.layers[0].color=Qt::blue;
        auto& chase=state.layers[1];
        chase.color=Qt::red;
        chase.chaseSpeed=1;
        chase.chaseLength=1;
    });
    auto frame=doc.render(1.0);
    auto colors=doc.sampleChannels(frame,1.0).value(a.id);
    QCOMPARE(colors.size(),9);
    for (int i=0;i<colors.size();++i) QCOMPARE(colors[i],QColor(i==1 ? Qt::red : Qt::blue));
    doc.edit("Reverse chase",[](auto& state){state.layers.last().chaseReverse=1;});
    frame=doc.render(1.0);
    colors=doc.sampleChannels(frame,1.0).value(a.id);
    for (int i=0;i<colors.size();++i) QCOMPARE(colors[i],QColor(i==7 ? Qt::red : Qt::blue));
    // Owner decision 2026-11-29 (CodeRabbit PR #10): intensity, hue rotation and the palette loop act on Chase too.
    doc.edit("Pulse chase",[](auto& state){state.layers.last().pulse=1;});
    frame=doc.render(1.5); colors=doc.sampleChannels(frame,1.5).value(a.id);
    for (int i=0;i<colors.size();++i) QCOMPARE(colors[i],QColor(Qt::blue)); // the pulse is at its minimum
    doc.edit("Rotate chase",[](auto& state){state.layers.last().pulse=0;state.layers.last().hueShift=120;});
    frame=doc.render(1.0); colors=doc.sampleChannels(frame,1.0).value(a.id);
    QCOMPARE(colors[7],QColor(Qt::green));
    doc.edit("Loop chase",[](auto& state){auto& chase=state.layers.last();chase.hueShift=0;chase.colorCycle={Qt::yellow,Qt::yellow};chase.cycleRate=1;});
    frame=doc.render(1.0); colors=doc.sampleChannels(frame,1.0).value(a.id);
    QCOMPARE(colors[7],QColor(Qt::yellow));
    doc.edit("Plain chase",[](auto& state){state.layers.last().cycleRate=0;});
    // CodeRabbit PR #10: a Chase that cannot be seen must not recompose every channel. The given frame is then used as is.
    {QImage green(LightingDocument::canvasSize(),QImage::Format_ARGB32_Premultiplied);green.fill(Qt::green);
     const auto plain=[&]{return doc.sampleChannels(green,1.0).value(a.id)==QVector<QColor>(9,QColor(Qt::green));};
     QVERIFY(!plain());
     doc.edit("Transparent chase",[](auto& state){state.layers.last().transparency=100;});QVERIFY(plain());
     doc.edit("Other channel",[](auto& state){state.layers.last().transparency=0;state.layers.last().allChannels=false;});
     QCOMPARE(doc.sampleChannels(green,1.0).value(a.id),QVector<QColor>(9,QColor(Qt::blue)));
     const auto group=doc.addEmptyLayer();
     doc.edit("Hidden group",[&](auto& state){for(auto& item:state.layers){if(item.effect==EffectKind::Chase){item.allChannels=true;item.parentId=group;}if(item.id==group)item.visible=false;}});QVERIFY(plain());
     for(int i=0;i<4;++i)doc.history()->undo();}
    frame=doc.render(1.0);
    doc.setIdentifyPlacement(copy);
    colors=doc.sampleChannels(frame,1.0).value(a.id);
    for (int i=0;i<colors.size();++i) QCOMPARE(colors[i],QColor(i>=3 && i<=5 ? Qt::white : i==7 ? Qt::red : Qt::blue));
}

void EditorTest::customEffectRoundTrip()
{
    LightingDocument document(catalog());
    const auto group=document.addEmptyLayer();
    const auto child=document.addLayer(EffectKind::Chase,group);
    document.edit("Customize",[](auto& state) {
        auto& layer=state.layers.last();
        layer.blend=LayerBlend::Screen;
        layer.chaseSpeed=7;
        layer.mask.fill(113);
    });
    QTemporaryDir folder;
    const auto path=folder.filePath("preset.effect.json");
    document.saveCustomEffect(group,path);
    LightingDocument destination(catalog());
    const auto inserted=destination.insertCustomEffect(path);
    QVERIFY(inserted!=group);
    QCOMPARE(destination.state().layers.size(),2);
    const auto& layer=destination.state().layers.last();
    QVERIFY(layer.id!=child);
    QCOMPARE(layer.parentId,inserted);
    QCOMPARE(layer.effect,EffectKind::Chase);
    QCOMPARE(layer.chaseSpeed,7.0);
    QCOMPARE(layer.blend,LayerBlend::Screen);
    QCOMPARE(layer.mask.constScanLine(0)[0],uchar(113));
    destination.edit("Paint inserted mask",[](auto& state){state.layers.last().mask.fill(0);});
    QCOMPARE(document.state().layers.last().mask.constScanLine(0)[0],uchar(113));
}

void EditorTest::phanteksSharedAddresses()
{
    auto profile=channelProfile();
    profile.channels[0].maxLeds=30;
    const QVariantMap identity{{"profileId",profile.id},{"channelId",profile.channels[0].id},{"path","fake"}};
    HardwarePicker picker(shippedCatalog(),{{"Direct",identity,30,0}},identity);
    picker.findChild<QLineEdit*>("hardwareSearch")->setText("Phanteks M25");
    const auto fan=picker.component();
    QCOMPARE(fan.positions.size(),12);
    QCOMPARE(fan.addresses(),6);
    QCOMPARE(fan.mapping,QVector<int>({0,0,1,1,2,2,3,3,4,4,5,5}));
    QVERIFY(fan.positions[0].y()>fan.positions[2].y());
    QVERIFY(fan.positions[0].y()>fan.positions[10].y());
    QVERIFY(fan.positions[0].x()>fan.positions[1].x());
    QCOMPARE(ComponentDefinition::fromJson(fan.toJson()).mapping,fan.mapping);

    auto parts=catalog();
    parts.insert(fan.id,fan);
    auto strip=parts.value("test.strip");
    strip.id="test.strip.eight";
    strip.positions.clear();
    strip.mapping.clear();
    for (int i=0;i<8;++i) { strip.positions.append(QPointF(i,0)); strip.mapping.append(i); }
    parts.insert(strip.id,strip);
    LightingDocument doc(parts,nullptr,{profile});
    ChannelAssignment chain;
    chain.profileId=profile.id;
    chain.channelId=profile.channels[0].id;
    chain.endpoint="fake";
    chain.software=true;
    for (int i=0;i<4;++i) chain.placements.append(doc.addComponent(fan.id));
    chain.placements.append(doc.addComponent(strip.id));
    for (const auto& id : chain.placements) chain.starts[id]=1;
    doc.assignChannel(chain);
    QCOMPARE(doc.outputLedsUsed(chain),8);
    QImage frame(LightingDocument::canvasSize(),QImage::Format_ARGB32_Premultiplied);
    frame.fill(Qt::black);
    const auto bounds=doc.layoutBounds();
    const auto pointToRaster=[bounds](QPointF point) {
        return QPoint(int((point.x()-bounds.left())/bounds.width()*640),int((point.y()-bounds.top())/bounds.height()*400));
    };
    const auto fanPoints=doc.componentPoints(doc.state().placements.first());
    for (int i=0;i<6;++i) frame.setPixelColor(pointToRaster(fanPoints[2*i]),QColor(240-20*i,40,80));
    const auto stripPoints=doc.componentPoints(doc.state().placements.last());
    frame.setPixelColor(pointToRaster(stripPoints[6]),Qt::green);
    frame.setPixelColor(pointToRaster(stripPoints[7]),Qt::cyan);
    const auto colors=doc.previewComponentColors(frame);
    const auto first=colors.value(chain.placements.first());
    for (int i=0;i<6;++i) QCOMPARE(first[i],QColor(240-20*i,40,80));
    for (int i=0;i<4;++i) QCOMPARE(colors.value(chain.placements[i]),first);
    const auto stripColors=colors.value(chain.placements.last());
    QCOMPARE(stripColors.mid(0,6),first);
    QCOMPARE(stripColors[6],QColor(Qt::green));
    QCOMPARE(stripColors[7],QColor(Qt::cyan));
}

void EditorTest::offlineDevicesWorkflow()
{
    QTemporaryDir folder;
    auto profile=channelProfile();
    LightingWindow window(catalog(),[]{ return QVector<ProfileCandidate>{}; },nullptr,{profile},false,
        folder.filePath("components"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* devices=window.findChild<QTreeView*>("hardwareComponents");
    QVERIFY(devices->isVisible());
    auto* offline=window.findChild<QComboBox*>("offlineController");
    offline->setFocus();
    QTest::keyClick(offline,Qt::Key_Down);
    QCOMPARE(offline->currentData().toString(),profile.id);
    auto* add=window.findChild<QPushButton*>("addHeaderComponents");
    QVERIFY(add->isEnabled());
    bool picked=false;
    QTimer::singleShot(0,&window,[&] {
        auto* picker=dynamic_cast<HardwarePicker*>(QApplication::activeModalWidget());
        if (!picker) { rejectModal(); return; }
        auto* search=picker->findChild<QLineEdit*>("hardwareSearch");
        search->setFocus();
        QTest::keyClicks(search,"test strip");
        auto* quantity=picker->findChild<QSpinBox*>("hardwareQuantity");
        quantity->setFocus();
        QTest::keyClick(quantity,Qt::Key_Up);
        auto* confirm=picker->findChild<QPushButton*>("confirmAddHardware");
        if (confirm->isEnabled()) { picked=true; QTest::mouseClick(confirm,Qt::LeftButton); }
        else picker->reject();
    });
    QTest::mouseClick(add,Qt::LeftButton);
    QVERIFY(picked);
    QCOMPARE(window.document().state().placements.size(),2);
    const auto assignment=window.document().state().assignments.first();
    QVERIFY(assignment.endpoint.startsWith("offline:"));
    const auto id=assignment.placements.first();
    window.findChild<QAction*>("workspaceLayout")->trigger();
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas");
    canvas->select(id);
    QCoreApplication::processEvents();
    const auto before=window.document().state().placements.first().origin;
    const auto point=canvas->viewportPoint(before+QPointF(20,0)).toPoint();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,point);
    QTest::mouseMove(canvas,point+QPoint(30,15));
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,point+QPoint(30,15));
    QVERIFY(window.document().state().placements.first().origin!=before);
    const auto opensWiring=[&window](const char* actionName) {
        QTest::mouseClick(window.findChild<QPushButton*>(actionName),Qt::LeftButton);
        auto* page=window.findChild<ComponentEditorPage*>("componentEditorPage");
        const bool available=page && window.findChild<QStackedWidget*>("applicationPages")->currentWidget()==page
            && page->findChild<QToolButton*>("componentToolWire")->isEnabled();
        if (page) page->findChild<QPushButton*>("componentBack")->click();
        return available;
    };
    canvas->select(id);
    QVERIFY(opensWiring("editLayoutLeds"));
    window.findChild<QAction*>("workspaceHardware")->trigger();
    canvas->select(id);
    const auto actionRows=[&window] {
        QVector<int> rows;
        for(const auto* name:{"identifyDeviceComponent","removeHardwareComponent","headerSettings"})
            rows.append(window.findChild<QAbstractButton*>(name)->mapToGlobal(QPoint()).y());
        return rows;
    };
    QCoreApplication::processEvents();
    const auto componentRows=actionRows();
    canvas->select(assignment.id);
    QCoreApplication::processEvents();
    QCOMPARE(actionRows(),componentRows);
    canvas->select(id);
    auto* wiring=window.findChild<QPushButton*>("headerSettings");
    QVERIFY(wiring->isEnabled());
    bool changedOrder=false;
    int chainRows=-1, selectedRow=-1;
    QTimer::singleShot(0,&window,[&] {
        auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) { rejectModal(); return; }
        auto* chain=dialog->findChild<QListWidget*>("channelChain");
        auto* up=dialog->findChild<QPushButton*>("instanceUp");
        if (!chain || !up) { dialog->reject(); return; }
        chainRows=chain->count();
        if (chainRows!=2) { dialog->reject(); return; }
        chain->setFocus();
        QTest::keyClick(chain,Qt::Key_Down);
        selectedRow=chain->currentRow();
        up->setFocus();
        QTest::keyClick(up,Qt::Key_Space);
        changedOrder=chain->item(0)->data(Qt::UserRole).toUuid()==assignment.placements.last();
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    QTest::mouseClick(wiring,Qt::LeftButton);
    QVERIFY2(changedOrder,qPrintable(QString("Wiring rows: %1, selected row after Down: %2").arg(chainRows).arg(selectedRow)));
    QCOMPARE(window.document().state().assignments.first().placements.last(),id);
    QVERIFY(window.grab().save(artifactDirectory()+"/redesign-devices.png"));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QAction*>("create_chase")->trigger();
    auto* inspector=window.findChild<QTabWidget*>("layerInspectorTabs");
    inspector->setCurrentIndex(2);
    QTest::mouseClick(window.findChild<QPushButton*>("maskHideBrush"),Qt::LeftButton);
    auto* effects=window.findChild<LightingCanvas*>("effectsCanvas");
    const auto brush=effects->viewportPoint({320,200}).toPoint();
    QTest::mouseClick(effects,Qt::LeftButton,Qt::NoModifier,brush);
    QVERIFY(window.document().state().layers.last().mask.constScanLine(200)[320]<255);
    const auto brushFields=inspector->widget(2)->findChildren<QDoubleSpinBox*>();
    const auto* brushHint=window.findChild<QLabel*>("maskBrushSummary");
    QCOMPARE(brushFields.size(),3);
    const auto spacingIsValid=[&] {
        int previousBottom=-1;
        for (auto* field:brushFields) {
            const QRect bounds(field->mapTo(inspector,QPoint()),field->size());
            if (bounds.top()<=previousBottom) return false;
            previousBottom=bounds.bottom();
        }
        return brushHint->mapTo(inspector,QPoint()).y()>previousBottom;
    };
    QTRY_VERIFY_WITH_TIMEOUT(spacingIsValid(),1000); // Scroll area layout requests are queued after switching tabs.
    QVERIFY(window.grab().save(artifactDirectory()+"/redesign-mask.png"));
    inspector->setCurrentIndex(0);
    const auto path=folder.filePath("Custom effects/offline.effect.json");
    const auto useNative=!QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    const auto restore=qScopeGuard([useNative] { QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs,!useNative); });
    QTimer::singleShot(0,&window,[&] {
        auto* dialog=qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (!dialog) { rejectModal(); return; }
        dialog->selectFile(path);
        auto* buttons=dialog->findChild<QDialogButtonBox*>();
        for (auto* button:buttons->buttons()) if (buttons->buttonRole(button)==QDialogButtonBox::AcceptRole) {
            QTest::mouseClick(button,Qt::LeftButton);
            // Bounded fallback if Accept leaves the dialog open; the timer dies with the dialog.
            QTimer::singleShot(2000,dialog,[dialog] { if (dialog->isVisible()) dialog->reject(); });
            return;
        }
        dialog->reject();
    });
    // A failed write opens a message box the dialog's own timer cannot reach: close whatever is open, so the click
    // returns and the assertion below names the failure (CodeRabbit PR #10).
    QTimer watchdog; watchdog.setInterval(10000); connect(&watchdog,&QTimer::timeout,&watchdog,[]{rejectModal();}); watchdog.start();
    QTest::mouseClick(window.findChild<QPushButton*>("saveCustomEffect"),Qt::LeftButton); watchdog.stop();
    QVERIFY(QFileInfo::exists(path));
}

void EditorTest::identifyFlash()
{
    // Identify lights one placement's outputs; shared outputs light with it. Document-level only, no hardware.
    ComponentDefinition fan; fan.id="test.fan"; fan.name="Test fan"; fan.category="Fans";
    for(int i=0;i<6;++i){const double angle=i*3.14159265358979/3;fan.positions.append({1.27*std::sin(angle),-1.27*std::cos(angle)});fan.mapping.append(i);}
    DeviceProfile profile=channelProfile(); profile.channels[0].maxLeds=120;
    LightingDocument document({{fan.id,fan}},nullptr,{profile});
    QVector<QUuid> fans; for(int i=0;i<3;++i) fans.append(document.addComponent(fan.id));
    ChannelAssignment assignment; assignment.endpoint="fake://one"; assignment.profileId=profile.id; assignment.channelId="Direct";
    assignment.software=true; assignment.placements=fans;
    document.assignChannel(assignment);
    QVERIFY(document.hasSoftwareChannel(fans[0]));
    QVERIFY(!document.hasSoftwareChannel(QUuid::createUuid()));
    const auto base=document.addLayer(EffectKind::StaticColor);
    document.edit("Identify background",[&](auto& state){state.layers.last().color=Qt::blue;});
    const auto frame=document.render(.4);
    const auto before=document.sampleChannels(frame,.4)[assignment.id];
    QCOMPARE(before.first(),QColor(Qt::blue));
    QVERIFY(!base.isNull());
    const auto revision=document.revision(); const auto undo=document.history()->count();
    // Serial chain: fan 2 owns outputs 7-12 (1-based), so only indexes 6-11 turn white.
    document.setIdentifyPlacement(fans[1]);
    QCOMPARE(document.identifyPlacement(),fans[1]);
    QCOMPARE(document.revision(),revision); QCOMPARE(document.history()->count(),undo);
    const auto serial=document.sampleChannels(frame,.4)[assignment.id];
    QCOMPARE(serial.size(),18);
    for(int led=0;led<18;++led) QCOMPARE(serial[led],(led>=6 && led<12 ? QColor(Qt::white) : before[led]));
    // Shared outputs: every fan starts at LED 1, so identifying one lights all three.
    for(const auto& id:fans) assignment.starts.insert(id,1);
    document.assignChannel(assignment);
    const auto shared=document.sampleChannels(frame,.4)[assignment.id];
    QCOMPARE(shared.size(),6);
    for(const auto& color:shared) QCOMPARE(color,QColor(Qt::white));
    // Clearing the identify target restores the normal output exactly.
    document.setIdentifyPlacement({});
    assignment.starts.clear(); document.assignChannel(assignment);
    QCOMPARE(document.sampleChannels(frame,.4)[assignment.id],before);
}

void EditorTest::layoutAutoFitKeepsComponentsVisible()
{
    // Owner report 2026-11-14: with automatic fit active, components extended past the canvas edge.
    LightingDocument document(catalog());const auto near=document.addComponent("test.strip");
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);applyStudioStyle(&canvas);canvas.resize(900,560);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();QCoreApplication::processEvents();
    const auto inside=[&](const QString& step) {
        const auto content=canvas.contentRect();
        for(const auto& placement:document.state().placements) for(const auto& point:document.componentPoints(placement)) {
            const auto view=canvas.viewportPoint(point);
            QVERIFY2(content.contains(view),qPrintable(QString("%1: LED at %2,%3 outside %4,%5 %6x%7").arg(step).arg(view.x()).arg(view.y())
                .arg(content.x()).arg(content.y()).arg(content.width()).arg(content.height())));
        }
    };
    inside("initial fit");
    // Content grows beyond the previous fit (a component moved far right, another added far below).
    document.edit("Move far",[&](LightingState& state){state.placements[0].origin={1800,90};});QCoreApplication::processEvents();inside("moved");
    const auto far=document.addComponent("test.strip");
    document.edit("Place far",[&](LightingState& state){for(auto& placement:state.placements)if(placement.id==far)placement.origin={120,1300};});
    QCoreApplication::processEvents();inside("added");Q_UNUSED(near);
    document.history()->setClean();
}

void EditorTest::sharedOutputsLayout()
{
    // docs/JARGB2_TOPOLOGY_TEST.md: four six-zone fans and a 15-LED strip all start at LED 1.
    ComponentDefinition fan; fan.id="test.fan"; fan.name="Test fan"; fan.category="Fans";
    for(int i=0;i<6;++i){const double angle=i*3.14159265358979/3;fan.positions.append({1.27*std::sin(angle),-1.27*std::cos(angle)});fan.mapping.append(i);}
    ComponentDefinition strip; strip.id="test.strip15"; strip.name="Test strip"; strip.category="Strips";
    for(int i=0;i<15;++i){strip.positions.append({i*.29,0});strip.mapping.append(i);}
    DeviceProfile profile=channelProfile(); profile.channels[0].maxLeds=120;
    LightingDocument document({{fan.id,fan},{strip.id,strip}},nullptr,{profile});
    QVector<QUuid> fans; for(int i=0;i<4;++i) fans.append(document.addComponent(fan.id));
    const auto bar=document.addComponent(strip.id);
    document.edit("Arrange",[&](LightingState& state) {
        for(int i=0;i<4;++i){state.placements[i].origin={120.+i*80,260};state.placements[i].rotation=90;}
        state.placements[4].origin={90,170};state.placements[4].scale={6,6};
    });
    ChannelAssignment assignment; assignment.endpoint="fake://one"; assignment.profileId=profile.id; assignment.channelId="Direct";
    assignment.software=true; assignment.placements=fans; assignment.placements.append(bar);
    for(const auto& id:assignment.placements) assignment.starts.insert(id,1);
    document.assignChannel(assignment); document.addLayer(EffectKind::Ripples);
    const auto frame=document.render(.4); const auto preview=document.previewComponentColors(frame,.4);
    for(const auto& id:fans) QCOMPARE(preview[id],preview[fans[0]]);
    QCOMPARE(preview[bar].mid(0,6),preview[fans[0]]); QCOMPARE(preview[bar].size(),15);
    QCOMPARE(document.sampleChannels(frame,.4)[assignment.id],preview[bar]);
    const auto notes=document.sharedColorNotes(); QCOMPARE(notes.value(fans[0]),QString("Color source"));
    for(int i=1;i<4;++i) QCOMPARE(notes.value(fans[i]),QString("Same as #1"));
    QVERIFY(notes.value(bar).startsWith("LEDs 1-6 same as "));
    // LED numbers on the canvas use these offsets: shared items all start at output 1.
    for(const auto& id:assignment.placements) QCOMPARE(document.componentLedOffsets().value(id,-1),0);
    {
        LightingDocument serial({{fan.id,fan},{strip.id,strip}},nullptr,{profile});
        QVector<QUuid> items{serial.addComponent(fan.id),serial.addComponent(fan.id),serial.addComponent(strip.id)};
        ChannelAssignment chain=assignment; chain.placements=items; chain.starts.clear(); serial.assignChannel(chain);
        const auto offsets=serial.componentLedOffsets();
        QCOMPARE(offsets.value(items[0],-1),0); QCOMPARE(offsets.value(items[1],-1),6); QCOMPARE(offsets.value(items[2],-1),12);
    }
    LightingCanvas canvas(document,LightingCanvas::Context::Layout);applyStudioStyle(&canvas);canvas.resize(1100,700);canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();QCoreApplication::processEvents();
    QVERIFY(canvas.grab().save(artifactDirectory()+"/shared-outputs-layout.png"));document.history()->setClean();
}

void EditorTest::fixedDeviceSettings()
{
    QFETCH(QString,profileFile);QFETCH(QString,channelId);
    const auto profile=DeviceProfile::load(QString(TEST_COMPONENT_DIR)+"/../profiles/"+profileFile);
    const auto channel=assignmentChannel(profile,channelId);QVERIFY(channelHasFixedComponent(channel));
    auto components=loadComponentCatalog(TEST_COMPONENT_DIR);const auto componentId=channel.address["componentId"].toString();
    LightingDocument document(components,nullptr,{profile});const auto device=document.addComponent(componentId);
    document.addComponent("generic.strip-8");
    ChannelAssignment initial;initial.profileId=profile.id;initial.endpoint="fixture://device";initial.channelId=channel.id;initial.software=true;initial.placements={device};document.assignChannel(initial);
    ChannelEditor editor(document,initial);editor.show();QVERIFY(QTest::qWaitForWindowExposed(&editor));QVERIFY(editor.windowTitle().startsWith("Device settings"));
    auto* chain=editor.findChild<QListWidget*>("channelChain");QVERIFY(!chain->isVisible());QVERIFY(!chain->isEnabled());QCOMPARE(chain->dragDropMode(),QAbstractItemView::NoDragDrop);
    QVERIFY(!editor.findChild<QComboBox*>("availableInstances")->isVisible());
    for(const auto* name:{"appendInstance","removeInstance","instanceUp","instanceDown"}) {
        auto* button=editor.findChild<QPushButton*>(name);QVERIFY(!button->isVisible());QVERIFY(!button->isEnabled());button->click();
    }
    QCOMPARE(editor.assignment().placements,QVector<QUuid>{device});
    // Hidden-list mutation must not bypass the fixed-device contract when accepting settings.
    chain->clear();auto* item=new QListWidgetItem("Wrong component",chain);item->setData(Qt::UserRole,document.state().placements.last().id);
    editor.findChild<QDoubleSpinBox*>("channelRate")->setValue(2);
    QCOMPARE(editor.assignment().placements,QVector<QUuid>{device});QCOMPARE(editor.assignment().timeScale,2.);
    auto* mode=editor.findChild<QComboBox*>("channelMode");
    if(mode->findData(false)>=0) {mode->setCurrentIndex(mode->findData(false));mode->setCurrentIndex(mode->findData(true));QVERIFY(!chain->isVisible());}
    editor.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();QCOMPARE(editor.result(),int(QDialog::Accepted));
    document.assignChannel(editor.assignment());QCOMPARE(document.state().assignments.first().placements,QVector<QUuid>{device});document.history()->setClean();
}
void EditorTest::fixedDeviceRejectsChain()
{
    const auto profile=DeviceProfile::load(QString(TEST_COMPONENT_DIR)+"/../profiles/apex3-161a.json");
    ComponentDefinition half;half.id="test.five";half.name="Generic five LED strip";
    for(int i=0;i<5;++i){half.positions.append({double(i),0});half.mapping.append(i);}
    LightingDocument document({{half.id,half}},nullptr,{profile});
    const auto first=document.addComponent(half.id),second=document.addComponent(half.id);
    ChannelAssignment invalid;invalid.profileId=profile.id;invalid.endpoint="fixture://apex";invalid.channelId="SteelSeriesApex3";invalid.software=true;invalid.placements={first,second};
    // Two five-LED strips fit the ten-slot capacity, but must still be rejected as a keyboard chain.
    const int history=document.history()->index();QVERIFY_EXCEPTION_THROWN(document.assignChannel(invalid),std::invalid_argument);
    QCOMPARE(document.history()->index(),history);QVERIFY(document.state().assignments.isEmpty());document.history()->setClean();
}

void EditorTest::integerDisplayRoundTrip()
{
    ParameterSpinBox field;field.setRange(0,10);field.setDisplayUnit(60," /min");field.setValue(.25);
    QCOMPARE(field.text(),QString("15 /min"));QCOMPARE(field.value(),.25);
    field.setValue(.123456789);const auto exact=field.value();QCOMPARE(field.text(),QString("7 /min"));
    field.show();field.setFocus();QTest::keyClick(&field,Qt::Key_Tab);QCOMPARE(field.value(),exact);
    field.setFocus();QTest::keyClick(&field,Qt::Key_A,Qt::ControlModifier);QTest::keyClicks(&field,"30");QTest::keyClick(&field,Qt::Key_Return);QCOMPARE(field.value(),.5);
    // Retyping the shown integer is an explicit edit and rounds (CodeRabbit review 2026-11-16).
    field.setValue(.123456789);field.setFocus();QTest::keyClick(&field,Qt::Key_A,Qt::ControlModifier);QTest::keyClicks(&field,"7");
    QTest::keyClick(&field,Qt::Key_Return);QCOMPARE(field.value(),7.0/60);
    // A refresh under QSignalBlocker replaces typed text; the refreshed exact value survives Return.
    field.setFocus();QTest::keyClick(&field,Qt::Key_A,Qt::ControlModifier);QTest::keyClicks(&field,"9");
    {const QSignalBlocker blocker(&field);field.setValue(.123456789);}
    QTest::keyClick(&field,Qt::Key_Return);QCOMPARE(field.value(),.123456789);
    // A refresh whose display equals the typed text still wins over it (CodeRabbit review 2026-11-18).
    field.setFocus();QTest::keyClick(&field,Qt::Key_A,Qt::ControlModifier);QTest::keyClicks(&field,"7");
    {const QSignalBlocker blocker(&field);field.setValue(.12);}QCOMPARE(field.text(),QString("7 /min"));
    QTest::keyClick(&field,Qt::Key_Return);QCOMPARE(field.value(),.12);
    field.setDisplayUnit(1000," ms");field.setValue(.375);QCOMPARE(field.text(),QString("375 ms"));
    QTest::keyClick(&field,Qt::Key_Up);QCOMPARE(field.value(),.376);
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});addEffect(window,EffectKind::Circle);
    const double precise=.12345678901234567;
    window.document().edit("Legacy precision",[=](auto& state){auto& layer=state.layers[0];layer.pulse=precise;layer.breathe=.8765432109876543;layer.center={123.456789012345,210.987654321};layer.trails=.000123456789;});
    const auto original=window.document().state().layers[0];const auto revision=window.document().revision();
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(1);
    QCOMPARE(window.document().revision(),revision);QCOMPARE(window.document().state().layers[0].pulse,original.pulse);
    QCOMPARE(window.findChild<QComboBox*>("intensityMode")->currentText(),QString("Combined"));
    auto* horizontal=window.findChild<QDoubleSpinBox*>("driftX");
    auto* vertical=window.findChild<QDoubleSpinBox*>("driftY");
    QCOMPARE(horizontal->minimum(),-500.);QCOMPARE(horizontal->maximum(),500.);
    QCOMPARE(vertical->minimum(),-500.);QCOMPARE(vertical->maximum(),500.);
    QVERIFY(horizontal->maximumWidth()<80);
    auto* zoom=window.findChild<QDoubleSpinBox*>("zoom");
    QCOMPARE(zoom->maximumWidth(),horizontal->maximumWidth());
    const int numericWidth=horizontal->maximumWidth();
    for(const auto* name:{"placement0","effectGeometry0","imageCrop0","transparencyValue","gridSpacing","paletteSnapPercent","brushDiameter","previewTime"}) {
        auto* control=window.findChild<QAbstractSpinBox*>(name);QVERIFY(control);control->ensurePolished();QCOMPARE(control->width(),numericWidth);
    }
    ParameterSpinBox seed;seed.setRange(-9999999,9999999);seed.setValue(7654321);
    seed.ensurePolished();QCOMPARE(seed.width(),numericWidth);QCOMPARE(numericWidth,64);
    QCOMPARE(seed.text(),QString("7654321"));
    seed.setValue(-500);QCOMPARE(seed.width(),numericWidth);QCOMPARE(seed.text(),QString("-500"));
    seed.setValue(.12345678901234567);QCOMPARE(seed.text(),QString("0"));
    QCOMPARE(seed.value(),.12345678901234567);QCOMPARE(seed.width(),numericWidth);
    QSpinBox integer;styleStudioNumericField(&integer);integer.ensurePolished();QCOMPARE(integer.width(),numericWidth);
    auto larger=seed.font();larger.setPointSizeF(16);seed.setFont(larger);integer.setFont(larger);
    QCOMPARE(seed.width(),integer.width());QVERIFY(seed.width()>numericWidth);
    const int largeWidth=seed.width();seed.setValue(9999999);QCOMPARE(seed.width(),largeWidth);
    horizontal->setValue(500);QCOMPARE(window.document().state().layers[0].driftX,500.);
    vertical->setValue(-500);QCOMPARE(window.document().state().layers[0].driftY,-500.);
    QCOMPARE(horizontal->maximumWidth(),numericWidth);QCOMPARE(vertical->maximumWidth(),numericWidth);
    window.findChild<QDoubleSpinBox*>("animationRate0")->setValue(42);
    QCOMPARE(window.document().state().layers[0].pulse,original.pulse);QCOMPARE(window.document().state().layers[0].center,original.center);
    QTemporaryDir dir;window.document().save(dir.filePath("exact.json"));LightingDocument restored(catalog());restored.load(dir.filePath("exact.json"));
    QCOMPARE(restored.state().layers[0].pulse,original.pulse);QCOMPARE(restored.state().layers[0].trails,original.trails);
    const auto assignment=channelProfile();ChannelAssignment channel;channel.profileId=assignment.id;channel.channelId=assignment.channels.first().id;channel.endpoint="test";channel.timeScale=precise;channel.timeOffset=precise;
    LightingDocument document(catalog(),nullptr,{assignment});ChannelEditor editor(document,channel);QCOMPARE(editor.assignment().timeScale,precise);QCOMPARE(editor.assignment().timeOffset,precise);
    window.document().history()->setClean();
}

void EditorTest::panControlsSurviveRefresh()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});addEffect(window,EffectKind::Plasma);
    window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));window.findChild<QAction*>("workspaceEffects")->trigger();
    auto* pan=window.findChild<QToolButton*>("panCanvasTool");pan->click();QVERIFY(pan->isChecked());QVERIFY(!window.findChild<QPushButton*>("moveEffectTool")->isChecked());
    window.document().edit("Refresh while panning",[](auto& state){state.layers.last().transparency=10;});
    QVERIFY(window.findChild<QLabel*>("toolHint")->text().contains("Pan"));QVERIFY(!window.findChild<QWidget*>("brushWidthField")->isVisible());
    window.findChild<QPushButton*>("moveEffectTool")->click();QVERIFY(!pan->isChecked());
    window.document().history()->setClean();
}

void EditorTest::restoredPanelPreferences()
{
    QTemporaryDir dir;QSettings settings(dir.filePath("session.ini"),QSettings::IniFormat);
    {
        LightingWindow original(catalog(),[]{return QVector<ProfileCandidate>{};});original.resize(1440,900);
        AppSession session(original,settings,dir.filePath("recovery.json"));original.show();QVERIFY(QTest::qWaitForWindowExposed(&original));
        original.findChild<QAction*>("toggleNavigator")->trigger();QVERIFY(original.findChild<QDockWidget*>("layersDock")->isHidden());
        original.findChild<QAction*>("workspaceHardware")->trigger();QCoreApplication::processEvents();original.close();
    }
    LightingWindow restored(catalog(),[]{return QVector<ProfileCandidate>{};});AppSession session(restored,settings,dir.filePath("recovery.json"));session.restore([]{return false;});
    // restoreGeometry clamps to the offscreen plugin's tiny virtual monitor; test wide-mode preferences explicitly.
    restored.resize(1440,900);restored.show();QVERIFY(QTest::qWaitForWindowExposed(&restored));QVERIFY(restored.width()>=1180);
    for(const auto* mode:{"workspaceEffects","workspaceLayout","workspaceHardware","workspaceEffects"}) {
        restored.findChild<QAction*>(mode)->trigger();QCoreApplication::processEvents();QVERIFY(restored.findChild<QDockWidget*>("layersDock")->isHidden());
        if(QString(mode)!="workspaceHardware")QVERIFY(restored.findChild<QDockWidget*>("propertiesDock")->isVisible());
    }
    restored.close();
}

void EditorTest::desktopDesignPolish()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.resize(1440,960);addEffect(window,EffectKind::LavaLamp);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("playPreview")->setChecked(false);
    auto* palette=window.findChild<ColorListEditor*>("gradientColors");QVERIFY(!palette->findChild<QSpinBox*>("paletteSnapPercent"));
    auto* align=window.findChild<QToolButton*>("alignSelection");QVERIFY(align->menu()->actions().contains(window.findChild<QAction*>("snapToGrid")));
    QCOMPARE(window.findChildren<QSpinBox*>("paletteSnapPercent").size(),1);
    auto* opacity=window.findChild<QSpinBox*>("transparencyValue");opacity->setValue(37);QCOMPARE(window.document().state().layers.last().transparency,63);window.document().history()->undo();
    auto* bar=palette->findChild<QWidget*>("colorStopBar");bar->setFocus();QTest::keyClick(bar,Qt::Key_Right,Qt::ControlModifier);
    QVERIFY(window.document().state().layers.last().gradientPositions.first()>0);window.document().history()->undo();
    QVERIFY(window.findChild<QLabel*>("effectDescription")->text().contains("blobs"));
    auto* effectCanvas=window.findChild<LightingCanvas*>("effectsCanvas");QVERIFY(effectCanvas->contentRect().contains(effectCanvas->viewportPoint({320,200})));
    QVERIFY(window.grab().save(artifactDirectory()+"/desktop-polish.png"));
    align->menu()->popup(align->mapToGlobal(QPoint(0,align->height())));QCoreApplication::processEvents();QVERIFY(align->menu()->grab().save(artifactDirectory()+"/align-snap.png"));align->menu()->hide();
    window.resize(1100,800);QCoreApplication::processEvents();QVERIFY(window.grab().save(artifactDirectory()+"/desktop-polish-compact.png"));
    window.document().history()->setClean();
    LightingDocument document(catalog());const auto id=document.addLayer(EffectKind::Circle);LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(800,600);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(id);
    canvas.setTool(LightingCanvas::Tool::Move);QTest::keyPress(&canvas,Qt::Key_Space);QFocusEvent lost(QEvent::FocusOut,Qt::OtherFocusReason);QCoreApplication::sendEvent(&canvas,&lost);
    const auto original=document.state().layers.first().center;
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint(original).toPoint());QTest::mouseMove(&canvas,canvas.viewportPoint(original+QPointF(20,0)).toPoint());QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint(original+QPointF(20,0)).toPoint());
    QVERIFY(document.state().layers.first().center!=original);
    canvas.zoomBy(2);canvas.repaint();QVERIFY(canvas.findChild<QScrollBar*>("canvasHorizontalScroll")->isVisible());
    canvas.setTool(LightingCanvas::Tool::Pan);const auto camera=canvas.canvasPoint({300,300});QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,{canvas.width()-176,canvas.height()-110});QVERIFY(canvas.canvasPoint({300,300})!=camera);
}

void EditorTest::authoringControlsRegression()
{
    ColorEditor editor;editor.resize(400,80);editor.show();QVERIFY(QTest::qWaitForWindowExposed(&editor));
    auto* hex=editor.findChild<QLineEdit*>("rgbHex");hex->setFocus();hex->selectAll();QTest::keyClicks(hex,"#123ABC");
    editor.setColor(Qt::red);QCOMPARE(hex->text(),QString("#123ABC"));
    QTest::keyClick(hex,Qt::Key_Return);QCOMPARE(editor.color(),QColor("#123ABC"));
    LightingDocument document(catalog());QTemporaryDir dir;
    for(auto kind:{EffectKind::Plasma,EffectKind::Ripples}) {
        document.addLayer(kind);const auto source=document.state().layers.last();
        QVERIFY(renderEffect(source,0)!=renderEffect(source,1));
        QCOMPARE(renderEffect(source,1),renderEffect(source,1));
    }
    document.edit("Independent wave axes",[](auto& state){state.layers.last().warpY=18;});
    const auto verticalFrame=document.render(.37);
    document.edit("Both wave axes",[](auto& state){state.layers.last().warp=23;});
    QVERIFY(document.render(.37)!=verticalFrame);
    document.history()->undo();QCOMPARE(document.render(.37),verticalFrame);
    const auto path=dir.filePath("new-effects.json");document.save(path);LightingDocument loaded(catalog());loaded.load(path);
    QCOMPARE(loaded.render(.5),document.render(.5));
    QFile saved(path);QVERIFY(saved.open(QIODevice::ReadOnly));auto old=QJsonDocument::fromJson(saved.readAll()).object();saved.close();old["schemaVersion"]=17;
    QVERIFY(saved.open(QIODevice::WriteOnly|QIODevice::Truncate));saved.write(QJsonDocument(old).toJson());saved.close();
    QVERIFY_EXCEPTION_THROWN(loaded.load(path),std::invalid_argument);QCOMPARE(loaded.render(.5),document.render(.5));
    auto fire=layer(Qt::red);fire.effect=EffectKind::Fireplace;fire.center={320,200};fire.extent={320,200};fire.patternHeight=2;fire.patternDetail=16;
    validateEffect(fire);const auto image=renderEffect(fire,.7);
    QCOMPARE(qAlpha(image.pixel(0,0)),0);QVERIFY(qAlpha(image.pixel(320,299))<255);QVERIFY(qAlpha(image.pixel(320,250))>0);
    LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(800,600);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.setTool(LightingCanvas::Tool::Pan);const auto before=canvas.canvasPoint({300,300});const auto revision=document.revision();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,{300,300});QTest::mouseMove(&canvas,{350,320});QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,{350,320});
    QVERIFY(canvas.canvasPoint({300,300})!=before);QCOMPARE(document.revision(),revision);
}

// Owner report 2026-11-17: a stop added between complementary colors interpolates to gray; moving
// only the hue slider changed nothing and Apply kept gray. Hue on an achromatic color must show.
// Owner report 2026-11-17: saving was impossible in Devices, Edit offered commands without effect
// there, "Add layer" existed twice, and the output link duplicated the Devices button.
// Owner report 2026-11-17: the effect list looked unsorted, and the "+" with a dropdown arrow did
// not say what it does.
void EditorTest::effectLibraryCategorized()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{channelProfile()}); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    auto* button=window.findChild<QToolButton*>("sourcesTool");QVERIFY(button);
    QCOMPARE(button->text(),QString("Add effect"));QVERIFY(button->styleSheet().contains("menu-indicator{image:none"));
    QVERIFY(button->icon().pixmap(24,24).toImage()!=studioToolIcon("add").pixmap(24,24).toImage());
    // Owner review 2026-11-17: categories are submenus like the menu bar, in the button and in Tools.
    const auto submenus=[](QMenu* menu){QList<QMenu*> found;for(auto* entry:menu->actions())if(entry->menu())found.append(entry->menu());return found;};
    const auto library=submenus(window.findChild<QMenu*>("effectLibraryMenu"));
    QCOMPARE(library.size(),5);QCOMPARE(submenus(window.findChild<QMenu*>("toolsAddEffectMenu")),library);
    for(auto* category:library) {
        QString previous;QVERIFY(!category->actions().isEmpty());
        for(auto* entry:category->actions()) {
            QVERIFY2(QString::localeAwareCompare(previous,entry->text())<=0,qPrintable(previous+" > "+entry->text()));previous=entry->text();
        }
    }
    auto* results=window.findChild<QListWidget*>("effectLibraryResults");QVERIFY(results);
    auto* menu=window.findChild<QMenu*>("effectLibraryMenu");menu->popup(button->mapToGlobal(QPoint(32,0)));QCoreApplication::processEvents();
    QVERIFY(!results->isVisible());
    auto* category=library.first();
    auto* firstEffect=category->actions().first();
    menu->setActiveAction(category->menuAction());
    QTRY_VERIFY(category->isVisible());
    const auto target=category->actionGeometry(firstEffect).center();
    QTest::mouseMove(category->windowHandle(),target);
    QTRY_COMPARE(category->activeAction(),firstEffect);
    auto* preview=window.findChild<QLabel*>("effectLibraryPreview");
    QTRY_VERIFY(preview->isVisible() && !preview->pixmap().isNull());
    QVERIFY(!preview->geometry().intersects(category->geometry()));
    category->close();
    QTRY_VERIFY(!preview->isVisible());
    window.findChild<QLineEdit*>("effectLibrarySearch")->setText("a");QCoreApplication::processEvents();
    QVERIFY(results->isVisible());
    for(int i=0;i<results->count();++i)QVERIFY(!results->item(i)->data(Qt::UserRole).toString().isEmpty()); // No headings.
    // The hits are exactly the matching effects (CodeRabbit review 2026-11-18).
    window.findChild<QLineEdit*>("effectLibrarySearch")->setText("plasma");QCoreApplication::processEvents();
    int shown=0,hidden=0;
    for(int i=0;i<results->count();++i){auto* item=results->item(i);
        QCOMPARE(item->isHidden(),!item->text().contains("plasma",Qt::CaseInsensitive));item->isHidden() ? ++hidden : ++shown;}
    QCOMPARE(shown,1);QVERIFY(hidden>0);QCOMPARE(results->currentItem()->text(),QString("Plasma"));
    // CodeRabbit PR #10: hiding Import image from the menu during a search also disabled it, so its row was dead.
    window.findChild<QLineEdit*>("effectLibrarySearch")->setText("Import image");QCoreApplication::processEvents();
    QVERIFY(results->currentItem()); QCOMPARE(results->currentItem()->text(),QString("Import image..."));
    QVERIFY(results->currentItem()->flags()&Qt::ItemIsEnabled);
    window.findChild<QLineEdit*>("effectLibrarySearch")->setText("plasma");QCoreApplication::processEvents();
    QVERIFY(preview->isVisible());
    QVERIFY(preview->grab().save(artifactDirectory()+"/r32-effect-preview.png"));
    QTest::mouseMove(results->viewport(),results->visualItemRect(results->currentItem()).center());
    QVERIFY(preview->isVisible());
    menu->close();
    QVERIFY(!preview->isVisible());
}

void EditorTest::chaseInspector()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; });
    window.resize(1450,900);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();
    window.findChild<QAction*>("create_chase")->trigger();
    auto* field=window.findChild<QDoubleSpinBox*>("chaseReverse");
    auto* toggle=window.findChild<QCheckBox*>("chaseReverseToggle");
    auto* speed=window.findChild<QDoubleSpinBox*>("chaseSpeed");
    auto* length=window.findChild<QDoubleSpinBox*>("chaseLength");
    QVERIFY(toggle && speed && length && field);
    QTRY_VERIFY(toggle->isVisible() && speed->isVisible() && length->isVisible());
    QCoreApplication::processEvents();
    QVERIFY(window.grab().save(artifactDirectory()+"/r32-chase-inspector.png"));
    QVERIFY(field->isHidden());
    QTRY_VERIFY(!toggle->geometry().intersects(speed->geometry()));
    QTRY_VERIFY(!toggle->geometry().intersects(length->geometry()));
    toggle->click();
    QCOMPARE(window.document().state().layers.last().chaseReverse,1.0);
    window.document().history()->undo();
    QVERIFY(!toggle->isChecked());
    window.document().history()->redo();
    QVERIFY(toggle->isChecked());
    QVERIFY(field->isHidden());
    window.document().history()->setClean();
}

void EditorTest::menusFollowWorkspace()
{
    LightingWindow window(catalog(),[] { return QVector<ProfileCandidate>{}; },nullptr,{channelProfile()}); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QStringList canvasEdits{"lockSelection","unlockSelection","duplicateSelection","deleteSelection"};
    // Hardware is attached only in Devices; the Layout canvas menu offers no second entry (owner review 2026-11-18).
    {auto* layout=window.findChild<LightingCanvas*>("layoutCanvas");window.findChild<QAction*>("workspaceLayout")->trigger();QCoreApplication::processEvents();bool offered=true;
     auto c=connect(layout,&LightingCanvas::contextMenuRequested,&window,[&](QMenu* menu,bool object){offered=object || std::any_of(menu->actions().cbegin(),menu->actions().cend(),[](QAction* a){return a->text().startsWith("Add components");});QTimer::singleShot(0,menu,&QMenu::close);});
     QTest::mouseClick(layout,Qt::RightButton,Qt::NoModifier,QPoint(5,5));QVERIFY(!offered);disconnect(c);}
    window.findChild<QAction*>("workspaceHardware")->trigger();QCoreApplication::processEvents();
    for(const auto* name:{"saveProject","saveProjectAs"}) {
        auto* action=window.findChild<QAction*>(name);QVERIFY2(action->isVisible() && action->isEnabled(),name);
    }
    for(const auto& name:canvasEdits)QVERIFY2(!window.findChild<QAction*>(name)->isEnabled(),qPrintable(name));
    // Devices has no canvas: canvas-only menus stay in place but are disabled, so the menu bar is the
    // same in every area (workspace brief 2026-11-26; replaces hiding them, owner review 2026-11-18).
    // Settings is the last File entry; the performance readout moves no other badge (owner review 2026-12-01, R62).
    QCOMPARE(window.menuBar()->actions().first()->menu()->actions().last()->objectName(),QString("programSettings"));
    {auto* badge=window.findChild<QLabel*>("previewPlaybackStatus");auto* readout=window.findChild<QLabel*>("previewPerformance");const int x=badge->x();
     static_cast<PerformanceReadout*>(readout)->setRunning(true);QTRY_VERIFY(readout->isVisible() && readout->geometry().right()<badge->x());QCOMPARE(badge->x(),x);
     static_cast<PerformanceReadout*>(readout)->setRunning(false);}
    auto* toolsMenu=window.findChild<QMenu*>("drawingToolsMenu");
    QVERIFY(toolsMenu->menuAction()->isVisible());QVERIFY(!toolsMenu->menuAction()->isEnabled());
    auto* previewMenu=window.findChild<QMenu*>("previewMenu");
    QVERIFY(previewMenu->menuAction()->isVisible());QVERIFY(!previewMenu->menuAction()->isEnabled());
    for(const auto& name:canvasEdits+QStringList{"resetWorkspace","toggleNavigator"})QVERIFY2(!window.findChild<QAction*>(name)->isEnabled(),qPrintable(name));
    // The canvas toolbar is greyed, not hidden, as well (owner review 2026-11-26).
    auto* fitCanvas=window.findChild<QAction*>("fitCanvas");auto* scope=window.findChild<QComboBox*>("previewChannel");
    auto* zoomButton=window.findChild<QToolButton*>("zoomMenuButton");
    QVERIFY(fitCanvas->isVisible());QVERIFY(!fitCanvas->isEnabled());
    QVERIFY(scope->isVisible());QVERIFY(!scope->isEnabled());QVERIFY(zoomButton->isVisible());QVERIFY(!zoomButton->isEnabled());
    QVERIFY(window.findChild<QAction*>("saveProject")->isEnabled());
    window.findChild<QAction*>("workspaceLayout")->trigger();QCoreApplication::processEvents();
    QVERIFY(fitCanvas->isEnabled());QVERIFY(scope->isEnabled());QVERIFY(zoomButton->isEnabled());
    QVERIFY(toolsMenu->menuAction()->isEnabled());QVERIFY(previewMenu->menuAction()->isEnabled());
    for(const auto& name:canvasEdits)QVERIFY2(window.findChild<QAction*>(name)->isVisible(),qPrintable(name));
    // Components: the strip offers only Move and Pan, so the Tools menu lists only those.
    window.findChild<QTabWidget*>("lightingViews")->setCurrentIndex(0);QCoreApplication::processEvents();emit toolsMenu->aboutToShow();
    QVERIFY(window.findChild<QAction*>("choose_moveEffectTool")->isVisible());QVERIFY(window.findChild<QAction*>("choose_panCanvasTool")->isVisible());
    QVERIFY(!window.findChild<QAction*>("choose_pencilTool")->isVisible());QVERIFY(!window.findChild<QMenu*>("toolsAddEffectMenu")->menuAction()->isVisible());
    window.findChild<QTabWidget*>("lightingViews")->setCurrentIndex(1);QCoreApplication::processEvents();emit toolsMenu->aboutToShow();
    QVERIFY(window.findChild<QAction*>("choose_pencilTool")->isVisible());QVERIFY(window.findChild<QMenu*>("toolsAddEffectMenu")->menuAction()->isVisible());
    // Back in Design with nothing selected they still have no effect (final review 2026-11-17).
    for(const auto& name:canvasEdits)QVERIFY2(!window.findChild<QAction*>(name)->isEnabled(),qPrintable(name));
    // One entry point for new effects: the library button, not a second full menu under Edit.
    for(auto* top:window.menuBar()->actions())if(top->menu())for(auto* entry:top->menu()->actions())
        QVERIFY2(entry->menu()!=window.findChild<QMenu*>("addLayerMenu"),qPrintable(top->text()));
    // Output state is a compact traffic light, not a second way into Devices.
    window.setOutputState("2 active / 4 configured / 1 errors");
    auto* status=window.findChild<QLabel*>("toolbarOutputStatus");
    QVERIFY(!status->text().contains("href"));QVERIFY(status->toolTip().contains("2 active"));
    QVERIFY(status->text().contains("#3fb950"));QVERIFY(status->text().contains("#f85149"));
    QCOMPARE(status->property("outputState").toString(),QString("faulted"));
    window.setOutputState("9 active / 19 configured / 10 errors / 9 faulted");QCOMPARE(status->property("outputState").toString(),QString("faulted"));
    // A service-wide error with one offline channel: the channel stays counted as idle.
    window.setOutputState("0 active / 1 configured / 1 errors / 0 faulted");
    QVERIFY(status->text().contains("#8b949e\">&#9679;</span> 1"));
    // Unplugged devices are counted in words, neither idle nor an error (owner concept 2026-11-30).
    window.setOutputState("9 active / 9 configured / 0 errors / 0 faulted / 2 not connected");
    QCOMPARE(status->property("outputState").toString(),QString("running")); // "0 errors" is none; the pill was always red.
    QVERIFY(status->text().contains("2 not connected"));QVERIFY(status->text().contains("#8b949e\">&#9679;</span> 0"));
}

// Final review 2026-11-17: every picker input path on a newly added stop must survive Apply and
// reach the stop list, not only the hue slider. (The screen pipette needs a real desktop grab.)
void EditorTest::pickerApplyKeepsEveryInputPath()
{
    enum class Path { Red, Hex, Field, Swatch };
    for(const auto path:{Path::Red,Path::Hex,Path::Field,Path::Swatch}) {
        ColorListEditor list(1,8);list.setGradientMode();applyStudioStyle(&list);
        list.setStops({QColor(Qt::red),QColor(Qt::cyan)},{0,1});list.resize(420,200);list.show();QVERIFY(QTest::qWaitForWindowExposed(&list));
        list.findChild<QPushButton*>("addColorStop")->click();
        const int stop=1;QCOMPARE(list.colors().size(),3);
        QSettings().setValue("editor/recentColors",QStringList{"#00ffff"}); // Swatches come from recent colors.
        auto* editor=list.findChild<ColorEditor*>("selectedStopColor");editor->findChild<QPushButton*>()->click();
        auto* popup=editor->findChild<QDialog*>("liveColorPicker");QVERIFY(popup);
        // Expected colors are independent of the picker's own result (CodeRabbit review 2026-11-18); the
        // saturation field has no exact target and is checked against gray only.
        const QColor base=editor->color();QColor expected;
        if(path==Path::Red){auto* red=popup->findChild<QSpinBox*>("pickerRed");red->setFocus();red->selectAll();
            // Typed and confirmed with Return, which applies the picker (it used to click the original swatch).
            QPointer<QDialog> open(popup);QTest::keyClicks(red,"10");QTest::keyClick(red,Qt::Key_Return);
            QTRY_VERIFY(!open || !open->isVisible());QCOMPARE(list.colors()[stop].name(),QColor(10,base.green(),base.blue()).name());continue;}
        else if(path==Path::Hex){auto* hex=popup->findChild<QLineEdit*>("pickerHex");hex->setText("#12AB34");emit hex->editingFinished();expected=QColor("#12ab34");}
        else if(path==Path::Field){auto* field=popup->findChild<QWidget*>("saturationValueField");
            QTest::mousePress(field,Qt::LeftButton,{},QPoint(field->width()-5,5));QTest::mouseMove(field,QPoint(field->width()-3,4));QTest::mouseRelease(field,Qt::LeftButton,{},QPoint(field->width()-3,4));}
        else {QPushButton* swatch=nullptr;for(auto* button:popup->findChildren<QPushButton*>())if(button->accessibleName()=="Use #00ffff")swatch=button;QVERIFY(swatch);swatch->click();expected=QColor("#00ffff");}
        QCoreApplication::processEvents();
        const QColor chosen=editor->color();QVERIFY2(chosen!=QColor(128,128,128),qPrintable(chosen.name()));
        if(expected.isValid())QCOMPARE(chosen.name(),expected.name());
        popup->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();QCoreApplication::processEvents();
        QCOMPARE(list.colors()[stop],chosen);
    }
    // Owner decision 2026-11-18: an outside click (the popup closes itself) keeps the chosen color;
    // Escape restores the original.
    for(const bool escape:{false,true}) {
        ColorListEditor list(1,8);list.setGradientMode();applyStudioStyle(&list);
        list.setStops({QColor(Qt::red),QColor(Qt::cyan)},{0,1});list.resize(420,200);list.show();QVERIFY(QTest::qWaitForWindowExposed(&list));
        auto* editor=list.findChild<ColorEditor*>("selectedStopColor");const QColor original=list.colors()[0];
        editor->findChild<QPushButton*>()->click();QPointer<QDialog> popup=editor->findChild<QDialog*>("liveColorPicker");QVERIFY(popup);
        auto* hex=popup->findChild<QLineEdit*>("pickerHex");hex->setText("#12AB34");emit hex->editingFinished();
        if(escape)QTest::keyClick(popup,Qt::Key_Escape);else popup->hide();
        QTRY_VERIFY(!popup || !popup->isVisible());
        QCOMPARE(list.colors()[0].name(),escape ? original.name() : QString("#12ab34"));
    }
}

void EditorTest::hueSliderColorizesGrayStop()
{
    for(const QColor start:{QColor("#808080"),QColor(Qt::black)}) {
        ColorEditor editor;applyStudioStyle(&editor);editor.setColor(start);editor.resize(400,80);editor.show();
        QVERIFY(QTest::qWaitForWindowExposed(&editor));editor.findChild<QPushButton*>()->click();
        auto* popup=editor.findChild<QDialog*>("liveColorPicker");QVERIFY(popup);
        popup->findChild<QSlider*>("pickerHue")->setValue(200);QCoreApplication::processEvents();
        auto* buttons=popup->findChild<QDialogButtonBox*>();QVERIFY(buttons);
        buttons->button(QDialogButtonBox::Apply)->click();QCoreApplication::processEvents();
        QVERIFY2(editor.color().hsvSaturation()>0 && editor.color().value()>0,qPrintable(editor.color().name()));
        QVERIFY(std::abs(editor.color().hsvHue()-200)<=1);
    }
}

void EditorTest::hueTrackRetainsSpectrum()
{
    ColorEditor editor;applyStudioStyle(&editor);editor.setColor(Qt::red);editor.resize(400,80);editor.show();
    QVERIFY(QTest::qWaitForWindowExposed(&editor));editor.findChild<QPushButton*>()->click();
    auto* popup=editor.findChild<QDialog*>("liveColorPicker");QVERIFY(popup);
    auto* hue=popup->findChild<QSlider*>("pickerHue");QVERIFY(hue);QCoreApplication::processEvents();
    // Numeric entry must survive intermediate keystrokes before the commit.
    auto* numericHue=popup->findChild<QSpinBox*>("pickerHue");QVERIFY(numericHue);
    numericHue->setFocus();numericHue->selectAll();QTest::keyClicks(numericHue,"210");
    QTest::keyClick(numericHue,Qt::Key_Tab);QCOMPARE(numericHue->value(),210);
    QVERIFY(popup->findChild<QSpinBox*>("pickerRed")->isVisible());
    hue->setValue(0);QCoreApplication::processEvents();
    const auto before=hue->grab().toImage();hue->setValue(359);QCoreApplication::processEvents();
    const auto after=hue->grab().toImage();
    for(double fraction:{.2,.4,.6,.8}) {
        const QPoint point(qRound(fraction*(before.width()-1)),before.height()/2);
        QCOMPARE(after.pixelColor(point),before.pixelColor(point));
    }
    QVERIFY(editor.color().red()>250);QVERIFY(editor.color().green()<5);QVERIFY(editor.color().blue()<8);
    QVERIFY(popup->grab().save(artifactDirectory()+"/hue-359-spectrum.png"));
    popup->reject();QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);QCOMPARE(editor.color(),QColor(Qt::red));
}

void EditorTest::liveColorPicker()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});addEffect(window,EffectKind::Circle);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("playPreview")->setChecked(false);
    auto* color=window.findChild<ColorEditor*>("sourceColor");const auto original=window.document().state().layers[0].color;auto* history=window.document().history();history->setClean();const int before=history->count();
    color->findChild<QPushButton*>()->click();auto* popup=color->findChild<QDialog*>("liveColorPicker");QVERIFY(popup);QVERIFY(!popup->isModal());
    popup->findChild<QSpinBox*>("pickerSaturation")->setValue(100);popup->findChild<QSpinBox*>("pickerHue")->setValue(210);
    QVERIFY(window.document().state().layers[0].color!=original);
    for(auto* button:popup->findChildren<QPushButton*>())if(button->text()=="Color Picker..."){button->click();break;}
    auto* screenDialog=window.findChild<QDialog*>("screenColorDialog");
    if(screenDialog)screenDialog->reject();else {bool unavailable=false;for(auto* button:popup->findChildren<QPushButton*>())unavailable|=button->text()=="Screen capture unavailable";QVERIFY(unavailable);}
    QVERIFY(popup->isVisible());QTest::keyClick(popup,Qt::Key_Escape);QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    QCOMPARE(window.document().state().layers[0].color,original);QCOMPARE(history->count(),before);QVERIFY(history->isClean());
    color->findChild<QPushButton*>()->click();popup=color->findChild<QDialog*>("liveColorPicker");QVERIFY(popup);
    popup->findChild<QSpinBox*>("pickerSaturation")->setValue(100);popup->findChild<QSpinBox*>("pickerHue")->setValue(120);
    popup->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    QCOMPARE(history->count(),before+1);QCOMPARE(window.document().state().layers[0].color,QColor(Qt::green));history->undo();QCOMPARE(window.document().state().layers[0].color,original);
    // A canceled preview must preserve an existing redo branch, including autosave.
    QVERIFY(history->canRedo());const int priorIndex=history->index(),priorCount=history->count();
    color->findChild<QPushButton*>()->click();popup=color->findChild<QDialog*>("liveColorPicker");
    popup->findChild<QSpinBox*>("pickerSaturation")->setValue(100);popup->findChild<QSpinBox*>("pickerHue")->setValue(240);
    QTemporaryDir snapshot;window.document().save(snapshot.filePath("autosave.json"),false);LightingDocument saved(catalog());saved.load(snapshot.filePath("autosave.json"));QCOMPARE(saved.state().layers[0].color,original);
    popup->reject();QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    QCOMPARE(history->index(),priorIndex);QCOMPARE(history->count(),priorCount);QVERIFY(history->canRedo());history->redo();QCOMPARE(window.document().state().layers[0].color,QColor(Qt::green));
    window.document().history()->setClean();
}

void EditorTest::auditWorkspace()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.findChild<QLabel*>("studioBrand"));QVERIFY(window.findChild<QAction*>("aboutLightingStudio"));QVERIFY(window.findChild<QMenu*>("addLayerMenu"));
    addEffect(window,EffectKind::Rain);window.findChild<QAction*>("workspaceEffects")->trigger();QCoreApplication::processEvents();
    auto* inspector=window.findChild<QTabWidget*>("layerInspectorTabs");inspector->setCurrentIndex(0);QVERIFY(window.findChild<QWidget*>("particleParameters")->isVisible());
    QVERIFY(window.findChild<QAction*>("showComponentLabels")->isVisible());QVERIFY(!window.findChild<QCheckBox*>("allLayerMotion"));
    QVERIFY(window.findChild<QPushButton*>("randomizeParticleSeed"));QVERIFY(window.findChild<QDoubleSpinBox*>("particleSeed")->isVisible());
    inspector->setCurrentIndex(1);QCoreApplication::processEvents();QSettings().setValue("editor/reduceMotion",false);
    auto* disclosure=window.findChild<QWidget*>("advancedMotion")->findChild<QToolButton*>();auto* turn=disclosure->findChild<QVariantAnimation*>();QVERIFY(turn);QSignalSpy motion(turn,&QVariantAnimation::stateChanged);
    QTest::mouseClick(disclosure,Qt::LeftButton);QVERIFY(!motion.isEmpty());QTRY_COMPARE(disclosure->property("arrowAngle").toDouble(),90.0);
    QSettings().setValue("editor/reduceMotion",true);QTest::mouseClick(disclosure,Qt::LeftButton);QCOMPARE(turn->state(),QAbstractAnimation::Stopped);QCOMPARE(disclosure->property("arrowAngle").toDouble(),0.0);
    auto* spacing=window.findChild<QSpinBox*>("gridSpacing");const int before=spacing->value();
    if(auto* stop=window.findChild<QSpinBox*>("paletteSnapPercent"))stop->setValue(5);QCOMPARE(spacing->value(),before);
    const auto revision=window.document().revision();auto* opacity=window.findChild<QSlider*>("layerTransparency");QCOMPARE(opacity->value(),100);
    opacity->setValue(25);QCOMPARE(window.document().state().layers[0].transparency,75);window.document().history()->undo();QCOMPARE(window.document().revision(),revision+2);
    window.resize(1060,720);QCoreApplication::processEvents();QVERIFY(window.findChild<QToolButton*>("workspacePanels")->isVisible());
    window.document().history()->setClean();
}

void EditorTest::objectLayersAndGestures()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.resize(1440,900);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("playPreview")->setChecked(false);
    window.findChild<QAction*>("newGroup")->trigger();
    auto& document=window.document();QCOMPARE(document.state().layers.size(),1);QVERIFY(document.state().layers[0].container);
    const auto root=document.state().layers[0].id;
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    auto drag=[&](QPointF from,QPointF to){QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(from).toPoint());QTest::mouseMove(canvas,canvas->viewportPoint(to).toPoint());QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(to).toPoint());};
    window.findChild<QPushButton*>("ellipseTool")->click();
    const auto revision=document.revision();QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());QCOMPARE(document.revision(),revision);QCOMPARE(document.state().layers.size(),1);
    drag({150,100},{300,250});QCOMPARE(document.state().layers.size(),2);QCOMPARE(document.state().layers.last().parentId,root);QCOMPARE(document.state().layers.last().effect,EffectKind::Circle);
    const auto first=document.state().layers.last().id;
    drag({340,120},{460,260});QCOMPARE(document.state().layers.size(),3);QCOMPARE(document.state().layers.last().parentId,root);
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");QCOMPARE(tree->topLevelItemCount(),1);QCOMPARE(tree->topLevelItem(0)->childCount(),2);
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({220,180}).toPoint());QCOMPARE(canvas->selection(),first);QCOMPARE(tree->currentItem()->data(0,Qt::UserRole).toUuid(),first);
    window.findChild<QComboBox*>("shapeFillMode")->setCurrentIndex(1);
    document.edit("Fill colors",[](auto& state){state.layers[1].gradientColors={Qt::red,Qt::blue};state.layers[1].gradientPositions={0,1};});
    QCOMPARE(document.state().layers.size(),3);QVERIFY(document.state().layers[1].gradientFill);QCOMPARE(document.state().layers[1].effect,EffectKind::Circle);
    const auto before=document.render();QCOMPARE(before.pixelColor(20,20).alpha(),0);QVERIFY(before.pixelColor(200,180).red()>before.pixelColor(270,180).red());
    document.history()->undo();document.history()->undo();QVERIFY(!document.state().layers[1].gradientFill);document.history()->redo();document.history()->redo();QCOMPARE(document.render(),before);
    window.findChild<QPushButton*>("rectangleTool")->click();const int count=document.history()->count();
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({50,40}).toPoint());QTest::mouseMove(canvas,canvas->viewportPoint({100,90}).toPoint());QTest::keyClick(canvas,Qt::Key_Escape);QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({100,90}).toPoint());
    QCOMPARE(document.history()->count(),count);QCOMPARE(document.state().layers.size(),3);QCOMPARE(document.render(),before);
    document.edit("Group opacity",[&](auto& state){state.layers[0].transparency=50;});QCOMPARE(document.render().pixelColor(200,180).alpha(),128);document.history()->undo();QCOMPARE(document.render(),before);
    QTemporaryDir directory;const auto path=directory.filePath("objects.json");document.save(path);LightingDocument loaded(catalog());loaded.load(path);QCOMPARE(loaded.render(),before);QCOMPARE(loaded.state().layers[1].parentId,root);
    QVERIFY_EXCEPTION_THROWN(document.edit("Invalid parent",[](auto& state){state.layers[1].parentId=QUuid::createUuid();}),std::invalid_argument);QCOMPARE(document.render(),before);
    QVERIFY(!window.findChild<QCheckBox*>("focusLiveHardware"));QVERIFY(!window.findChild<QAction*>("fitCanvas")->icon().isNull());QVERIFY(!window.findChild<QAction*>("zoomIn")->icon().isNull());QVERIFY(!window.findChild<QAction*>("zoomOut")->icon().isNull());
    window.findChild<QAction*>("workspaceLayout")->trigger();QVERIFY(window.findChild<QComboBox*>("previewChannel")->isVisible());
    window.findChild<QAction*>("workspaceEffects")->trigger();QCoreApplication::processEvents();QVERIFY(window.grab().save(artifactDirectory()+"/object-layers.png"));
    document.history()->setClean();
}

void EditorTest::unifiedEditorWorkflow()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{channelProfile()});window.resize(1440,900);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto& document=window.document();const auto first=document.addComponent("test.strip"),second=document.addComponent("test.strip");
    ChannelAssignment a;a.endpoint="first";a.profileId="test.device";a.channelId="Direct";a.software=true;a.placements={first};document.assignChannel(a);
    auto b=a;b.id=QUuid::createUuid();b.endpoint="second";b.placements={second};document.assignChannel(b);
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("playPreview")->setChecked(false);
    window.findChild<QAction*>("newGroup")->trigger();const auto root=document.state().layers.first().id;
    document.edit("Route layer",[&](auto& state){state.layers[0].allChannels=false;state.layers[0].channelTargets={a.id};});
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");auto* layout=window.findChild<LightingCanvas*>("layoutCanvas");
    auto* scope=window.findChild<QComboBox*>("previewChannel");scope->setCurrentIndex(scope->findData(a.id));
    auto* play=window.findChild<QPushButton*>("playPreview");auto* time=window.findChild<QDoubleSpinBox*>("previewTime");time->setValue(2);play->setChecked(true);
    window.findChild<QPushButton*>("gradientTool")->click();
    auto drag=[&](QPointF from,QPointF to){QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(from).toPoint());QTest::mouseMove(canvas,canvas->viewportPoint(to).toPoint());QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint(to).toPoint());};
    drag({80,110},{300,170});drag({100,280},{500,300});
    QCOMPARE(document.state().layers.size(),3);QCOMPARE(document.state().layers[1].parentId,root);QCOMPARE(document.state().layers[2].parentId,root);
    QVERIFY(play->isChecked());QVERIFY(time->value()>=2);QCOMPARE(scope->currentData().toUuid(),a.id);
    QCOMPARE(document.renderForChannel(b.id,2).pixelColor(320,200).alpha(),0);
    const auto primary=canvas->selection();canvas->selectMany({document.state().layers[1].id,document.state().layers[2].id},primary);
    QCOMPARE(window.findChild<QTreeWidget*>("effectLayers")->selectedItems().size(),2);canvas->selectMany({primary},primary);
    const auto selected=canvas->selection();canvas->zoomBy(1.2);const auto bounds=document.layoutBounds();const auto anchor=canvas->mapToGlobal(canvas->viewportPoint({0,0}).toPoint());
    QVERIFY(!window.findChild<QWidget*>("editorTargetGroup"));
    window.findChild<QAction*>("workspaceLayout")->trigger();QCoreApplication::processEvents();
    QVERIFY(layout->isVisible());QVERIFY(!canvas->isVisible());QVERIFY(QLineF(layout->mapToGlobal(layout->viewportPoint(bounds.topLeft()).toPoint()),anchor).length()<2);
    layout->select(first);
    for(int i=0;i<5;++i){auto* field=window.findChild<QDoubleSpinBox*>(QString("placement%1").arg(i));QVERIFY(field);QTRY_VERIFY(field->height()>=field->minimumSizeHint().height());if(i>0){auto* above=window.findChild<QDoubleSpinBox*>(QString("placement%1").arg(i-1));QVERIFY(field->geometry().top()>above->geometry().bottom());}}
    QCoreApplication::processEvents();QVERIFY(window.grab().save(artifactDirectory()+"/unified-components.png"));const auto origin=document.state().placements[0].origin;QTest::keyClick(layout,Qt::Key_Right,Qt::AltModifier);QCOMPARE(document.state().placements[0].origin,origin+QPointF(1,0));
    window.findChild<QAction*>("workspaceEffects")->trigger();QCoreApplication::processEvents();QVERIFY(canvas->isVisible());QCOMPARE(canvas->selection(),selected);QVERIFY(play->isChecked());QCOMPARE(scope->currentData().toUuid(),a.id);
    auto* overlay=window.findChild<QAction*>("showEffectComponents");QVERIFY(overlay->isVisible());overlay->trigger();
    QVERIFY(canvas->isVisible());QVERIFY(!overlay->isChecked());
    window.findChild<QAction*>("workspaceLayout")->trigger();QVERIFY(layout->isVisible());QVERIFY(!overlay->isVisible());
    window.findChild<QAction*>("workspaceEffects")->trigger();play->setChecked(false);
    QVERIFY(!window.findChild<QWidget*>("hardwarePreviewPanel")->isVisible());
    auto* navigation=window.findChild<QToolBar*>("workspaceNavigation");QVERIFY(window.findChild<QLabel*>("studioBrand")->isVisible());
    QVERIFY(window.grab().save(artifactDirectory()+"/unified-editor.png"));document.history()->setClean();
}

void EditorTest::selectionActionsAndLocks()
{
    LightingDocument document(catalog());const auto root=document.addEmptyLayer();
    const auto first=document.addLayer(EffectKind::Rectangle,root),second=document.addLayer(EffectKind::Circle,root),third=document.addLayer(EffectKind::Circle,root);
    document.edit("Fixture",[](auto& state){state.layers[1].center={100,100};state.layers[2].center={300,200};state.layers[3].center={500,300};for(auto& layer:state.layers)if(!layer.container)layer.extent={50,50};});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(1000,700);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.fitToView();canvas.selectMany({first,second,third},first);
    const auto before=document.history()->index();canvas.alignSelection("top");QCOMPARE(document.state().layers[2].center.y(),100.);QCOMPARE(document.state().layers[3].center.y(),100.);QCOMPARE(document.history()->index(),before+1);
    canvas.alignSelection("distribute-horizontal");QCOMPARE(document.state().layers[2].center.x(),300.);
    document.history()->undo();document.history()->undo();
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({100,100}).toPoint());QTest::mouseMove(&canvas,canvas.viewportPoint({120,130}).toPoint());QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({120,130}).toPoint());
    QVERIFY(QLineF(document.state().layers[1].center,QPointF(120,130)).length()<1);QVERIFY(QLineF(document.state().layers[2].center,QPointF(320,230)).length()<1);
    document.history()->undo();canvas.selectMany({first},first);canvas.lockSelection(true);const auto frozen=document.state().layers[1].center;
    QTest::keyClick(&canvas,Qt::Key_Right);QCOMPARE(document.state().layers[1].center,frozen);
    QTemporaryDir dir;const auto file=dir.filePath("locked.json");document.save(file);LightingDocument loaded(catalog());loaded.load(file);QVERIFY(loaded.state().layers[1].locked);QCOMPARE(loaded.render(),document.render());
    canvas.lockSelection(false);canvas.selectMany({first,second},first);const auto count=document.state().layers.size();canvas.duplicateSelection();QCOMPARE(document.state().layers.size(),count+2);QCOMPARE(canvas.selections().size(),2);
    canvas.deleteSelection();QCOMPARE(document.state().layers.size(),count);document.history()->undo();QCOMPARE(document.state().layers.size(),count+2);
    document.history()->undo();canvas.selectMany({first},first);
    QTest::mouseClick(&canvas,Qt::LeftButton,Qt::ShiftModifier,canvas.viewportPoint({300,200}).toPoint());QCOMPARE(canvas.selections().size(),2);
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({40,40}).toPoint());QTest::mouseMove(&canvas,canvas.viewportPoint({550,350}).toPoint());QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({550,350}).toPoint());QCOMPARE(canvas.selections().size(),3);
    const auto otherRoot=document.addEmptyLayer(),other=document.addLayer(EffectKind::Rectangle,otherRoot);
    document.edit("Group fixture",[&](auto& state){for(auto& layer:state.layers)if(layer.id==other){layer.center={600,50};layer.extent={50,50};}});
    const auto relative=document.state().layers[2].center-document.state().layers[1].center;
    canvas.selectMany({root,otherRoot},root);canvas.alignSelection("middle");QCOMPARE(document.state().layers[2].center-document.state().layers[1].center,relative);
    document.save(file);QFile json(file);QVERIFY(json.open(QIODevice::ReadOnly));auto malformed=QJsonDocument::fromJson(json.readAll()).object();json.close();auto layers=malformed["layers"].toArray();auto invalid=layers[0].toObject();invalid["locked"]="false";layers[0]=invalid;malformed["layers"]=layers;
    QVERIFY(json.open(QIODevice::WriteOnly));json.write(QJsonDocument(malformed).toJson());json.close();const auto unchanged=loaded.render();QVERIFY_EXCEPTION_THROWN(loaded.load(file),std::invalid_argument);QCOMPARE(loaded.render(),unchanged);
    LightingDocument devices(catalog());const auto a=devices.addComponent("test.strip"),b=devices.addComponent("test.strip"),c=devices.addComponent("test.strip");devices.edit("Fixture",[](auto& state){state.placements[1].origin={200,150};state.placements[2].origin={400,250};});
    LightingCanvas hardware(devices,LightingCanvas::Context::Layout);hardware.selectMany({a,b,c},a);hardware.alignSelection("middle");QCOMPARE(devices.state().placements[0].origin.y(),devices.state().placements[1].origin.y());QCOMPARE(devices.state().placements[1].origin.y(),devices.state().placements[2].origin.y());
    hardware.selectMany({a},a);hardware.lockSelection(true);devices.save(dir.filePath("device.json"));LightingDocument persisted(catalog());persisted.load(dir.filePath("device.json"));QVERIFY(persisted.state().placements[0].locked);
}

void EditorTest::overlapAndSmartGuides()
{
    LightingDocument document(catalog());const auto a=document.addLayer(EffectKind::Rectangle),b=document.addLayer(EffectKind::Rectangle);
    document.edit("Fixture",[](auto& state){state.layers[0].center={100,100};state.layers[0].extent={50,50};state.layers[1].center={100,100};state.layers[1].extent={150,150};});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(1000,700);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(a);canvas.fitToView();
    auto drag=[&](QPointF from,QPointF to,Qt::KeyboardModifiers modifiers=Qt::NoModifier){QTest::mousePress(&canvas,Qt::LeftButton,modifiers,canvas.viewportPoint(from).toPoint());QTest::mouseMove(&canvas,canvas.viewportPoint(to).toPoint());QTest::mouseRelease(&canvas,Qt::LeftButton,modifiers,canvas.viewportPoint(to).toPoint());};
    drag({100,100},{130,120});QCOMPARE(canvas.selection(),a);QVERIFY(QLineF(document.state().layers[0].center,QPointF(130,120)).length()<1);QCOMPARE(document.state().layers[1].center,QPointF(100,100));document.history()->undo();
    QTest::mouseClick(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint({100,100}).toPoint());QCOMPARE(canvas.selection(),b);
    bool menuChecked=false;QTimer::singleShot(0,&canvas,[&]{auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());if(menu){auto* pick=menu->actions().isEmpty() ? nullptr : menu->actions().first()->menu();menuChecked=pick && pick->actions().size()==2;if(menuChecked)pick->actions().last()->trigger();menu->close();}});
    QTest::mouseClick(&canvas,Qt::RightButton,Qt::NoModifier,canvas.viewportPoint({100,100}).toPoint());QVERIFY(menuChecked);QCOMPARE(canvas.selection(),a);
    document.edit("Guide fixture",[](auto& state){state.layers[1].center={300,200};state.layers[1].extent={50,50};});canvas.setSmartGuides(true);canvas.select(a);
    drag({100,100},{170,198});QCOMPARE(document.state().layers[0].center.y(),200.);document.history()->undo();canvas.select(a);
    drag({100,100},{170,198},Qt::AltModifier);QVERIFY(std::abs(document.state().layers[0].center.y()-198)<1);
}

void EditorTest::gradientMotionGeometry()
{
    EffectLayer gradient=layer(Qt::red);gradient.effect=EffectKind::LinearGradient;gradient.secondaryColor=Qt::blue;gradient.center={300,200};gradient.extent={200,100};gradient.driftX=100;gradient.driftY=40;
    QCOMPARE(effectTransform(gradient,0),effectTransform(gradient,2));QVERIFY(renderEffect(gradient,0)!=renderEffect(gradient,1));
    LightingDocument document(catalog());const auto id=document.addLayer(EffectKind::LinearGradient);document.edit("Fixture",[&](auto& state){gradient.id=id;state.layers[0]=gradient;});
    LightingCanvas canvas(document,LightingCanvas::Context::Effects);canvas.resize(1000,700);canvas.show();QVERIFY(QTest::qWaitForWindowExposed(&canvas));canvas.select(id);canvas.setPreviewFrame(document.render(2),2);canvas.fitToView();
    const auto from=effectTransform(gradient,2).map(QPointF(.5,0));const auto to=from+QPointF(40,0);
    QTest::mousePress(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint(from).toPoint());QTest::mouseMove(&canvas,canvas.viewportPoint(to).toPoint());QTest::mouseRelease(&canvas,Qt::LeftButton,Qt::NoModifier,canvas.viewportPoint(to).toPoint());
    QCOMPARE(document.state().layers.size(),1);QVERIFY(QLineF(effectTransform(document.state().layers[0],2).map(QPointF(.5,0)),to).length()<2);QCOMPARE(document.state().layers[0].driftX,100.);
}

void EditorTest::routedCompositionCache()
{
    LightingDocument document(catalog(),nullptr,{channelProfile()});
    const auto first=document.addComponent("test.strip"),second=document.addComponent("test.strip");
    ChannelAssignment a;a.endpoint="first";a.profileId="test.device";a.channelId="Direct";a.software=true;a.placements={first};document.assignChannel(a);
    auto b=a;b.id=QUuid::createUuid();b.endpoint="second";b.placements={second};document.assignChannel(b);
    const auto root=document.addEmptyLayer();const auto red=document.addLayer(EffectKind::StaticColor,root),blue=document.addLayer(EffectKind::StaticColor,root);
    document.edit("Route composition",[&](auto& state){for(auto& item:state.layers){if(item.id==root){item.allChannels=false;item.channelTargets={a.id};}if(item.id==red)item.color=Qt::red;if(item.id==blue)item.color=Qt::blue;}});
    const auto global=document.render(),routed=document.renderForChannel(a.id,0),other=document.renderForChannel(b.id,0);
    QCOMPARE(global,routed);QCOMPARE(global.pixelColor(320,200),QColor(Qt::blue));QCOMPARE(other.pixelColor(320,200).alpha(),0);
    QCOMPARE(routed.cacheKey(),document.renderForChannel(a.id,0).cacheKey());QCOMPARE(global.cacheKey(),routed.cacheKey());
    auto samples=document.sampleChannels(global);QCOMPARE(samples[a.id][0],QColor(Qt::blue));QCOMPARE(samples[b.id][0],QColor(Qt::black));
    document.edit("Swap objects",[](auto& state){state.layers.swapItemsAt(1,2);});QCOMPARE(document.render().pixelColor(320,200),QColor(Qt::red));
    document.history()->undo();QCOMPARE(document.render(),global);
    document.edit("Common clock",[&](auto& state){state.layers[0].allChannels=true;state.layers[0].channelTargets.clear();});
    QCOMPARE(document.renderForChannel(a.id,1).cacheKey(),document.renderForChannel(b.id,1).cacheKey());
    QElapsedTimer timer;timer.start();for(int i=0;i<30;++i){const auto frame=document.render(i/60.0);document.sampleChannels(frame,i/60.0);}qInfo()<<"Scoped/shared 30 frames:"<<timer.elapsed()<<"ms";
}

void EditorTest::screenEyedropperGeometry()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});addEffect(window,EffectKind::Circle);
    window.resize(1280,800);window.setWindowFlag(Qt::WindowStaysOnTopHint);window.show();window.raise();window.activateWindow();QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* inspector=window.findChild<QDockWidget*>("propertiesDock");
    QLabel sample(&window);sample.setStyleSheet("background:#123456;");sample.setGeometry(150,220,80,60);sample.show();sample.raise();
    QTest::qWait(150);const auto windowBounds=window.geometry(),inspectorBounds=inspector->geometry();
    auto* color=window.findChild<ColorEditor*>("sourceColor");const auto original=color->color();
    color->findChild<QPushButton*>()->click();auto* popup=color->findChild<QDialog*>("liveColorPicker");QVERIFY(popup);
    QPushButton* eyedropper=nullptr;for(auto* button:popup->findChildren<QPushButton*>())if(button->text()=="Color Picker...")eyedropper=button;
    QVERIFY(eyedropper);QVERIFY(!popup->findChild<QCheckBox*>("pickerRgbDetails"));QVERIFY(popup->findChild<QSpinBox*>("pickerRed")->isVisible());QCoreApplication::processEvents();
    QVERIFY(color->screen()->availableGeometry().contains(popup->geometry()));
    eyedropper->click();QCoreApplication::processEvents();
    const auto overlays=window.findChildren<QDialog*>("screenColorDialog");
    QCOMPARE(window.geometry(),windowBounds);QCOMPARE(inspector->geometry(),inspectorBounds);
    if(overlays.isEmpty())QCOMPARE(eyedropper->text(),QString("Screen capture unavailable"));
    else {
        qInfo()<<"Screen sampler windows:"<<overlays.size();
        QDialog* target=nullptr;const auto global=sample.mapToGlobal(sample.rect().center());
        for(auto* overlay:overlays) {
            QVERIFY(overlay->isWindow());QCOMPARE(overlay->geometry(),overlay->screen()->geometry());
            if(overlay->geometry().contains(global))target=overlay;
        }
        QVERIFY(target);QTest::mouseClick(target,Qt::LeftButton,Qt::NoModifier,target->mapFromGlobal(global));
        if(qEnvironmentVariableIsSet("STUDIO_TEST_DESKTOP_CAPTURE"))QCOMPARE(color->color(),QColor("#123456"));
        else qInfo()<<"Exact desktop color requires STUDIO_TEST_DESKTOP_CAPTURE=1 on an interactive desktop; geometry and accept/cancel are checked here.";
        for(auto* overlay:overlays)QVERIFY(!overlay->isVisible());QVERIFY(popup->isVisible());QVERIFY(color->screen()->availableGeometry().contains(popup->geometry()));
    }
    QCOMPARE(window.geometry(),windowBounds);QCOMPARE(inspector->geometry(),inspectorBounds);
    popup->reject();QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    QCOMPARE(color->color(),original);QCOMPARE(window.geometry(),windowBounds);QCOMPARE(inspector->geometry(),inspectorBounds);
    window.document().history()->setClean();
}

void EditorTest::activeLayerPickingAndCanvasControls()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.resize(1440,900);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.document().addComponent("test.strip");auto& doc=window.document();
    const auto lower=doc.addEmptyLayer(),small=doc.addLayer(EffectKind::Rectangle,lower);
    const auto upper=doc.addEmptyLayer(),cover=doc.addLayer(EffectKind::Rectangle,upper);
    doc.edit("Overlapping layers",[&](auto& state){for(auto& layer:state.layers){if(layer.id==small){layer.center={320,240};layer.extent={70,70};layer.color=Qt::red;}if(layer.id==cover){layer.center={320,200};layer.extent={600,360};layer.color=Qt::yellow;}}});
    window.findChild<QAction*>("workspaceEffects")->trigger();auto* play=window.findChild<QPushButton*>("playPreview");play->setChecked(false);
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");auto* components=window.findChild<LightingCanvas*>("layoutCanvas");
    auto* tree=window.findChild<QTreeWidget*>("effectLayers");
    const auto choose=[&](QUuid id){for(QTreeWidgetItemIterator it(tree);*it;++it)if((*it)->data(0,Qt::UserRole).toUuid()==id){tree->setCurrentItem(*it,0,QItemSelectionModel::ClearAndSelect);break;}QCoreApplication::processEvents();};
    choose(lower);canvas->fitToView();
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,240}).toPoint());QCOMPARE(canvas->selection(),small);
    // Clearing an object does not surrender the active layer to a covering layer.
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({140,180}).toPoint());QVERIFY(canvas->selection().isNull());
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,240}).toPoint());QCOMPARE(canvas->selection(),small);
    choose(lower);
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({200,150}).toPoint());QTest::mouseMove(canvas,canvas->viewportPoint({420,320}).toPoint());QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({420,320}).toPoint());
    QVERIFY(canvas->selections().contains(small));QVERIFY(!canvas->selections().contains(cover));
    choose(upper);QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,240}).toPoint());QCOMPARE(canvas->selection(),cover);
    auto* labels=window.findChild<QAction*>("showComponentLabels");QCOMPARE(labels->text(),QString("Labels"));
    auto* eye=canvas->findChild<QToolButton*>("canvasLabelsButton");QVERIFY(eye);QVERIFY(eye->isVisible());QCOMPARE(eye->defaultAction(),labels);
    QVERIFY(!window.findChild<QToolBar*>("previewToolbar")->actions().contains(labels));
    const auto anchor=canvas->viewportPoint({0,0});const auto before=canvas->grab().toImage();
    QTest::mouseClick(eye,Qt::LeftButton);QVERIFY(canvas->showLabels());QVERIFY(components->showLabels());const auto after=canvas->grab().toImage();
    const QRect caption(canvas->viewportPoint({60,95}).toPoint(),canvas->viewportPoint({240,125}).toPoint());
    const double dpr=canvas->devicePixelRatioF();const QRect pixels((QPointF(caption.topLeft())*dpr).toPoint(),(QPointF(caption.bottomRight())*dpr).toPoint());
    QVERIFY(before.copy(pixels)!=after.copy(pixels));QCOMPARE(canvas->viewportPoint({0,0}),anchor);
    QVERIFY(window.grab().save(artifactDirectory()+"/layers-component-labels.png"));
    window.findChild<QAction*>("workspaceLayout")->trigger();QCoreApplication::processEvents();
    auto* componentEye=components->findChild<QToolButton*>("canvasLabelsButton");QVERIFY(componentEye->isVisible());QVERIFY(componentEye->isChecked());
    const auto fixed=componentEye->pos();components->zoomBy(4);components->repaint();QCOMPARE(componentEye->pos(),fixed);
    QTest::mouseClick(componentEye,Qt::LeftButton);QVERIFY(!canvas->showLabels());QVERIFY(!components->showLabels());
    const auto iconColor=[&]{auto image=play->icon().pixmap(QSize(24,24)).toImage();return image.pixelColor(image.width()/2,image.height()/2);};
    QCOMPARE(play->text(),QString("Play"));QVERIFY(iconColor().green()>iconColor().red());QCOMPARE(play->accessibleName(),QString("Play preview"));
    QTest::mouseClick(play,Qt::LeftButton);QVERIFY(play->isChecked());QVERIFY(iconColor().red()>iconColor().green());QCOMPARE(play->accessibleName(),QString("Stop preview"));
    QTest::mouseClick(play,Qt::LeftButton);const auto held=window.previewSeconds();QTest::qWait(60);QCOMPARE(window.previewSeconds(),held);
    QVERIFY(window.grab().save(artifactDirectory()+"/canvas-header-controls.png"));doc.history()->setClean();
}

void EditorTest::explicitGroupCreationRules()
{
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.resize(1600,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("playPreview")->setChecked(false);
    auto& doc=window.document();auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");
    window.findChild<QToolButton*>("addLayer")->click();QVERIFY(!doc.state().layers.last().container);QCOMPARE(doc.state().layers.last().effect,EffectKind::Paint);QVERIFY(doc.state().layers.last().image.isNull());doc.history()->undo();
    window.findChild<QAction*>("newGroup")->trigger();const auto group=doc.state().layers.last().id;QVERIFY(doc.state().layers.last().container);
    int checked=0;
    for(const auto& definition:effectDefinitions())if(auto* action=window.findChild<QAction*>("create_"+definition.id)){
        canvas->select(group);const int index=doc.history()->index();action->trigger();
        QCOMPARE(doc.state().layers.size(),2);QCOMPARE(doc.state().layers.last().parentId,group);QCOMPARE(doc.history()->index(),index+1);
        const auto id=doc.state().layers.last().id;doc.history()->undo();QCOMPARE(doc.state().layers.size(),1);doc.history()->redo();QCOMPARE(doc.state().layers.last().id,id);doc.history()->undo();++checked;
    }
    QVERIFY(checked>20);
    canvas->select(group);window.findChild<QAction*>("create_circle")->trigger();const auto child=doc.state().layers.last().id;
    canvas->select(child);window.findChild<QAction*>("create_fireworks")->trigger();QCOMPARE(doc.state().layers.last().parentId,group);
    const auto root=doc.addLayer(EffectKind::Circle);canvas->select(root);window.findChild<QAction*>("create_linear")->trigger();QVERIFY(doc.state().layers.last().parentId.isNull());
    QCOMPARE(doc.creationParent(QUuid::createUuid()),QUuid{});QCOMPARE(doc.creationParent({}),QUuid{});
    canvas->select(group);doc.edit("Lock group",[&](auto& state){for(auto& layer:state.layers)if(layer.id==group)layer.locked=true;});
    QVERIFY(!window.findChild<QAction*>("create_circle")->isEnabled());QVERIFY(!window.findChild<QToolButton*>("addLayer")->isEnabled());const auto count=doc.state().layers.size();window.findChild<QAction*>("create_circle")->trigger();QCOMPARE(doc.state().layers.size(),count);
    doc.history()->undo();QVERIFY(window.findChild<QAction*>("create_circle")->isEnabled());
    // Existing source parents retain their rendering and sibling destinations; no migration runs on load.
    LightingDocument legacy(catalog());const auto oldRoot=legacy.addLayer(EffectKind::Circle),oldChild=legacy.addLayer(EffectKind::Plasma,oldRoot);const auto pixels=legacy.render(.25);
    QTemporaryDir directory;const auto path=directory.filePath("legacy-parent.json");legacy.save(path);LightingDocument loaded(catalog());loaded.load(path);QCOMPARE(loaded.render(.25),pixels);QCOMPARE(loaded.creationParent(oldChild),oldRoot);QCOMPARE(loaded.creationParent(oldRoot),oldRoot);
    doc.history()->setClean();
}

void EditorTest::compactInteractionContracts()
{
    SnapGrid{false,10}.save();LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};});window.resize(1600,960);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(!QPixmap(":/branding/dropdown-arrow.svg").isNull()); // Exercise deployed SVG decoding, not just resource presence.
    window.findChild<QAction*>("workspaceEffects")->trigger();window.findChild<QPushButton*>("playPreview")->setChecked(false);const auto id=window.document().addLayer(EffectKind::Circle);
    auto* canvas=window.findChild<LightingCanvas*>("effectsCanvas");canvas->select(id);QCoreApplication::processEvents();
    auto* options=window.findChild<QToolBar*>("drawingOptions");auto* hint=window.findChild<QLabel*>("toolHint");const auto origin=hint->mapToGlobal(QPoint(0,0));const int canvasTop=canvas->mapToGlobal(QPoint(0,0)).y(),height=options->height();
    for(const auto& name:{"pencilTool","lineTool","gradientTool","eraserTool","moveEffectTool"}){
        window.findChild<QPushButton*>(name)->click();QCoreApplication::processEvents();QCOMPARE(options->height(),height);QCOMPARE(canvas->mapToGlobal(QPoint(0,0)).y(),canvasTop);QCOMPARE(hint->mapToGlobal(QPoint(0,0)),origin);
    }
    auto* crop=window.findChild<QToolButton*>("cropImageTool");QVERIFY(!crop->isEnabled());QVERIFY(!crop->isChecked());QTest::keyClick(canvas,Qt::Key_C);QVERIFY(!crop->isChecked());
    auto* inspector=window.findChild<QStackedWidget*>("inspectorSurface");
    // Stylesheets paint through a transparent viewport even when QPalette::Base stays opaque.
    // Compare real pixels to a single surface blend, rather than asserting an unused palette role.
    for(const int yOffset:{20,40}) {
        auto* viewport=window.findChild<QTreeWidget*>("effectLayers")->viewport();
        const auto frame=window.grab().toImage();
        // Match the backing-store DPR: sampling a logical-resolution photo introduces interpolation differences.
        QPixmap background(frame.size());background.setDevicePixelRatio(frame.devicePixelRatio());background.fill(Qt::magenta);
        window.render(&background,QPoint(),QRegion(),QWidget::DrawWindowBackground);const auto bg=background.toImage();
        for(auto* area:{viewport,static_cast<QWidget*>(inspector)}){
            const QPoint local=area==viewport ? QPoint(area->width()/2,area->height()-yOffset) : QPoint(2,area->height()-yOffset);
            const QPoint point=area->mapTo(&window,local);
            QImage expected(1,1,QImage::Format_ARGB32_Premultiplied);expected.fill(bg.pixelColor((QPointF(point)*bg.devicePixelRatio()).toPoint()));QPainter painter(&expected);painter.fillRect(expected.rect(),QColor(9,22,37,180));painter.end();
            QCOMPARE(frame.pixelColor((QPointF(point)*frame.devicePixelRatio()).toPoint()),expected.pixelColor(0,0));
        }
    }
    QVERIFY(window.grab().save(artifactDirectory()+"/navigator-inspector-transparency.png"));
    QTest::keyPress(canvas,Qt::Key_Space);QCOMPARE(canvas->cursor().shape(),Qt::OpenHandCursor);
    const auto center=canvas->viewportPoint({320,200}).toPoint();QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,center);QCOMPARE(canvas->cursor().shape(),Qt::ClosedHandCursor);QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,center);QTest::keyRelease(canvas,Qt::Key_Space);QCOMPARE(canvas->cursor().shape(),Qt::ArrowCursor);
    bool contextual=false;connect(canvas,&LightingCanvas::contextMenuRequested,&window,[&](QMenu* menu,bool object){contextual=object && menu->actions().contains(window.findChild<QAction*>("duplicateSelection")) && menu->actions().contains(window.findChild<QAction*>("deleteSelection"));QTimer::singleShot(0,menu,&QMenu::close);});
    QTest::mouseClick(canvas,Qt::RightButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());QVERIFY(contextual);
    // A selected image alone enables Crop; switching to mask or a locked source cancels it.
    const auto image=window.document().addLayer(EffectKind::Image);window.document().edit("Image fixture",[&](auto& state){auto& layer=state.layers.last();layer.image=QImage(100,100,QImage::Format_ARGB32_Premultiplied);layer.image.fill(Qt::blue);});canvas->select(image);QVERIFY(crop->isEnabled());crop->click();QVERIFY(crop->isChecked());
    window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(2);QVERIFY(!crop->isEnabled());QVERIFY(!crop->isChecked());window.findChild<QTabWidget*>("layerInspectorTabs")->setCurrentIndex(0);
    window.document().edit("Lock image",[&](auto& state){state.layers.last().locked=true;});QVERIFY(!crop->isEnabled());window.document().history()->undo();
    auto* menu=window.findChild<QMenu*>("effectLibraryMenu");menu->popup(window.findChild<QToolButton*>("sourcesTool")->mapToGlobal(QPoint(32,0)));QCoreApplication::processEvents();
    auto* search=window.findChild<QLineEdit*>("effectLibrarySearch");auto* results=window.findChild<QListWidget*>("effectLibraryResults");search->setText("not-a-real-effect");QVERIFY(!results->currentItem());
    const int before=window.document().state().layers.size();QTest::keyClick(search,Qt::Key_Return);QCOMPARE(window.document().state().layers.size(),before);
    search->setText("Plasma");QVERIFY(results->currentItem());QCOMPARE(results->currentItem()->text(),QString("Plasma"));QTest::keyClick(search,Qt::Key_Down);QCOMPARE(QApplication::focusWidget(),results);QTest::keyClick(results,Qt::Key_Return);QCOMPARE(window.document().state().layers.size(),before+1);QVERIFY(!menu->isVisible());
    window.resize(1440,940);QCoreApplication::processEvents();
    QVERIFY(window.findChild<QToolButton*>("zoomMenuButton")->isVisible());
    window.resize(1060,720);QCoreApplication::processEvents();QVERIFY(window.findChild<QToolButton*>("workspacePanels")->isVisible());
    window.document().history()->setClean();
}

void EditorTest::canvasTeardownWithActiveGesture()
{
    // Native Qt delivers focus/hide callbacks during teardown; none may read a destroyed model.
    for(int mode=0;mode<4;++mode){
        auto window=std::make_unique<LightingWindow>(catalog(),[]{return QVector<ProfileCandidate>{};});window->resize(1440,940);window->show();QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        window->findChild<QAction*>("workspaceEffects")->trigger();window->findChild<QPushButton*>("playPreview")->setChecked(false);
        window->document().addLayer(EffectKind::Circle);auto* canvas=window->findChild<LightingCanvas*>("effectsCanvas");
        if(mode==1)canvas->setTool(LightingCanvas::Tool::Pan);
        if(mode==2){window->document().addLayer(EffectKind::Image);window->document().edit("Image fixture",[](auto& state){state.layers.last().image=QImage(100,100,QImage::Format_ARGB32_Premultiplied);state.layers.last().image.fill(Qt::blue);});canvas->select(window->document().state().layers.last().id);window->findChild<QToolButton*>("cropImageTool")->click();}
        if(mode==3){
            window->findChild<QAction*>("workspaceLayout")->trigger();window->document().addComponent("test.strip");canvas=window->findChild<LightingCanvas*>("layoutCanvas");
            canvas->findChild<QPushButton*>("canvasFullscreenButton")->click();QCoreApplication::processEvents();QCOMPARE(canvas->window()->objectName(),QString("canvasFullscreen"));
        }
        canvas->setFocus();QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,canvas->viewportPoint({320,200}).toPoint());
        bool documentAlive=true,lateEvent=false;
        class TeardownProbe final:public QObject {
            bool& alive_;bool& late_;
        public:
            TeardownProbe(bool& alive,bool& late,QObject* parent):QObject(parent),alive_(alive),late_(late){}
            bool eventFilter(QObject*,QEvent* event)override{if(!alive_ && (event->type()==QEvent::Hide || event->type()==QEvent::FocusOut))late_=true;return false;}
        };
        auto* probe=new TeardownProbe(documentAlive,lateEvent,canvas);canvas->installEventFilter(probe);
        connect(&window->document(),&QObject::destroyed,probe,[&]{documentAlive=false;});
        window.reset();QVERIFY(!documentAlive);QVERIFY(!lateEvent);
    }
}

void EditorTest::componentFolderMoveKeepsProjects()
{
    // CodeRabbit PR #10: "Move components" moved every *.json, so a project saved in the component folder
    // left with them.
    QSettings().remove("components/userFolder");
    const auto cleanup=qScopeGuard([]{QSettings().remove("components/userFolder");});
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto source=temporary.filePath("Source"), target=temporary.filePath("Target");
    QVERIFY(QDir().mkpath(source));
    auto a=catalog().first(); a.id="custom.a"; a.name="Alpha"; writeComponentFile(source,a);
    { QFile project(source+"/Desk.lighting.json"); QVERIFY(project.open(QIODevice::WriteOnly)); project.write("{\"schemaVersion\":26}"); }
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,source);
    QString question; window.confirmMoveComponents=[&](const QString& text){question=text;return true;};
    QVERIFY(window.setComponentFolder(target));
    QVERIFY2(question.startsWith("Move 1 component file(s)"),qPrintable(question));
    QVERIFY(QFileInfo::exists(source+"/Desk.lighting.json"));
    QVERIFY(!QFileInfo::exists(target+"/Desk.lighting.json"));
    QVERIFY(componentFilePath(source,"custom.a").isEmpty());
    QVERIFY(window.document().customComponents().contains("custom.a"));
    QCOMPARE(QSettings().value("components/userFolder").toString(),target);
}

void EditorTest::independentCopyIsAProduct()
{
    // CodeRabbit PR #10: "Save as new" from a placement variant kept its baseId, so "Remove copies..."
    // offered to delete the new library product.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto library=temporary.filePath("Lib"); QVERIFY(QDir().mkpath(library));
    LightingDocument document(catalog(),nullptr,{},library);
    auto variant=catalog().first(); variant.baseId=variant.id; variant.name="My arrangement";
    const auto id=document.saveComponentCopy(variant);
    QVERIFY(document.customComponents().value(id).baseId.isEmpty());
    QVERIFY(!document.placementCopiesInLibrary().contains(id));
}

void EditorTest::libraryFreeProjectsReopen()
{
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    // CodeRabbit PR #10: without a library the whole catalog was embedded; 213 shipped + 50 own parts
    // saved fine but failed the 256-entry check on open.
    {
        LightingDocument document(shippedCatalog());
        auto own=catalog().first();
        for(int i=0;i<50;++i) { own.id=QString("custom.own%1").arg(i); own.name=own.id; document.defineComponent(own); }
        document.addComponent("custom.own0");
        const auto file=temporary.filePath("many.lighting.json"); document.save(file);
        LightingDocument reopened(shippedCatalog()); reopened.load(file);
        QCOMPARE(reopened.customComponents().size(),50);
        QCOMPARE(reopened.state().placements.first().componentId,QString("custom.own0"));
    }
    // CodeRabbit PR #10: with a Chase layer only placed parts were embedded; an unplaced own part was lost.
    {
        LightingDocument document(catalog());
        auto own=catalog().first(); own.id="custom.unplaced"; own.name="Unplaced";
        document.defineComponent(own);
        document.addComponent(catalog().first().id);
        document.addLayer(EffectKind::Chase);
        const auto file=temporary.filePath("chase.lighting.json"); document.save(file);
        LightingDocument reopened(catalog()); reopened.load(file);
        QVERIFY(reopened.customComponents().contains("custom.unplaced"));
    }
}

void EditorTest::libraryOnlyCopyNeedsSave()
{
    // CodeRabbit PR #10: a project of an earlier build that references a folder-held placement copy which
    // already has a baseId stayed clean, so "Remove copies..." could delete the only copy it needs.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto library=temporary.filePath("Lib"); QVERIFY(QDir().mkpath(library));
    auto copy=catalog().first(); copy.id="custom.arranged"; copy.name="Arranged"; copy.baseId=catalog().first().id;
    copy.positions[0]+=QPointF(0,1);
    writeComponentFile(library,copy);
    const auto file=temporary.filePath("old.lighting.json");
    {
        LightingDocument document(catalog(),nullptr,{},library);
        document.addComponent(copy.id);
        document.save(file);
    }
    // The earlier build referenced the folder copy instead of embedding it.
    QFile project(file); QVERIFY(project.open(QIODevice::ReadOnly));
    auto root=QJsonDocument::fromJson(project.readAll()).object(); project.close();
    root.remove("components");
    QVERIFY(project.open(QIODevice::WriteOnly|QIODevice::Truncate)); project.write(QJsonDocument(root).toJson()); project.close();
    LightingDocument reopened(catalog(),nullptr,{},library); reopened.load(file);
    QVERIFY(!reopened.history()->isClean());
    QVERIFY(!reopened.placementCopiesInLibrary().contains(copy.id));
}

void EditorTest::settingsFolderMigratesLegacyLibrary()
{
    // CodeRabbit PR #10: choosing the first folder in Settings skipped the migration of the old
    // custom-components.json, and later starts never tried again because a folder was set.
    QSettings().remove("components/userFolder");
    const auto cleanup=qScopeGuard([]{QSettings().remove("components/userFolder");});
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto legacy=temporary.filePath("custom-components.json"), folder=temporary.filePath("Mine");
    auto own=catalog().first(); own.id="custom.legacy"; own.name="Legacy part";
    { QFile file(legacy); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(QJsonArray{own.toJson()}).toJson()); }
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,QString());
    window.setLegacyComponentLibrary(legacy);
    QVERIFY(window.setComponentFolder(folder));
    QVERIFY(window.document().customComponents().contains("custom.legacy"));
}

void EditorTest::bundledVariantIdConflict()
{
    // CodeRabbit PR #10: a changed shipped part gets a derived "<id>.<sha256>" ID; a later bundle entry that
    // carries exactly that ID with other geometry replaced it silently.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto product=catalog().first();
    LightingDocument document(catalog()); document.addComponent(product.id);
    const auto file=temporary.filePath("p.lighting.json"); QJsonArray playing; document.save(file,false,nullptr,&playing);
    auto changed=product; changed.positions[0]={0,4};
    auto impostor=product; impostor.positions[0]={0,8};
    impostor.id=product.id+"."+QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(changed.toJson()).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
    LightingDocument service(catalog());
    QVERIFY_EXCEPTION_THROWN(service.load(file,QJsonArray{changed.toJson(),impostor.toJson()}),std::invalid_argument);
}

void EditorTest::migrationRetryReusesCopy()
{
    // CodeRabbit PR #10: a retry after a failed migration found "<id>.own" taken and wrote "<id>.own2".
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    auto edited=catalog().first(); edited.positions[0]={0,9}; edited.name="My edited strip";
    const auto legacy=temporary.filePath("custom-components.json"), target=temporary.filePath("Migrated");
    for(int run=0;run<2;++run) {
        { QFile file(legacy); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QJsonDocument(QJsonArray{edited.toJson()}).toJson()); }
        migrateLibraryFile(legacy,target,catalog(),nullptr);
    }
    QCOMPARE(readComponentFolder(target,catalog()).components.size(),1);
}

void EditorTest::migratedProjectOpensWithoutLock()
{
    // CodeRabbit PR #10: reopening an old project whose parts the library already holds still demanded the
    // write lock, so a read-only or busy library blocked it.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const auto library=temporary.filePath("Lib"); QVERIFY(QDir().mkpath(library));
    auto own=catalog().first(); own.id="custom.old"; own.name="Old part";
    const auto file=temporary.filePath("old.lighting.json");
    {
        LightingDocument old(catalog()); old.defineComponent(own); old.addComponent(own.id); old.save(file);
    }
    QFile saved(file); QVERIFY(saved.open(QIODevice::ReadOnly));
    QVERIFY(QJsonDocument::fromJson(saved.readAll()).object().value("schemaVersion").toInt()<25); saved.close();
    { LightingDocument first(catalog(),nullptr,{},library); first.load(file); } // migrates once
    QLockFile busy(QDir(library).filePath(".library.lock")); QVERIFY(busy.tryLock());
    LightingDocument again(catalog(),nullptr,{},library);
    again.load(file);
    QCOMPARE(again.state().placements.first().componentId,own.id);
}

void EditorTest::quickCreateKeepsListTidy()
{
    // CodeRabbit PR #10: with "My components" already listed, quick create added a second heading, and a part
    // that does not fit (dialog stays open) showed even under a type filter it does not match.
    QTemporaryDir temporary; QVERIFY(temporary.isValid());
    const QVariantMap jargb{{"channelId","JARGB1"}};
    HeaderChoice small{"JARGB_V2_1",jargb,8,0};
    auto mine=catalog().first(); mine.id="custom.mine"; mine.name="Mine"; mine.category="Fans";
    HardwarePicker picker(catalog(),{{mine.id,mine}},{small},jargb);
    picker.saveComponent=[&](const ComponentDefinition& definition){ auto saved=definition; saved.id="custom.long"; return saved.id; };
    auto* list=picker.findChild<QListWidget*>("hardwareProducts");
    const auto headings=[&]{ int n=0; for(int i=0;i<list->count();++i) if(list->item(i)->text()=="My components") ++n; return n; };
    QCOMPARE(headings(),1);
    picker.findChild<QComboBox*>("hardwareCategory")->setCurrentText("Fans");
    picker.findChild<QPushButton*>("attachNewComponent")->click();
    picker.findChild<QLineEdit*>("quickName")->setText("Long strip");
    picker.findChild<QToolButton*>("quickType_Strips")->click();
    picker.findChild<QSpinBox*>("quickAddresses")->setValue(12);
    picker.findChild<QPushButton*>("quickCreateAttach")->click();
    QVERIFY(picker.result()!=int(QDialog::Accepted)); // 12 addresses do not fit 8
    QCOMPARE(headings(),1);
    QVERIFY(list->currentItem()); QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(),QString("custom.long"));
    QVERIFY(!list->currentItem()->isHidden());
    for(int i=0;i<list->count();++i) if(!list->item(i)->isHidden() && !list->item(i)->data(Qt::UserRole).toString().isEmpty())
        QVERIFY2(list->item(i)->data(Qt::UserRole).toString()=="custom.long",qPrintable(list->item(i)->text()));
}

void EditorTest::fitFollowsHiddenParts()
{
    // CodeRabbit PR #10: with Fit active, a distant part that disconnects left the remaining one small and off
    // centre until Fit was clicked again.
    LightingDocument doc(catalog());
    const auto a=doc.addComponent("test.strip"), b=doc.addComponent("test.strip");
    doc.edit("Spread",[&](LightingState& state){ for(auto& placement:state.placements) if(placement.id==b) placement.origin+=QPointF(3000,2000); });
    LightingCanvas canvas(doc,LightingCanvas::Context::Layout); canvas.resize(900,600); canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    const auto spacing=[&]{
        const auto points=doc.componentPoints(*std::find_if(doc.state().placements.cbegin(),doc.state().placements.cend(),[&](const auto& p){return p.id==a;}));
        return QLineF(canvas.viewportPoint(points.value(0)),canvas.viewportPoint(points.value(2))).length();
    };
    const double before=spacing();
    canvas.setDisconnectedPlacements({b},false);
    QVERIFY2(spacing()>before*3,qPrintable(QString("%1 -> %2").arg(before).arg(spacing())));
}

void EditorTest::disconnectedPartIsReadOnly()
{
    // CodeRabbit PR #10: a disconnected part selected through the tree still had editable position fields.
    LightingWindow window(catalog(),[]{return QVector<ProfileCandidate>{};},nullptr,{},false,QString());
    const auto id=window.document().addComponent("test.strip");
    auto* canvas=window.findChild<LightingCanvas*>("layoutCanvas"); QVERIFY(canvas);
    auto* x=window.findChild<QDoubleSpinBox*>("placement0"); QVERIFY(x);
    canvas->select(id); QVERIFY(x->isEnabled());
    canvas->select({});
    canvas->setDisconnectedPlacements({id},true);
    canvas->select(id);
    QVERIFY(!x->isEnabled());
    window.document().history()->setClean();
}

void EditorTest::matrixRowsAndColumns()
{
    // Owner request 2026-11-29: a Strimer is several LED rows side by side. Matrix takes a column count (rows
    // follow, the last row may be shorter) and is wired zigzag: row 1 left to right, row 2 back.
    const ComponentDraft empty;
    const auto strimer=withShape(empty,DraftShape::Matrix,120,20);
    QCOMPARE(strimer.positions.size(),120);
    QSet<double> rows; for(const auto& point:strimer.positions) rows.insert(point.y());
    QCOMPARE(rows.size(),6);
    QCOMPARE(strimer.positions[19],QPointF(19,0)); QCOMPARE(strimer.positions[20],QPointF(19,1)); // zigzag turn
    QCOMPARE(strimer.positions[39],QPointF(0,1)); QCOMPARE(strimer.positions[40],QPointF(0,2));
    const auto uneven=withShape(empty,DraftShape::Matrix,10,4); // 4 + 4 + 2
    QCOMPARE(uneven.positions[7],QPointF(0,1)); QCOMPARE(uneven.positions[8],QPointF(0,2)); QCOMPARE(uneven.positions[9],QPointF(1,2));
    QCOMPARE(withShape(empty,DraftShape::Matrix,9).positions[3],QPointF(2,1)); // default stays square, zigzag too
    // The editor: Rows and Columns follow each other and arrange the existing LEDs.
    LightingDocument document(catalog());
    ComponentEditorPage page(document,catalog()); page.openLibrary();
    page.findChild<QPushButton*>("componentNew")->click();
    page.findChild<QSpinBox*>("componentShapeCount")->setValue(120);
    page.findChild<QPushButton*>("componentShapeStrip")->click();
    auto* rowsField=page.findChild<QDoubleSpinBox*>("componentMatrixRows"); auto* columnsField=page.findChild<QDoubleSpinBox*>("componentMatrixColumns");
    QVERIFY(rowsField && columnsField);
    // Rows and Columns belong to Matrix only; the buttons show which shape the part has (owner decision 2026-11-30).
    auto* box=page.findChild<QWidget*>("componentMatrixBox"); auto* matrix=page.findChild<QPushButton*>("componentShapeMatrix");
    auto* strip=page.findChild<QPushButton*>("componentShapeStrip");
    QVERIFY(strip->isChecked() && !matrix->isChecked() && box->isHidden());
    matrix->click(); QVERIFY(matrix->isChecked() && !strip->isChecked() && !box->isHidden());
    matrix->click(); QVERIFY(matrix->isChecked()); // a second click keeps it
    QCOMPARE(columnsField->value(),11.0);
    rowsField->setValue(6); QCOMPARE(columnsField->value(),20.0);
    QSet<double> shown; for(const auto& point:page.draft().positions) shown.insert(point.y());
    QCOMPARE(shown.size(),6); QCOMPARE(page.draft().positions.size(),120);
    columnsField->setValue(40); QCOMPARE(rowsField->value(),3.0);
    rowsField->setValue(7); QCOMPARE(columnsField->value(),18.0); // 7 rows of 18 hold 120, the last one shorter
    // 120 LEDs never make 13 rows: the next lower count is taken, stepping up from 12 goes on to 14.
    rowsField->setValue(13); QCOMPARE(rowsField->value(),12.0);
    rowsField->stepUp(); QCOMPARE(rowsField->value(),14.0);
    rowsField->stepDown(); QCOMPARE(rowsField->value(),12.0);
    for(int count=1;count<=130;++count) for(int rows=1;rows<count;) { // every step up leads further, up to one LED per row
        const int next=(count+columnsForRows(count,rows+1,rows)-1)/columnsForRows(count,rows+1,rows);
        QVERIFY(next>rows); rows=next;
    }
    // One drag is one undo step; one row stays a matrix while it is set, undo reads the shape from the LEDs.
    QSlider* slider=nullptr;
    for(auto* item:box->findChildren<QSlider*>()) if(item->property("numericField").value<QObject*>()==columnsField) slider=item;
    QVERIFY(slider);
    const auto beforeDrag=page.draft();
    slider->setSliderDown(true); slider->setValue(700); slider->setValue(400); slider->setValue(1000); slider->setSliderDown(false);
    QCOMPARE(columnsField->value(),120.0); QCOMPARE(rowsField->value(),1.0); QVERIFY(!box->isHidden());
    page.show(); QVERIFY(QTest::qWaitForWindowActive(&page));
    QTest::keyClick(&page,Qt::Key_Z,Qt::ControlModifier);
    QCOMPARE(page.draft().positions,beforeDrag.positions);
    QCOMPARE(columnsField->value(),10.0); QVERIFY(matrix->isChecked());
    page.resize(1450,900); QCoreApplication::processEvents();
    QVERIFY(page.grab().save(artifactDirectory()+"/r54-matrix-sliders.png"));
    // Detection on saved parts: every shape is found again, moved LEDs have none.
    for(const auto shape:{DraftShape::Matrix,DraftShape::Strip,DraftShape::Ring,DraftShape::Frame,DraftShape::LShape,DraftShape::UShape})
        QVERIFY(detectedShape(withShape(empty,shape,24,5))==shape);
    auto moved=withShape(empty,DraftShape::Matrix,24,5); moved.positions[3].ry()+=.5;
    QVERIFY(!detectedShape(moved));
    QCOMPARE(matrixColumns(withShape(empty,DraftShape::Matrix,120,24)),24);
    page.askUnsaved=[](const QString&){return QMessageBox::Discard;};
}

void EditorTest::strimersHaveTheirOwnCategory()
{
    // Owner decision 2026-11-29: Strimers are rows of LEDs, not plain cables; Add LED continues the row as on strips.
    ComponentDefinition strimer; strimer.id="fixture.strimer"; strimer.name="Lian Li ATX Strimer Plus";
    for(int i=0;i<4;++i){strimer.positions.append({i*kStripTile,0});strimer.mapping.append(i);}
    QCOMPARE(hardwareCategory(strimer),QString("Strimers"));
    QCOMPARE(hardwareArtworkCategory(strimer),QString("Cables")); // still drawn as a lit cable
    ComponentDraft draft=ComponentDraft::fromDefinition(strimer);
    QCOMPARE(stripNextPosition(draft),std::optional<QPointF>(QPointF(4*kStripTile,0)));
}

#include "test_editor.moc"

void EditorTest::projectSuffixEnforced()
{
    QCOMPARE(withProjectSuffix("C:/p/a.lighting.json"), QString("C:/p/a.lighting.json"));
    QCOMPARE(withProjectSuffix("C:/p/a.LIGHTING.JSON"), QString("C:/p/a.LIGHTING.JSON"));
    QCOMPARE(withProjectSuffix("C:/p/a.json"), QString("C:/p/a.lighting.json"));
    QCOMPARE(withProjectSuffix("C:/p/a"), QString("C:/p/a.lighting.json"));
    QCOMPARE(withProjectSuffix("C:/p/a.backup"), QString("C:/p/a.backup.lighting.json"));
}
