#include "accessibility.h"
#include "navigator_panel.h"

#include "theme.h"

#include "api/document_api.h"
#include "color_swatch_widget.h"
#include "guide_colors.h"
#include "icons.h"
#include "image_view.h"
#include "jump_slider.h"
#include "numeric_field.h"
#include "session.h"

#include "api/view_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {
// The canvas clamps to the same range (image_view_document.cpp).
constexpr double kMinZoom = 0.01;
constexpr double kMaxZoom = 32.0;
constexpr int kSliderSteps = 1000;
// A Ctrl-drag band narrower than this on either side is a Ctrl-click.
constexpr double kMinBand = 3.0;

double zoomForSlider(int value)
{
    const double t = double(value) / kSliderSteps;
    return kMinZoom * std::pow(kMaxZoom / kMinZoom, t);
}

int sliderForZoom(double zoom)
{
    const double t = std::log(std::clamp(zoom, kMinZoom, kMaxZoom) / kMinZoom)
                     / std::log(kMaxZoom / kMinZoom);
    return int(std::lround(t * kSliderSteps));
}
} // namespace

NavigatorThumbnail::NavigatorThumbnail(QWidget* parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::TabFocus);
    accessibility::setPaintedRole(this, QAccessible::Graphic);
    setAccessibleName(tr("Navigator preview"));
}

void NavigatorThumbnail::setImage(const QImage& image)
{
    source_ = image;
    scaled_ = QImage();
    update();
}

void NavigatorThumbnail::setDocumentSize(const QSize& size)
{
    documentSize_ = size;
    scaled_ = QImage();
    update();
}

QSize NavigatorThumbnail::documentSize() const
{
    return documentSize_.isEmpty() ? source_.size() : documentSize_;
}

void NavigatorThumbnail::setView(double zoom, const QPointF& offset, const QSize& viewport)
{
    zoom_ = zoom;
    offset_ = offset;
    viewport_ = viewport;
    update();
}

void NavigatorThumbnail::setProxyColor(const QColor& color)
{
    proxyColor_ = color;
    update();
}

void NavigatorThumbnail::setCenterRequested(std::function<void(const QPointF&)> callback)
{
    centerRequested_ = std::move(callback);
}

void NavigatorThumbnail::setZoomAreaRequested(std::function<void(const QRectF&)> callback)
{
    zoomAreaRequested_ = std::move(callback);
}

bool NavigatorThumbnail::hasImage() const
{
    return !source_.isNull() && !documentSize().isEmpty();
}

QRect NavigatorThumbnail::imageRect() const
{
    const QSize doc = documentSize();
    if (!hasImage()) {
        return rect();
    }
    const double fit = std::min(double(width()) / doc.width(),
                                double(height()) / doc.height());
    const double scale = std::min(fit, 1.0);
    const QSize size(std::max(1, int(doc.width() * scale)),
                     std::max(1, int(doc.height() * scale)));
    return QRect(QPoint((width() - size.width()) / 2, (height() - size.height()) / 2),
                 size);
}

QRectF NavigatorThumbnail::proxyImageRect() const
{
    const double zoom = zoom_ > 0.0 ? zoom_ : 1.0;
    const QSize doc = documentSize();
    const double x0 = std::clamp(-offset_.x() / zoom, 0.0, double(doc.width()));
    const double y0 = std::clamp(-offset_.y() / zoom, 0.0, double(doc.height()));
    const double x1 = std::clamp((viewport_.width() - offset_.x()) / zoom, 0.0,
                                 double(doc.width()));
    const double y1 = std::clamp((viewport_.height() - offset_.y()) / zoom, 0.0,
                                 double(doc.height()));
    if (x1 <= x0 || y1 <= y0) {
        return QRectF();
    }
    return QRectF(QPointF(x0, y0), QPointF(x1, y1));
}

QPointF NavigatorThumbnail::mapFromImage(const QPointF& imagePoint) const
{
    const QRect area = imageRect();
    const QSize doc = documentSize();
    if (!hasImage()) {
        return QPointF();
    }
    return QPointF(area.x() + imagePoint.x() * area.width() / doc.width(),
                   area.y() + imagePoint.y() * area.height() / doc.height());
}

QPointF NavigatorThumbnail::mapToImage(const QPointF& pos) const
{
    const QRect area = imageRect();
    const QSize doc = documentSize();
    if (!hasImage() || area.isEmpty()) {
        return QPointF();
    }
    return QPointF((pos.x() - area.x()) * doc.width() / area.width(),
                   (pos.y() - area.y()) * doc.height() / area.height());
}

