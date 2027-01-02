#include "acr_preview_pane.h"
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeyEvent>
#include <QTabletEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <cmath>

namespace pictura
{

void AcrPreviewPane::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() != Qt::Key_Space || !temporaryHand_)
        return QWidget::keyReleaseEvent(event);
    if (event->isAutoRepeat())
        return;
    temporaryHand_ = false;
    setCursor(tool_ == AcrTool::Hand ? Qt::OpenHandCursor : Qt::CrossCursor);
    if (!handDragged_) {
        // A tap retains the keyboard-only gesture shortcut.
        QKeyEvent tap(QEvent::KeyPress, Qt::Key_Return, event->modifiers());
        keyPressEvent(&tap);
    }
}

void AcrPreviewPane::moveCropBox(QPointF p)
{
    if (!cropStart_ || !cropBox_)
        return;
    auto& box = *cropBox_;
    if (!cropEdges_) {
        const auto topLeft = originalCrop_.topLeft() + p - *cropStart_;
        box.moveTo(qBound(0., topLeft.x(), qMax(0., 1. - box.width())),
            qBound(0., topLeft.y(), qMax(0., 1. - box.height())));
    } else {
        if (cropEdges_ & Qt::LeftEdge)
            box.setLeft(qMin(p.x(), box.right() - .01));
        if (cropEdges_ & Qt::RightEdge)
            box.setRight(qMax(p.x(), box.left() + .01));
        if (cropEdges_ & Qt::TopEdge)
            box.setTop(qMin(p.y(), box.bottom() - .01));
        if (cropEdges_ & Qt::BottomEdge)
            box.setBottom(qMax(p.y(), box.top() + .01));
    }
    update();
}

void AcrPreviewPane::tabletEvent(QTabletEvent* event)
{
    if (tool_ != AcrTool::AdjustmentBrush && !refine_)
        return QWidget::tabletEvent(event);
    const auto type = event->type() == QEvent::TabletPress ? QEvent::MouseButtonPress
        : event->type() == QEvent::TabletRelease           ? QEvent::MouseButtonRelease
                                                           : QEvent::MouseMove;
    if (type == QEvent::MouseButtonPress) {
        pressureSum_ = 0;
        pressureCount_ = 0;
    }
    if (event->pressure() > 0) {
        pressureSum_ += event->pressure();
        ++pressureCount_;
    }
    QMouseEvent pointer(type, event->position(), event->globalPosition(), event->button(),
        event->buttons(), event->modifiers());
    if (type == QEvent::MouseButtonPress)
        mousePressEvent(&pointer);
    else if (type == QEvent::MouseMove)
        mouseMoveEvent(&pointer);
    else {
        mouseReleaseEvent(&pointer);
        pressureCount_ = 0;
    }
    event->accept();
}

void AcrPreviewPane::targetDelta(QPoint delta)
{
    if (referenceActive_ && colorReference_.isNull()) {
        deferredTarget_ += delta;
        return;
    }
    QColor color(gestureR_, gestureG_, gestureB_);
    if (referenceActive_) {
        const int x = qBound(
            0, int(gestureStart_.x() * colorReference_.width()), colorReference_.width() - 1);
        const int y = qBound(
            0, int(gestureStart_.y() * colorReference_.height()), colorReference_.height() - 1);
        color = colorReference_.pixelColor(x, y);
    }
    emit targetedDragged(delta.x(), delta.y(), color.red(), color.green(), color.blue());
}

