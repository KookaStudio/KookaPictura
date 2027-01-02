#pragma once

// The ACR preview pane: the active layer rendered with the current settings on
// the workspace surface, with zoom controls and the shadow / highlight clipping
// toggles.

#include "acr_tool.h"

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtCore/QRect>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>

#include <memory>
#include <optional>

class QEvent;
class QLabel;
class QLineEdit;
class QMouseEvent;
class QPainter;
class QToolButton;
class QWheelEvent;

namespace pictura {

class PictureView;
class NumericField;

class AcrPreviewPane : public QWidget {
    Q_OBJECT

public:
    AcrPreviewPane(PictureView* view, const QString& path, QWidget* parent = nullptr);
    ~AcrPreviewPane() override;

    // Re-render from the bridge with `text` as the settings.
    void setSettingsText(const QString& text);
    // Render the view's pending camera raw source instead of the layer.
    void setRawSource(bool raw) { rawSource_ = raw; }
    void setActiveTool(AcrTool tool);
    void setBeforeImage(const QImage& image);
    void setPreviewEnabled(bool enabled);
    void setGestureRadius(double fraction) { gestureRadius_ = fraction; }

    const QImage& image() const { return image_; }
    bool previewEnabled() const { return previewEnabled_; }
    bool shadowClipping() const;
    bool highlightClipping() const;
    AcrTool activeToolForTest() const { return tool_; }
    int colorSampleCountForTest() const { return samples_.size(); }
    QColor colorSampleForTest(int index) const;
    QPointF panForTest() const { return pan_; }
    QImage displayedImageForTest() const { return displayedImage(); }
    QSize rawDetailSizeForTest() const;
    void clearColorSamples();

    // Test seam: replace the rendered image without a bridge call.
    void setPreviewImageForTest(const QImage& image);

    QToolButton* shadowToggle() const { return shadowToggle_; }
    QToolButton* highlightToggle() const { return highlightToggle_; }
    QToolButton* previewToggleForTest() const { return previewToggle_; }
    QLineEdit* zoomEditForTest() const { return zoomEdit_; }
    QRect imageRectForTest() const { return imageRect_; }

    // Tint pixels at or below black (blue) / at or above white (red).
    static QImage applyClipping(const QImage& image, bool shadow, bool highlight);

signals:
    // The pixel under the cursor, or -1 in each channel when it leaves.
    void comparisonRequested(bool swap);
    void picked(int r, int g, int b);
    // A White Balance tool click sampled this colour.
    void whiteBalancePicked(int r, int g, int b);
    // A Color Sampler tool click placed sample `index` with this colour.
    void colorSamplerPicked(int index, int r, int g, int b);
    void cropPicked(double x, double y, double width, double height);
    void straightenPicked(double angleDegrees);
    void spotPicked(double x, double y, double radius);
    void redEyePicked(double x, double y, double width, double height);
    void brushStrokePicked(const QList<QPointF>& points);
    void graduatedPicked(double x0, double y0, double x1, double y1);
    void radialPicked(double cx, double cy, double ex, double ey);
    void targetedDragged(double dx, double dy, int r, int g, int b);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct ColorSample {
        QPointF normalized;
        QColor color;
    };

    struct RawDetail;

    const QImage& displayedImage() const;
    QSize photoSize() const;
    QRect imageArea() const;
    QSize beforeSize() const;
    QRect viewport(bool before) const;
    QRect targetRect(bool before) const;
    double fitZoom() const;
    void drawOverlays(QPainter& painter, const QRect& target);
    QPointF boundedPan(const QPointF& pan) const;
    bool drawRawDetail(QPainter& painter, const QRect& area, const QRect& target,
                       RawDetail& detail,
                       const QImage& coarse, const QSize& native, const QString& settings);
    void setZoom(double zoom, std::optional<QPointF> anchor = std::nullopt);
    void updatePicker(const QPoint& pos);
    bool imageColorAt(const QPoint& pos, int* r, int* g, int* b) const;
    bool normalizedAt(const QPoint& pos, QPointF* out) const;
    void stepZoom(int direction, std::optional<QPointF> anchor = std::nullopt);
    void commitZoomEdit();
    void refreshZoomEdit();

    PictureView* view_ = nullptr;
    QString path_;
    bool rawSource_ = false;
    QImage image_;
    QImage beforeImage_;
    std::unique_ptr<RawDetail> rawDetail_;
    std::unique_ptr<RawDetail> comparisonDetail_;
    QToolButton* cycle_ = nullptr;
    int splitMode_ = 0;
    bool previewEnabled_ = true;
    QRect imageRect_;
    QRect beforeRect_;
    bool gestureBefore_ = false;
    bool scrubby_ = true;
    std::optional<QPoint> scrubStart_;
    QRect scrubFrame_;
    double scrubZoom_ = 1.0;
    bool scrubMoved_ = false;
    std::optional<QPoint> keyboardPoint_;
    QPoint lastPickPos_;
    bool pickerActive_ = false;
    double zoom_ = 1.0;
    bool fit_ = true;
    AcrTool tool_ = AcrTool::Zoom;
    Qt::MouseButton panButton_ = Qt::NoButton;
    bool panning_ = false;
    QPoint panStartPos_;
    QPointF panStart_;
    QPointF pan_;
    bool gestureActive_ = false;
    QPoint gestureStartPos_;
    QPoint gestureCurrentPos_;
    QPointF gestureStart_;
    QPointF gestureCurrent_;
    QList<QPointF> gesturePoints_;
    int gestureR_ = 0;
    int gestureG_ = 0;
    int gestureB_ = 0;
    double gestureRadius_ = 0.05;
    QList<ColorSample> samples_;
    QToolButton* zoomOut_ = nullptr;
    QToolButton* zoomIn_ = nullptr;
    NumericField* zoomField_ = nullptr;
    QLineEdit* zoomEdit_ = nullptr;
    QToolButton* previewToggle_ = nullptr;
    QToolButton* shadowToggle_ = nullptr;
    QToolButton* highlightToggle_ = nullptr;
};

} // namespace pictura
