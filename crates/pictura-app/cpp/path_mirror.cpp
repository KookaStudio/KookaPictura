#include "path_mirror.h"

#include <QtCore/QCoreApplication>
#include <QtWidgets/QComboBox>

#include <algorithm>
#include <cmath>

namespace pictura {

PathMirror PathMirror::of(int axis, double position, QSizeF document)
{
    PathMirror m;
    m.document = document;
    if (axis != 1 && axis != 2) {
        return m;
    }
    m.axis = axis;
    const double span = axis == 1 ? document.width() : document.height();
    m.at = std::clamp(position, 0.0, 1.0) * span;
    return m;
}

double PathMirror::hitRadius(double zoom)
{
    return 8.0 / std::max(zoom, 1e-6);
}

QLineF PathMirror::line() const
{
    switch (axis) {
    case 1:
        return QLineF(at, 0.0, at, document.height());
    case 2:
        return QLineF(0.0, at, document.width(), at);
    default:
        return {};
    }
}

QTransform PathMirror::reflection() const
{
    switch (axis) {
    case 1:
        return QTransform(-1.0, 0.0, 0.0, 1.0, 2.0 * at, 0.0);
    case 2:
        return QTransform(1.0, 0.0, 0.0, -1.0, 0.0, 2.0 * at);
    default:
        return {};
    }
}

double PathMirror::distance(QPointF p) const
{
    switch (axis) {
    case 1:
        return std::abs(p.x() - at);
    case 2:
        return std::abs(p.y() - at);
    default:
        return INFINITY;
    }
}

QPointF PathMirror::snap(QPointF p, double radius) const
{
    if (distance(p) > radius) {
        return p;
    }
    return axis == 1 ? QPointF(at, p.y()) : QPointF(p.x(), at);
}

bool PathMirror::onGrip(QPointF p, double radius) const
{
    const QLineF axisLine = line();
    return !axisLine.isNull()
        && (QLineF(p, axisLine.p1()).length() <= radius
            || QLineF(p, axisLine.p2()).length() <= radius);
}

double PathMirror::positionAt(QPointF p) const
{
    const double span = axis == 1 ? document.width() : document.height();
    if (!on() || span <= 0.0) {
        return 0.5;
    }
    return std::clamp((axis == 1 ? p.x() : p.y()) / span, 0.0, 1.0);
}

QComboBox* makeMirrorCombo(QWidget* parent, const QString& objectName, int axis)
{
    auto* combo = new QComboBox(parent);
    combo->setObjectName(objectName);
    combo->setToolTip(QCoreApplication::translate(
        "PicturaUi", "Mirror the path while drawing (a Kooka Pictura extension)"));
    combo->addItems({QCoreApplication::translate("PicturaUi", "Mirror: Off"),
                     QCoreApplication::translate("PicturaUi", "Mirror: Vertical"),
                     QCoreApplication::translate("PicturaUi", "Mirror: Horizontal")});
    combo->setCurrentIndex(std::clamp(axis, 0, 2));
    return combo;
}

} // namespace pictura
