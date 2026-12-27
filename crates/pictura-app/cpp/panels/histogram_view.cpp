#include "histogram_view.h"

#include "theme.h"
#include "accessibility.h"

#include <QtCore/QRectF>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>

#include <algorithm>

namespace pictura {

HistogramView::HistogramView(QWidget* parent)
    : QWidget(parent)
{
    setAccessibleName(tr("Histogram"));
}

void HistogramView::setSeries(const QVector<Series>& series, bool additive)
{
    series_ = series;
    setAccessibleDescription(tr("%1 series, levels 0 to 255").arg(series_.size()));
    additive_ = additive;
    update();
}

void HistogramView::clear()
{
    series_.clear();
    setAccessibleDescription(tr("Empty histogram"));
    resetPointer();
    update();
}

void HistogramView::resetPointer()
{
    dragging_ = false;
    ranged_ = false;
    point(-1, -1);
}

void HistogramView::setInteractive(bool interactive)
{
    interactive_ = interactive;
    setFocusPolicy(interactive ? Qt::StrongFocus : Qt::NoFocus);
    setMouseTracking(interactive);
}

QColor HistogramView::seriesColorForTest(int index) const
{
    return index >= 0 && index < series_.size() ? series_.at(index).color : QColor();
}

int HistogramView::levelAt(int x) const
{
    const int width = std::max(1, this->width() - 2);
    return std::clamp((x - 1) * 256 / width, 0, 255);
}

void HistogramView::point(int first, int last)
{
    if (first == first_ && last == last_) {
        return;
    }
    first_ = first;
    last_ = last;
    update();
    if (first >= 0 && !series_.isEmpty())
        setAccessibleDescription(tr("Levels %1 to %2, count at %2 is %3")
            .arg(first).arg(last).arg(series_.first().bins.value(last)));
    emit pointerChanged(first, last);
}

void HistogramView::mousePressEvent(QMouseEvent* event)
{
    if (!interactive_ || event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    anchor_ = levelAt(event->position().toPoint().x());
    dragging_ = true;
    ranged_ = false;
    point(anchor_, anchor_);
}

void HistogramView::mouseMoveEvent(QMouseEvent* event)
{
    if (!interactive_) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const int level = levelAt(event->position().toPoint().x());
    if (dragging_) {
        ranged_ = level != anchor_;
        point(std::min(anchor_, level), std::max(anchor_, level));
    } else if (!ranged_) {
        point(level, level);
    }
}

void HistogramView::mouseReleaseEvent(QMouseEvent* event)
{
    if (!interactive_ || event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    dragging_ = false;
}

void HistogramView::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!interactive_ || event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    emit uncachedRefreshRequested();
}

void HistogramView::leaveEvent(QEvent* event)
{
    if (interactive_ && !dragging_ && !ranged_) {
        point(-1, -1);
    }
    QWidget::leaveEvent(event);
}

void HistogramView::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), Theme::tokenColor(QStringLiteral("surface-input")));
    painter.setPen(Theme::tokenColor(QStringLiteral("border-input")));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
    const QRect area = rect().adjusted(1, 1, -1, -1);
    if (ranged_ && first_ >= 0) {
        const double step = double(area.width()) / 256.0;
        QColor band = Theme::tokenColor(QStringLiteral("graph-axis"));
        band.setAlpha(60);
        painter.fillRect(QRectF(area.x() + first_ * step, area.y(),
                                (last_ - first_ + 1) * step, area.height()),
                         band);
    }
    if (series_.isEmpty()) {
        return;
    }
    quint32 peak = 0;
    for (const Series& series : series_) {
        for (quint32 count : series.bins) {
            peak = std::max(peak, count);
        }
    }
    if (peak == 0) {
        return;
    }
    painter.setPen(Qt::NoPen);
    const auto draw = [&](const Series& series) {
        if (series.bins.isEmpty()) {
            return;
        }
        const double barWidth = double(area.width()) / series.bins.size();
        if (accessibility::colourBlindSafe() && series_.size() > 1) {
            constexpr Qt::BrushStyle styles[] = {Qt::HorPattern, Qt::BDiagPattern, Qt::FDiagPattern,
                                                  Qt::CrossPattern};
            painter.setBrush(QBrush(series.color, styles[(&series - series_.constData()) % 4]));
        } else {
            painter.setBrush(series.color);
        }
        for (int i = 0; i < series.bins.size(); ++i) {
            const double barHeight = double(series.bins[i]) / peak * area.height();
            painter.drawRect(QRectF(area.x() + i * barWidth, area.bottom() + 1 - barHeight,
                                    std::max(1.0, barWidth), barHeight));
        }
    };
    for (const Series& series : series_) {
        if (series.background) {
            draw(series);
        }
    }
    // Additive blend so overlapping channel curves brighten toward white, the
    // way Photoshop's RGB overlay reads.
    if (additive_) {
        painter.setCompositionMode(QPainter::CompositionMode_Plus);
    }
    for (const Series& series : series_) {
        if (!series.background) {
            draw(series);
        }
    }
}

} // namespace pictura

#include "moc_histogram_view.cpp"
