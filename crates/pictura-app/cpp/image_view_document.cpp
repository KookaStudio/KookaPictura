#include "accessibility.h"
// ImageView's document: the image or the document size it presents, the
// zoom/pan view state over it, the region blits a paint delivers, and a
// filter dialog's reduced preview. Split from image_view.cpp to keep each
// translation unit small.

#include "image_view.h"

#include "canvas_preferences.h"
#include "canvas_range.h"
#include "pictura_debug_timing.h"

#include <QtGui/QPainter>
#include <QtGui/QScreen>
#include <QtGui/QWheelEvent>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace pictura {

namespace {
constexpr double kMinZoom = 0.01;
constexpr double kMaxZoom = 32.0;
} // namespace

void ImageView::replaceImage(const QImage& image)
{
    cancelHandNavigation();
    image_ = image;
    docSize_ = image.size();
    ++frameKey_;
    presentCache_.valid = false;
    // An empty image is the first half of a document-size replacement; leave the
    // offset for replaceDocument to clamp once the new size is known.
    if (!docSize_.isEmpty()) {
        clampOffset();
    }
    update();
}

void ImageView::setDocument(const QSize& size)
{
    setImage(QImage());
    docSize_ = size;
    if (!docSize_.isEmpty()) {
        pendingSettle_ = true;
        applyInitialView();
    }
}

void ImageView::replaceDocument(const QSize& size)
{
    replaceImage(QImage());
    docSize_ = size;
    clampOffset();
    update();
    emit viewChanged();
}

bool ImageView::smoothSamplingForZoom(double zoom)
{
    return zoom < 2.0;
}

void ImageView::setFilterPreview(const QImage& picture, const QRect& area, bool replaceComposite)
{
    filterPreview_ = picture;
    filterPreviewArea_ = area;
    filterPreviewReplacesComposite_ = replaceComposite;
    emit filterPreviewChanged();
    update();
}

void ImageView::clearFilterPreview()
{
    if (filterPreview_.isNull()) {
        return;
    }
    filterPreview_ = QImage();
    filterPreviewArea_ = QRect();
    filterPreviewReplacesComposite_ = false;
    emit filterPreviewChanged();
    update();
}

