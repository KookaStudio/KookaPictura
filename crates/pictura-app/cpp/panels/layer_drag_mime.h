#pragma once

#include <QtCore/QMimeData>
#include <QtCore/QStringList>

namespace pictura {

/// MIME type carrying dragged layer paths between the tree and the strip buttons.
inline constexpr char kLayerMimeType[] = "application/x-pictura-layer";
/// MIME type tagging a layer drag with its document (the source PictureView's
/// address, compared but never dereferenced until a frame lookup vouches for it).
inline constexpr char kLayerSourceMimeType[] = "application/x-pictura-layer-source";

/// MIME type carrying one dragged layer-effect path (`<layer>/@fx` for the
/// Effects bar, `<layer>/@fx/<key>` for one effect), tagged with its document
/// by `kLayerSourceMimeType`. Kept apart from `kLayerMimeType` so an effect
/// drag is never a layer reorder, a strip-button drop or a cross-document copy.
inline constexpr char kLayerEffectMimeType[] = "application/x-pictura-layer-effect";

inline const void* layerDragSource(const QMimeData* mime)
{
    return mime ? reinterpret_cast<const void*>(static_cast<quintptr>(
                      mime->data(kLayerSourceMimeType).toULongLong()))
                : nullptr;
}

// A layer drag's payload: the dragged panel `paths` tagged with their document.
inline QMimeData* makeLayerDragMime(const void* source, const QStringList& paths)
{
    auto* mime = new QMimeData();
    mime->setData(kLayerMimeType, paths.join(QLatin1Char('\n')).toUtf8());
    mime->setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(source)));
    return mime;
}

// An effect drag's payload: the dragged `/@fx` path tagged with its document.
inline QMimeData* makeEffectDragMime(const void* source, const QString& path)
{
    auto* mime = new QMimeData();
    mime->setData(kLayerEffectMimeType, path.toUtf8());
    mime->setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(source)));
    return mime;
}

// The owning layer of a panel path: the part before any synthetic `/@` suffix.
inline QString owningLayerPath(const QString& path)
{
    const int at = path.indexOf(QLatin1String("/@"));
    return at < 0 ? path : path.left(at);
}

// The effect key of a dragged `/@fx` path: `<key>` for `<layer>/@fx/<key>`,
// empty for the Effects bar `<layer>/@fx`.
inline QString draggedEffectKey(const QString& path)
{
    const int at = path.indexOf(QLatin1String("/@fx/"));
    return at < 0 ? QString() : path.mid(at + 5);
}

} // namespace pictura
