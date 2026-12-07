#include "EffectRenderer.h"
#include "LightingDocument.h"
#include <QPainter>
#include <QPainterPath>
#include <QHash>
#include <QTransform>
#include <QRandomGenerator>
#include <QSemaphore>
#include <array>
#include <QThread>
#include <QThreadPool>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
constexpr double pi = 3.14159265358979323846;
double noise2d(double x,double y,quint32 seed)
{
    const int ix=int(std::floor(x)),iy=int(std::floor(y));
    auto sample=[seed](int x,int y) {
        quint32 hash=quint32(x)*374761393u+quint32(y)*668265263u+seed*1442695041u;
        hash=(hash^(hash>>13))*1274126177u;hash^=hash>>16;
        return (hash&0xffffff)/double(0xffffff);
    };
    const double fx=x-ix,fy=y-iy,sx=fx*fx*(3-2*fx),sy=fy*fy*(3-2*fy);
    const double top=sample(ix,iy)*(1-sx)+sample(ix+1,iy)*sx;
    const double bottom=sample(ix,iy+1)*(1-sx)+sample(ix+1,iy+1)*sx;
    return top*(1-sy)+bottom*sy;
}
QPainterPath polygon(int vertices, double inner = 0)
{
    QPainterPath path;
    const int count = inner > 0 ? vertices * 2 : vertices;
    for (int i = 0; i < count; ++i) {
        const double angle = 2 * pi * i / count - pi / 2;
        const double radius = inner > 0 && i % 2 ? inner : 0.5;
        const QPointF point(radius * std::cos(angle), radius * std::sin(angle));
        if (i == 0) path.moveTo(point); else path.lineTo(point);
    }
    path.closeSubpath();
    return path;
}
QRgb interpolate(QRgb from, QRgb to, double t)
{
    // Interpolate premultiplied channels, avoiding color halos at transparent stops.
    return qRgba(qRound(qRed(from) + (qRed(to) - qRed(from)) * t),
        qRound(qGreen(from) + (qGreen(to) - qGreen(from)) * t),
        qRound(qBlue(from) + (qBlue(to) - qBlue(from)) * t),
        qRound(qAlpha(from) + (qAlpha(to) - qAlpha(from)) * t));
}
}

