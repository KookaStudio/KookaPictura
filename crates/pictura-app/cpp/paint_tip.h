#pragma once

#include "tool_options.h"

#include "api/paint_bridge.h"

#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QPainter>

#include <cstddef>
#include <cstdint>

namespace pictura {

// The engine's brush previews paint white coverage on a transparent layer.
// Recolour that coverage to the active theme's ink so a tip stays visible on
// the light family as well as the dark one.
inline QImage brushPreviewInk(const QImage& preview, const QColor& ink)
{
    QImage tinted = preview.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&tinted);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(tinted.rect(), ink);
    painter.end();
    return tinted;
}

// The intern key of a sampled Dual Brush tip's library bytes (0: round), with
// the sample's longer side in `sampleSize` when asked.
inline std::uint64_t dualTipKey(const QByteArray& tip, int* sampleSize = nullptr)
{
    std::int32_t size = 0;
    const std::uint64_t key = tip.isEmpty() ? 0
        : intern_brush_tip({reinterpret_cast<const std::uint8_t*>(tip.constData()),
                            std::size_t(tip.size())}, size);
    if (sampleSize) {
        *sampleSize = size;
    }
    return key;
}

// The paint family's shared brush as the paint-tool bridge's tip.
inline PaintDynamics paintDynamics(const BrushDynamics& d)
{
    return PaintDynamics{
        d.shapeEnabled,       d.sizeControl,       d.sizeFade,
        d.minDiameter,        d.angleControl,      d.angleFade,
        d.roundnessControl,   d.roundnessFade,     d.minRoundness,
        d.tiltScale,          d.brushProjection,   d.scatterEnabled,
        d.scatterControl,     d.scatterFade,       d.bothAxes,
        d.countControl,       d.countFade,         d.countJitter,
        d.colorEnabled,       d.applyPerTip,       d.fgBgJitter,
        d.fgBgControl,        d.fgBgFade,          d.hueJitter,
        d.saturationJitter,   d.brightnessJitter,  d.purity,
        d.transferEnabled,    d.opacityJitter,     d.opacityControl,
        d.opacityFade,        d.flowJitter,        d.flowControl,
        d.flowFade,           d.poseEnabled,       d.poseTiltX,
        d.poseTiltY,          d.poseRotation,      d.posePressure,
        d.overrideTiltX,      d.overrideTiltY,     d.overrideRotation,
        d.overridePressure,   d.lockShape,         d.lockScatter,
        d.lockColor,          d.lockTransfer,      d.lockPose,
        d.lockTexture,        d.lockDual,          d.textureEnabled,
        d.texturePattern,     d.textureInvert,     d.textureScale,
        d.textureEachTip,     d.textureMode,       d.textureDepth,
        d.textureMinDepth,    d.textureDepthJitter, d.textureDepthControl,
        d.textureDepthFade,   d.textureBrightness, d.textureContrast,
        d.dualEnabled,        d.dualMode,          d.dualSize,
        d.dualHardness,       d.dualSpacing,       d.dualScatter,
        d.dualBothAxes,       d.dualCount,         d.dualFlip,
        dualTipKey(d.dualTip)};
}

inline PaintTip paintTip(const PaintOptions& paint)
{
    const BrushDynamics& d = paint.dynamics();
    const BrushMediaOptions& media = paint.media();
    return PaintTip{paint.size(), paint.hardness(), paint.roundness(), paint.angle(),
                    paint.spacing(), d.scatter, d.count, d.sizeJitter, d.angleJitter,
                    d.roundnessJitter, paint.grain(), paint.wetEdges(), paintDynamics(d),
                    paint.bristleEnabled(), paint.bristleShape(), paint.bristleDensity(),
                    paint.bristleLength(), paint.bristleThickness(), paint.bristleStiffness(),
                    paint.noise(), paint.smoothing(),
                    {media.kind, media.shape, media.softness, media.wear, media.distortion,
                     media.granularity, media.spatterSize, media.spatterAmount}};
}

} // namespace pictura