// Drawn in document space under the document clip, over the presented base.
void ImageView::paintFilterPreview(QPainter& painter)
{
    if (filterPreview_.isNull() || filterPreviewArea_.isEmpty()) {
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(QRectF(filterPreviewArea_), filterPreview_);
    painter.restore();
}

void ImageView::setMaskOverlay(const QImage& overlay, const QRect& area, bool alphaChannels)
{
    patternedMaskOverlay_ = {};
    maskOverlay_ = overlay;
    maskOverlayArea_ = area;
    maskOverlayFromAlphaChannels_ = alphaChannels;
    update();
}

void ImageView::clearMaskOverlay()
{
    if (maskOverlay_.isNull()) {
        return;
    }
    patternedMaskOverlay_ = {};
    maskOverlay_ = QImage();
    maskOverlayArea_ = QRect();
    maskOverlayFromAlphaChannels_ = false;
    update();
}

// Drawn like the filter preview: document space, under the document clip.
void ImageView::paintMaskOverlay(QPainter& painter)
{
    const bool warpOverlay = !maskOverlayFromAlphaChannels_ && !puppetWarpMaskOverlay_.isNull();
    const QImage& image = warpOverlay ? puppetWarpMaskOverlay_ : maskOverlay_;
    const QRect area = warpOverlay ? QRect(QPoint(), docSize_) : maskOverlayArea_;
    if (image.isNull() || area.isEmpty()) {
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    if (accessibility::colourBlindSafe()) {
        if (patternedMaskOverlay_.isNull())
            patternedMaskOverlay_ = accessibility::patternedOverlay(image, maskOverlayFromAlphaChannels_);
        painter.drawImage(QRectF(area), patternedMaskOverlay_);
    } else {
        painter.drawImage(QRectF(area), image);
    }
    painter.restore();
}

void ImageView::setRefinePreview(const QImage& overlay, const QRect& area)
{
    refinePreview_ = overlay;
    refinePreviewArea_ = area;
    update();
}

void ImageView::clearRefinePreview()
{
    if (refinePreview_.isNull()) {
        return;
    }
    refinePreview_ = QImage();
    refinePreviewArea_ = QRect();
    update();
}

// Drawn like the mask overlay: document space, under the document clip.
void ImageView::paintRefinePreview(QPainter& painter)
{
    if (refinePreview_.isNull() || refinePreviewArea_.isEmpty()) {
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(QRectF(refinePreviewArea_), refinePreview_);
    painter.restore();
}

QImage ImageView::image() const
{
    if (!image_.isNull() || docSize_.isEmpty() || !levelProvider_.crop) {
        return image_;
    }
    return levelProvider_.crop(0, 0, 0, docSize_.width(), docSize_.height());
}

void ImageView::blitRegion(const QImage& region, int x, int y)
{
    pictura::ScopedTimer blitTimer("cxx_blitRegion");
    if (region.isNull() || region.width() <= 0 || region.height() <= 0 || docSize_.isEmpty()) {
        return;
    }
    // A document canvas holds no image: the region already landed in the
    // pyramid the next paint crops.
    if (image_.isNull()) {
        presentCache_.valid = false;
        update();
        return;
    }
    // Copy the region rows straight into the canvas instead of constructing a
    // QPainter on the full-resolution image: a painter on a shared buffer
    // detaches the whole image. Own the buffer once, then every later dab is an
    // in-place row copy. CompositionMode_Source semantics (replace, clipped to
    // the image rect) are reproduced by the clamped memcpy below.
    if (!image_.isDetached()) {
        pictura::ScopedTimer detachTimer("cxx_blit_detach_image");
        image_ = image_.copy();
    }
    QImage src = region;
    if (src.format() != image_.format()) {
        src = src.convertToFormat(image_.format());
    }
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(docSize_.width(), x + src.width());
    const int y1 = std::min(docSize_.height(), y + src.height());
    if (x1 > x0 && y1 > y0) {
        const int bpp = std::max(1, image_.depth() / 8);
        const int rowBytes = (x1 - x0) * bpp;
        const int sx = x0 - x;
        const int sy = y0 - y;
        for (int row = 0; row < y1 - y0; ++row) {
            std::memcpy(image_.scanLine(y0 + row) + x0 * bpp,
                        src.constScanLine(sy + row) + sx * bpp, rowBytes);
        }
    }
    // The cached level crop no longer matches the patched image; the next paint
    // re-crops the updated pyramid level.
    presentCache_.valid = false;
    update();
}

void ImageView::setHdrExposure(int offset)
{
    offset = qBound(-160, offset, 160);
    if (hdrExposure_ != offset) {
        hdrExposure_ = offset;
        dropPresentCache();
        update();
    }
}

void ImageView::damageRegion(const QRect& damaged)
{
    const QRect docRect = damaged.intersected(QRect(QPoint(0, 0), docSize_));
    if (docRect.isEmpty()) {
        return;
    }
    const int level = presentLevel();
    if (!(presentCacheEnabledForTest_ && presentCache_.valid
            && presentCache_.level == level && !presentCache_.crop.isNull()
            && levelProvider_.crop)) {
        presentCache_.valid = false;
    } else {
        // Crop-backed modes need a patch at every zoom; a stored-level view
        // drops its crop cache in paintEvent and never enters this branch.
        const qint64 scale = qint64(1) << std::clamp(level, 0, 30);
        const int left = int(docRect.x() / scale), top = int(docRect.y() / scale);
        const int right = int((qint64(docRect.x()) + docRect.width() + scale - 1) / scale);
        const int bottom = int((qint64(docRect.y()) + docRect.height() + scale - 1) / scale);
        const QRect hit = QRect(left, top, right - left, bottom - top).intersected(presentCache_.levelRect);
        // A damage outside the cached rectangle needs no work: the crop stays
        // exactly as it was.
        if (!hit.isEmpty()) {
            bool patched = false;
            const auto cropped = cropForPaint(level, hit);
            const QImage& part = cropped.image;
            if (part.size() == hit.size() && part.format() == presentCache_.crop.format()) {
                const int bpp = std::max(1, presentCache_.crop.depth() / 8);
                const QPoint origin = presentCache_.levelRect.topLeft();
                for (int row = 0; row < hit.height(); ++row) {
                    std::memcpy(presentCache_.crop.scanLine(hit.y() - origin.y() + row)
                            + (hit.x() - origin.x()) * bpp,
                        part.constScanLine(row), hit.width() * bpp);
                }
                eraseFrameSamples(presentCache_.samples, hit);
                copyFrameSamples(presentCache_.samples, cropped.samples, hit);
                presentCache_.revision = levelProvider_.canvasRevision
                    ? levelProvider_.canvasRevision()
                    : quint64(0);
                // The crop's cache key survives an in-place patch, so a
                // single-channel conversion keyed on it must be rebuilt.
                channelImageKey_ = -1;
                patched = true;
            }
            if (!patched) {
                presentCache_.valid = false;
            }
        }
    }
    // A full repaint: the present is a stored-level view or a patched crop, so
    // this stays cheap, and it keeps rotated and straightened views correct.
    update();
}

void ImageView::setImage(const QImage& image)
{
    cancelHandNavigation();
    image_ = image;
    docSize_ = image.size();
    ++frameKey_;
    presentCache_.valid = false;
    userAdjusted_ = false;
    pendingSettle_ = !docSize_.isEmpty();
    if (docSize_.isEmpty()) {
        zoom_ = 1.0;
        offset_ = QPointF();
        update();
        emit viewChanged();
        return;
    }
    applyInitialView();
}

double ImageView::pixelAspectScale() const
{
    if (!correctPixelAspect_ || pixelAspectRatio_ == 1.0) {
        return 1.0;
    }
    // Leave room for pan offsets and integer paint/scroll ranges at maximum zoom.
    const double maxWidth = std::numeric_limits<int>::max() / 2.0;
    const double maxScale = maxWidth / (std::max(1, docSize_.width()) * kMaxZoom);
    return std::clamp(pixelAspectRatio_, 1e-6, maxScale);
}

QSizeF ImageView::displayDocumentSize() const
{
    return QSizeF(docSize_.width() * pixelAspectScale(), docSize_.height());
}

QTransform ImageView::imageToUnrotated() const
{
    return QTransform::fromScale(horizontalZoom(), zoom_)
        * QTransform::fromTranslate(offset_.x(), offset_.y());
}

QRectF ImageView::documentWidgetRect() const
{
    const QRectF canvasDoc = cropBox_.isNull()
        ? QRectF(QPointF(0.0, 0.0), QSizeF(docSize_))
        : cropCanvasImageRect();
    return viewRotation().mapRect(imageToUnrotated().mapRect(canvasDoc));
}

void ImageView::setPixelAspectRatio(double ratio)
{
    if (pixelAspectRatio_ == ratio) {
        return;
    }
    const double oldScale = pixelAspectScale();
    pixelAspectRatio_ = std::isfinite(ratio) && ratio > 0.0 ? ratio : 1.0;
    applyPixelAspectChange(oldScale);
}

void ImageView::setPixelAspectCorrection(bool on)
{
    const double oldScale = pixelAspectScale();
    correctPixelAspect_ = on;
    applyPixelAspectChange(oldScale);
}

void ImageView::applyPixelAspectChange(double oldScale)
{
    const double newScale = pixelAspectScale();
    if (oldScale == newScale || docSize_.isEmpty()) {
        return;
    }
    cancelHandNavigation();
    const double middle = width() / 2.0;
    offset_.setX(middle - (middle - offset_.x()) * newScale / oldScale);
    clampOffset();
    emit viewChanged();
    update();
}

void ImageView::applyInitialView()
{
    if (docSize_.isEmpty()) {
        return;
    }
    const QSizeF display = displayDocumentSize();
    if (display.width() > width() || display.height() > height()) {
        const double fit = std::min(width() / display.width(), height() / display.height())
                           * 0.95;
        zoom_ = std::clamp(fit, kMinZoom, kMaxZoom);
    } else {
        zoom_ = 1.0;
    }
    centreImage();
    clampOffset();
    emit zoomChanged(zoom_);
    emit viewChanged();
    update();
    userAdjusted_ = true;
}

// The viewport in document coordinates, unclipped: a Modern crop content pan
// moves the document under the viewport, so the present shifts this rect before
// clipping it (image_view_present.cpp). The dialogs keep visibleDocumentRect().
QRectF ImageView::viewportDocumentRect() const
{
    if (docSize_.isEmpty() || zoom_ <= 0.0) {
        return QRectF();
    }
    return imageToUnrotated().inverted().mapRect(viewRect());
}

void ImageView::centreImage()
{
    offset_ = QPointF((width() - docSize_.width() * horizontalZoom()) / 2.0,
                      (height() - docSize_.height() * zoom_) / 2.0);
    clampOffset();
}

void ImageView::clampOffset()
{
    if (docSize_.isEmpty()) {
        offset_ = QPointF();
        return;
    }
    const OffsetRange range = offsetRangeFor(
        displayDocumentSize(), zoom_, QSizeF(width(), height()), freePan_,
        kCanvasRevealMarginPx, snapToWorkspace_);
    offset_.setX(std::clamp(offset_.x(), range.minX, range.maxX));
    offset_.setY(std::clamp(offset_.y(), range.minY, range.maxY));
}

QTransform ImageView::viewRotation() const
{
    if (rotation_ == 0.0) {
        return QTransform();
    }
    const QPointF centre(width() / 2.0, height() / 2.0);
    return QTransform::fromTranslate(-centre.x(), -centre.y()) * QTransform().rotate(rotation_)
        * QTransform::fromTranslate(centre.x(), centre.y());
}

QRectF ImageView::viewRect() const
{
    return viewRotation().inverted().mapRect(QRectF(rect()));
}

void ImageView::setCompassVisible(bool visible)
{
    if (compassVisible_ != visible) {
        compassVisible_ = visible;
        update();
    }
}

// The compass in widget space: a ring at the canvas centre whose red needle
// points to the document's top edge however the canvas is turned.
void ImageView::paintCompass(QPainter& painter)
{
    painter.save();
    painter.resetTransform();
    painter.setClipping(false);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QPointF centre(width() / 2.0, height() / 2.0);
    const double radius = std::min(60.0, std::min(width(), height()) / 4.0);
    painter.setPen(QPen(QColor(255, 255, 255, 200), 2));
    painter.setBrush(QColor(0, 0, 0, 90));
    painter.drawEllipse(centre, radius, radius);
    const QTransform turn = QTransform().rotate(rotation_);
    const QPointF north = turn.map(QPointF(0.0, -radius * 0.85));
    const QPointF side = turn.map(QPointF(radius * 0.12, 0.0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0xe0, 0x20, 0x20));
    painter.drawPolygon(QPolygonF({centre + north, centre + side, centre - side}));
    painter.setBrush(QColor(255, 255, 255, 220));
    painter.drawPolygon(QPolygonF({centre - north, centre + side, centre - side}));
    painter.restore();
}

void ImageView::setRotation(double degrees)
{
    cancelHandNavigation();
    FrameViewportTiming timing(*this);
    double normalised = std::fmod(degrees, 360.0);
    if (normalised <= -180.0) {
        normalised += 360.0;
    } else if (normalised > 180.0) {
        normalised -= 360.0;
    }
    if (normalised == rotation_) {
        return;
    }
    timing.changed();
    rotation_ = normalised;
    presentCache_.valid = false;
    update();
    emit viewChanged();
}

void ImageView::zoomAt(const QPointF& cursor, int angleDelta)
{
    const double factor = std::pow(1.0015, angleDelta);
    // Zoom-in keeps the point under the cursor fixed; zoom-out steps at the
    // canvas centre so the image does not drift toward (and off) the pointer.
    const QPointF anchor = angleDelta < 0 ? QPointF(width() / 2.0, height() / 2.0) : cursor;
    setZoom(zoom_ * factor, anchor);
}

void ImageView::wheelEvent(QWheelEvent* event)
{
    const FrameViewportTiming timing(*this);
    const QPoint delta = event->angleDelta();
    const Qt::KeyboardModifiers mods = event->modifiers();
    // Shared wheel precedence: a horizontal side-wheel pans horizontally;
    // Ctrl+Alt pans vertically; Alt (without Ctrl) pans horizontally; otherwise
    // the vertical wheel zooms at the cursor, with Shift doubling the step.
    if (delta.x() != 0) {
        panBy(QPointF(delta.x(), 0.0));
    } else if (!canvasPreferences().zoomWithScrollWheel && !mods.testFlag(Qt::AltModifier)) {
        // Zoom With Scroll Wheel off: the wheel scrolls, Ctrl sideways; Alt zooms.
        panBy(mods.testFlag(Qt::ControlModifier) ? QPointF(delta.y(), 0.0)
                                                 : QPointF(0.0, delta.y()));
    } else if (mods.testFlag(Qt::ControlModifier) && mods.testFlag(Qt::AltModifier)) {
        panBy(QPointF(0.0, delta.y()));
    } else if (mods.testFlag(Qt::AltModifier) && canvasPreferences().zoomWithScrollWheel) {
        panBy(QPointF(delta.y(), 0.0));
    } else {
        const int step = (delta.y() != 0 && mods.testFlag(Qt::ShiftModifier)) ? delta.y() * 2
                                                                              : delta.y();
        zoomAt(viewRotation().inverted().map(event->position()), step);
    }
    event->accept();
}

void ImageView::panBy(const QPointF& delta)
{
    cancelHandNavigation();
    applyPanDelta(delta);
}

void ImageView::applyPanDelta(const QPointF& delta)
{
    FrameViewportTiming timing(*this);
    timing.changed();
    userAdjusted_ = true;
    pendingSettle_ = false;
    offset_ += delta;
    clampOffset();
    update();
    emit viewChanged();
}

void ImageView::setOffset(const QPointF& offset)
{
    cancelHandNavigation();
    FrameViewportTiming timing(*this);
    timing.changed();
    userAdjusted_ = true;
    pendingSettle_ = false;
    offset_ = offset;
    clampOffset();
    update();
    emit viewChanged();
}

void ImageView::zoomIn()
{
    setZoom(zoom_ * 1.2, QPointF(width() / 2.0, height() / 2.0));
}

void ImageView::zoomOut()
{
    setZoom(zoom_ / 1.2, QPointF(width() / 2.0, height() / 2.0));
}

void ImageView::setZoom(double zoom, const QPointF& anchor)
{
    cancelHandNavigation();
    FrameViewportTiming timing(*this);
    timing.changed();
    userAdjusted_ = true;
    pendingSettle_ = false;
    const double target = std::clamp(zoom, kMinZoom, kMaxZoom);
    const double factor = (zoom_ > 0.0) ? target / zoom_ : 1.0;
    offset_ = anchor - (anchor - offset_) * factor;
    zoom_ = target;
    clampOffset();
    emit zoomChanged(zoom_);
    emit viewChanged();
    update();
}

void ImageView::printSize(double ppi)
{
    const QScreen* display = screen();
    if (!display) {
        return;
    }
    const auto target = printSizeZoom(ppi, display->physicalDotsPerInch(),
                                      display->logicalDotsPerInch());
    if (target) {
        setZoom(*target, QPointF(width() / 2.0, height() / 2.0));
    }
}

void ImageView::fitOnScreen()
{
    cancelHandNavigation();
    FrameViewportTiming timing(*this);
    userAdjusted_ = false;
    pendingSettle_ = false;
    if (docSize_.isEmpty()) {
        return;
    }
    timing.changed();
    const QSizeF display = displayDocumentSize();
    const QSizeF bounds = pixelAspectScale() == 1.0
        ? display
        : viewRotation().mapRect(QRectF(QPointF(), display)).size();
    const double fit = std::min(width() / bounds.width(), height() / bounds.height()) * 0.95;
    zoom_ = std::clamp(fit, kMinZoom, kMaxZoom);
    offset_ = QPointF((width() - docSize_.width() * horizontalZoom()) / 2.0,
                      (height() - docSize_.height() * zoom_) / 2.0);
    clampOffset();
    emit zoomChanged(zoom_);
    emit viewChanged();
    update();
}

void ImageView::actualPixels()
{
    cancelHandNavigation();
    FrameViewportTiming timing(*this);
    timing.changed();
    // 100% is an explicit user choice: keep it when the workspace scrollbars
    // appear and resize the canvas instead of refitting on the next resize.
    userAdjusted_ = true;
    pendingSettle_ = false;
    zoom_ = 1.0;
    offset_ = docSize_.isEmpty()
                  ? QPointF()
                  : QPointF((width() - displayDocumentSize().width()) / 2.0,
                            (height() - docSize_.height()) / 2.0);
    clampOffset();
    emit zoomChanged(zoom_);
    emit viewChanged();
    update();
}

} // namespace pictura
