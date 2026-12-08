#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QRect>
#include <QtCore/QRectF>

namespace pictura {

// The ink box of a rendered type preview: the box round its non-transparent
// pixels inside `rect`, or `rect` itself when the buffer is missing or blank.
inline QRectF typeInkBox(const QRect& rect, const QByteArray& rgba)
{
    if (rect.isEmpty()) {
        return QRectF();
    }
    const int width = rect.width();
    const int height = rect.height();
    if (rgba.size() != width * height * 4) {
        return QRectF(rect);
    }
    int left = width;
    int right = -1;
    int top = height;
    int bottom = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (uchar(rgba.at((y * width + x) * 4 + 3)) != 0) {
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
    }
    if (right < 0) {
        return QRectF(rect);
    }
    return QRectF(rect.left() + left, rect.top() + top, right - left + 1, bottom - top + 1);
}

} // namespace pictura