QRectF NavigatorThumbnail::proxyRect() const
{
    const QRectF proxy = proxyImageRect();
    if (!hasImage() || proxy.isEmpty()) {
        return QRectF();
    }
    return QRectF(mapFromImage(proxy.topLeft()), mapFromImage(proxy.bottomRight()));
}

void NavigatorThumbnail::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), Theme::tokenColor(QStringLiteral("surface-input")));
    const QRect area = imageRect();
    if (!hasImage() || area.isEmpty()) {
        painter.setPen(Theme::tokenColor(QStringLiteral("content-body")));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("No document"));
        return;
    }
    if (scaled_.size() != area.size()) {
        scaled_ = source_.scaled(area.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    painter.drawImage(area.topLeft(), scaled_);

    painter.setBrush(Qt::NoBrush);
    const QRectF proxy = proxyRect();
    if (!proxy.isEmpty()) {
        // A 2 px box drawn inside the proxy, so it stays on the thumbnail when
        // the whole document is in view.
        QPen pen(proxyColor_, 2);
        pen.setJoinStyle(Qt::MiterJoin);
        painter.setPen(pen);
        painter.drawRect(proxy.adjusted(1, 1, -1, -1));
    }
    if (gesture_ == Gesture::ZoomArea) {
        QPen band(proxyColor_, 1, Qt::DashLine);
        painter.setPen(band);
        painter.drawRect(QRectF(bandStart_, bandEnd_).normalized());
    }
}

void NavigatorThumbnail::resizeEvent(QResizeEvent* event)
{
    scaled_ = QImage();
    QWidget::resizeEvent(event);
}

void NavigatorThumbnail::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !hasImage()) {
        QWidget::mousePressEvent(event);
        return;
    }
    event->accept();
    const QPointF image = mapToImage(event->position());
    cursorImage_ = image;
    cursorValid_ = true;
    // Qt reports macOS Command as Control, so this is Ctrl- and Cmd-drag.
    if (event->modifiers().testFlag(Qt::ControlModifier)) {
        gesture_ = Gesture::ZoomArea;
        bandStart_ = event->position();
        bandEnd_ = bandStart_;
        update();
        return;
    }
    gesture_ = Gesture::Pan;
    if (proxyImageRect().contains(image)) {
        // Hold the offset from the view centre so the proxy follows the
        // pointer instead of jumping its centre to it.
        const double zoom = zoom_ > 0.0 ? zoom_ : 1.0;
        const QPointF viewCentre(
            (viewport_.width() / 2.0 - offset_.x()) / zoom,
            (viewport_.height() / 2.0 - offset_.y()) / zoom);
        grab_ = image - viewCentre;
        return;
    }
    grab_ = QPointF();
    if (centerRequested_) {
        centerRequested_(image);
    }
}

void NavigatorThumbnail::mouseMoveEvent(QMouseEvent* event)
{
    if (!hasImage()) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const QPointF image = mapToImage(event->position());
    cursorImage_ = image;
    cursorValid_ = true;
    if (gesture_ == Gesture::ZoomArea) {
        bandEnd_ = event->position();
        update();
        event->accept();
        return;
    }
    if (gesture_ == Gesture::Pan && (event->buttons() & Qt::LeftButton)) {
        if (centerRequested_) {
            centerRequested_(image - grab_);
        }
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void NavigatorThumbnail::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || gesture_ == Gesture::None) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    event->accept();
    const Gesture gesture = gesture_;
    gesture_ = Gesture::None;
    if (gesture != Gesture::ZoomArea) {
        return;
    }
    bandEnd_ = event->position();
    const QRectF band = QRectF(bandStart_, bandEnd_).normalized() & QRectF(imageRect());
    if (band.width() >= kMinBand && band.height() >= kMinBand) {
        if (zoomAreaRequested_) {
            zoomAreaRequested_(QRectF(mapToImage(band.topLeft()), mapToImage(band.bottomRight())));
        }
    } else if (centerRequested_) {
        centerRequested_(mapToImage(bandStart_));
    }
    update();
}

