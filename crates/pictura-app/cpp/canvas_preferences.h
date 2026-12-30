#pragma once

#include <QtCore/QPointF>
#include <QtCore/QSizeF>
#include <QtCore/QString>
#include <QtGui/QColor>

#include <array>

namespace pictura {

struct Preferences;

// Where a drag's value box sits relative to the pointer. The values are the
// stored `transformationValues` codes.
enum class TransformationValues { Never, TopLeft, TopRight, BottomLeft, BottomRight };

// The preferences canvases read while they paint or handle input.
struct CanvasPreferences {
    bool zoomWithScrollWheel = true;
    bool zoomClickedPointToCenter = false;
    TransformationValues transformationValues = TransformationValues::BottomRight;
    QColor smartGuideColor{255, 74, 255};
    QColor sliceColor{74, 113, 255};
    bool showSliceNumbers = true;
    bool showSliceBadges = true;
    // Snap Vector Tools And Transforms To Pixel Grid.
    bool snapToPixelGrid = true;
};

const CanvasPreferences& canvasPreferences();

// Take the canvas settings and the Type unit from `preferences`.
void configureCanvasPreferences(const Preferences& preferences);

// The canvas colour chosen for each screen mode, in ScreenMode order; invalid
// for the automatic one.
std::array<QColor, 3> preferredCanvasColors(const Preferences& preferences);

// The top-left corner of a value box of `size` beside `pointer`.
QPointF transformationValuesOrigin(TransformationValues side, const QPointF& pointer,
                                   const QSizeF& size);

// Units & Rulers > Type: document pixels per unit at `ppi`, and the suffix the
// type fields show.
double pixelsPerTypeUnit(double ppi);
QString typeUnitSuffix();

// A typed type length in document pixels. Its own px, pt or mm suffix wins over
// the Type unit; false when it is not a number.
bool parseTypeLength(QString text, double ppi, double& pixels);

} // namespace pictura
