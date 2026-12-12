#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtCore/QRect>
#include <QtCore/QRectF>
#include <QtGui/QImage>

#include <functional>

class QKeyEvent;
class QMouseEvent;
class QPainter;
class QPixmap;

namespace pictura {

class ImageView;
class QuickCompareBar;

// Quick Compare on one canvas (#1515): the document as its window received it
// beside the live canvas, split by a draggable divider or one at a time. The
// comparison is view-only: while it runs, canvas input never reaches a tool.
class QuickCompare : public QObject {
    Q_OBJECT

public:
    enum Mode { LeftRight = 0, TopBottom = 1, Single = 2 };
    // A premultiplied crop of the baseline at pyramid `level`, level-space
    // `(x, y, w, h)`; null when it misses the level.
    using Crop = std::function<QImage(int level, int x, int y, int w, int h)>;

    explicit QuickCompare(ImageView* view);

    void setCrop(Crop crop) { crop_ = std::move(crop); }
    bool active() const { return active_; }
    void setActive(bool active);
    Mode mode() const { return mode_; }
    void setMode(Mode mode);
    // The divider as a fraction of the canvas width (Left/Right) or height.
    double divider() const { return divider_; }
    void setDivider(double fraction);
    // Single View: whether the live canvas (after) is shown.
    bool showingAfter() const { return showingAfter_; }
    void setShowingAfter(bool after);
    // What a plain canvas drag does: zoom clicks, or pan (the default).
    bool zoomNavigation() const { return zoomNavigation_; }
    void setZoomNavigation(bool zoom);
    QuickCompareBar* bar() const { return bar_; }
    // "Before" or "After": the side Single View shows.
    QString singleLabel() const;
    // The divider's position along its axis, in canvas widget pixels, clamped
    // to the document's visible extent.
    double dividerWidgetPos() const;

    // ImageView hooks. `paintBefore` runs with the painter in document space,
    // inside the document clip; `paintChrome` runs last, in widget space.
    void paintBefore(QPainter& painter, const QRect& docDevice, const QPixmap& checker);
    void paintChrome(QPainter& painter);
    bool mousePress(QMouseEvent* event);
    bool mouseMove(QMouseEvent* event);
    bool mouseRelease(QMouseEvent* event);
    bool keyPress(QKeyEvent* event);
    void viewResized();

signals:
    // Any state change: active, mode, divider, side, or navigation.
    void changed();
    // Done, Enter or Escape: the frame ends the comparison.
    void exitRequested();

private:
    QRectF beforeRegion() const;
    bool nearDivider(const QPointF& pos) const;
    void syncBar();
    void updateCursor(const QPointF& pos);

    ImageView* view_;
    QuickCompareBar* bar_ = nullptr;
    Crop crop_;
    bool active_ = false;
    Mode mode_ = LeftRight;
    double divider_ = 0.5;
    bool showingAfter_ = false;
    bool zoomNavigation_ = false;
    bool draggingDivider_ = false;
    bool pressed_ = false;
    bool pressMoved_ = false;
    QPointF pressPos_;
};

} // namespace pictura
