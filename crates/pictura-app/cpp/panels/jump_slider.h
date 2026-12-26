#pragma once

#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QSlider>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOptionSlider>

namespace pictura {

// A slider that jumps to the clicked point and then tracks the
// cursor while held. Under the Fusion style the stock QSlider only page-steps on
// a left groove click (`SH_Slider_PageSetButtons` includes `LeftButton`), so the
// tracking branch never runs.
class JumpSlider : public QSlider {
public:
    enum class PressMode { Track, GrooveOnly };
    using QSlider::QSlider;

    JumpSlider(Qt::Orientation orientation, PressMode mode, QWidget* parent = nullptr)
        : QSlider(orientation, parent), mode_(mode)
    {
    }

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && startsSeek(event)) {
            seeking_ = true;
            setSliderDown(true);
            setSliderPosition(valueAt(event->position().toPoint()));
            event->accept();
            return;
        }
        if (!isSliderDown()) seeking_ = false;
        QSlider::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (isSeeking()) {
            setSliderPosition(valueAt(event->position().toPoint()));
            event->accept();
            return;
        }
        QSlider::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && isSeeking()) {
            seeking_ = false;
            setSliderPosition(valueAt(event->position().toPoint()));
            setSliderDown(false);
            event->accept();
            return;
        }
        QSlider::mouseReleaseEvent(event);
    }

private:
    bool isSeeking() const
    {
        return isSliderDown() && seeking_;
    }

    bool startsSeek(const QMouseEvent* event) const
    {
        if (event->buttons() != Qt::LeftButton || isSliderDown() || minimum() == maximum()) {
            return false;
        }
        QStyleOptionSlider option;
        initStyleOption(&option);
        const auto hit = style()->hitTestComplexControl(
            QStyle::CC_Slider, &option, event->position().toPoint(), this);
        // Keep Qt's grab offset on the handle. Wide targets also accept the
        // space above and below the thin painted track.
        return mode_ == PressMode::GrooveOnly ? hit == QStyle::SC_SliderGroove
                                              : hit != QStyle::SC_SliderHandle;
    }

    int valueAt(const QPoint& pos) const
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        const QRect groove =
            style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
        const QRect handle =
            style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
        const bool horizontal = orientation() == Qt::Horizontal;
        const int span = horizontal ? groove.width() - handle.width()
                                    : groove.height() - handle.height();
        if (span <= 0) return value();
        const QPoint relative = pos - groove.topLeft() - (handle.center() - handle.topLeft());
        const int offset = qBound(0, horizontal ? relative.x() : relative.y(), span);
        return QStyle::sliderValueFromPosition(minimum(), maximum(), offset, span, option.upsideDown);
    }

    PressMode mode_ = PressMode::Track;
    bool seeking_ = false;
};

} // namespace pictura