NavigatorPanel::NavigatorPanel(QWidget* parent)
    : PanelContent(parent)
{
    QWidget* body = this;
    auto* layout = new QVBoxLayout(body);

    thumbnail_ = new NavigatorThumbnail(body);
    thumbnail_->setCenterRequested([this](const QPointF& point) { centerOn(point); });
    thumbnail_->setZoomAreaRequested([this](const QRectF& area) { zoomToArea(area); });
    layout->addWidget(thumbnail_, 1);

    // CS6 order (Help labels D-G): zoom box, Zoom Out, slider, Zoom In.
    auto* zoomRow = new QHBoxLayout();
    NumericFieldConfig zoomConfig;
    zoomConfig.minimum = 1;
    zoomConfig.maximum = 3200;
    zoomConfig.decimals = 0;
    zoomConfig.allowFractional = true;
    zoomConfig.suffix = QStringLiteral("%");
    zoomConfig.namePrefix = QStringLiteral("navigatorZoom");
    zoomConfig.objectName = QStringLiteral("navigatorZoomField");
    zoomField_ = new NumericField(QString(), zoomConfig, body);
    zoomField_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);

    const auto zoomButton = [body](const QString& id, const QString& name, const QString& tip) {
        auto* button = new QToolButton(body);
        button->setObjectName(name);
        button->setIcon(icon(id));
        button->setToolTip(tip);
        button->setAutoRaise(true);
        return button;
    };
    zoomOut_ = zoomButton(QStringLiteral("view.zoomOut"), QStringLiteral("navigatorZoomOut"),
                          tr("Zoom Out"));
    zoomIn_ = zoomButton(QStringLiteral("view.zoomIn"), QStringLiteral("navigatorZoomIn"),
                         tr("Zoom In"));
    slider_ = new JumpSlider(Qt::Horizontal, body);
    slider_->setObjectName(QStringLiteral("navigatorZoomSlider"));
    slider_->setRange(0, kSliderSteps);
    zoomRow->addWidget(zoomField_);
    zoomRow->addWidget(zoomOut_);
    zoomRow->addWidget(slider_, 1);
    zoomRow->addWidget(zoomIn_);
    layout->addLayout(zoomRow);

    setProxyColor(QColor(loadSession().navigatorProxyColor));
    refresh();

    connect(slider_, &QSlider::valueChanged, this, [this](int value) {
        if (updating_ || !canvas_) {
            return;
        }
        // Anchor at the point under the proxy cursor (last hover/click) so it
        // stays fixed; fall back to the viewport centre when there is none.
        QPointF anchor = viewportCenter();
        if (thumbnail_->hasCursorImagePoint()) {
            anchor = thumbnail_->cursorImagePoint() * canvas_->zoom() + canvas_->offset();
        }
        canvas_->setZoom(zoomForSlider(value), anchor);
    });
    connect(zoomField_, &NumericField::valueCommitted, this, [this](double percent) {
        if (!updating_ && canvas_) {
            canvas_->setZoom(percent / 100.0, viewportCenter());
        }
    });
    connect(zoomOut_, &QToolButton::clicked, this, [this] {
        if (canvas_) {
            canvas_->zoomOut();
        }
    });
    connect(zoomIn_, &QToolButton::clicked, this, [this] {
        if (canvas_) {
            canvas_->zoomIn();
        }
    });
}

void NavigatorPanel::setCanvas(ImageView* canvas)
{
    if (canvas_ == canvas) {
        return;
    }
    if (canvas_) {
        disconnect(canvas_.data(), nullptr, this, nullptr);
        canvas_->removeEventFilter(this);
    }
    canvas_ = canvas;
    if (canvas_) {
        connect(canvas_.data(), &ImageView::zoomChanged, this, [this](double) { syncFromCanvas(); });
        canvas_->installEventFilter(this);
    }
}

