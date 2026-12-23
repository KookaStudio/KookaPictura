// The Info panel's gesture readouts (PAN-013 readout grid): the marquee, crop,
// line-like, and Free Transform geometry of the drag in progress, shown in the
// measure block and the X/Y and W/H blocks.

#include "info_panel.h"

#include "localization.h"

#include "api/document_bridge.h"
#include "api/transform_bridge.h"

#include <QtCore/QLocale>
#include <QtWidgets/QLabel>
#include <QtWidgets/QWidget>

#include <cmath>

namespace pictura {

void InfoPanel::setGestureReadout(const GestureReadout& readout)
{
    gesture_ = readout;
    updateMeasureBlocks();
    refresh(false);
}

QStringList InfoPanel::measureKeys() const
{
    switch (gesture_.kind) {
    case GestureReadout::Kind::Crop:
        return {QStringLiteral("A")};
    case GestureReadout::Kind::Line:
        return {QStringLiteral("A"), QStringLiteral("D")};
    case GestureReadout::Kind::Transform:
        return {QStringLiteral("A"), QStringLiteral("H"), QStringLiteral("V")};
    case GestureReadout::Kind::Box:
    case GestureReadout::Kind::None:
        break;
    }
    if (rulerMode_) {
        return {QStringLiteral("A"), QStringLiteral("L"), QStringLiteral("D2")};
    }
    return {};
}

void InfoPanel::updateMeasureBlocks()
{
    const QStringList keys = measureKeys();
    measureShown_ = !keys.isEmpty();
    if (measureShown_ && measure_->keyNames != keys) {
        rebuildRows(measure_, keys);
    }
    measure_->widget->setVisible(measureShown_);
    topRight_->widget->setVisible(!measureShown_);
    const QStringList sizeKeys = gesture_.kind == GestureReadout::Kind::Line
        ? QStringList{QStringLiteral("ΔX"), QStringLiteral("ΔY")}
        : QStringList{QStringLiteral("W"), QStringLiteral("H")};
    if (size_->keyNames != sizeKeys) {
        rebuildRows(size_, sizeKeys);
    }
}

QString InfoPanel::formatAngle(double degrees) const
{
    // Whatever rounds to zero reads 0.0, never -0.0.
    if (std::abs(degrees) < 0.05) {
        degrees = 0.0;
    }
    return uiNumericLocale().toString(degrees, 'f', 1) + QChar(u'°');
}

void InfoPanel::refreshGesture(int width, int height)
{
    const QLocale locale = uiNumericLocale();
    switch (gesture_.kind) {
    case GestureReadout::Kind::None:
        return;
    case GestureReadout::Kind::Box:
        setValues(size_, {formatMeasure(gesture_.size.width(), size_->unit, width),
                          formatMeasure(gesture_.size.height(), size_->unit, height)});
        return;
    case GestureReadout::Kind::Crop:
        setValues(size_, {formatMeasure(gesture_.size.width(), size_->unit, width),
                          formatMeasure(gesture_.size.height(), size_->unit, height)});
        setValues(measure_, {formatAngle(gesture_.angle)});
        return;
    case GestureReadout::Kind::Line: {
        const QPointF start = gesture_.start - rulerOrigin_;
        const QPointF delta = gesture_.delta;
        setValues(position_, {formatMeasure(start.x(), position_->unit, width),
                              formatMeasure(start.y(), position_->unit, height)});
        setValues(size_, {formatMeasure(delta.x(), size_->unit, width),
                          formatMeasure(delta.y(), size_->unit, height)});
        // Counter-clockwise from +X on screen, as the Ruler's A reads.
        const double angle = delta.isNull() ? 0.0 : std::atan2(-delta.y(), delta.x()) * 180.0 / M_PI;
        const double distance = std::hypot(delta.x(), delta.y());
        setValues(measure_, {formatAngle(angle),
                             position_->unit == MeasureUnit::Pixels
                                 ? locale.toString(distance, 'f', 1)
                                 : formatMeasure(distance, position_->unit, width)});
        return;
    }
    case GestureReadout::Kind::Transform: {
        if (!view_->transform_session_active()) {
            setValues(size_, {});
            setValues(measure_, {});
            return;
        }
        const auto percent = [&locale](double value) {
            return locale.toString(value, 'f', 1) + QLatin1Char('%');
        };
        setValues(size_, {percent(transform_width_pct(*view_)),
                          percent(transform_height_pct(*view_))});
        setValues(measure_, {formatAngle(transform_angle_degrees(*view_)),
                             formatAngle(transform_skew_h_degrees(*view_)),
                             formatAngle(transform_skew_v_degrees(*view_))});
        return;
    }
    }
}

} // namespace pictura