void AcrPreviewPane::mousePressEvent(QMouseEvent* event)
{
    if ((event->button() == Qt::MiddleButton
            || (event->button() == Qt::LeftButton && (tool_ == AcrTool::Hand || temporaryHand_)
                && pick_ == Pick::None))
        && !gestureActive_ && !displayedImage().isNull() && imageArea().contains(event->pos())) {
        handDragged_ = temporaryHand_;
        panning_ = true;
        panButton_ = event->button();
        panStartPos_ = event->pos();
        panStart_ = pan_;
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPoint pos = event->position().toPoint();
    int r = 0, g = 0, b = 0;
    if (!imageColorAt(pos, &r, &g, &b)) {
        QWidget::mousePressEvent(event);
        return;
    }
    gestureBefore_ = viewport(true).contains(pos);
    QPointF normalized;
    normalizedAt(pos, &normalized);
    if (pick_ != Pick::None) {
        if (pick_ == Pick::Guide) {
            guideStart_ = normalized;
            gestureCurrent_ = normalized;
        } else {
            const auto operation = pick_;
            pick_ = Pick::None;
            if (operation == Pick::Fringe)
                emit fringePicked(QColor(r, g, b));
            else
                emit rangePicked(QColor(r, g, b));
        }
        event->accept();
        return;
    }
    const QRect frame = gestureBefore_ ? beforeRect_ : imageRect_;
    const auto near = [&](QPointF p) {
        return std::hypot((normalized.x() - p.x()) * frame.width(),
                   (normalized.y() - p.y()) * frame.height())
            < 8;
    };
    if (cropBox_) {
        cropStart_ = normalized;
        originalCrop_ = *cropBox_;
        cropEdges_ = { };
        if (qAbs(normalized.x() - cropBox_->left()) * frame.width() < 9)
            cropEdges_ |= Qt::LeftEdge;
        else if (qAbs(normalized.x() - cropBox_->right()) * frame.width() < 9)
            cropEdges_ |= Qt::RightEdge;
        if (qAbs(normalized.y() - cropBox_->top()) * frame.height() < 9)
            cropEdges_ |= Qt::TopEdge;
        else if (qAbs(normalized.y() - cropBox_->bottom()) * frame.height() < 9)
            cropEdges_ |= Qt::BottomEdge;
        event->accept();
        return;
    }
    if (pins_ && !refine_) {
        for (const auto& pin : handles()) {
            if (!near(pin.point))
                continue;
            gestureStartPos_ = pos;
            moving_ = pin;
            emit pinSelected(pin.index);
            event->accept();
            return;
        }
    }
    switch (tool_) {
    case AcrTool::Zoom:
        if (!scrubby_ && !event->modifiers().testFlag(Qt::AltModifier)) {
            zoomRegion_ = QRect(pos, pos);
            event->accept();
            return;
        }
        if (scrubby_ && !event->modifiers().testFlag(Qt::AltModifier)) {
            scrubStart_ = pos;
            scrubFrame_ = targetRect(gestureBefore_);
            scrubZoom_ = fit_ ? fitZoom() : zoom_;
            scrubMoved_ = false;
            event->accept();
            return;
        }
        stepZoom(event->modifiers().testFlag(Qt::AltModifier) ? -1 : 1, event->position());
        event->accept();
        return;
    case AcrTool::WhiteBalance:
        emit whiteBalancePicked(r, g, b);
        event->accept();
        return;
    case AcrTool::ColorSampler: {
        QPointF point;
        normalizedAt(pos, &point);
        for (int i = 0; i < samples_.size(); ++i) {
            if (!near(samples_[i].normalized))
                continue;
            if (event->modifiers().testFlag(Qt::AltModifier))
                samples_.removeAt(i);
            else
                movingSample_ = i;
            updateSamples();
            update();
            event->accept();
            return;
        }
        if (samples_.size() >= 9)
            return;
        samples_.append({ point, QColor(r, g, b) });
        updateSamples();
        emit colorSamplerPicked(samples_.size() - 1, r, g, b);
        update();
        event->accept();
        return;
    }
    case AcrTool::TargetedAdjustment:
    case AcrTool::Crop:
    case AcrTool::Straighten:
    case AcrTool::AdjustmentBrush:
    case AcrTool::GraduatedFilter:
    case AcrTool::RadialFilter:
    case AcrTool::SpotRemoval:
    case AcrTool::RedEye: {
        QPointF start;
        if (!normalizedAt(pos, &start)) {
            QWidget::mousePressEvent(event);
            return;
        }
        gestureActive_ = true;
        gestureStartPos_ = pos;
        gestureCurrentPos_ = pos;
        gestureStart_ = start;
        gestureCurrent_ = start;
        gesturePoints_.clear();
        gesturePoints_.append(start);
        gestureR_ = r;
        gestureG_ = g;
        gestureB_ = b;
        update();
        event->accept();
        return;
    }
    default:
        break;
    }
    QWidget::mousePressEvent(event);
}

void AcrPreviewPane::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint pos = event->position().toPoint();
    if (cropStart_) {
        QPointF p;
        normalizedAt(pos, &p);
        moveCropBox(p);
        event->accept();
        return;
    }
    if (zoomRegion_) {
        zoomRegion_->setBottomRight(pos);
        update();
        event->accept();
        return;
    }
    if (scrubStart_ && event->buttons().testFlag(Qt::LeftButton)) {
        const int distance = pos.x() - scrubStart_->x();
        if (scrubMoved_ || qAbs(distance) >= 3) {
            scrubMoved_ = true;
            setZoom(scrubZoom_ * std::exp2(distance / 120.0), QPointF(*scrubStart_));
        }
        event->accept();
        return;
    }
    if (guideStart_ || moving_ || movingSample_ >= 0) {
        normalizedAt(pos, &gestureCurrent_);
        if (movingSample_ >= 0 && movingSample_ < samples_.size())
            samples_[movingSample_].normalized = gestureCurrent_;
        if (moving_)
            moving_->point = gestureCurrent_;
        update();
        event->accept();
        return;
    }
    updatePicker(pos);
    if (gestureActive_ && event->buttons().testFlag(Qt::LeftButton)) {
        gestureCurrentPos_ = pos;
        normalizedAt(pos, &gestureCurrent_);
        if ((tool_ == AcrTool::AdjustmentBrush || tool_ == AcrTool::SpotRemoval || refine_)
            && gesturePoints_.last() != gestureCurrent_)
            gesturePoints_.append(gestureCurrent_);
        if (tool_ == AcrTool::TargetedAdjustment) {
            const auto d = pos - gestureStartPos_;
            if (d.manhattanLength() >= 2) {
                targetDelta(d);
                gestureStartPos_ = pos;
            }
        }
        update();
        event->accept();
        return;
    }
    if (panning_ && event->buttons().testFlag(panButton_) && !displayedImage().isNull()) {
        pan_ = boundedPan(panStart_ + (event->position() - panStartPos_));
        update();
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void AcrPreviewPane::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && cropStart_) {
        QPointF p;
        normalizedAt(event->pos(), &p);
        moveCropBox(p);
        const auto crop = *cropBox_;
        cropStart_.reset();
        cropBox_.reset();
        emit cropEdited(crop);
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && (guideStart_ || moving_ || movingSample_ >= 0)) {
        QPointF p;
        normalizedAt(event->pos(), &p);
        if (guideStart_) {
            QLineF line(*guideStart_, p);
            guideStart_.reset();
            if (line.length() > 0.01) {
                if (guides_.size() >= 4)
                    guides_.clear();
                guides_.append(line);
                emit guidePicked(line);
            }
            // Keep the tool armed until there are enough guides to solve.
            pick_ = guides_.size() < 2 ? Pick::Guide : Pick::None;
        }
        if (moving_) {
            const auto pin = *moving_;
            moving_.reset();
            if (gestureStartPos_ != event->pos())
                emit pinMoved(pin.index, pin.handle, p);
        }
        if (movingSample_ >= 0 && movingSample_ < samples_.size())
            samples_[movingSample_].normalized = p;
        movingSample_ = -1;
        update();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && zoomRegion_) {
        zoomRegion_->setBottomRight(event->pos());
        const auto region = zoomRegion_->normalized();
        zoomRegion_.reset();
        if (region.width() < 4 || region.height() < 4)
            stepZoom(1, event->position());
        else {
            const QRect view = splitMode_ >= 3 ? imageArea() : viewport(gestureBefore_);
            const double scale = qMin(
                double(view.width()) / region.width(), double(view.height()) / region.height());
            setZoom((fit_ ? fitZoom() : zoom_) * scale, region.center());
            pan_ = boundedPan(pan_ + view.center() - region.center());
        }
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && scrubStart_) {
        if (!scrubMoved_)
            stepZoom(1, QPointF(*scrubStart_));
        scrubStart_.reset();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && gestureActive_) {
        gestureActive_ = false;
        normalizedAt(event->position().toPoint(), &gestureCurrent_);
        const QPointF a = gestureStart_;
        const QPointF c = gestureCurrent_;
        const double x0 = qMin(a.x(), c.x());
        const double y0 = qMin(a.y(), c.y());
        const double x1 = qMax(a.x(), c.x());
        const double y1 = qMax(a.y(), c.y());
        const QSize area = (gestureBefore_ ? beforeRect_ : imageRect_).size();
        const double dx = (c.x() - a.x()) * area.width();
        const double dy = (c.y() - a.y()) * area.height();
        const double dragPx = std::hypot(dx, dy);
        if (gesturePoints_.last() != c)
            gesturePoints_.append(c);
        if (refine_)
            emit brushStrokePicked(gesturePoints_);
        else
            switch (tool_) {
            case AcrTool::Crop:
                if (cropRatio_ > 0) {
                    const double ratio = cropRatio_ * area.height() / qMax(1, area.width());
                    const double width = qMin(x1 - x0, (y1 - y0) * ratio);
                    emit cropPicked(x0, y0, width, width / ratio);
                } else
                    emit cropPicked(x0, y0, x1 - x0, y1 - y0);
                break;
            case AcrTool::Straighten:
                if (dragPx >= 1.0) {
                    const double angle = std::atan2(dy, dx) * (180.0 / std::acos(-1.0));
                    emit straightenPicked(-std::remainder(angle, 90.0));
                }
                break;
            case AcrTool::SpotRemoval:
                emit spotPicked(a.x(), a.y(), 0.0);
                break;
            case AcrTool::RedEye:
                emit redEyePicked(x0, y0, qMax(0.005, x1 - x0), qMax(0.005, y1 - y0));
                break;
            case AcrTool::AdjustmentBrush:
                emit brushStrokePicked(gesturePoints_);
                break;
            case AcrTool::GraduatedFilter:
                emit graduatedPicked(a.x(), a.y(), c.x(), c.y());
                break;
            case AcrTool::RadialFilter:
                emit radialPicked(a.x(), a.y(), c.x(), c.y());
                break;
            case AcrTool::TargetedAdjustment:
                if (event->pos() != gestureStartPos_)
                    targetDelta(event->pos() - gestureStartPos_);
                break;
            default:
                break;
            }
        gesturePoints_.clear();
        update();
        event->accept();
        return;
    }
    if (event->button() == panButton_ && panning_) {
        panning_ = false;
        setCursor(tool_ == AcrTool::Hand ? Qt::OpenHandCursor : Qt::CrossCursor);
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void AcrPreviewPane::pickGuide()
{
    pick_ = Pick::Guide;
    setCursor(Qt::CrossCursor);
}
void AcrPreviewPane::pickFringe()
{
    pick_ = Pick::Fringe;
    setCursor(Qt::CrossCursor);
}
void AcrPreviewPane::pickRange()
{
    pick_ = Pick::Range;
    setCursor(Qt::CrossCursor);
}

void AcrPreviewPane::setCorrections(const AcrToolState& state, int selected, bool refine)
{
    corrections_ = state;
    selected_ = selected;
    refine_ = refine;
    update();
}

QList<AcrPreviewPane::Pin> AcrPreviewPane::handles() const
{
    QList<Pin> result;
    if (tool_ == AcrTool::SpotRemoval) {
        for (int i = 0; i < corrections_.spots.size(); ++i) {
            const auto& spot = corrections_.spots.at(i);
            result.append(Pin { i, 0, { spot.x, spot.y } });
            if (spot.sourceX >= 0)
                result.append(Pin { i, 1, { spot.sourceX, spot.sourceY } });
        }
    } else if (tool_ == AcrTool::RedEye) {
        for (int i = 0; i < corrections_.redEyes.size(); ++i) {
            const auto& eye = corrections_.redEyes.at(i);
            result.append(Pin { i, 0, { eye.x + eye.width / 2, eye.y + eye.height / 2 } });
            result.append(Pin { i, 1, { eye.x + eye.width, eye.y + eye.height } });
        }
    } else {
        const int kind = tool_ == AcrTool::AdjustmentBrush ? 0
            : tool_ == AcrTool::GraduatedFilter            ? 1
            : tool_ == AcrTool::RadialFilter               ? 2
                                                           : -1;
        for (int i = 0; i < corrections_.locals.size(); ++i) {
            const auto& edit = corrections_.locals.at(i);
            if (edit.kind != kind || edit.points.isEmpty())
                continue;
            result.append(Pin { i, 0, edit.points.first() });
            if (kind && edit.points.size() > 1)
                result.append(Pin { i, 1, edit.points.last() });
        }
    }
    return result;
}

void AcrPreviewPane::drawPins(QPainter& painter, const QRect& target)
{
    const auto at = [&](QPointF p) {
        return QPointF(target.x() + p.x() * target.width(), target.y() + p.y() * target.height());
    };
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (zoomRegion_) {
        painter.setPen(QPen(Qt::white, 1.5, Qt::DashLine));
        painter.drawRect(zoomRegion_->normalized());
    }
    if (cropBox_) {
        const QRectF box(at(cropBox_->topLeft()), at(cropBox_->bottomRight()));
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(Qt::white, 2));
        painter.drawRect(box);
        for (auto corner : { box.topLeft(), box.bottomRight(), box.topRight(), box.bottomLeft() })
            painter.drawEllipse(corner, 4., 4.);
    }
    if (tool_ == AcrTool::Crop && cropGrid_) {
        const auto box = cropBox_ ? QRectF(at(cropBox_->topLeft()), at(cropBox_->bottomRight()))
            : gestureActive_      ? QRectF(at(gestureStart_), at(gestureCurrent_)).normalized()
                                  : QRectF(target);
        painter.setPen(QPen(QColor(255, 255, 255, 175), 1));
        for (int i : { 1, 2 }) {
            auto x = box.x() + box.width() * i / 3;
            auto y = box.y() + box.height() * i / 3;
            painter.drawLine(QPointF(x, box.top()), QPointF(x, box.bottom()));
            painter.drawLine(QPointF(box.left(), y), QPointF(box.right(), y));
        }
    }
    painter.setPen(QPen(Qt::cyan, 1.5));
    for (auto line : guides_)
        painter.drawLine(at(line.p1()), at(line.p2()));
    if (guideStart_)
        painter.drawLine(at(*guideStart_), at(gestureCurrent_));
    if (mask_ && selected_ >= 0 && selected_ < corrections_.locals.size()
        && (tool_ == AcrTool::AdjustmentBrush || tool_ == AcrTool::GraduatedFilter
            || tool_ == AcrTool::RadialFilter)) {
        auto& local = corrections_.locals.at(selected_);
        auto brush = [&](const QList<QPointF>& points, double radius, bool erase) {
            QPolygonF path;
            for (auto point : points)
                path << at(point);
            painter.setPen(QPen(erase ? QColor(50, 150, 255, 140) : QColor(255, 60, 35, 110),
                qMax(1., 2 * radius * qMin(target.width(), target.height())), Qt::SolidLine,
                Qt::RoundCap, Qt::RoundJoin));
            if (path.size() == 1)
                painter.drawPoint(path.first());
            else
                painter.drawPolyline(path);
        };
        if (!local.kind)
            brush(local.points, local.radius, false);
        else if (local.points.size() > 1) {
            auto a = at(local.points.first()), b = at(local.points.last());
            QColor red(255, 60, 35, 110);
            if (local.kind == 1) {
                QLinearGradient gradient(a, b);
                gradient.setColorAt(0, local.invert ? red : QColor(Qt::transparent));
                gradient.setColorAt(1, local.invert ? QColor(Qt::transparent) : red);
                painter.fillRect(target, gradient);
            } else {
                painter.save();
                painter.translate(a);
                painter.rotate(local.angle);
                painter.setBrush(red);
                painter.drawEllipse(QPointF(), qAbs(b.x() - a.x()), qAbs(b.y() - a.y()));
                painter.restore();
            }
        }
        for (const auto& stroke : local.strokes)
            brush(stroke.points, stroke.radius, stroke.erase);
    }
    if (!pins_)
        return;
    QPointF last;
    for (auto pin : handles()) {
        if (moving_ && moving_->index == pin.index && moving_->handle == pin.handle)
            pin.point = moving_->point;
        const auto center = at(pin.point);
        painter.setPen(QPen(Qt::black, 1.5));
        if (pin.handle)
            painter.drawLine(last, center);
        painter.setBrush(pin.index == selected_ ? Qt::yellow : Qt::white);
        painter.drawEllipse(center, 5., 5.);
        last = center;
    }
}

void AcrPreviewPane::nextSource()
{
    if (tool_ != AcrTool::SpotRemoval || selected_ < 0 || selected_ >= corrections_.spots.size())
        return;
    auto& spot = corrections_.spots.at(selected_);
    const QPointF origin(spot.x, spot.y);
    const auto d = QPointF(spot.sourceX, spot.sourceY) - origin;
    emit pinMoved(selected_, 1, origin + QPointF(-d.y(), d.x()));
}

void AcrPreviewPane::initializeSamples()
{
    samplesBar_ = new QWidget(this);
    auto* layout = new QHBoxLayout(samplesBar_);
    layout->setContentsMargins(2, 0, 2, 0);
    format_ = new QComboBox(samplesBar_);
    format_->setObjectName(QStringLiteral("acrSampleFormat"));
    format_->addItems({ tr("RGB"), tr("Lab") });
    layout->addWidget(format_);
    sampleLabel_ = new QLabel(samplesBar_);
    sampleLabel_->setObjectName(QStringLiteral("acrSamples"));
    sampleLabel_->setWordWrap(true);
    sampleLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(sampleLabel_, 1);
    auto* clear = new QToolButton(samplesBar_);
    clear->setText(tr("Clear samples"));
    layout->addWidget(clear);
    connect(clear, &QToolButton::clicked, this, &AcrPreviewPane::clearColorSamples);
    connect(format_, &QComboBox::currentIndexChanged, this, &AcrPreviewPane::updateSamples);
    samplesBar_->hide();
}

// sRGB to CIE Lab using the D65 reference white of the displayed preview.
static QString labReadout(const QColor& color)
{
    auto linear
        = [](double t) { return t > .04045 ? std::pow((t + .055) / 1.055, 2.4) : t / 12.92; };
    auto f = [](double t) { return t > .008856 ? std::cbrt(t) : 7.787 * t + 16. / 116.; };
    const auto r = linear(color.redF()), g = linear(color.greenF()), b = linear(color.blueF());
    const auto x = f((.412456 * r + .357576 * g + .180438 * b) / .95047);
    const auto y = f(.212673 * r + .715152 * g + .072175 * b);
    const auto z = f((.019334 * r + .119192 * g + .950304 * b) / 1.08883);
    return QStringLiteral("%1/%2/%3")
        .arg(qRound(116 * y - 16))
        .arg(qRound(500 * (x - y)))
        .arg(qRound(200 * (y - z)));
}

void AcrPreviewPane::updateSamples()
{
    QStringList values;
    int index = 0;
    for (auto& sample : samples_) {
        const auto& image = displayedImage();
        auto pt = sample.normalized;
        if (!image.isNull()) {
            sample.color
                = image.pixelColor(qBound(0, int(pt.x() * image.width()), image.width() - 1),
                    qBound(0, int(pt.y() * image.height()), image.height() - 1));
            int r, g, b;
            if (imageColorAt(imageRect_.topLeft()
                        + QPoint(
                            int(pt.x() * imageRect_.width()), int(pt.y() * imageRect_.height())),
                    &r, &g, &b))
                sample.color = QColor(r, g, b);
        }
        const auto& c = sample.color;
        QString value = format_->currentIndex()
            ? labReadout(c)
            : QStringLiteral("%1/%2/%3").arg(c.red()).arg(c.green()).arg(c.blue());
        values << QStringLiteral("%1: %2").arg(++index).arg(value);
    }
    sampleLabel_->setText(values.join(QStringLiteral("    ")));
}

QImage AcrPreviewPane::displayPixels(const QImage& image) const
{
    if (!visualize_ || tool_ != AcrTool::SpotRemoval)
        return applyClipping(image, shadowClipping(), highlightClipping());
    const auto gray = image.convertToFormat(QImage::Format_Grayscale8);
    auto edges = gray;
    for (int y = 0; y < gray.height(); ++y) {
        auto* out = edges.scanLine(y);
        const auto* row = gray.constScanLine(y);
        const auto* next = gray.constScanLine(qMin(y + 1, gray.height() - 1));
        for (int x = 0; x < gray.width(); ++x)
            out[x] = qMin(255,
                6 * (qAbs(row[x] - row[qMin(x + 1, gray.width() - 1)]) + qAbs(row[x] - next[x])));
    }
    return edges;
}

} // namespace pictura
