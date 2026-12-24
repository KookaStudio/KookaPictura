#pragma once

#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QRectF>
#include <QtCore/QString>

#include <optional>

class QWidget;

namespace pictura {

class BrushTipPreview;
class CanvasScrollBars;
class DocumentFloatWindow;
class DocumentTilePane;
class ImageView;
class LoadingCard;
class PictureView;
struct DocWindow;

enum class OpenKind { Psd, Raster, SmartObject, Pdf, PdfPage, Eps, Svg };

// How an open ended. A user cancel is not a failure: callers must not show an
// error for it.
enum class OpenOutcome { Opened, Cancelled, Failed };

// Values from the Rust operation status registry.
enum class OperationStatus : quint32 {
    Ok = 0,
    InvalidArg = 3,
    Cancelled = 4,
    Host = 5,
    Panic = 6,
};

// The canvas property recording the view `frame_revision` its image came from.
inline constexpr const char* kFrameRevisionKey = "picturaFrameRevision";

// One open document. The windows that show it hold the per-viewport state.
struct DocEntry {
    struct LayerEdgeCache {
        QString path;
        quint64 revision;
        QString geometry;
        QRectF rect;
    };

    PictureView* view = nullptr;
    quint64 selectionGeneration = 0;
    std::optional<LayerEdgeCache> layerEdges;
    QString path;
    // Display name for a path-less import (Open As Smart Object, PDF/EPS
    // import); preferred over the generated Untitled-N name while `path`
    // stays empty.
    QString displayName;
    // The path Open Recent should remember for a path-less import.
    QString recentPath;
    int untitledNumber = 0;
    bool loading = false;
    int saveProgress = -1;
    quint64 token = 0;
    OpenKind kind = OpenKind::Psd;
    // The user selected another tab while this one loaded; do not steal the
    // activation when it finishes.
    bool userMovedAway = false;
    // Set when Filter > Digimarc > Read Watermark decoded a watermark on this
    // document; the title then carries a copyright symbol.
    bool watermarkDetected = false;
    // The document that was active when this open started; a failure or
    // cancel restores it. Guarded because the user may close it mid-load.
    QPointer<PictureView> previousActiveView;
    // The floating window that was active when this open started, so the
    // finished document opens as a tab in it. Guarded because the user may
    // dock or close the float mid-load.
    QPointer<DocumentFloatWindow> previousActiveFloat;
    // In ordinal order: window i is labelled `:i+1` from the second on.
    QList<DocWindow*> windows;
    // The window of this document that was active last; activating the
    // document by index returns to it. Null until one is active.
    DocWindow* lastActive = nullptr;
};

// One viewport onto a document: its canvas, scroll bars, and the host it
// lives in.
struct DocWindow {
    enum class Host { Tab, Float, Tile };

    DocEntry* doc = nullptr;
    ImageView* canvas = nullptr;
    CanvasScrollBars* host = nullptr;
    BrushTipPreview* tip = nullptr;
    // The widget the host holds. A ready window's page is its canvas host; a
    // loading window's page is a placeholder until finishLoadingDocument adds
    // the canvas host to it.
    QWidget* page = nullptr;
    // The empty-workspace progress card while loading; null once filled.
    QPointer<LoadingCard> card;
    Host kind = Host::Tab;
    // The floating document window holding `page` while `kind` is Float.
    DocumentFloatWindow* floating = nullptr;
    // The tab index in `floating` while a full-screen mode borrows the page
    // into the document area; -1 otherwise.
    int floatTabIndex = -1;
    // The tile pane holding `page` while `kind` is Tile.
    DocumentTilePane* tile = nullptr;
};

// The document's name: its display name, file name, or `Untitled-N`.
QString documentDisplayName(const DocEntry& doc);

// The window's unelided label: name, `:N` ordinal, zoom, layer, and mode/bits. A
// loading document's label is its name alone.
QString fullLabel(const DocWindow* window);
QString activeLayerName(const DocEntry& doc);


} // namespace pictura
