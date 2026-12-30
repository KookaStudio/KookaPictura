#include "canvas_preferences.h"

#include "canvas_ruler.h"
#include "preferences.h"

#include <QtCore/QLocale>

#include <cmath>
#include <iterator>

namespace pictura {

namespace {

struct TypeUnitInfo {
    RulerUnit unit;
    const char* suffix;
};

// Indexed by the stored `typeUnit` code.
constexpr TypeUnitInfo kTypeUnits[] = {
    {RulerUnit::Pixels, "px"},
    {RulerUnit::Points, "pt"},
    {RulerUnit::Millimeters, "mm"},
};

CanvasPreferences g_canvas;
int g_typeUnit = 0;
bool g_traditionalPoints = false;

QColor colorOr(const QString& stored, const QColor& fallback)
{
    const QColor color(stored);
    return color.isValid() ? color : fallback;
}

} // namespace

const CanvasPreferences& canvasPreferences()
{
    return g_canvas;
}

void configureCanvasPreferences(const Preferences& preferences)
{
    const CanvasPreferences defaults;
    g_canvas.zoomWithScrollWheel = preferences.zoomWithScrollWheel;
    g_canvas.zoomClickedPointToCenter = preferences.zoomClickedPointToCenter;
    g_canvas.transformationValues =
        TransformationValues(qBound(0, preferences.transformationValues, 4));
    g_canvas.smartGuideColor = colorOr(preferences.smartGuideColor, defaults.smartGuideColor);
    g_canvas.sliceColor = colorOr(preferences.sliceColor, defaults.sliceColor);
    g_canvas.showSliceNumbers = preferences.showSliceNumbers;
    g_canvas.showSliceBadges = preferences.showSliceBadges;
    g_canvas.snapToPixelGrid = preferences.snapToPixelGrid;
    g_typeUnit = qBound(0, preferences.typeUnit, int(std::size(kTypeUnits)) - 1);
    g_traditionalPoints = preferences.traditionalPoints;
}

std::array<QColor, 3> preferredCanvasColors(const Preferences& preferences)
{
    return {QColor(preferences.canvasColorStandard),
            QColor(preferences.canvasColorFullScreenMenus),
            QColor(preferences.canvasColorFullScreen)};
}

QPointF transformationValuesOrigin(TransformationValues side, const QPointF& pointer,
                                   const QSizeF& size)
{
    constexpr double kGap = 14.0;
    const bool left = side == TransformationValues::TopLeft
        || side == TransformationValues::BottomLeft;
    const bool top = side == TransformationValues::TopLeft
        || side == TransformationValues::TopRight;
    return pointer
        + QPointF(left ? -kGap - size.width() : kGap, top ? -kGap - size.height() : kGap);
}

double pixelsPerTypeUnit(double ppi)
{
    return pixelsPerRulerUnit(kTypeUnits[g_typeUnit].unit, ppi, g_traditionalPoints, 0);
}

QString typeUnitSuffix()
{
    return QString::fromLatin1(kTypeUnits[g_typeUnit].suffix);
}

bool parseTypeLength(QString text, double ppi, double& pixels)
{
    text = text.trimmed();
    double perUnit = pixelsPerTypeUnit(ppi);
    for (const TypeUnitInfo& info : kTypeUnits) {
        const QLatin1String suffix(info.suffix);
        if (text.endsWith(suffix, Qt::CaseInsensitive)) {
            text.chop(suffix.size());
            perUnit = pixelsPerRulerUnit(info.unit, ppi, g_traditionalPoints, 0);
            break;
        }
    }
    bool ok = false;
    const double value = QLocale::c().toDouble(text.trimmed(), &ok);
    pixels = value * perUnit;
    return ok && std::isfinite(pixels);
}

} // namespace pictura
