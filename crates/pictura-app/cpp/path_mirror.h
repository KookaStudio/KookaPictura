#pragma once

// The live path mirror (#691), a Kooka Pictura extension: no Photoshop version
// mirrors a path while it is drawn. The Pen and shape tools keep the axis in
// their options (0 Off, 1 Vertical, 2 Horizontal; the position a fraction of
// the document's width or height); this resolves it for one document.

#include <QtCore/QLineF>
#include <QtCore/QPointF>
#include <QtCore/QSizeF>
#include <QtGui/QTransform>

class QComboBox;
class QWidget;

namespace pictura {

struct PathMirror {
    int axis = 0;
    // The axis in document pixels: x when Vertical, y when Horizontal.
    double at = 0.0;
    QSizeF document;

    static PathMirror of(int axis, double position, QSizeF document);
    // The reach of the grips and the snap in document pixels: eight screen
    // pixels at `zoom`, as the Pen's anchors.
    static double hitRadius(double zoom);

    bool on() const { return axis == 1 || axis == 2; }
    // The axis across the document; null when Off.
    QLineF line() const;
    QTransform reflection() const;
    double distance(QPointF p) const;
    // `p` moved onto the axis when within `radius` px of it.
    QPointF snap(QPointF p, double radius) const;
    // Whether `p` is within `radius` px of a grip, one at each end of the axis.
    bool onGrip(QPointF p, double radius) const;
    // The position (0-1) that puts the axis through `p`.
    double positionAt(QPointF p) const;
};

// The options-bar Mirror combo: Off, Vertical, Horizontal, by axis index.
QComboBox* makeMirrorCombo(QWidget* parent, const QString& objectName, int axis);

} // namespace pictura
