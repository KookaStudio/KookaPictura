#pragma once

#include "panel_content.h"

#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtCore/QRect>
#include <QtCore/QRectF>
#include <QtCore/QSize>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <functional>

class QMenu;
class QSlider;
class QToolButton;

namespace pictura {

class ImageView;
class NumericField;
class PictureView;

// Paints the document thumbnail and the proxy rectangle for the region the
// canvas currently shows, and turns presses into view requests: a drag inside
// the proxy moves it by the grab offset, a press outside recentres there, and
// Ctrl-drag (Cmd on macOS) draws a zoom area.
class NavigatorThumbnail : public QWidget {
public:
    explicit NavigatorThumbnail(QWidget* parent = nullptr);

    // `image` is the drawn thumbnail (from a pyramid level); `size` is the full
    // document pixel size, used for the proxy and cursor mapping.
    void setImage(const QImage& image);
    void setDocumentSize(const QSize& size);
    void setView(double zoom, const QPointF& offset, const QSize& viewport);
    void setProxyColor(const QColor& color);
    // The document point the view should centre on.
    void setCenterRequested(std::function<void(const QPointF&)> callback);
    // A Ctrl-drag zoom area, in document pixels.
    void setZoomAreaRequested(std::function<void(const QRectF&)> callback);

    // The document point under the proxy cursor (last hover or click), used as
    // the slider's zoom anchor so the point under the cursor stays fixed.
    QPointF cursorImagePoint() const { return cursorImage_; }
    bool hasCursorImagePoint() const { return cursorValid_; }
    QSize sourceImageSizeForTest() const { return source_.size(); }
    QImage sourceImage() const { return source_; }
    // The proxy in widget coordinates (empty with no document).
    QRectF proxyRect() const;
    // Widget position of a document point.
    QPointF mapFromImage(const QPointF& imagePoint) const;

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    enum class Gesture { None, Pan, ZoomArea };

    QSize documentSize() const;
    QRect imageRect() const;
    QRectF proxyImageRect() const;
    QPointF mapToImage(const QPointF& pos) const;
    bool hasImage() const;

    QImage source_;
    QImage scaled_;
    QSize documentSize_;
    double zoom_ = 1.0;
    QPointF offset_;
    QSize viewport_;
    QColor proxyColor_;
    std::function<void(const QPointF&)> centerRequested_;
    std::function<void(const QRectF&)> zoomAreaRequested_;
    QPointF cursorImage_;
    bool cursorValid_ = false;
    Gesture gesture_ = Gesture::None;
    // Pan: cursor minus proxy centre, in document pixels, held for the drag.
    QPointF grab_;
    // ZoomArea: the band's corners in widget coordinates.
    QPointF bandStart_;
    QPointF bandEnd_;
};

class NavigatorPanel : public PanelContent {
    Q_OBJECT

public:
    explicit NavigatorPanel(QWidget* parent = nullptr);

    void setCanvas(ImageView* canvas);
    // The document's pyramid source; thumbnails are drawn from its coarsest
    // level rather than scaling a second full-resolution copy.
    void setView(PictureView* view) override;

    QColor proxyColor() const { return proxyColor_; }
    // Panel Options…: the proxy colour dialog; an accepted colour persists.
    void openPanelOptions();
    // The panel-menu hook: enables Panel Options… and binds it to the dialog.
    void updatePanelMenu(QMenu* menu);

    QSize thumbnailSourceSizeForTest() const { return thumbnail_->sourceImageSizeForTest(); }
    QImage thumbnailSourceImageForTest() const { return thumbnail_->sourceImage(); }
    NavigatorThumbnail* thumbnailForTest() const { return thumbnail_; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void refreshContent() override;
    void syncFromCanvas();
    void centerOn(const QPointF& imagePoint);
    void zoomToArea(const QRectF& imageRect);
    void setProxyColor(const QColor& color);
    QPointF viewportCenter() const;

    // A floating window's canvas can be deleted before the panels retarget.
    QPointer<ImageView> canvas_;
    PictureView* view_ = nullptr;
    NavigatorThumbnail* thumbnail_ = nullptr;
    NumericField* zoomField_ = nullptr;
    QToolButton* zoomOut_ = nullptr;
    QSlider* slider_ = nullptr;
    QToolButton* zoomIn_ = nullptr;
    QColor proxyColor_;
    bool updating_ = false;
};

} // namespace pictura
