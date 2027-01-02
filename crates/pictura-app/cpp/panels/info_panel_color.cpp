// The Info panel's colour readouts (PAN-013): the sampled colour in each colour
// mode and depth, and its before/after values while an adjustment is being made.

#include "info_panel.h"

#include "color_models.h"
#include "localization.h"

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include <QtCore/QPointer>
#include <QtCore/QTimer>

#include <cmath>

namespace pictura {

namespace {

// The CMYK readout's four whole percentages, through the working profile. A
// clear sample holds no ink, where the profile would print black.
QVector<int> cmykPercents(const QColor& color)
{
    if (color.alpha() == 0) {
        return {0, 0, 0, 0};
    }
    const CmykPercent inks = rgbToCmyk(color);
    return {int(std::lround(inks.c)), int(std::lround(inks.m)), int(std::lround(inks.y)),
            int(std::lround(inks.k))};
}

// `before/after` per channel, or the values alone when only one is read.
QStringList paired(const QList<QStringList>& readings)
{
    QStringList values = readings.first();
    for (int i = 0; readings.size() == 2 && i < values.size(); ++i) {
        values[i] += QLatin1Char('/') + readings.last().at(i);
    }
    return values;
}

} // namespace

void InfoPanel::setSampleSize(int size)
{
    if (size == sampleSize_) {
        return;
    }
    sampleSize_ = size;
    refresh(false);
    refreshSamplers();
}

// The mean of the sampled box of `colorPreview_`, by the engine's integer rule:
// colour weighted by alpha, clear when nothing in the box is visible.
// ponytail: the preview image covers only the visible section, so a box across
// its edge averages the part inside.
QColor InfoPanel::previewColor(int x, int y) const
{
    if (!previewArea_.contains(x, y)) {
        return {};
    }
    const int radius = (sampleSize_ - 1) / 2;
    const QRect box = QRect(x - radius, y - radius, sampleSize_, sampleSize_)
                          .intersected(previewArea_)
                          .translated(-previewArea_.topLeft())
                          .intersected(colorPreview_.rect());
    if (box.isEmpty()) {
        return {};
    }
    int red = 0;
    int green = 0;
    int blue = 0;
    int weight = 0;
    for (int row = box.top(); row <= box.bottom(); ++row) {
        for (int column = box.left(); column <= box.right(); ++column) {
            const QRgb pixel = colorPreview_.pixel(column, row);
            const int alpha = qAlpha(pixel);
            red += qRed(pixel) * alpha;
            green += qGreen(pixel) * alpha;
            blue += qBlue(pixel) * alpha;
            weight += alpha;
        }
    }
    if (weight == 0) {
        return QColor::fromRgba(0);
    }
    return QColor(red / weight, green / weight, blue / weight);
}

bool InfoPanel::showColor(Readout* readout, int x, int y, ColorSample& sample)
{
    const ColorReadout mode = readout->colorMode;
    // No adjustment changes the layer's opacity, so it never pairs.
    if (mode == ColorReadout::Opacity) {
        setValues(readout, colorValues(readout, QColor()));
        return false;
    }
    const bool wantsScene = readout->bits == 32
        && (mode == ColorReadout::ActualColor || mode == ColorReadout::Rgb
            || mode == ColorReadout::Grayscale);
    if (wantsScene && sample.scenes.isEmpty()) {
        auto scene = adjustment_preview_scene(*view_, x, y, sampleSize_);
        adjustmentShown_ = adjustmentShown_ || !scene.empty();
        if (scene.empty()) {
            scene = hdr_scene_mean(*view_, x, y, sampleSize_);
        }
        for (std::size_t at = 0; at + 4 <= scene.size(); at += 4) {
            sample.scenes.append({scene[at], scene[at + 1], scene[at + 2]});
        }
    }
    QList<QStringList> readings;
    if (wantsScene && !sample.scenes.isEmpty()) {
        const auto format = [](double value) { return uiNumericLocale().toString(value, 'g', 7); };
        for (const auto& [r, g, b] : std::as_const(sample.scenes)) {
            readings << (mode == ColorReadout::Grayscale
                             ? QStringList{format(0.2126 * r + 0.7152 * g + 0.0722 * b)}
                             : QStringList{format(r), format(g), format(b)});
        }
        setValues(readout, paired(readings));
        return true;
    }
    if (sample.colors.isEmpty()) {
        if (const QColor preview = previewColor(x, y); preview.isValid()) {
            sample.colors.append(preview);
        }
    }
    if (sample.colors.isEmpty()) {
        for (const quint32 argb : adjustment_preview_argb(*view_, x, y, sampleSize_)) {
            sample.colors.append(QColor::fromRgba(QRgb(argb)));
            adjustmentShown_ = true;
        }
        if (sample.colors.isEmpty()) {
            // The readout follows the pointer; a pending Move composite must not
            // stall it. It catches up on the next refresh after the worker lands.
            sample.colors.append(QColor::fromRgba(QRgb(sample_argb_shown(*view_, x, y, sampleSize_))));
        }
    }
    for (const QColor& color : std::as_const(sample.colors)) {
        readings << colorValues(readout, color);
    }
    setValues(readout, paired(readings));
    return false;
}

QStringList InfoPanel::colorValues(const Readout* readout, const QColor& color) const
{
    const auto number = [](int value) { return uiNumericLocale().toString(value); };
    const int bits = readout->bits;
    switch (readout->colorMode) {
    // ponytail: no proofing engine; Proof Color reads the same sRGB values as Actual Color.
    case ColorReadout::ActualColor:
    case ColorReadout::ProofColor:
    case ColorReadout::Rgb:
        return {formatChannel(color.red(), bits), formatChannel(color.green(), bits),
                formatChannel(color.blue(), bits)};
    case ColorReadout::Grayscale:
        return {formatChannel(qGray(color.rgb()), bits)};
    case ColorReadout::Hsb:
        return {number(qMax(0, color.hue())), number(qRound(color.saturationF() * 100.0)),
                number(qRound(color.valueF() * 100.0))};
    case ColorReadout::Cmyk: {
        const QVector<int> cmyk = cmykPercents(color);
        const bool printable = color.alpha() == 0
            || picker_in_gamut(color.red(), color.green(), color.blue());
        const QString mark = printable ? QString() : QStringLiteral("!");
        return {number(cmyk[0]) + mark, number(cmyk[1]) + mark, number(cmyk[2]) + mark,
                number(cmyk[3]) + mark};
    }
    case ColorReadout::Lab: {
        double l = 0.0;
        double a = 0.0;
        double b = 0.0;
        rgbToLab(color, &l, &a, &b);
        return {number(qRound(l)), number(qRound(a)), number(qRound(b))};
    }
    case ColorReadout::TotalInk: {
        const QVector<int> cmyk = cmykPercents(color);
        return {number(cmyk[0] + cmyk[1] + cmyk[2] + cmyk[3])};
    }
    case ColorReadout::Opacity: {
        const int opacity = view_ ? active_layer_opacity(*view_) : -1;
        return opacity >= 0 ? QStringList{number(qRound(opacity / 255.0 * 100.0))} : QStringList{};
    }
    }
    return {};
}

// The legacy readout scales the 8-bit sample. Native HDR cursor values take the scene path.
QString InfoPanel::formatChannel(int value, int bits) const
{
    switch (bits) {
    case 16:
        return uiNumericLocale().toString(value * 257);
    case 32:
        return uiNumericLocale().toString(value / 255.0, 'f', 3);
    default:
        return uiNumericLocale().toString(value);
    }
}

void InfoPanel::followAdjustments()
{
    for (const QMetaObject::Connection& link : std::as_const(adjustmentLinks_)) {
        disconnect(link);
    }
    adjustmentLinks_.clear();
    adjustmentShown_ = view_ && adjustment_preview_active(*view_);
    // A new timer per view: a pending refresh of the previous one goes with it.
    delete adjustmentTimer_;
    adjustmentTimer_ = nullptr;
    if (!view_) {
        return;
    }
    adjustmentTimer_ = new QTimer(this);
    adjustmentTimer_->setSingleShot(true);
    adjustmentTimer_->setInterval(0);
    const QPointer<PictureView> view = view_;
    connect(adjustmentTimer_, &QTimer::timeout, this, [this, view] {
        const bool live = view && adjustment_preview_active(*view);
        if (!live && !adjustmentShown_) {
            return;
        }
        adjustmentShown_ = live;
        refresh(false);
        refreshSamplers();
    });
    // Ask for the preview on the next turn, not in the signal: an exact present
    // reports its damage while the preview state is set aside.
    const auto changed = [this] {
        if (!adjustmentTimer_->isActive()) {
            adjustmentTimer_->start();
        }
    };
    adjustmentLinks_ = {connect(view_, &PictureView::regionDamaged, this, changed),
                        connect(view_, &PictureView::changed, this, changed)};
}

} // namespace pictura
