#pragma once

#include <QImage>
#include <QString>
#include <QVector>
#include <QTransform>
#include <QSizeF>
#include <optional>

enum class EffectKind {
    StaticColor, LinearGradient, RadialGradient, ConicalGradient, Stripes, Waves,
    Circle, Ring, Star, Heart, Triangle, Hexagon, Diamond, Cross, Moon, Image, Rain, Orbit, Fireflies, Burst, Paint, Rectangle,
    Pinwheel, Spiral, Visor, SineWave, Dna, PixelFill, Voronoi, Fireplace, Radar, Fireworks, Plasma, Ripples, Aurora, LavaLamp, Checkerboard, Kaleidoscope, Lightning, Starfield, Chase
};
struct EffectDefinition {
    EffectKind kind;
    QString id, label;
    // Source creation and Reset to default must use the same effect-specific values.
    double patternSpeed=.25, particleCount=80;
    QString description;
    double patternSites=12;
};
const QVector<EffectDefinition>& effectDefinitions();
const EffectDefinition& effectDefinition(EffectKind kind);
const EffectDefinition& effectDefinition(const QString& id);
bool isGradient(EffectKind kind);
bool isPattern(EffectKind kind);
bool isShape(EffectKind kind);
// Legacy-only sources remain readable but are omitted from new-source menus.
bool canCreateEffect(EffectKind kind);
struct EffectLayer;
struct EffectParameter {
    QString id, label;
    double EffectLayer::*member;
    double minimum, maximum;
    int schemaVersion=5; // New parameters must not become mandatory in older saved documents.
};
// Stable parameter IDs are also project-file keys; keep controls and validation aligned.
const QVector<EffectParameter>& advancedParameters();
bool isParticle(EffectKind kind);
// Particles that can be soft lights. Fireworks and Lightning draw their own glow.
bool canGlow(EffectKind kind);
// Sources that "Limit source to its frame" applies to: gradients and patterns, particles and images (owner 2026-12-02).
// Not shapes (their outline is the frame), Static Color, Paint (canvas-sized) or Chase (LED addresses).
bool canClipToFrame(EffectKind kind);
constexpr double newParticleGlow=16; // of new sources: a little wider than the LED distance on a fan (owner 2026-12-01)
QTransform effectTransform(const EffectLayer& layer, double seconds = 0);
QImage renderMask(const EffectLayer& layer, double seconds);
// Canvas point to mask point of a linked mask, or nothing when it cannot be inverted.
std::optional<QTransform> linkedMaskTransform(const EffectLayer& layer, double seconds);
QImage renderMaskPoints(const EffectLayer& layer, const QVector<QPoint>& points, double seconds);
QImage transformedMask(const EffectLayer& layer, const QTransform& transform);
// One source raster, before layer masks/transparency/blending. No hardware I/O.
QImage renderEffect(const EffectLayer& layer, double seconds = 0);
// Premultiplied Nx1 atlas of containing raster pixels, before layer composition.
QImage renderEffectPoints(const EffectLayer& layer, const QVector<QPoint>& points, double seconds = 0);
// Chase lights output addresses directly; its colour still follows the palette loop, hue rotation and
// pulse/breathe like every rendered effect (owner decision 2026-11-29, CodeRabbit PR #10). Premultiplied.
QRgb chaseColor(const EffectLayer& layer, double seconds);
void validateEffect(const EffectLayer& layer);
// While one lives, shapes, particles and images are drawn once per layer and time on this thread: the GPU preview and the LED
// colors of every channel share the picture. Only around one frame of one unchanged document.
class SharedSources {
public:
    SharedSources();
    ~SharedSources();
    SharedSources(const SharedSources&) = delete;
    SharedSources& operator=(const SharedSources&) = delete;
private:
    bool owner_;
};
// A particle as a light with a tail (owner request 2026-12-01: hard 3 px dots hit an LED for one or two frames and looked like
// gray flicker). Positions in canvas pixels, color as light, not as display value.
struct GlowParticle {
    float x,y,dx,dy,length2;        // head, way to the end of the tail
    float color[3],core[3];
    float halo,spot,fade,reach;     // 1/radius^2 of the glow and of its bright core; how much the tail loses; where both end
    float left,right,top,bottom;
};
// One step of the GPU preview: a source at one time, or the begin/end of a group. Evaluated by the same code as the CPU
// picture, in double; what grows with time is reduced to one turn or split, because floats lose it.
struct GpuEffect {
    enum class Operation { Draw, Begin, End };
    Operation operation=Operation::Draw;
    EffectKind kind=EffectKind::StaticColor;
    double cosine=1, sine=0;
    QPointF origin, frameCenter;
    QSizeF extent{1,1};
    double phase=0, repetitions=1, warp=0, warpY=0, warpTime=0, opacity=1, gradientOffset=0, phaseAngle=0;
    double width=0, amplitude=0, cells=0, fillOrder=0, detail=0, height=1, frequency=1, contrast=1, patternWarp=0, wavelength=1, distance=0, seed=0;
    double noiseFraction[4]{};
    qint32 noiseBase[4]{};
    bool travelling=false, clipToFrame=false;
    int blend=0; // LayerBlend
    QImage mask; // null: no mask
    bool maskLinked=false;
    QTransform maskTransform; // canvas point -> mask point
    QImage raster; // canvas picture of a source without a formula in the shader, before warp and intensity; null: formula
    bool glow=false; // the source is the sum of these lights
    QVector<GlowParticle> lights;
    double hue=0; // turns by which the colors of the raster rotate
    QRgb back=0; // premultiplied color where a pattern does not cover
    QVector<QRgb> stops; // premultiplied, at most 17
    QVector<double> positions;
    QVector<QPointF> sites;
};
// The steps of one layer's source (several with trails), or nothing at an invalid time or for Chase.
std::optional<QVector<GpuEffect>> gpuEffect(const EffectLayer& layer, double seconds);
// True when the mask changes nothing. Cached per image content; painting on a mask gives it a new key.
bool whiteMask(const QImage& mask);
