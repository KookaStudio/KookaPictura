#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QPoint>
#include <QtCore/QStringList>

class QMimeData;
class QWidget;

namespace pictura {

class ImageView;
class PicturaMainWindow;
class PictureView;

// The layer paths a cross-document drop copies: the whole source target when
// `dragged` belongs to it, minus any path whose selected ancestor is also in
// the target; the dragged path alone otherwise. The bridge re-sorts them into
// the source document's top-to-bottom order.
QStringList layerDragCopyPaths(const QStringList& target, const QString& dragged);

// Routes an OS file drag over the frame's drop targets: a document ImageView
// places the files into the active document one at a time through the File >
// Place sequence (started after the drop returns), every other watched target opens
// each file as a new tab. A Layers-panel drag from another document copies the
// layer into the document under the drop (hovering a tab activates it). Any other drag is
// never consumed, so the in-panel drag and tab reordering keep their handlers.
class FileDropRouter : public QObject {
    Q_OBJECT

public:
    explicit FileDropRouter(PicturaMainWindow* frame);

    bool eventFilter(QObject* watched, QEvent* event) override;

    // The local regular files carried by `mime`; directories and non-file URLs
    // are discarded and a URL-less drag yields an empty list.
    static QStringList localPaths(const QMimeData* mime);
    // The document tab under the global point `globalPos` when it is not the
    // current document's, else -1 (also off the document tab bar).
    static int otherDocumentTabAt(const QPoint& globalPos);
    // Whether `globalPos` lies over another document's tab or canvas, for a
    // selection drag that starts on `source`. `within` is the source canvas.
    static bool otherDocumentAt(const QPoint& globalPos, const PictureView* source,
                                QWidget* within);
    // The layer an effect drag of `dragged` (a `/@fx` path) dropped at
    // document point `imagePoint` lands on: the topmost visible layer with
    // pixels there, when it takes the drop. Empty otherwise (#692).
    static QString effectDropLayerAt(const PictureView& view, const QString& dragged,
                                     const QPoint& imagePoint, bool copy);

private:
    // Whether `view` is one of the frame's open document views. Drag MIME data
    // carries a raw address, so it is validated before any dereference.
    bool isOpenView(const void* view) const;
    // The Layers-panel drag branch; false when `event` carries no layer drag.
    bool routeLayerDrag(QObject* watched, QEvent* event);
    // A Move-tool drag of selected pixels: a new layer in the target (#1770).
    bool routeMovePixelsDrag(QObject* watched, QEvent* event);
    // A Layers-panel effect drag over its own document's canvas (#692).
    bool routeEffectDrag(QObject* watched, QEvent* event);
    // A Styles-panel style dropped on a canvas: applied to the layer with
    // pixels under the pointer (#512).
    bool routeStyleDrag(QObject* watched, QEvent* event);
    bool routeSwatchDrag(QObject* watched, QEvent* event);
    // The Channels-panel and selection-outline drag branches.
    bool routeChannelDrag(QObject* watched, QEvent* event);
    bool routeSelectionDrag(QObject* watched, QEvent* event);
    // The document under a drag event: the hovered tab activates its document;
    // a canvas resolves to its own document. Null when the target is unknown.
    PictureView* dragTarget(QObject* watched, QEvent* event);

    // The canvas a drop on `watched` lands in: the canvas itself, or the
    // active canvas behind a hovered tab.
    ImageView* canvasOf(QObject* watched) const;
    // Frame `canvas` as the drop zone, clearing any other; null clears.
    void showDropZone(ImageView* canvas);

    PicturaMainWindow* frame_ = nullptr;
    QPointer<ImageView> dropZone_;
};

} // namespace pictura
