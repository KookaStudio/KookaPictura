#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QScrollArea>

#include "api/layers_api.h"
#include "localization.h"

namespace pictura::info_panel_detail {

inline QString fileSizeText(double bytes)
{
    if (!(bytes > 0.0)) {
        return QStringLiteral("—");
    }
    constexpr double kMiB = 1024.0 * 1024.0;
    if (bytes >= kMiB) {
        return uiNumericLocale().toString(bytes / kMiB, 'f', 1) + QLatin1Char('M');
    }
    return uiNumericLocale().toString(bytes / 1024.0, 'f', 1) + QLatin1Char('K');
}

inline QString colourModeText(const QString& mode)
{
    if (mode == QLatin1String("rgb")) return QStringLiteral("RGB");
    if (mode == QLatin1String("grayscale")) return QStringLiteral("Grayscale");
    if (mode == QLatin1String("cmyk")) return QStringLiteral("CMYK");
    if (mode == QLatin1String("lab")) return QStringLiteral("Lab");
    if (mode == QLatin1String("bitmap")) return QStringLiteral("Bitmap");
    if (mode == QLatin1String("indexed")) return QStringLiteral("Indexed");
    if (mode == QLatin1String("duotone")) return QStringLiteral("Duotone");
    if (mode == QLatin1String("multichannel")) return QStringLiteral("Multichannel");
    return mode.isEmpty() ? QStringLiteral("—") : mode;
}

inline QStringList colourChannelNames(const QString& mode)
{
    if (mode == QLatin1String("grayscale")) return {QStringLiteral("Gray")};
    if (mode == QLatin1String("cmyk")) {
        return {QStringLiteral("C"), QStringLiteral("M"), QStringLiteral("Y"), QStringLiteral("K")};
    }
    if (mode == QLatin1String("lab")) {
        return {QStringLiteral("L"), QStringLiteral("a"), QStringLiteral("b")};
    }
    if (mode == QLatin1String("bitmap")) return {QStringLiteral("Bitmap")};
    if (mode == QLatin1String("indexed")) return {QStringLiteral("Indexed")};
    if (mode == QLatin1String("duotone")) return {QStringLiteral("Duotone")};
    if (mode == QLatin1String("multichannel")) {
        return {QStringLiteral("Channel 1"), QStringLiteral("Channel 2"), QStringLiteral("Channel 3")};
    }
    return {QStringLiteral("R"), QStringLiteral("G"), QStringLiteral("B")};
}

inline QString layerTypeText(const layers_api::LayerRow& row)
{
    if (row.kind == QLatin1String("group")) return QStringLiteral("Group");
    if (row.kind == QLatin1String("background")) return QStringLiteral("Background");
    if (row.kind == QLatin1String("type")) return QStringLiteral("Type");
    if (row.shape) return QStringLiteral("Shape");
    if (row.hasAdjustment) return QStringLiteral("Adjustment");
    if (row.smartObject) return QStringLiteral("Smart Object");
    if (row.kind == QLatin1String("pixel")) return QStringLiteral("Pixel");
    return row.kind;
}

// The panel content scrolls inside its dock so the taller detail rows never
// force the panel column's minimum height.
class InfoScrollArea : public QScrollArea {
public:
    explicit InfoScrollArea(QWidget* parent = nullptr)
        : QScrollArea(parent)
    {
    }
    QSize minimumSizeHint() const override { return QSize(0, 0); }
};

} // namespace pictura::info_panel_detail
