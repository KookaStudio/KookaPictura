#pragma once

// The Move tool's drags into another document (#1770): the grab point a
// layer drag adds so the drop can land under the pointer, and the payload of a
// drag of selected pixels.

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QMimeData>
#include <QtCore/QPointF>

#include <optional>

namespace pictura {

inline constexpr char kMoveGrabMime[] = "application/x-pictura-move-grab";
inline constexpr char kMovePixelsMime[] = "application/x-pictura-move-pixels";

// The source image point where the Move-tool drag was pressed.
inline void setMoveGrab(QMimeData* mime, const QPointF& grab)
{
    mime->setData(kMoveGrabMime,
                  QByteArray::number(grab.x()) + ',' + QByteArray::number(grab.y()));
}

inline std::optional<QPointF> moveGrab(const QMimeData* mime)
{
    if (!mime || !mime->hasFormat(kMoveGrabMime)) {
        return std::nullopt;
    }
    const QList<QByteArray> parts = mime->data(kMoveGrabMime).split(',');
    bool okX = false;
    bool okY = false;
    const QPointF grab(parts.value(0).toDouble(&okX), parts.value(1).toDouble(&okY));
    if (parts.size() != 2 || !okX || !okY) {
        return std::nullopt;
    }
    return grab;
}

inline const void* movePixelsSource(const QMimeData* mime)
{
    return mime ? reinterpret_cast<const void*>(static_cast<quintptr>(
                      mime->data(kMovePixelsMime).toULongLong()))
                : nullptr;
}

inline QMimeData* makeMovePixelsDragMime(const void* source, const QPointF& grab)
{
    auto* mime = new QMimeData;
    mime->setData(kMovePixelsMime, QByteArray::number(reinterpret_cast<quintptr>(source)));
    setMoveGrab(mime, grab);
    return mime;
}

} // namespace pictura
