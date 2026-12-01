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
QTransform effectTransform(const EffectLayer& layer, double seconds = 0);
QImage renderMask(const EffectLayer& layer, double seconds);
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
// Parameters of one layer at one time, for the GPU preview. Evaluated by the same code as the CPU picture, in double;
// phases are reduced to one turn because floats lose them at large times. Empty when the GPU has no formula for the layer.
struct GpuEffect {
    EffectKind kind;
    double cosine=1, sine=0;
    QPointF origin;
    QSizeF extent;
    double phase=0, repetitions=1, warp=0, warpY=0, warpTime=0, opacity=1;
    QVector<QRgb> stops; // premultiplied, at most 17
    QVector<double> positions;
    QVector<QPointF> sites;
};
std::optional<GpuEffect> gpuEffect(const EffectLayer& layer, double seconds);
// True when the mask changes nothing. Cached per image content; painting on a mask gives it a new key.
bool whiteMask(const QImage& mask);