bool NavigatorPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == canvas_ && canvas_) {
        if (event->type() == QEvent::Paint || event->type() == QEvent::Resize) {
            syncFromCanvas();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void NavigatorPanel::setView(PictureView* view)
{
    view_ = view;
    refresh();
}

void NavigatorPanel::refreshContent()
{
    if (!canvas_) {
        thumbnail_->setImage(QImage());
        thumbnail_->setDocumentSize(QSize());
        thumbnail_->setView(1.0, QPointF(), QSize());
        updating_ = true;
        slider_->setValue(0);
        updating_ = false;
        for (QWidget* control : {static_cast<QWidget*>(slider_), static_cast<QWidget*>(zoomField_),
                                 static_cast<QWidget*>(zoomOut_), static_cast<QWidget*>(zoomIn_)}) {
            control->setEnabled(false);
        }
        zoomField_->setBlank(true);
        return;
    }
    QSize docSize = canvas_->documentSize();
    QImage thumb;
    if (!view_ || !view_->has_document()) {
        thumb = canvas_->image();
    } else {
        docSize = QSize(view_->document_width(), view_->document_height());
        const QVector<document_api::CanvasSize> levels = document_api::pyramidSizes(*view_);
        if (!levels.isEmpty()) {
            const document_api::CanvasSize& level = levels.last();
            thumb = view_->display_image(levels.size() - 1, 0, 0, level.width, level.height);
        }
    }
    thumbnail_->setDocumentSize(docSize);
    thumbnail_->setImage(thumb);
    syncFromCanvas();
}

void NavigatorPanel::syncFromCanvas()
{
    if (!canvas_) {
        return;
    }
    const double zoom = canvas_->zoom();
    thumbnail_->setView(zoom, canvas_->offset(), canvas_->size());
    updating_ = true;
    slider_->setEnabled(true);
    slider_->setValue(sliderForZoom(zoom));
    zoomField_->setEnabled(true);
    zoomField_->setValue(zoom * 100.0);
    updating_ = false;
    // A small tolerance: the ×1.2 steps land on the clamp exactly, but a
    // typed or anchored zoom can sit a rounding error inside it.
    zoomOut_->setEnabled(zoom > kMinZoom * (1.0 + 1e-9));
    zoomIn_->setEnabled(zoom < kMaxZoom * (1.0 - 1e-9));
}

QPointF NavigatorPanel::viewportCenter() const
{
    return canvas_ ? QPointF(canvas_->width() / 2.0, canvas_->height() / 2.0) : QPointF();
}

void NavigatorPanel::centerOn(const QPointF& imagePoint)
{
    if (!canvas_) {
        return;
    }
    const QPointF target = viewportCenter() - imagePoint * canvas_->zoom();
    canvas_->panBy(target - canvas_->offset());
    syncFromCanvas();
}

void NavigatorPanel::zoomToArea(const QRectF& imageRect)
{
    if (!canvas_ || imageRect.width() <= 0.0 || imageRect.height() <= 0.0) {
        return;
    }
    // Size and position in one gesture: both calls run inside the release, so
    // the canvas repaints once. View state only; nothing reaches History.
    const double zoom = std::min(canvas_->width() / imageRect.width(),
                                 canvas_->height() / imageRect.height());
    canvas_->setZoom(zoom, viewportCenter());
    centerOn(imageRect.center());
}

void NavigatorPanel::setProxyColor(const QColor& color)
{
    proxyColor_ = color.isValid() ? color : QColor(255, 74, 74);
    thumbnail_->setProxyColor(proxyColor_);
}

void NavigatorPanel::openPanelOptions()
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("navigatorPanelOptionsDialog"));
    dialog.setWindowTitle(tr("Navigator Panel Options"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* group = new QGroupBox(tr("Proxy View Area"), &dialog);
    auto* grid = new QGridLayout(group);
    QComboBox* combo = guideColorCombo(QStringLiteral("navigatorProxyColorCombo"), group);
    auto* swatch = new ColorSwatchWidget(group);
    swatch->setObjectName(QStringLiteral("navigatorProxyColorSwatch"));
    swatch->setFixedSize(40, 40);
    swatch->setToolTip(tr("Custom Color"));
    grid->addWidget(new QLabel(tr("Color:"), group), 0, 0, Qt::AlignRight);
    grid->addWidget(combo, 0, 1);
    grid->setColumnStretch(2, 1);
    grid->addWidget(swatch, 0, 3);
    layout->addWidget(group);
    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    QColor chosen;
    const auto show = [&chosen, combo, swatch](const QColor& color) {
        chosen = color;
        swatch->setColor(color);
        const int preset = combo->findData(color);
        combo->setCurrentIndex(preset >= 0 ? preset : combo->count() - 1);
    };
    const auto pickCustom = [&dialog, &chosen]() {
        return QColorDialog::getColor(chosen, &dialog, tr("Custom Proxy Color"));
    };
    show(proxyColor_);
    connect(combo, &QComboBox::activated, &dialog, [&](int index) {
        QColor color = combo->itemData(index).value<QColor>();
        if (!color.isValid()) {
            color = pickCustom();
        }
        show(color.isValid() ? color : chosen);
    });
    connect(swatch, &QPushButton::clicked, &dialog, [&]() {
        const QColor color = pickCustom();
        if (color.isValid()) {
            show(color);
        }
    });
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    setProxyColor(chosen);
    SessionState state = loadSession();
    state.navigatorProxyColor = proxyColor_.name();
    saveSession(state);
}

void NavigatorPanel::updatePanelMenu(QMenu* menu)
{
    const QString label = QCoreApplication::translate("PicturaUi", "Panel Options…");
    for (QAction* options : menu->actions()) {
        if (options->text() != label) {
            continue;
        }
        options->setEnabled(true);
        options->setToolTip(QString());
        // The header menu is built once per panel, so bind on first show only.
        if (!options->property("navigatorBound").toBool()) {
            options->setProperty("navigatorBound", true);
            connect(options, &QAction::triggered, this, [this] { openPanelOptions(); });
        }
        break;
    }
}

} // namespace pictura

#include "moc_navigator_panel.cpp"