const QVector<EffectDefinition>& effectDefinitions()
{
    static const QVector<EffectDefinition> definitions{
        {EffectKind::Paint, "paint", "Paint layer", .25, 80, "Paint pixels with the drawing tools. Source and mask remain independently editable."},
        {EffectKind::StaticColor, "static", "Static Color", .25, 80, "One solid color across the canvas."},
        {EffectKind::LinearGradient, "linear", "Linear Gradient", .25, 80, "Colors follow a straight line. Drag the gradient endpoints to set its direction and length."},
        {EffectKind::RadialGradient, "radial", "Radial Gradient", .25, 80, "Colors spread from the center outwards. Resize and move the source to place the glow."},
        {EffectKind::ConicalGradient, "conical", "Conical Gradient", .25, 80, "Colors wrap around the source center like a color wheel."},
        {EffectKind::Stripes, "stripes", "Stripes", .25, 80, "Repeating hard color bands. Repetitions controls their count."}, {EffectKind::Waves, "waves", "Waves", .25, 80, "Repeating smooth color waves along the gradient direction."},
        {EffectKind::Rectangle, "rectangle", "Rectangle", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."}, {EffectKind::Circle, "circle", "Circle", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."}, {EffectKind::Ring, "ring", "Ring", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."},
        {EffectKind::Star, "star", "Star", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."}, {EffectKind::Heart, "heart", "Heart", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."},
        {EffectKind::Triangle, "triangle", "Triangle", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."}, {EffectKind::Hexagon, "hexagon", "Hexagon", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."},
        {EffectKind::Diamond, "diamond", "Diamond", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."}, {EffectKind::Cross, "cross", "Cross", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."},
        {EffectKind::Moon, "moon", "Moon", .25, 80, "An editable shape with solid or gradient fill, geometry and a separate mask."}, {EffectKind::Image, "image", "Image", .25, 80, "An imported image with editable fit, crop, geometry and mask."},
        {EffectKind::Rain, "rain", "Particle Rain", .25, 80, "Seeded falling particles with adjustable count, speed and size."}, {EffectKind::Orbit, "orbit", "Particle Orbit", .25, 80, "Particles travel around the source center."},
        {EffectKind::Fireflies, "fireflies", "Fireflies", .25, 80, "Seeded drifting, flickering points of light."}, {EffectKind::Burst, "burst", "Particle Burst", .25, 80, "Short particle cohorts explode outward with seeded velocities, gravity and fading. Trails are optional."},
        {EffectKind::Pinwheel, "pinwheel", "Gradient Pinwheel", .25, 80, "Repeating color sectors around the center. Positive speed rotates clockwise; negative reverses."}, {EffectKind::Spiral, "spiral", "Spiral", .25, 80, "A rotating spiral. Repetitions controls its winding; signed speed controls direction."},
        {EffectKind::Visor, "visor", "Visor", .25, 80, "A soft band sweeps back and forth across the source."}, {EffectKind::SineWave, "sine-wave", "Sine Wave", .25, 80, "A moving sine wave. Width, amplitude and repetitions control its shape."},
        {EffectKind::Dna, "dna", "DNA", .25, 80, "Two moving sine waves connected by rungs."}, {EffectKind::PixelFill, "pixel-fill", "Pixel Fill", .25, 80, "Cells fill in rows, snake or spiral order, then restart."},
        {EffectKind::Voronoi, "voronoi", "Voronoi", .1, 80, "Moving sites divide the canvas into colored cells. Distance changes how cell boundaries form."}, {EffectKind::Fireplace, "fireplace", "Fireplace", .1, 80, "Rising flame texture. Detail controls texture density; height stretches the flames."},
        {EffectKind::Aurora, "aurora", "Aurora", .08, 80, "Legacy wave source retained for existing projects. Use Sine Wave for new ribbon layouts."}, {EffectKind::LavaLamp, "lava-lamp", "Lava Lamp", .08, 80, "Soft blobs merge and separate. Blob count and seed change their layout.", 6},
        {EffectKind::Checkerboard, "checkerboard", "Checkerboard", .1, 80, "A moving checker pattern. Grid size controls the number of cells per axis."}, {EffectKind::Kaleidoscope, "kaleidoscope", "Kaleidoscope", .1, 80, "Mirrored radial color patterns. Repetitions controls the number of symmetric sectors."},
        {EffectKind::Plasma, "plasma", "Plasma", .1, 80, "Smooth flowing colors formed by overlapping animated sine fields."}, {EffectKind::Ripples, "ripples", "Ripples", .1, 80, "Concentric color rings. Positive speed expands them; negative contracts them."},
        {EffectKind::Lightning, "lightning", "Lightning", .25, 3, "Seeded branching lightning flashes. Flash rate, bolt count and width shape the discharge."},
        {EffectKind::Chase, "chase", "Chase", .25, 80, "Move a band of color along the configured LED addresses of each output."},
        {EffectKind::Starfield, "starfield", "Starfield", .25, 120, "Stars approach through perspective depth, accelerating and growing towards the viewer."},
        {EffectKind::Radar, "radar", "Radar", .2, 80, "A rotating radar beam. Speed is revolutions per minute: positive clockwise, negative counterclockwise."}, {EffectKind::Fireworks, "fireworks", "Fireworks", .25, 320, "Staggered launches explode into fading ballistic spark trails."}
    };
    return definitions;
}
const EffectDefinition& effectDefinition(EffectKind kind)
{
    for (const auto& definition : effectDefinitions()) if (definition.kind == kind) return definition;
    throw std::invalid_argument("Unknown effect kind");
}
const EffectDefinition& effectDefinition(const QString& id)
{
    for (const auto& definition : effectDefinitions()) if (definition.id == id) return definition;
    throw std::invalid_argument("Unknown effect type");
}
bool isShape(EffectKind kind) { return (kind>=EffectKind::Circle && kind<=EffectKind::Moon) || kind==EffectKind::Rectangle; }

bool isPattern(EffectKind kind) { return kind>=EffectKind::Pinwheel && (kind<=EffectKind::Radar || (kind>=EffectKind::Plasma && kind<=EffectKind::Kaleidoscope)); }
static double periodic(double value,double size);
bool isGradient(EffectKind kind) { return (kind >= EffectKind::LinearGradient && kind <= EffectKind::Waves) || isPattern(kind); }

bool canCreateEffect(EffectKind kind) { return kind!=EffectKind::Aurora; }
bool isParticle(EffectKind kind) { return (kind >= EffectKind::Rain && kind <= EffectKind::Burst) || kind==EffectKind::Fireworks || kind==EffectKind::Lightning || kind==EffectKind::Starfield; }
bool canGlow(EffectKind kind) { return (kind>=EffectKind::Rain && kind<=EffectKind::Burst) || kind==EffectKind::Starfield; }
// Images are not listed: they are always cut to their frame (renderClippedBaseEffect); owner 2026-12-02 after CodeRabbit.
bool canClipToFrame(EffectKind kind) { return isGradient(kind) || isParticle(kind); }
// Owner 2026-12-02: without "Limit source to its frame" a particle effect covers the whole canvas. Rain and Fireflies
// flow over the canvas in its own (unturned) coordinates and wrap seamlessly at its edges; the frame's rotation only
// turns the fall direction. The others spread out from their center on a round 755 x 755 field (the canvas diagonal),
// drawn once: wrapped copies of a turned field would leave gaps or overlap.
// Owner 2026-12-07: an image that leaves the canvas ends at its edge instead of re-entering at the opposite one; that
// suits effects, not photos. A drifting image still wraps, or it would travel away and never come back.
static bool wrapsAround(const EffectLayer& layer) { return layer.effect!=EffectKind::Image || layer.driftX!=0 || layer.driftY!=0; }
static bool spreads(const EffectLayer& layer) { return isParticle(layer.effect) && !layer.clipToFrame; }
static bool flows(const EffectLayer& layer) { return spreads(layer) && (layer.effect==EffectKind::Rain || layer.effect==EffectKind::Fireflies); }
static QSizeF spreadField(const EffectLayer& layer) { return flows(layer) ? QSizeF(LightingDocument::canvasSize()) : QSizeF(755,755); }
// Fall direction of Rain in frame units per cycle: down in its frame, or the frame's rotation turned into the canvas.
static QPointF fallDirection(const EffectLayer& layer)
{
    if(!flows(layer)) return {0,1};
    const double turn=layer.rotation*3.14159265358979323846/180;
    return {-std::sin(turn)*400/640,std::cos(turn)};
}
// Spread Starfield (owner 2026-12-02, variant C of four): far stars are brighter, so the canvas does not look empty.
// Starting them further out was tried and left the canvas emptier: they left it before they were bright.
static bool starBright(const EffectLayer& layer) { return spreads(layer); }
const QVector<EffectParameter>& advancedParameters()
{
    static const QVector<EffectParameter> parameters{
        {"driftX", "Horizontal speed", &EffectLayer::driftX, -500, 500},
        {"driftY", "Vertical speed", &EffectLayer::driftY, -500, 500},
        {"zoom", "Size change %", &EffectLayer::zoom, 0, 90},
        {"warp", "Horizontal distortion", &EffectLayer::warp, 0, 100},
        {"warpY", "Vertical distortion", &EffectLayer::warpY, 0, 100, 21},
        {"breathe", "Breathe rate", &EffectLayer::breathe, 0, 10},
        {"trails", "Trail duration", &EffectLayer::trails, 0, 2},
        {"cycleRate", "Palette loops / sec", &EffectLayer::cycleRate, 0, 10},
        {"particleCount", "Particle count", &EffectLayer::particleCount, 1, 400},
        {"particleSeed", "Random pattern", &EffectLayer::particleSeed, 0, 1000000},
        {"particleSpeed", "Movement speed", &EffectLayer::particleSpeed, 0, 500},
        {"particleSize", "Particle radius", &EffectLayer::particleSize, 1, 40},
        {"patternSpeed", "Pattern rate", &EffectLayer::patternSpeed, -10, 10, 16},
        {"patternWidth", "Band width", &EffectLayer::patternWidth, .005, .5, 16},
        {"patternAmplitude", "Wave amplitude", &EffectLayer::patternAmplitude, 0, .45, 16},
        {"patternCells", "Grid size", &EffectLayer::patternCells, 2, 64, 16},
        {"fillOrder", "Fill order", &EffectLayer::fillOrder, 0, 2, 16},
        {"patternSeed", "Random pattern", &EffectLayer::patternSeed, 0, 1000000, 17},
        {"patternSites", "Sites", &EffectLayer::patternSites, 2, 48, 17},
        {"patternDistance", "Distance", &EffectLayer::patternDistance, 0, 2, 17},
        {"patternDetail", "Flame detail", &EffectLayer::patternDetail, 1, 16, 17},
        {"patternHeight", "Flame height", &EffectLayer::patternHeight, .1, 2, 17},
        {"patternFrequency", "Spatial frequency", &EffectLayer::patternFrequency, .25, 4, 22},
        {"patternContrast", "Color contrast", &EffectLayer::patternContrast, .25, 3, 22},
        {"patternWarp", "Pattern distortion", &EffectLayer::patternWarp, 0, 1, 22},
        {"patternWavelength", "Wave width", &EffectLayer::patternWavelength, .25, 4, 22},
        {"chaseSpeed", "Speed (addresses/s)", &EffectLayer::chaseSpeed, 0, 500, 26},
        {"chaseLength", "Length (addresses)", &EffectLayer::chaseLength, 1, 65535, 26},
        {"chaseReverse", "Reverse direction", &EffectLayer::chaseReverse, 0, 1, 26},
        {"particleGlow", "Glow", &EffectLayer::particleGlow, 0, 60, 27},
        {"particleSpiral", "Spiral", &EffectLayer::particleSpiral, -360, 360, 28}
    };
    return parameters;
}

void validateEffect(const EffectLayer& layer)
{
    effectDefinition(layer.effect);
    if(layer.gradientFill) {
        if(!isShape(layer.effect)) throw std::invalid_argument("Gradient fill requires a shape");
        for(const auto point:{layer.gradientStart,layer.gradientEnd})
            if(!std::isfinite(point.x()) || !std::isfinite(point.y()) || std::abs(point.x())>20000 || std::abs(point.y())>20000) throw std::invalid_argument("Invalid gradient fill endpoint");
    }
    if(layer.effect==EffectKind::Paint && !layer.image.isNull() && layer.image.size()!=LightingDocument::canvasSize())
        throw std::invalid_argument("Paint sources must match the canvas size");
    if(!layer.gradientColors.isEmpty() && (layer.gradientColors.size()<2 || layer.gradientColors.size()>16))
        throw std::invalid_argument("Source palettes require 2..16 colors");
    if(!layer.gradientPositions.isEmpty()) {
        if(layer.gradientPositions.size()!=(layer.gradientColors.isEmpty() ? 2 : layer.gradientColors.size())) throw std::invalid_argument("Gradient stop count mismatch");
        double before=-1;
        for(double position:layer.gradientPositions) {
            if(!std::isfinite(position) || position<0 || position>1 || position<=before) throw std::invalid_argument("Gradient stops must increase within 0..1");
            before=position;
        }
    }
    for(const auto& color:layer.gradientColors) if(!color.isValid()) throw std::invalid_argument("Invalid gradient color");
    for (const auto& parameter : advancedParameters()) {
        const double value = layer.*(parameter.member);
        if (!std::isfinite(value) || value < parameter.minimum || value > parameter.maximum)
            throw std::invalid_argument("Invalid advanced effect parameter");
    }
    if (std::floor(layer.chaseLength)!=layer.chaseLength || std::floor(layer.chaseReverse)!=layer.chaseReverse)
        throw std::invalid_argument("Chase length and direction must be integers");
    if(std::floor(layer.patternCells)!=layer.patternCells || std::floor(layer.fillOrder)!=layer.fillOrder)
        throw std::invalid_argument("Pattern grid size and fill order must be integers");
    if(std::floor(layer.patternSeed)!=layer.patternSeed || std::floor(layer.patternSites)!=layer.patternSites ||
       std::floor(layer.patternDistance)!=layer.patternDistance)
        throw std::invalid_argument("Pattern seed, sites and distance metric must be integers");
    if(layer.effect==EffectKind::Lightning && layer.particleCount>12) throw std::invalid_argument("Lightning supports at most 12 bolts");
    if (std::floor(layer.particleCount) != layer.particleCount || std::floor(layer.particleSeed) != layer.particleSeed ||
        layer.colorCycle.size() < 2 || layer.colorCycle.size() > 16)
        throw std::invalid_argument("Invalid particle count/seed or color cycle");
    for (const auto& color : layer.colorCycle) if (!color.isValid()) throw std::invalid_argument("Invalid cycle color");
    if(!layer.colorCyclePositions.isEmpty()) {
        if(layer.colorCyclePositions.size()!=layer.colorCycle.size()) throw std::invalid_argument("Cycle stop count mismatch");
        double before=-1;
        for(double position:layer.colorCyclePositions) {
            if(!std::isfinite(position) || position<0 || position>1 || position<=before) throw std::invalid_argument("Cycle stops must increase within 0..1");
            before=position;
        }
    }
    const auto crop = layer.crop;
    if (!std::isfinite(crop.x()) || !std::isfinite(crop.y()) || !std::isfinite(crop.width()) || !std::isfinite(crop.height()) ||
        crop.x() < 0 || crop.y() < 0 || crop.width() < 0.001 || crop.height() < 0.001 ||
        crop.right() > 1.0000001 || crop.bottom() > 1.0000001)
        throw std::invalid_argument("Invalid normalized image crop");
    if (!std::isfinite(layer.spin) || std::abs(layer.spin) > 360 ||
        !std::isfinite(layer.pulse) || layer.pulse < 0 || layer.pulse > 10 ||
        !std::isfinite(layer.hueShift) || std::abs(layer.hueShift) > 360)
        throw std::invalid_argument("Invalid animation parameters");
    if (!layer.image.isNull() && (layer.image.width() > 4096 || layer.image.height() > 4096))
        throw std::invalid_argument("Image exceeds 4096 pixels per side");
    if (!layer.color.isValid() || !layer.secondaryColor.isValid() ||
        !std::isfinite(layer.center.x()) || !std::isfinite(layer.center.y()) ||
        std::abs(layer.center.x()) > 10000 || std::abs(layer.center.y()) > 10000 ||
        !std::isfinite(layer.extent.width()) || !std::isfinite(layer.extent.height()) ||
        layer.extent.width() < 1 || layer.extent.width() > 10000 ||
        layer.extent.height() < 1 || layer.extent.height() > 10000 ||
        !std::isfinite(layer.rotation) || layer.rotation < -360 || layer.rotation > 360 ||
        layer.repetitions < 1 || layer.repetitions > 64)
        throw std::invalid_argument("Invalid effect parameters");
}

// Canvas rows on a few pool threads; the caller works too, so a busy pool only costs speed. Four, because more gained
// little in the measurement of 2026-11-30 (144, 71, 39, 25, 19 ms on 1 to 16 threads) and the PC also runs games.
template<class Row> static void parallelRows(int rows,const Row& row)
{
    const int helpers=std::clamp(QThread::idealThreadCount()/2,1,4)-1;
    std::atomic_int next{0}; QSemaphore done;
    const auto work=[&] { for(int y;(y=next.fetch_add(8))<rows;) for(int i=y;i<std::min(y+8,rows);++i) row(i); };
    int started=0;
    for(int i=0;i<helpers;++i) if(QThreadPool::globalInstance()->tryStart([&] { work(); done.release(); })) ++started;
    work();
    done.acquire(started);
}

// Everything of a gradient that is constant for one frame; the CPU pixel loop and the GPU preview share it.
struct GradientSetup {
    double cosine,sine,phase;
    QPointF origin;
    QVector<QColor> colors;
    QVector<QRgb> stops;
    QVector<double> positions;
    QVector<QPointF> sites;
    bool travelling;
};
static GradientSetup gradientSetup(const EffectLayer& layer, double seconds)
{
    const double angle = layer.rotation * pi / 180;
    const double cosine = std::cos(angle), sine = std::sin(angle);
    const auto colors=layer.gradientColors.isEmpty() ? QVector<QColor>{layer.color,layer.secondaryColor} : layer.gradientColors;
    QVector<QRgb> stops; for(const auto& color:colors) stops.append(qPremultiply(color.rgba()));
    const bool travelling=layer.driftX!=0 || layer.driftY!=0;
    // Issue #8: angle-based patterns need their center on the canvas; offset by speed x time alone it left the
    // canvas and only an edge gradient remained. Wrap it to the opposite edge, as the Motion help promises.
    // Linear and radial gradients keep the unwrapped offset: they tile while travelling (see below).
    const bool wrapCenter=layer.effect==EffectKind::Pinwheel || layer.effect==EffectKind::Spiral ||
        layer.effect==EffectKind::ConicalGradient;
    const QPointF drifted=layer.center+QPointF(layer.driftX*seconds,layer.driftY*seconds);
    // A wrapped copy of a clipped frame (renderBaseEffect) keeps its whole-canvas offset; wrapping that away too
    // showed another texture where the frame re-enters at the opposite edge (CodeRabbit PR #10).
    const QPointF tile(layer.center.x()-periodic(layer.center.x(),640),layer.center.y()-periodic(layer.center.y(),400));
    const QPointF origin=wrapCenter ? QPointF(periodic(drifted.x(),640),periodic(drifted.y(),400))+tile : drifted;
    const double phase=seconds*layer.patternSpeed;
    QVector<QPointF> sites;
    if(layer.effect==EffectKind::Voronoi || layer.effect==EffectKind::LavaLamp) {
        QRandomGenerator random(quint32(layer.patternSeed));
        // Move sites once per frame, rather than evaluating trigonometry for every site/pixel pair.
        for(int i=0;i<int(layer.patternSites);++i) {
            const double x=random.generateDouble(),y=random.generateDouble(),offset=random.generateDouble();
            sites.append({.45*std::sin(2*pi*(phase+x)),.45*std::cos(2*pi*(phase+offset+y))});
        }
    }
    auto positions=layer.gradientPositions;
    // Repeating wave colors must close too; wrapping an open palette creates a hard seam every turn.
    const bool closedPalette=layer.effect==EffectKind::Pinwheel || layer.effect==EffectKind::Spiral ||
        layer.effect==EffectKind::SineWave || layer.effect==EffectKind::Dna || layer.effect==EffectKind::Ripples;
    if(closedPalette || (travelling && (layer.effect==EffectKind::LinearGradient || layer.effect==EffectKind::RadialGradient))) {
        // Like the original paletteAt: reserve a closing segment from the last color back to the first.
        if(positions.isEmpty()) for(int i=0;i<stops.size();++i) positions.append(i/double(stops.size()-1));
        const double span=(stops.size()-1)/double(stops.size());
        for(auto& position:positions) position*=span;
        positions.append(1); stops.append(stops.first());
    }
    return {cosine,sine,phase,origin,colors,stops,positions,sites,travelling};
}

static auto preparedGradient(const EffectLayer& layer, double seconds)
{
    const auto setup=gradientSetup(layer,seconds);
    const double cosine=setup.cosine,sine=setup.sine,phase=setup.phase;
    const QPointF origin=setup.origin;
    const auto colors=setup.colors; const auto stops=setup.stops; const auto positions=setup.positions; const auto sites=setup.sites;
    const bool travelling=setup.travelling;

    return [=](int x,int y) {
        QRgb pixel;
        const auto* sitePoints=sites.constData();
        // Clamp stationary gradients at their endpoints; wrapping local coordinates creates an internal seam.
        const double dx = x+0.5-origin.x(), dy = y+0.5-origin.y();
        const double u = (dx * cosine + dy * sine) / layer.extent.width();
        const double v = (-dx * sine + dy * cosine) / layer.extent.height();
        // Opt-in frame clip (owner report 2026-11-20: Sine filled the canvas); drift moves only the texture.
        const double fx=x+0.5-layer.center.x(), fy=y+0.5-layer.center.y();
        if(layer.clipToFrame && (std::abs(fx*cosine+fy*sine)>layer.extent.width()/2 || std::abs(-fx*sine+fy*cosine)>layer.extent.height()/2)) return QRgb(0);
        double t = u + 0.5;
        double coverage=1;
        const auto wrap=[](double value) { return value-std::floor(value); };
        switch (layer.effect) {
        case EffectKind::Aurora: {
            const double noise=noise2d((u+.5)*layer.patternDetail,phase*2,quint32(layer.patternSeed));
            const double curtain=layer.patternAmplitude*std::sin(u*10+phase*2*pi)+.12*(noise-.5);
            const double distance=std::abs(v-curtain);
            coverage=std::exp(-distance/std::max(.01,layer.patternWidth))* (.55+.45*noise);
            t=std::clamp(.5+v+noise*.25,0.0,1.0);break;
        }
        case EffectKind::LavaLamp: {
            double field=0;
            for(int i=0;i<sites.size();++i) {
                const double sx=u-sitePoints[i].x(),sy=v-sitePoints[i].y();
                field+=.012/(sx*sx+sy*sy+.008);
            }
            t=std::clamp((field-.35)*.7,0.0,1.0);break;
        }
        case EffectKind::Checkerboard: {
            const double a=wrap(u+.5+phase),b=wrap(v+.5+phase);
            t=(int(a*layer.patternCells)+int(b*layer.patternCells))%2;break;
        }
        case EffectKind::Kaleidoscope: {
            const double radius=std::hypot(u,v)*layer.patternFrequency;
            const double sector=std::cos((std::atan2(v,u)+layer.patternWarp*radius*4)*layer.repetitions);
            t=.5+layer.patternContrast*.25*(std::sin(sector*radius*20+2*pi*phase)+std::sin(radius*16-2*pi*phase));break;
        }
        case EffectKind::Plasma: {
            const double a=2*pi*phase;
            const double x=u*layer.patternFrequency+layer.patternWarp*.3*std::sin(v*9+a);
            const double y=v*layer.patternFrequency+layer.patternWarp*.3*std::sin(u*9-a);
            t=.5+layer.patternContrast*(std::sin(x*12+a)+std::sin(y*12-a)+std::sin((x+y)*9+a)+std::sin(std::hypot(x,y)*18-a))/8;
            break;
        }
        case EffectKind::Ripples:
            t=wrap(std::hypot(u,v)*layer.repetitions-phase);break;
        case EffectKind::Voronoi: {
            double nearest=std::numeric_limits<double>::max();int site=0;
            for(int i=0;i<sites.size();++i) {
                const double sx=std::abs(u-sitePoints[i].x()),sy=std::abs(v-sitePoints[i].y());
                const double distance=layer.patternDistance==1 ? sx+sy : layer.patternDistance==2 ? std::max(sx,sy) : sx*sx+sy*sy;
                if(distance<nearest) {nearest=distance;site=i;}
            }
            t=site/double(sites.size()-1);break;
        }
        case EffectKind::Fireplace: {
            if(std::abs(u)>.5 || std::abs(v)>.5) {coverage=0;t=0;break;}
            const double x=(u+.5)*layer.patternDetail*3+.3*std::sin(v*8+phase*4),y=(v+.5)*layer.patternDetail+phase*8;
            const auto seed=quint32(layer.patternSeed);
            const double noise=.65*noise2d(x,y,seed)+.25*noise2d(x*2,y*2,seed+1)+.1*noise2d(x*4,y*4,seed+2);
            // Fade the source footprint independently of palette endpoint colors.
            coverage=std::clamp((.5-std::abs(u))*30,0.0,1.0)*std::clamp((.5-std::abs(v))*30,0.0,1.0);
            const double rise=(.5-v)/layer.patternHeight;
            const double base=std::clamp(1-rise,0.0,1.0);
            t=std::clamp((base*1.15-(1-noise)*.85)*1.15,0.0,1.0)*std::clamp((.5-std::abs(u))*8,0.0,1.0);
            break;
        }
        case EffectKind::Radar: {
            const double radius=std::hypot(u,v);
            if(radius>=.5) {coverage=0;t=1;break;}
            const double angle=wrap(std::atan2(v,u)/(2*pi));
            const double age=wrap(phase-angle),beam=std::clamp(1-age/layer.patternWidth,0.0,1.0);
            const double ring=std::abs(std::remainder(radius*2*layer.repetitions,1.0));
            const double grid=ring<.018 || std::min(std::abs(u),std::abs(v))<.002 ? .16 : 0;
            coverage=std::max(beam,grid)*std::clamp((.5-radius)*200,0.0,1.0);
            t=std::clamp(age/layer.patternWidth,0.0,1.0)*.7;break;
        }
        case EffectKind::Pinwheel:
            t=wrap(std::atan2(v,u)/(2*pi)*layer.repetitions-phase); break;
        case EffectKind::Spiral:
            t=wrap(std::atan2(v,u)/(2*pi)+std::hypot(u,v)*layer.repetitions-phase); break;
        case EffectKind::Visor: {
            const double center=.5+.5*std::sin(2*pi*phase);
            coverage=std::clamp(1-std::abs(u+.5-center)/layer.patternWidth,0.0,1.0);
            t=std::clamp(.5+(u+.5-center)/(2*layer.patternWidth),0.0,1.0); break;
        }
        case EffectKind::SineWave:
        case EffectKind::Dna: {
            const double repeats=layer.repetitions/(layer.effect==EffectKind::Dna ? layer.patternWavelength : 1);
            const double wave=(u+.5)*repeats-phase;
            const double height=layer.patternAmplitude*std::sin(2*pi*wave);
            double distance=std::abs(v-height);
            if(layer.effect==EffectKind::Dna) {
                distance=std::min(distance,std::abs(v+height));
                // Two rungs per turn connect the strands; their phase follows the same clock.
                if(std::abs(v)<=std::abs(height)) distance=std::min(distance,
                    std::abs(std::remainder(wave-.25,.5))/repeats*2);
            }
            coverage=std::clamp(1-distance/layer.patternWidth,0.0,1.0);
            t=wrap(wave); break;
        }
        case EffectKind::PixelFill: {
            const int cells=int(layer.patternCells);
            const int cx=std::clamp(int(std::floor((u+.5)*cells)),0,cells-1);
            const int cy=std::clamp(int(std::floor((v+.5)*cells)),0,cells-1);
            int order=cy*cells+cx;
            if(layer.fillOrder==1) order=cy*cells+(cy%2 ? cells-1-cx : cx);
            else if(layer.fillOrder==2) {
                // Closed-form clockwise spiral rank avoids rebuilding a grid for each frame/pixel.
                const int ring=std::min({cx,cy,cells-1-cx,cells-1-cy}),side=cells-2*ring;
                order=cells*cells-side*side;
                if(cy==ring) order+=cx-ring;
                else if(cx==cells-1-ring) order+=side-1+cy-ring;
                else if(cy==cells-1-ring) order+=2*(side-1)+cells-1-ring-cx;
                else order+=3*(side-1)+cells-1-ring-cy;
            }
            coverage=u<-.5 || u>=.5 || v<-.5 || v>=.5 ? 0 : std::clamp(wrap(phase)*cells*cells-order,0.0,1.0);
            t=order/double(cells*cells-1); break;
        }
        case EffectKind::RadialGradient: t = 2 * std::hypot(u, v); break;
        case EffectKind::ConicalGradient:
            t = std::atan2(v, u) / (2 * pi); if (t < 0) t += 1; break;
        case EffectKind::Stripes: {
            const double phase = t * layer.repetitions;
            t = std::min(int((phase-std::floor(phase))*stops.size()),int(stops.size()-1))/double(stops.size()-1); break;
        }
        case EffectKind::Waves: t = (1 - std::cos(2 * pi * t * layer.repetitions)) / 2; break;
        default: break;
        }
        if(travelling && (layer.effect==EffectKind::LinearGradient || layer.effect==EffectKind::RadialGradient)) t-=std::floor(t);
        if(positions.isEmpty()) {
            const double position=std::clamp(t,0.0,1.0)*(stops.size()-1);
            const int stop=std::min(int(position),int(stops.size()-2));
            pixel=interpolate(stops[stop],stops[stop+1],position-stop);
        } else {
            int right=int(std::upper_bound(positions.begin(),positions.end(),t)-positions.begin());
            if(right==0) pixel=stops.first();
            else if(right==stops.size()) pixel=stops.last();
            else pixel=interpolate(stops[right-1],stops[right],(t-positions[right-1])/(positions[right]-positions[right-1]));
        }
        if(coverage<1) pixel=interpolate(layer.effect==EffectKind::Fireplace ? QRgb(0) : qPremultiply(colors.last().rgba()),pixel,coverage);
        return pixel;
    };
}

// Starfield spiral (owner 2026-12-02): a star leaves the side of its frame `spiral` degrees from its start angle.
// Progress is measured by the square "radius" max(|x|,|y|) (the frame side is at .5), not the distance: a star that flies
// towards a corner reaches the side later than one along an axis (CodeRabbit 2026-12-02). The turned star keeps that
// square radius, so it crosses the side exactly once, at the full turn. Beyond the frame the turn eases out instead of
// circling the frame.
static QPointF spiralled(const EffectLayer& layer,const QPointF& point,double start)
{
    const double r=std::hypot(point.x(),point.y());
    if(layer.particleSpiral==0 || r==0) return point;
    const auto side=[](double angle) { return std::max(std::abs(std::cos(angle)),std::abs(std::sin(angle))); };
    const double angle=std::atan2(point.y(),point.x()),square=r*side(angle),from=start*side(angle);
    const double way=(square-from)/(.5-from),eased=way<=1 ? way : 2-std::exp(1-way);
    const double turned=angle+layer.particleSpiral*pi/180*eased,reach=square/side(turned);
    return {reach*std::cos(turned),reach*std::sin(turned)};
}
// Stars leave their frame and fade out between 1.6 and 2.4 times its half size (frame units .8 to 1.2), as the glowing
// stars did since CodeRabbit 2026-12-01; the hard stars were cut at the frame edge instead (owner video 2026-12-02).
static double starEdgeFade(const QPointF& point)
{
    const double value=std::clamp((1.2-std::max(std::abs(point.x()),std::abs(point.y())))/.4,0.,1.);
    return value*value*(3-2*value);
}
// Palette color of a particle, 0..1.
static QColor particleColor(const EffectLayer& layer, double position)
{
    if(layer.gradientColors.isEmpty()) return QColor::fromRgba(qUnpremultiply(interpolate(qPremultiply(layer.color.rgba()),qPremultiply(layer.secondaryColor.rgba()),position)));
    const auto& colors=layer.gradientColors;
    int right=0;
    while(right<colors.size() && layer.gradientPositions.value(right,right/double(colors.size()-1))<=position)++right;
    if(right==0)return colors.first();if(right==colors.size())return colors.last();
    const double start=layer.gradientPositions.value(right-1,(right-1)/double(colors.size()-1));
    const double finish=layer.gradientPositions.value(right,right/double(colors.size()-1));
    return QColor::fromRgba(qUnpremultiply(interpolate(qPremultiply(colors[right-1].rgba()),qPremultiply(colors[right].rgba()),(position-start)/(finish-start))));
}

static QImage renderClippedBaseEffect(const EffectLayer& layer, double seconds, const QVector<QPoint>* points = nullptr)
{
    QImage image(points ? QSize(points->size(),1) : LightingDocument::canvasSize(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    if (layer.effect == EffectKind::StaticColor) {
        image.fill(layer.color);
        if(points)for(int i=0;i<points->size();++i)if(points->at(i).x()<0)image.setPixel(i,0,0);
        return image;
    }
    if (layer.effect == EffectKind::Image || layer.effect == EffectKind::Paint) {
        if (layer.image.isNull()) return image;
        QPainter painter(&image);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.translate(layer.center);
        painter.rotate(layer.rotation);
        const QRectF frame(-layer.extent.width()/2, -layer.extent.height()/2,
            layer.extent.width(), layer.extent.height());
        painter.setClipRect(frame);
        const QRectF source(layer.crop.x()*layer.image.width(), layer.crop.y()*layer.image.height(),
            layer.crop.width()*layer.image.width(), layer.crop.height()*layer.image.height());
        const QSizeF size = source.size().scaled(layer.extent,
            layer.imageFill ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);
        painter.drawImage(QRectF(QPointF(-size.width()/2, -size.height()/2), size), layer.image, source);
        return image;
    }
    if (isGradient(layer.effect)) {
        const auto pixel=preparedGradient(layer,seconds);
        if(points) {
            auto* row=reinterpret_cast<QRgb*>(image.scanLine(0));
            for(int x=0;x<image.width();++x) { const auto point=points->at(x); row[x]=point.x()<0 ? 0 : pixel(point.x(),point.y()); }
            return image;
        }
        auto* bytes=image.bits(); const auto stride=image.bytesPerLine(); const int width=image.width();
        parallelRows(image.height(),[&,bytes,stride,width](int y) {
            auto* row=reinterpret_cast<QRgb*>(bytes+y*stride);
            for(int x=0;x<width;++x) row[x]=pixel(x,y);
        });
        return image;
    }
    if (isParticle(layer.effect)) {
        QPainter painter(&image); painter.setRenderHint(QPainter::Antialiasing);
        QTransform placement; placement.translate(layer.center.x(),layer.center.y()); placement.rotate(flows(layer) ? 0 : layer.rotation); placement.scale(layer.extent.width(),layer.extent.height());
        painter.setTransform(placement); painter.setPen(Qt::NoPen);
        QRandomGenerator random(static_cast<quint32>(layer.particleSeed));
        const auto unit = [&] { return random.generateDouble(); };
        // A source as large as the canvas is drawn in up to nine wrapped tiles; most of its particles are outside of most tiles.
        const auto seen = [&](const QRectF& local) {
            return placement.mapRect(local.normalized()).adjusted(-2,-2,2,2).intersects(QRectF(QPointF(0,0),LightingDocument::canvasSize()));
        };
        const auto ellipse = [&](const QPointF& point,double rx,double ry) {
            if(seen({point.x()-rx,point.y()-ry,2*rx,2*ry})) painter.drawEllipse(point,rx,ry);
        };
        const auto wrap = [](double value) { return value - std::floor(value); };
        const auto particleColor=[&](double position) { return ::particleColor(layer,position); };
        if(layer.effect==EffectKind::Lightning) {
            const double phase=seconds*layer.particleSpeed/200,age=wrap(phase);
            if(age>=.24)return image;
            random.seed(quint32(layer.particleSeed)^(quint32(std::floor(phase))*0x9e3779b9u));
            // High-speed reference: a growing branched leader precedes bright return strokes on the same channel.
            const double progress=std::min(1.0,age/.035);
            const double brightness=age<.035 ? .32 : .18*(1-age/.24)+
                std::exp(-std::pow((age-.055)/.028,2))+.65*std::exp(-std::pow((age-.14)/.022,2));
            painter.setCompositionMode(QPainter::CompositionMode_Plus);
            for(int bolt=0;bolt<int(layer.particleCount);++bolt) {
                const double start=-.35+.7*unit(),finish=std::clamp(start+.6*(unit()-.5),-.43,.43);
                QPolygonF channel;channel.append({start,-.5});double wander=0;
                for(int step=1;step<=36;++step) {
                    wander=.7*wander+.035*(unit()-.5);const double t=step/36.;
                    channel.append({start+(finish-start)*t+wander,t-.5});
                }
                const auto color=particleColor(unit());
                const auto stroke=[&](const QPolygonF& line,double width,double opacity) {
                    if(line.size()<2)return;
                    for(int pass=0;pass<3;++pass) {
                        auto ink=pass==2 ? color.lighter(175) : color;
                        ink.setAlphaF(std::clamp(color.alphaF()*brightness*opacity*(pass==0 ? .10 : pass==1 ? .30 : .9),0.0,1.0));
                        painter.setPen(QPen(ink,width*(pass==0 ? 4 : pass==1 ? 1.7 : .55)/layer.extent.width(),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                        painter.drawPolyline(line);
                    }
                };
                stroke(channel.mid(0,1+int(progress*36)),layer.particleSize,1);
                const int forks=5+int(unit()*4);
                for(int branch=0;branch<forks;++branch) {
                    const int root=4+int(unit()*26),steps=6+int(unit()*8);const double direction=unit()<.5 ? -1 : 1;
                    QPolygonF fork;fork.append(channel[root]);QPointF point=channel[root];
                    for(int step=1;step<=steps;++step){point+=QPointF(direction*(.01+.018*unit()),.008+.019*unit());fork.append(point);}
                    if(progress*36>root)stroke(fork.mid(0,1+std::min(steps,int((progress*36-root)*1.6))),layer.particleSize*.5,.65);
                    // A short secondary fork gives depth without unbounded recursion or per-frame state.
                    QPolygonF twig;twig.append(fork[steps/2]);point=twig.first();
                    for(int step=0;step<4;++step){point+=QPointF(-direction*(.008+.01*unit()),.015);twig.append(point);}
                    if(progress==1)stroke(twig,layer.particleSize*.25,.35);
                }
            }
            return image;
        }
        if(layer.effect==EffectKind::Starfield) {
            // No hard clip at the frame: a big star crossing a turned frame edge was cut into wedges (owner video 2026-12-02).
            // As with glow, only stars inside the frame wrap around the canvas; renderBaseEffect normalizes the original center.
            const bool wrappedCopy=layer.center.x()<0 || layer.center.x()>=640 || layer.center.y()<0 || layer.center.y()>=400;
            for(int i=0;i<int(layer.particleCount);++i) {
                const double x=(unit()-.5)*.5,y=(unit()-.5)*.5,offset=unit();
                const double depth=.06+.94*wrap(offset-seconds*layer.particleSpeed/200);
                const QPointF point=spiralled(layer,{x/depth,y/depth},std::hypot(x,y));
                auto color=particleColor(unit());
                if(wrappedCopy && std::max(std::abs(point.x()),std::abs(point.y()))>.5) continue;
                color.setAlphaF(color.alphaF()*(starBright(layer) ? std::min(1.,1.15-.7*depth) : 1.05-depth)*starEdgeFade(point));painter.setBrush(color);
                const double radius=layer.particleSize*(.25+.2/depth);
                ellipse(point,radius/layer.extent.width(),radius/layer.extent.height());
            }
            return image;
        }

        if(layer.effect==EffectKind::Fireworks) {
            const int emitters=std::min(4,int(layer.particleCount));
            QVector<QPointF> targets;QVector<double> offsets,colors;
            for(int i=0;i<emitters;++i) {targets.append({-.28+.56*unit(),-.22+.2*unit()});offsets.append(unit());colors.append(unit());}
            painter.setCompositionMode(QPainter::CompositionMode_Plus);
            for(int i=0;i<int(layer.particleCount);++i) {
                const int emitter=i%emitters;const auto target=targets[emitter];
                const double cycle=wrap(seconds*layer.particleSpeed/200+offsets[emitter]);
                const double angle=2*pi*unit(),depth=2*unit()-1,velocity=(.8+.4*unit())*std::sqrt(1-depth*depth);
                const double flicker=unit();auto color=particleColor(std::clamp(colors[emitter]+.08*(unit()-.5),0.0,1.0));
                if(cycle<.25) {
                    if(i>=emitters)continue;
                    const double progress=cycle/.25;const QPointF start(target.x(),.5),point=start+(target-start)*progress;
                    painter.setPen(QPen(color.lighter(150),2/layer.extent.width(),Qt::SolidLine,Qt::RoundCap));
                    painter.drawLine(point,point-(target-start)*.10);continue;
                }
                // Reference photographs integrate curved spark paths: sample a finite trail, not a permanent radial spoke.
                // Spherical projection, drag and gravity stay analytic so seek/freeze/editor/service remain deterministic.
                const double age=(cycle-.25)/.75;
                const auto point=[&](double t) {const double distance=velocity*1.4*(1-std::exp(-2.4*t))/2.4;
                    return target+QPointF(std::cos(angle)*distance,std::sin(angle)*distance+.26*t*t);};
                for(int tail=0;tail<10;++tail) {
                    const double a=std::max(0.0,age-.30*(10-tail)/10),b=std::max(0.0,age-.30*(9-tail)/10);
                    auto ink=color;const double sparkle=.75+.25*std::sin(flicker*40+b*90);
                    ink.setAlphaF(color.alphaF()*std::pow(1-age,1.3)*(.12+.65*(tail+1)/10)*sparkle);
                    painter.setPen(QPen(ink,layer.particleSize*(.25+.5*(tail+1)/10)/layer.extent.width(),Qt::SolidLine,Qt::RoundCap));
                    const double nib=painter.pen().widthF();
                    if(const QPointF from=point(a),to=point(b); seen(QRectF(from,to).normalized().adjusted(-nib,-nib,nib,nib))) painter.drawLine(from,to);
                }
                auto halo=color;halo.setAlphaF(color.alphaF()*.12*std::pow(1-age,1.3));painter.setPen(Qt::NoPen);painter.setBrush(halo);
                ellipse(point(age),layer.particleSize*1.5/layer.extent.width(),layer.particleSize*1.5/layer.extent.height());
                auto core=color.lighter(180);core.setAlphaF(color.alphaF()*std::pow(1-age,1.3));painter.setPen(Qt::NoPen);painter.setBrush(core);
                ellipse(point(age),layer.particleSize*.45/layer.extent.width(),layer.particleSize*.45/layer.extent.height());
            }
            return image;
        }
        for (int i = 0; i < static_cast<int>(layer.particleCount); ++i) {
            const double a = unit(), b = unit(), c = unit();
            const double phase = seconds * layer.particleSpeed / 200;
            QPointF point;double opacity=1,sizeScale=1;
            switch (layer.effect) {
            case EffectKind::Rain: { const auto fall=fallDirection(layer); point = {wrap(a + fall.x()*phase) - 0.5, wrap(b + fall.y()*phase) - 0.5}; break; }
            case EffectKind::Orbit: {
                const double angle = 2*pi*(a + phase*(0.2 + b));
                point = {0.45*std::sqrt(c)*std::cos(angle), 0.45*std::sqrt(c)*std::sin(angle)}; break;
            }
            case EffectKind::Fireflies:
                // Spread fireflies drift about 40 pixels around homes all over the canvas.
                point = flows(layer) ? QPointF(wrap(a + .06*std::sin(2*pi*(c + phase*(0.1+c)))) - .5, wrap(b + .1*std::sin(2*pi*(c*1.7 + phase*0.17))) - .5)
                    : QPointF(0.35*std::sin(2*pi*(a + phase*(0.1+c))), 0.35*std::sin(2*pi*(b + phase*0.17))); break;
            default: {
                // A finite cohort has a lifetime and ballistic spread, rather than permanent radial spokes.
                const double age=wrap(.2+phase-b*.18),angle=2*pi*a,velocity=.3+.3*c;
                point={velocity*age*std::cos(angle),velocity*age*std::sin(angle)+.18*age*age};
                opacity=std::pow(1-age,1.5);sizeScale=.55+.45*(1-age);break;
            }
            }
            auto color=particleColor(c);color.setAlphaF(color.alphaF()*opacity);painter.setBrush(color);
            ellipse(point, sizeScale*layer.particleSize/layer.extent.width(), sizeScale*layer.particleSize/layer.extent.height());
        }
        return image;
    }
    QPainterPath path;
    switch (layer.effect) {
    case EffectKind::Rectangle: path.addRect(QRectF(-0.5,-0.5,1,1)); break;
    case EffectKind::Circle: path.addEllipse(QRectF(-0.5, -0.5, 1, 1)); break;
    case EffectKind::Ring:
        path.addEllipse(QRectF(-0.5, -0.5, 1, 1));
        path.addEllipse(QRectF(-0.325, -0.325, 0.65, 0.65)); break;
    case EffectKind::Star: path = polygon(5, 0.22); break;
    case EffectKind::Heart:
        path.moveTo(0, 0.5);
        path.cubicTo(-0.9, -0.1, -0.35, -0.8, 0, -0.25);
        path.cubicTo(0.35, -0.8, 0.9, -0.1, 0, 0.5); path.closeSubpath(); break;
    case EffectKind::Triangle: path = polygon(3); break;
    case EffectKind::Hexagon: path = polygon(6); break;
    case EffectKind::Diamond: path = polygon(4); break;
    case EffectKind::Cross: {
        QPainterPath horizontal, vertical;
        horizontal.addRect(-0.5, -0.15, 1, 0.3); vertical.addRect(-0.15, -0.5, 0.3, 1);
        path = horizontal.united(vertical); break;
    }
    case EffectKind::Moon: {
        // Half a circle and, as the terminator, half an ellipse of .65 its width (measured in a photo); lit on the left
        // like the waning moon, the crescent in the middle of the frame.
        path.moveTo(0.25, -0.5);
        path.arcTo(QRectF(-0.25, -0.5, 1, 1), 90, 180);
        path.arcTo(QRectF(-0.075, -0.5, 0.65, 1), 270, -180); path.closeSubpath(); break;
    }
    default: throw std::invalid_argument("Effect is not a shape");
    }
    QTransform transform;
    transform.translate(layer.center.x(), layer.center.y());
    transform.rotate(layer.rotation);
    transform.scale(layer.extent.width(), layer.extent.height());
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    if(layer.gradientFill) {
        QLinearGradient gradient(transform.map(layer.gradientStart-QPointF(.5,.5)),transform.map(layer.gradientEnd-QPointF(.5,.5)));
        const auto colors=layer.gradientColors.isEmpty() ? QVector<QColor>{layer.color,layer.secondaryColor} : layer.gradientColors;
        for(int i=0;i<colors.size();++i) gradient.setColorAt(layer.gradientPositions.value(i,i/double(colors.size()-1)),colors[i]);
        painter.fillPath(transform.map(path),gradient);
    } else painter.fillPath(transform.map(path), layer.color);
    return image;
}

static double periodic(double value,double size) { return value-size*std::floor(value/size); }

static bool glows(const EffectLayer& layer) { return layer.particleGlow>0 && canGlow(layer.effect); }
static QVector<GlowParticle> glowParticles(const EffectLayer& layer,double seconds)
{
    QRandomGenerator random(static_cast<quint32>(layer.particleSeed));
    const auto unit=[&] { return random.generateDouble(); };
    const auto wrap=[](double value) { return value-std::floor(value); };
    const auto rise=[](double value,double full) { value=std::clamp(value/full,0.,1.); return value*value*(3-2*value); };
    const auto light=[](double value) { return value*value; };
    QTransform placement; placement.translate(layer.center.x(),layer.center.y()); placement.rotate(flows(layer) ? 0 : layer.rotation); placement.scale(layer.extent.width(),layer.extent.height());
    const double phase=seconds*layer.particleSpeed/200;
    const auto fall=fallDirection(layer);
    QVector<GlowParticle> result;
    for(int i=0;i<int(layer.particleCount);++i) {
        QPointF head,tail; double size=1,strength=1,position=0;
        if(layer.effect==EffectKind::Starfield) {
            const double x=(unit()-.5)*.5,y=(unit()-.5)*.5,away=wrap(unit()-phase),near=1-away,variation=unit();
            const double depth=.06+.94*away,before=std::min(1.,depth*1.22+.02);
            head=spiralled(layer,{x/depth,y/depth},std::hypot(x,y)); tail=spiralled(layer,{x/before,y/before},std::hypot(x,y));
            size=.3+1.1*near*near; strength=starBright(layer) ? rise(near,.1)*rise(away,.08)*(.55+.45*near) : rise(near,.25)*rise(away,.08)*(.25+.75*near);
            strength*=starEdgeFade(head); // fades out beyond its frame, no pop (CodeRabbit 2026-12-01)
            position=.85*near+.15*variation;
        } else {
            const double a=unit(),b=unit(),c=unit();
            switch(layer.effect) {
            case EffectKind::Rain: {
                const double fallen=wrap(b+fall.y()*phase);
                head={wrap(a+fall.x()*phase)-.5,fallen-.5}; tail=head-.12*fall;
                size=.6+.5*c; strength=rise(fallen,.06)*rise(1-fallen,.06); position=.65*c+.35*fallen; break;
            }
            case EffectKind::Orbit: {
                const double angle=2*pi*(a+phase*(.2+b)),radius=.45*std::sqrt(c);
                head=radius*QPointF(std::cos(angle),std::sin(angle)); tail=radius*QPointF(std::cos(angle-.35),std::sin(angle-.35));
                size=.6+.5*b; strength=.8; position=.5+.5*std::cos(angle); break;
            }
            case EffectKind::Fireflies: {
                const auto at=[&](double time) { return flows(layer) ? QPointF(wrap(a+.06*std::sin(2*pi*(c+time*(.1+c))))-.5,wrap(b+.1*std::sin(2*pi*(c*1.7+time*.17)))-.5)
                    : QPointF(.35*std::sin(2*pi*(a+time*(.1+c))),.35*std::sin(2*pi*(b+time*.17))); };
                const double blink=.5+.5*std::sin(2*pi*(phase*(.6+.6*b)+c));
                head=at(phase); tail=at(phase-.06); strength=blink*blink; size=.7+.4*a; position=b;
                // Flowing positions wrap one by one: across an edge the tail must take the short way, not a canvas-long streak
                // (CodeRabbit 2026-12-03). Unwrapped tails are far shorter than half a frame, so they stay as they are.
                tail-=QPointF(std::round(tail.x()-head.x()),std::round(tail.y()-head.y())); break;
            }
            default: { // Burst, the same cohort as the hard dots
                const double age=wrap(.2+phase-b*.18),angle=2*pi*a,velocity=.3+.3*c;
                const auto at=[&](double time) { return QPointF(velocity*time*std::cos(angle),velocity*time*std::sin(angle)+.18*time*time); };
                head=at(age); tail=at(std::max(0.,age-.12));
                size=.55+.45*(1-age); strength=std::pow(1-age,1.5)*rise(age,.04); position=c; break; // random per particle like the hard dots; a cohort shares its age (owner 2026-12-02)
            }
            }
        }
        const auto color=particleColor(layer,std::clamp(position,0.,1.)); strength*=color.alphaF();
        if(strength<.002) continue;
        // Glow 0 -> 1 must not jump (owner 2026-12-02): the core is about as wide as the hard dot, the tail grows with the glow.
        tail=head+(tail-head)*std::min(1.,layer.particleGlow/8);
        const double sigma=layer.particleGlow*size,spot=layer.particleSize*.5*size;
        GlowParticle p; const auto from=placement.map(head),way=placement.map(tail)-from;
        p.dx=float(way.x()); p.dy=float(way.y()); p.length2=p.dx*p.dx+p.dy*p.dy;
        p.halo=float(1/(9*sigma*sigma)); p.spot=float(1/(9*spot*spot)); // (1-d^2/(3 sigma)^2)^4 looks like a bell curve, ends, and needs no exp()
        p.fade=float(std::min(.97,std::sqrt(double(p.length2))/(3*sigma))); p.reach=float(3*std::max(sigma,spot));
        const double rgb[]{light(color.redF()),light(color.greenF()),light(color.blueF())};
        // The core keeps the exact color: a core mixed towards white turned red stars pink (owner 2026-12-02).
        for(int k=0;k<3;++k) { p.color[k]=float(.75*strength*rgb[k]); p.core[k]=float(.6*strength*rgb[k]); }
        // Wrapped copies, as for the other sources.
        for(int tileY=-1;tileY<=1;++tileY) for(int tileX=-1;tileX<=1;++tileX) {
            if((tileX || tileY) && spreads(layer) && !flows(layer)) continue; // drawn once, see spreads()
            p.x=float(from.x()+tileX*640); p.y=float(from.y()+tileY*400);
            p.left=std::min(p.x,p.x+p.dx)-p.reach; p.right=std::max(p.x,p.x+p.dx)+p.reach;
            p.top=std::min(p.y,p.y+p.dy)-p.reach; p.bottom=std::max(p.y,p.y+p.dy)+p.reach;
            if(p.right<0 || p.left>640 || p.bottom<0 || p.top>400) continue;
            // Stars leave their frame; only what is inside it wraps around.
            if(layer.effect==EffectKind::Starfield && (tileX || tileY) && std::max(std::abs(head.x()),std::abs(head.y()))>.5) continue;
            result.append(p);
        }
    }
    return result;
}
// Light of a particle at x, y: the two factors of its color and its core.
static std::pair<float,float> glowAt(const GlowParticle& p,float x,float y,float perLength2)
{
    const float qx=x-p.x,qy=y-p.y,along=std::min(1.f,std::max(0.f,(qx*p.dx+qy*p.dy)*perLength2));
    const float ex=qx-along*p.dx,ey=qy-along*p.dy,distance2=ex*ex+ey*ey,left=1-p.fade*along;
    float halo=std::max(0.f,1-distance2*p.halo),spot=std::max(0.f,1-distance2*p.spot);
    halo*=halo; spot*=spot;
    return {halo*halo*left*left,spot*spot*left*left};
}
// Lights add up and approach full brightness softly; as opaque as they are bright.
static QRgb glowPixel(float red,float green,float blue)
{
    const float sum[]{red,green,blue};
    const float brightest=std::max({sum[0],sum[1],sum[2]});
    if(brightest<1e-5f) return 0;
    const float scale=(1-std::exp(-1.6f*brightest))/brightest;
    int value[3]; for(int k=0;k<3;++k) value[k]=qRound(255*std::sqrt(sum[k]*scale));
    return qRgba(value[0],value[1],value[2],std::max({value[0],value[1],value[2]}));
}
static QImage glowImage(const EffectLayer& layer,double seconds,const QVector<QPoint>* points)
{
    const auto particles=glowParticles(layer,seconds);
    QImage image(points ? QSize(points->size(),1) : LightingDocument::canvasSize(),QImage::Format_ARGB32_Premultiplied);
    auto* bytes=image.bits(); const auto stride=image.bytesPerLine(); const int width=image.width();
    if(points) {
        auto* row=reinterpret_cast<QRgb*>(bytes);
        for(int i=0;i<width;++i) {
            float sum[3]{}; const auto point=points->at(i); const float x=point.x()+.5f,y=point.y()+.5f;
            if(point.x()>=0) for(const auto& p:particles) if(x>=p.left && x<=p.right && y>=p.top && y<=p.bottom) {
                const auto [halo,spot]=glowAt(p,x,y,p.length2>0 ? 1/p.length2 : 0);
                for(int k=0;k<3;++k) sum[k]+=halo*p.color[k]+spot*p.core[k];
            }
            row[i]=glowPixel(sum[0],sum[1],sum[2]);
        }
        return image;
    }
    parallelRows(image.height(),[&,bytes,stride,width](int y) {
        std::array<float,640> red{},green{},blue{}; const float at=y+.5f;
        for(const auto& p:particles) if(at>=p.top && at<=p.bottom) {
            const int first=std::max(0,int(std::ceil(p.left-.5f))),last=std::min(width-1,int(std::floor(p.right-.5f)));
            const float perLength2=p.length2>0 ? 1/p.length2 : 0;
            for(int x=first;x<=last;++x) {
                const auto [halo,spot]=glowAt(p,x+.5f,at,perLength2);
                red[x]+=halo*p.color[0]+spot*p.core[0]; green[x]+=halo*p.color[1]+spot*p.core[1]; blue[x]+=halo*p.color[2]+spot*p.core[2];
            }
        }
        auto* row=reinterpret_cast<QRgb*>(bytes+y*stride);
        for(int x=0;x<width;++x) row[x]=glowPixel(red[x],green[x],blue[x]);
    });
    return image;
}
static QImage renderBaseEffect(const EffectLayer& source,double seconds,const QVector<QPoint>* points = nullptr,bool cut = true)
{
    // "Limit source to its frame" for particles and images (owner 2026-12-02): the unlimited picture keeps only the
    // pixels inside the frame and its wrapped copies, as clipped gradients do. A mask without antialiasing gives the
    // LED points exactly the picture's pixels.
    if(cut && source.clipToFrame && !isGradient(source.effect) && canClipToFrame(source.effect)) {
        // The source keeps its option while it is drawn: limited particles move in their frame, not over the canvas.
        auto image=renderBaseEffect(source,seconds,points,false);
        QImage inside(LightingDocument::canvasSize(),QImage::Format_Alpha8); inside.fill(0);
        {
            QPainter painter(&inside); painter.setPen(Qt::NoPen); painter.setBrush(Qt::white);
            const QPointF center(periodic(source.center.x(),640),periodic(source.center.y(),400));
            for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x) {
                QTransform frame; frame.translate(center.x()+x*640,center.y()+y*400); frame.rotate(source.rotation); frame.scale(source.extent.width(),source.extent.height());
                painter.drawPolygon(frame.map(QPolygonF(QRectF(-.5,-.5,1,1))));
            }
        }
        const auto outside=[&](int x,int y) { return inside.constScanLine(y)[x]==0; };
        if(points) {
            auto* row=reinterpret_cast<QRgb*>(image.scanLine(0));
            for(int i=0;i<points->size();++i) { const auto point=points->at(i); if(point.x()>=0 && outside(point.x(),point.y())) row[i]=0; }
        } else for(int y=0;y<image.height();++y) { auto* row=reinterpret_cast<QRgb*>(image.scanLine(y)); for(int x=0;x<image.width();++x) if(outside(x,y)) row[x]=0; }
        return image;
    }
    auto layer=source; if(wrapsAround(layer)) layer.center={periodic(layer.center.x(),640),periodic(layer.center.y(),400)};
    // Frame-clipped gradients need the same wrap-around tiling as other sources.
    if(layer.effect==EffectKind::StaticColor || (isGradient(layer.effect) && !layer.clipToFrame)) return renderClippedBaseEffect(layer,seconds,points);
    if(glows(layer)) return glowImage(layer,seconds,points);
    QImage result(points ? QSize(points->size(),1) : LightingDocument::canvasSize(),QImage::Format_ARGB32_Premultiplied); result.fill(Qt::transparent);
    // Flowing particles draw an unturned field (see the particle placement), so their tiles are culled unturned too; a turned
    // bound dropped the side copies and cut Rain at the left and right edges (CodeRabbit 2026-12-03).
    QTransform geometry; geometry.translate(layer.center.x(),layer.center.y()); geometry.rotate(flows(layer) ? 0 : layer.rotation); geometry.scale(layer.extent.width(),layer.extent.height());
    // Only particles reach beyond the frame; stars fly up to .7 frame sizes past its edge and grow to 3.6 times their radius.
    const double margin=layer.effect==EffectKind::Starfield ? .7*std::max(layer.extent.width(),layer.extent.height())+3.6*layer.particleSize : isParticle(layer.effect) ? layer.particleSize : 0;
    const auto bounds=geometry.mapRect(QRectF(-0.5,-0.5,1,1)).adjusted(-margin,-margin,margin,margin);
    QPainter painter(&result);
    // Original tile first; wrapped copies of a clipped gradient are kept out of the original frame, so a
    // frame larger than the canvas keeps its own (also translucent) colors where copies overlap (PR #9 review).
    QPainterPath outsideFrame; outsideFrame.addRect(QRectF(QPointF(0,0),LightingDocument::canvasSize()));
    {QPainterPath frame; frame.addPolygon(geometry.map(QPolygonF(QRectF(-0.5,-0.5,1,1)))); frame.closeSubpath(); outsideFrame=outsideFrame.subtracted(frame);}
    for(const QPoint step:{QPoint(0,0),QPoint(-1,-1),QPoint(0,-1),QPoint(1,-1),QPoint(-1,0),QPoint(1,0),QPoint(-1,1),QPoint(0,1),QPoint(1,1)}) {
        if(!step.isNull() && spreads(layer) && !flows(layer)) continue; // drawn once, see spreads()
        if(!step.isNull() && !wrapsAround(layer)) continue;
        const QPointF offset(step.x()*640,step.y()*400);
        if(!bounds.translated(offset).intersects(QRectF(QPointF(0,0),LightingDocument::canvasSize()))) continue;
        auto tile=layer; tile.center+=offset;
        const auto image=renderClippedBaseEffect(tile,seconds,points);
        if(!step.isNull() && isGradient(layer.effect)) {
            if(!points) painter.setClipPath(outsideFrame);
            else {
                // Integer translation preserves Qt's raster clip rule, including rotated frame edges.
                for(int i=0;i<points->size();++i) {
                    const auto point=points->at(i);if(point.x()<0)continue;
                    painter.save();painter.translate(i-point.x(),-point.y());painter.setClipPath(outsideFrame);
                    painter.drawImage(QPoint(point.x(),point.y()),image,QRect(i,0,1,1));painter.restore();
                }
                continue;
            }
        }
        painter.drawImage(0,0,image);
    }
    return result;
}

QTransform effectTransform(const EffectLayer& layer, double seconds)
{
    const double scale = 1 + layer.zoom/100 * std::sin(2*pi*seconds);
    QTransform transform;
    // Gradient drift moves the texture, not its geometry; handles and linked masks must agree with rendering.
    const QPointF moved(layer.center.x() + (isGradient(layer.effect) ? 0 : layer.driftX*seconds),layer.center.y() + (isGradient(layer.effect) ? 0 : layer.driftY*seconds));
    const QPointF at=wrapsAround(layer) ? QPointF(periodic(moved.x(),640),periodic(moved.y(),400)) : moved;
    transform.translate(at.x(),at.y());
    transform.rotate(std::remainder(layer.rotation + layer.spin*seconds, 360.0));
    transform.scale(layer.extent.width()*scale, layer.extent.height()*scale);
    return transform;
}
static auto preparedMask(const EffectLayer& layer,const QTransform& transform)
{
    bool invertible=false;const auto inverse=transform.inverted(&invertible);
    // Inverse sampling wraps before clipping, so black mask tiles cannot erase each other.
    return [=](int x,int y) {
        if(!invertible)return uchar(0);
        const auto point=inverse.map(QPointF(x+0.5,y+0.5))-QPointF(0.5,0.5);
        const double sx=periodic(point.x(),640),sy=periodic(point.y(),400);
        const int left=int(sx),top=int(sy),right=(left+1)%640,bottom=(top+1)%400;
        const double fx=sx-left,fy=sy-top;
        const auto* first=layer.mask.constScanLine(top); const auto* second=layer.mask.constScanLine(bottom);
        return uchar(qRound((first[left]*(1-fx)+first[right]*fx)*(1-fy)+(second[left]*(1-fx)+second[right]*fx)*fy));
    };
}
QImage transformedMask(const EffectLayer& layer,const QTransform& transform)
{
    QImage image(LightingDocument::canvasSize(),QImage::Format_Grayscale8);
    const auto pixel=preparedMask(layer,transform);
    auto* bytes=image.bits(); const auto stride=image.bytesPerLine(); const int width=image.width();
    parallelRows(image.height(),[&,bytes,stride,width](int y) {
        auto* row=bytes+y*stride;
        for(int x=0;x<width;++x)row[x]=pixel(x,y);
    });
    return image;
}

struct WarpSample {
    int left,top,right,bottom;
    double fx,fy;
};
static WarpSample warpSample(int x,int y,double shiftX,double shiftY)
{
    const double sx=std::clamp(x-shiftX,0.0,639.0);
    const double sy=std::clamp(y-shiftY,0.0,399.0);
    const int left=int(sx),top=int(sy);
    return {left,top,std::min(left+1,639),std::min(top+1,399),sx-left,sy-top};
}
// The horizontal shift depends on the row only, the vertical one on the column only, so a whole canvas needs 1040 sines
// instead of two per pixel (the demoscene's sine table, here with the exact values).
static double warpShift(int position,double amplitude,double seconds) { return amplitude*std::sin(2*pi*(position/100.0+seconds)); }
static WarpSample warpSample(int x,int y,double amplitude,double vertical,double seconds)
{
    return warpSample(x,y,warpShift(y,amplitude,seconds),warpShift(x,vertical,seconds));
}
template<class Pixel>
static QRgb warpedPixel(const WarpSample& sample,const Pixel& pixel)
{
    const double fx=sample.fx,fy=sample.fy;
    const QRgb a=pixel(sample.left,sample.top),b=pixel(sample.right,sample.top);
    const QRgb c=pixel(sample.left,sample.bottom),d=pixel(sample.right,sample.bottom);
    const auto blend=[&](int va,int vb,int vc,int vd){return qRound((va*(1-fx)+vb*fx)*(1-fy)+(vc*(1-fx)+vd*fx)*fy);};
    return qRgba(blend(qRed(a),qRed(b),qRed(c),qRed(d)),blend(qGreen(a),qGreen(b),qGreen(c),qGreen(d)),blend(qBlue(a),qBlue(b),qBlue(c),qBlue(d)),blend(qAlpha(a),qAlpha(b),qAlpha(c),qAlpha(d)));
}

static QImage warpRaster(const QImage& source, double amplitude, double vertical, double seconds, QColor background)
{
    QImage result(source.size(),QImage::Format_ARGB32_Premultiplied); result.fill(background);
    // Extend edge pixels instead of wrapping unrelated opposite edges into the image.
    // Bilinear sampling preserves soft gradients at fractional wave offsets.
    QVector<double> columns(result.width());
    for(int x=0;x<result.width();++x) columns[x]=warpShift(x,vertical,seconds);
    auto* bytes=result.bits(); const auto stride=result.bytesPerLine(); const int width=result.width();
    // Two rows per pixel are read with constScanLine; QImage::pixel() checks format and bounds each time. Masks (gray)
    // keep it, they convert on the way.
    const bool direct=source.depth()==32;
    parallelRows(result.height(),[&,bytes,stride,width](int y) {
        auto* row=reinterpret_cast<QRgb*>(bytes+y*stride);
        const double shiftX=warpShift(y,amplitude,seconds);
        for(int x=0;x<width;++x) {
            const auto sample=warpSample(x,y,shiftX,columns.at(x));
            row[x]=direct ? warpedPixel(sample,[&](int px,int py){return reinterpret_cast<const QRgb*>(source.constScanLine(py))[px];})
                : warpedPixel(sample,[&](int px,int py){return source.pixel(px,py);});
        }
    });
    return result;
}
QImage renderMask(const EffectLayer& layer, double seconds)
{
    if (!layer.maskLinked) return layer.mask;
    auto mask=transformedMask(layer,effectTransform(layer).inverted()*effectTransform(layer,seconds));
    if ((layer.warp>0 || layer.warpY>0)) mask=warpRaster(mask,layer.warp,layer.warpY,seconds,Qt::black).convertToFormat(QImage::Format_Grayscale8);
    return mask;
}

std::optional<QTransform> linkedMaskTransform(const EffectLayer& layer, double seconds)
{
    bool invertible=false;
    const auto inverse=(effectTransform(layer).inverted()*effectTransform(layer,seconds)).inverted(&invertible);
    return invertible ? std::optional(inverse) : std::nullopt;
}

QImage renderMaskPoints(const EffectLayer& layer,const QVector<QPoint>& points,double seconds)
{
    QImage image(QSize(points.size(),1),QImage::Format_Grayscale8);
    const auto linked=preparedMask(layer,effectTransform(layer).inverted()*effectTransform(layer,seconds));
    const auto pixel=[&](int x,int y){return layer.maskLinked ? linked(x,y) : layer.mask.constScanLine(y)[x];};
    for(int i=0;i<points.size();++i) {
        const auto point=points[i];
        image.scanLine(0)[i]=point.x()<0 ? 0 : layer.maskLinked && (layer.warp>0 || layer.warpY>0)
            ? uchar(qGray(warpedPixel(warpSample(point.x(),point.y(),layer.warp,layer.warpY,seconds),
                [&](int x,int y){const int gray=pixel(x,y);return qRgb(gray,gray,gray);})))
            : pixel(point.x(),point.y());
    }
    return image;
}

// Palette loop colour at phase (loops per second x time), shared by rendered effects and Chase.
static QColor paletteColor(const EffectLayer& layer, double phase)
{
    const int size=layer.colorCycle.size();
    // Reserve the legacy closing segment; moving stops changes timing without changing loop speed.
    auto stop=[&](int i) { return layer.colorCyclePositions.isEmpty() ? i/double(size) : layer.colorCyclePositions[i]*(size-1)/double(size); };
    phase=std::fmod(phase,1.0);
    int a=size-1,b=0; double start=stop(a),finish=stop(0)+1;
    if(phase<stop(0)) phase+=1;
    else for(int i=0;i+1<size;++i) if(phase<stop(i+1)) {a=i;b=i+1;start=stop(a);finish=stop(b);break;}
    return QColor::fromRgba(qUnpremultiply(interpolate(qPremultiply(layer.colorCycle[a].rgba()),
        qPremultiply(layer.colorCycle[b].rgba()),(phase-start)/(finish-start))));
}

static QColor rotatedHue(const EffectLayer& layer, QColor color, double seconds)
{
    float h, s, v, a; color.getHsvF(&h, &s, &v, &a);
    if (h < 0) return color; // Achromatic colors stay achromatic.
    h = std::fmod(h + layer.hueShift * seconds / 360.0, 1.0);
    return QColor::fromHsvF(h < 0 ? h + 1 : h, s, v, a);
}

// Pulse and breathe as a 0..1 factor.
static double intensity(const EffectLayer& layer, double seconds)
{
    double coverage = layer.pulse > 0 ? (1 + std::cos(2*pi*layer.pulse*seconds))/2 : 1;
    if (layer.breathe > 0) coverage *= std::exp(2*(std::cos(2*pi*layer.breathe*seconds)-1));
    return coverage;
}

QRgb chaseColor(const EffectLayer& layer, double seconds)
{
    auto color = layer.cycleRate > 0 && !layer.colorCycle.isEmpty() ? paletteColor(layer, seconds*layer.cycleRate) : layer.color;
    if (layer.hueShift != 0) color = rotatedHue(layer, color, seconds);
    const auto pixel = qPremultiply(color.rgba());
    if (layer.pulse <= 0 && layer.breathe <= 0) return pixel;
    const double coverage = intensity(layer, seconds);
    return qRgba(qRound(qRed(pixel)*coverage), qRound(qGreen(pixel)*coverage), qRound(qBlue(pixel)*coverage), qRound(qAlpha(pixel)*coverage));
}

// Motion and colour animation of a layer, resolved for one time.
static EffectLayer evaluatedLayer(const EffectLayer& layer, double seconds)
{
    auto evaluated = layer;
    // Evaluate from absolute time, without accumulating drift or editing undoable state.
    const double scale = 1 + layer.zoom/100 * std::sin(2*pi*seconds);
    if(!isGradient(layer.effect)) evaluated.center += QPointF(layer.driftX*seconds, layer.driftY*seconds);
    // Owner 2026-12-02: a particle effect covers the whole canvas around its frame's center and rotation; its small frame
    // only sets its size when "Limit source to its frame" is on (then the effect is drawn at frame size and cut to it).
    if(spreads(layer)) evaluated.extent = spreadField(layer);
    evaluated.extent *= scale;
    evaluated.zoom = 0;
    // An image keeps its drift: wrapsAround() reads it; nothing else reads the drift of an evaluated image.
    if(!isGradient(layer.effect) && layer.effect!=EffectKind::Image) { evaluated.driftX = 0; evaluated.driftY = 0; }
    // Evaluated geometry may be off-canvas or exceed editable bounds; only stored inputs are validated.
    evaluated.rotation = std::remainder(layer.rotation + layer.spin * seconds, 360.0);
    if (layer.cycleRate > 0) {
        const int size=layer.colorCycle.size();
        const auto cycleColor=[&](double phase) { return paletteColor(layer,phase); };
        const double position = seconds*layer.cycleRate;
        evaluated.color = cycleColor(position);
        if(isGradient(layer.effect) || isParticle(layer.effect) || layer.gradientFill) {
            const int count=layer.gradientColors.isEmpty() ? 2 : layer.gradientColors.size(); evaluated.gradientColors.clear();
            for(int i=0;i<count;++i) {
                evaluated.gradientColors.append(cycleColor(position+i*double(size-1)/(size*(count-1))));
            }
        }
    }
    if (layer.hueShift != 0 && layer.effect != EffectKind::Image) {
        const auto shift = [&](const QColor& color) { return rotatedHue(layer,color,seconds); };
        evaluated.color = shift(evaluated.color); evaluated.secondaryColor = shift(layer.secondaryColor);
        for(auto& color:evaluated.gradientColors) color=shift(color);

    }
    return evaluated;
}

static thread_local std::optional<QHash<QPair<QUuid,double>,QImage>> sharedSources;
SharedSources::SharedSources() : owner_(!sharedSources) { if(owner_) sharedSources.emplace(); }
SharedSources::~SharedSources() { if(owner_) sharedSources.reset(); }

// The whole picture of a shape, particle or image source.
static QImage paintedSource(const EffectLayer& evaluated, double seconds)
{
    const auto key = qMakePair(evaluated.id,seconds);
    if(sharedSources) if(const auto found=sharedSources->constFind(key); found!=sharedSources->cend()) return *found;
    auto image = renderBaseEffect(evaluated, seconds);
    if(evaluated.effect==EffectKind::Paint && evaluated.cycleRate>0) {
        QPainter painter(&image); painter.setCompositionMode(QPainter::CompositionMode_SourceIn); painter.fillRect(image.rect(),evaluated.color);
    }
    if(sharedSources) sharedSources->insert(key,image);
    return image;
}

// A source before warp, hue rotation of images and intensity.
static QImage unwarpedSource(const EffectLayer& evaluated, double seconds, const QVector<QPoint>* points = nullptr)
{
    // The lights of glowing particles are computed for the LEDs alone; no picture is needed.
    if(evaluated.effect==EffectKind::StaticColor || isGradient(evaluated.effect) || (points && glows(evaluated))) return renderBaseEffect(evaluated, seconds, points);
    const auto image = paintedSource(evaluated, seconds);
    if(!points) return image;
    QImage atlas(QSize(points->size(),1),QImage::Format_ARGB32_Premultiplied);
    auto* row = reinterpret_cast<QRgb*>(atlas.scanLine(0));
    for(int i=0;i<points->size();++i) { const auto point=points->at(i); row[i] = point.x()<0 ? 0 : reinterpret_cast<const QRgb*>(image.constScanLine(point.y()))[point.x()]; }
    return atlas;
}

static GpuEffect gpuSource(const EffectLayer& layer, double seconds)
{
    auto evaluated=evaluatedLayer(layer,seconds);
    const auto unmoved=evaluated;
    evaluated.center={periodic(evaluated.center.x(),640),periodic(evaluated.center.y(),400)}; // as renderBaseEffect
    GpuEffect result; result.kind=layer.effect;
    result.warp=layer.warp; result.warpY=layer.warpY; result.warpTime=periodic(seconds,1);
    result.opacity=intensity(layer,seconds);
    if(layer.effect==EffectKind::StaticColor) { result.back=qPremultiply(evaluated.color.rgba()); return result; }
    // Shapes, particles and images cost the processor well below a millisecond each (2026-12-01); Fireworks 5 ms.
    const auto raster=[&] {
        result.raster=unwarpedSource(unmoved,seconds);
        if(layer.effect==EffectKind::Image) result.hue=periodic(layer.hueShift*seconds/360,1);
        return result;
    };
    // A limited glowing source comes as the processor picture: the light pass on the graphics card does not clip.
    if(glows(evaluated) && !layer.clipToFrame) { result.glow=true; result.lights=glowParticles(evaluated,seconds); return result; }
    if(!isGradient(layer.effect)) return raster();
    const auto setup=gradientSetup(evaluated,seconds);
    result.cosine=setup.cosine; result.sine=setup.sine; result.origin=setup.origin; result.extent=evaluated.extent;
    result.phase=periodic(setup.phase,1); result.phaseAngle=periodic(setup.phase*4,2*pi); result.repetitions=layer.repetitions;
    if(layer.effect==EffectKind::LinearGradient || layer.effect==EffectKind::Stripes || layer.effect==EffectKind::Waves) {
        // Repeat after one extent: keep the drift as a fraction instead of an ever more distant origin.
        const auto drift=setup.origin-evaluated.center;
        result.origin=evaluated.center;
        result.gradientOffset=periodic((drift.x()*setup.cosine+drift.y()*setup.sine)/evaluated.extent.width(),1);
    }
    if(std::abs(result.origin.x())>1e5 || std::abs(result.origin.y())>1e5) return raster(); // beyond float precision
    result.clipToFrame=layer.clipToFrame; result.frameCenter=evaluated.center;
    if(layer.clipToFrame) {
        // Wrapped copies of a frame that crosses the canvas edge are left to the processor.
        QTransform geometry; geometry.translate(evaluated.center.x(),evaluated.center.y()); geometry.rotate(evaluated.rotation); geometry.scale(evaluated.extent.width(),evaluated.extent.height());
        const auto bounds=geometry.mapRect(QRectF(-.5,-.5,1,1));
        for(int x=-1;x<=1;++x) for(int y=-1;y<=1;++y)
            if((x || y) && bounds.translated(x*640,y*400).intersects(QRectF(QPointF(),LightingDocument::canvasSize()))) return raster();
    }
    result.travelling=setup.travelling;
    result.width=layer.patternWidth; result.amplitude=layer.patternAmplitude; result.cells=layer.patternCells; result.fillOrder=layer.fillOrder;
    result.detail=layer.patternDetail; result.height=layer.patternHeight; result.frequency=layer.patternFrequency; result.contrast=layer.patternContrast;
    result.patternWarp=layer.patternWarp; result.wavelength=layer.patternWavelength; result.distance=layer.patternDistance; result.seed=layer.patternSeed;
    const double moving[4]={setup.phase*8,setup.phase*16,setup.phase*32,setup.phase*2}; // Fireplace octaves, Aurora
    for(int i=0;i<4;++i) { result.noiseBase[i]=qint32(std::floor(moving[i])); result.noiseFraction[i]=moving[i]-std::floor(moving[i]); }
    result.back=qPremultiply(setup.colors.last().rgba());
    result.stops=setup.stops; result.positions=setup.positions; result.sites=setup.sites;
    if(result.positions.isEmpty()) for(int i=0;i<result.stops.size();++i) result.positions.append(i/double(result.stops.size()-1));
    return result;
}

std::optional<QVector<GpuEffect>> gpuEffect(const EffectLayer& layer, double seconds)
{
    if(layer.effect==EffectKind::Chase || !std::isfinite(seconds) || seconds<0 || seconds>86400) return {};
    QVector<GpuEffect> result;
    for(int i=layer.trails==0 ? 0 : 6;i>=0;--i) { // the taps of renderedEffect()
        const double time=seconds-layer.trails*i/6;
        if(time<0) continue;
        auto source=gpuSource(layer,time);
        if(i>0) source.opacity*=(1-i/7.0)*0.35;
        result.append(source);
    }
    return result;
}

bool whiteMask(const QImage& mask)
{
    thread_local QHash<qint64,bool> cache;
    if (const auto found = cache.constFind(mask.cacheKey()); found != cache.cend()) return *found;
    bool white = true;
    for (int y = 0; white && y < mask.height(); ++y)
        white = std::all_of(mask.constScanLine(y), mask.constScanLine(y) + mask.width(), [](uchar value) { return value == 255; });
    if (cache.size() > 256) cache.clear();
    cache.insert(mask.cacheKey(), white);
    return white;
}

static QImage renderAtTime(const EffectLayer& layer, double seconds, const QVector<QPoint>* points = nullptr)
{
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 86400)
        throw std::invalid_argument("Preview time must be between 0 and 86400 seconds");
    const auto evaluated = evaluatedLayer(layer,seconds);
    QVector<QPoint> neighbours;
    if(points && (layer.warp>0 || layer.warpY>0)) {
        neighbours.reserve(points->size()*4);
        for(const auto point:*points) {
            if(point.x()<0){for(int i=0;i<4;++i)neighbours.append({-1,-1});continue;}
            const auto sample=warpSample(point.x(),point.y(),layer.warp,layer.warpY,seconds);
            neighbours.append({sample.left,sample.top});neighbours.append({sample.right,sample.top});
            neighbours.append({sample.left,sample.bottom});neighbours.append({sample.right,sample.bottom});
        }
    }
    auto image = unwarpedSource(evaluated, seconds, neighbours.isEmpty() ? points : &neighbours);
    if ((layer.warp>0 || layer.warpY>0)) {
        if(!points) image=warpRaster(image,layer.warp,layer.warpY,seconds,Qt::transparent);
        else {
            QImage warped(QSize(points->size(),1),QImage::Format_ARGB32_Premultiplied);
            for(int i=0;i<points->size();++i) {
                const auto point=points->at(i);int neighbour=0;
                warped.setPixel(i,0,point.x()<0 ? 0 : warpedPixel(warpSample(point.x(),point.y(),layer.warp,layer.warpY,seconds),
                    [&](int,int){return image.pixel(i*4+neighbour++,0);}));
            }
            image=warped;
        }
    }
    if (layer.effect == EffectKind::Image && layer.hueShift != 0) {
        for (int y=0; y<image.height(); ++y) {
            auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x=0; x<image.width(); ++x) {
                QColor color = QColor::fromRgba(qUnpremultiply(row[x]));
                float h,s,v,a; color.getHsvF(&h,&s,&v,&a);
                if (h >= 0) {
                    double hue = std::fmod(h+layer.hueShift*seconds/360,1.0);
                    color = QColor::fromHsvF(hue<0 ? hue+1 : hue,s,v,a);
                }
                row[x] = qPremultiply(color.rgba());
            }
        }
    }
    if (layer.pulse > 0 || layer.breathe > 0) {
        const double coverage = intensity(layer,seconds);
        for (int y = 0; y < image.height(); ++y) {
            auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                const auto pixel = row[x];
                row[x] = qRgba(qRound(qRed(pixel)*coverage), qRound(qGreen(pixel)*coverage),
                    qRound(qBlue(pixel)*coverage), qRound(qAlpha(pixel)*coverage));
            }
        }
    }
    return image;
}

static QImage renderedEffect(const EffectLayer& layer, double seconds, const QVector<QPoint>* points)
{
    validateEffect(layer);
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 86400) throw std::invalid_argument("Invalid effect time");
    if (layer.effect == EffectKind::Chase) {
        QImage transparent(LightingDocument::canvasSize(), QImage::Format_ARGB32_Premultiplied);
        transparent.fill(Qt::transparent);
        return transparent; // Chase is composed over logical output addresses in LightingDocument.
    }
    if (layer.trails == 0) return renderAtTime(layer, seconds, points);
    QImage result(points ? QSize(points->size(),1) : LightingDocument::canvasSize(), QImage::Format_ARGB32_Premultiplied); result.fill(Qt::transparent);
    QPainter painter(&result);
    // Fixed temporal taps keep seeking reproducible and bound work independently of elapsed playback.
    for (int i=6; i>=0; --i) {
        const double time = seconds - layer.trails*i/6;
        if (time < 0) continue;
        painter.setOpacity(i == 0 ? 1 : (1-i/7.0)*0.35);
        painter.drawImage(0,0,renderAtTime(layer,time,points));
    }
    return result;
}

QImage renderEffect(const EffectLayer& layer, double seconds)
{
    return renderedEffect(layer,seconds,nullptr);
}

QImage renderEffectPoints(const EffectLayer& layer, const QVector<QPoint>& points, double seconds)
{
    for(const auto point:points) if(point.x()>=0 && !QRect(QPoint(0,0),LightingDocument::canvasSize()).contains(point))
        throw std::invalid_argument("Point outside the effect canvas");
    if(layer.effect!=EffectKind::Chase) return renderedEffect(layer,seconds,&points);
    QImage transparent(QSize(points.size(),1),QImage::Format_ARGB32_Premultiplied); transparent.fill(Qt::transparent);
    return transparent;
}
