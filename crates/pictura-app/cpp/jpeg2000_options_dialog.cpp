#include "jpeg2000_options_dialog.h"
#include "icons.h"

#include "api/document_bridge.h"
#include "api/document_api.h"
#include "dialogs.h"

#include <QtCore/QStringList>
#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtCore/QtMath>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtGui/QWheelEvent>
#include <QtGui/QScreen>
#include <QtGui/QStandardItemModel>
#include <QtGui/QShowEvent>
#include <QtWidgets/QAbstractScrollArea>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>
#include <functional>
#include <iterator>
#include <utility>

namespace pictura {
namespace {
constexpr int kFallbackSide = 512;
constexpr int kMaxCropSide = 2048;
constexpr double kMinZoom = 0.000000001;
constexpr double kMaxZoom = 16.0;
constexpr double kZoomSteps[] = {0.03125, 0.0625, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0};

QString zoomText(double zoom)
{
    return QStringLiteral("%1%").arg(zoom * 100.0, 0, 'g', 5);
}
}

class Jpeg2000Preview : public QAbstractScrollArea {
public:
    Jpeg2000Preview(PictureView* view, bool jp2, QWidget* parent)
        : QAbstractScrollArea(parent), view_(view), checkerboard_(jp2)
    {
        setObjectName(QStringLiteral("jpeg2000Preview"));
        setMinimumSize(160, 120);
        setFrameShape(QFrame::StyledPanel);
        viewport()->setAutoFillBackground(false);
        viewport()->setCursor(pictura::cursor(Qt::OpenHandCursor));
        if (!view) return;
        document_ = QSize(view->document_width(), view->document_height());
        levels_ = document_api::pyramidSizes(*view);
        connect(view, &PictureView::pyramid_settled, viewport(), qOverload<>(&QWidget::update));
        connect(view, &QObject::destroyed, viewport(), qOverload<>(&QWidget::update));
    }

    QSize sampleSize() const { return sampleSize_; }
    double zoomFactor() const { return zoom_; }
    bool fits() const { return fit_; }
    void onZoomChanged(std::function<void()> callback) { zoomChanged_ = std::move(callback); }
    void onReducedPreview(std::function<void(bool)> callback) { reducedPreview_ = std::move(callback); }
    void setCheckerboard(bool enabled)
    {
        checkerboard_ = enabled;
        viewport()->update();
    }
    void fit()
    {
        fit_ = true;
        updateFit();
    }
    void setZoom(double value) { setZoomAt(value, viewport()->rect().center()); }

    void stepZoom(bool increase, const QPointF& anchor)
    {
        const auto first = std::begin(kZoomSteps);
        const auto last = std::end(kZoomSteps);
        const double* selected;
        if (increase) {
            selected = std::upper_bound(first, last, zoom_ + 1e-8);
            if (selected == last) return;
        } else {
            selected = std::lower_bound(first, last, zoom_ - 1e-8);
            if (selected == first) return;
            --selected;
        }
        setZoomAt(*selected, anchor);
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QAbstractScrollArea::resizeEvent(event);
        if (fit_) updateFit(); else updateBars();
    }
    void scrollContentsBy(int, int) override { viewport()->update(); }
    void wheelEvent(QWheelEvent* event) override
    {
        const int delta = event->angleDelta().y() ? event->angleDelta().y() : event->pixelDelta().y();
        if (!delta) {
            QAbstractScrollArea::wheelEvent(event);
            return;
        }
        stepZoom(delta > 0, event->position());
        event->accept();
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton && event->button() != Qt::MiddleButton) {
            QAbstractScrollArea::mousePressEvent(event);
            return;
        }
        dragButton_ = event->button();
        dragStart_ = event->position().toPoint();
        dragScroll_ = QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value());
        viewport()->setCursor(pictura::cursor(Qt::ClosedHandCursor));
        event->accept();
    }
    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (dragButton_ == Qt::NoButton || !event->buttons().testFlag(dragButton_)) {
            QAbstractScrollArea::mouseMoveEvent(event);
            return;
        }
        const QPoint scroll = dragScroll_ - (event->position().toPoint() - dragStart_);
        horizontalScrollBar()->setValue(scroll.x());
        verticalScrollBar()->setValue(scroll.y());
        event->accept();
    }
    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() != dragButton_) {
            QAbstractScrollArea::mouseReleaseEvent(event);
            return;
        }
        dragButton_ = Qt::NoButton;
        viewport()->setCursor(pictura::cursor(Qt::OpenHandCursor));
        event->accept();
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(viewport());
        painter.fillRect(viewport()->rect(), palette().brush(QPalette::Window));
        sampleSize_ = {};
        if (!view_ || document_.isEmpty()) return;
        const QRectF target(origin(), QSizeF(document_) * zoom_);
        const QRectF visible = target.intersected(viewport()->rect());
        if (visible.isEmpty()) return;
        painter.setClipRect(visible);
        painter.fillRect(visible, checkerboard_ ? palette().brush(QPalette::Base) : QBrush(Qt::white));
        if (checkerboard_) {
            constexpr int tile = 12;
            const QRect clip = visible.toAlignedRect();
            for (int y = clip.top() / tile * tile; y <= clip.bottom(); y += tile) {
                for (int x = clip.left() / tile * tile; x <= clip.right(); x += tile) {
                    if ((x / tile + y / tile) % 2)
                        painter.fillRect(QRect(x, y, tile, tile), palette().brush(QPalette::Mid));
                }
            }
        }

        const auto dpr = devicePixelRatioF();
        const int last = levels_.size() - 1;
        if (last >= 0) {
            int level = std::clamp(int(std::floor(-std::log2(zoom_ * dpr))), 0, last);
            for (; level <= last; ++level) {
                const double factor = std::ldexp(zoom_, level);
                const QRectF levelRect((visible.topLeft() - target.topLeft()) / factor,
                                       visible.size() / factor);
                const auto& size = levels_.at(level);
                const QRect crop = levelRect.toAlignedRect().intersected(QRect(0, 0, size.width, size.height));
                if (crop.isEmpty()) break;
                // A thin document can reach the last stored level before its
                // sample matches the display scale. Use the bounded Fit fallback.
                if (fit_ && (crop.width() > qMax(kMaxCropSide, qCeil(visible.width() * dpr * 3.0))
                             || crop.height() > qMax(kMaxCropSide, qCeil(visible.height() * dpr * 3.0)))) {
                    continue;
                }
                bool received = false;
                painter.setRenderHint(QPainter::SmoothPixmapTransform, factor < 1.0);
                for (int y = crop.top(); y <= crop.bottom(); y += kMaxCropSide) {
                    for (int x = crop.left(); x <= crop.right(); x += kMaxCropSide) {
                        const int width = std::min(kMaxCropSide, crop.right() - x + 1);
                        const int height = std::min(kMaxCropSide, crop.bottom() - y + 1);
                        const QImage image = view_->display_image(level, x, y, width, height);
                        if (image.isNull()) continue;
                        const QRectF placement(target.topLeft() + QPointF(x, y) * factor,
                                               QSizeF(width, height) * factor);
                        received = true;
                        sampleSize_ = sampleSize_.expandedTo(image.size());
                        painter.drawImage(placement, image);
                    }
                }
                if (received) {
                    if (reducedPreview_) reducedPreview_(pictura::tiles_pending(*view_));
                    return;
                }
            }
        }

        // Extremely thin documents can outgrow the last stored pyramid level.
        if (fallback_.isNull()) fallback_ = pictura::preview_image(*view_, kFallbackSide);
        if (!fallback_.isNull()) {
            sampleSize_ = fallback_.size();
            const auto need = target.size() * dpr;
            if (reducedPreview_) reducedPreview_(need.width() > sampleSize_.width()
                                               || need.height() > sampleSize_.height());
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter.drawImage(target, fallback_);
        } else {
            painter.setPen(palette().color(QPalette::WindowText));
            painter.drawText(visible, Qt::AlignCenter, QObject::tr("Preview unavailable"));
        }
    }

private:
    QPointF origin() const
    {
        const auto coordinate = [](double extent, int available, const QScrollBar* bar) {
            return extent < available ? std::floor((available - extent) / 2.0) : -double(bar->value());
        };
        return {coordinate(document_.width() * zoom_, viewport()->width(), horizontalScrollBar()),
                coordinate(document_.height() * zoom_, viewport()->height(), verticalScrollBar())};
    }
    void setZoomAt(double value, const QPointF& anchor)
    {
        const QPointF documentPoint = (anchor - origin()) / zoom_;
        fit_ = false;
        zoom_ = std::clamp(value, kMinZoom, kMaxZoom);
        updateBars();
        horizontalScrollBar()->setValue(qRound(documentPoint.x() * zoom_ - anchor.x()));
        verticalScrollBar()->setValue(qRound(documentPoint.y() * zoom_ - anchor.y()));
        viewport()->update();
        if (zoomChanged_) zoomChanged_();
    }
    void updateFit()
    {
        if (document_.isEmpty() || viewport()->size().isEmpty()) return;
        const QSize available = maximumViewportSize();
        zoom_ = std::clamp(std::min(double(available.width()) / document_.width(),
                                    double(available.height()) / document_.height()), kMinZoom, 1.0);
        updateBars();
        viewport()->update();
        if (zoomChanged_) zoomChanged_();
    }
    void updateBars()
    {
        const auto update = [](QScrollBar* bar, double length, int available) {
            const double maximum = std::max(0.0, std::round(length) - available);
            bar->setRange(0, int(std::min(maximum, double(std::numeric_limits<int>::max()))));
            bar->setPageStep(available);
        };
        const QSize available = fit_ ? maximumViewportSize() : viewport()->size();
        update(horizontalScrollBar(), document_.width() * zoom_, available.width());
        update(verticalScrollBar(), document_.height() * zoom_, available.height());
    }

    QPointer<PictureView> view_;
    QVector<document_api::CanvasSize> levels_;
    QSize document_;
    QImage fallback_;
    QSize sampleSize_;
    bool checkerboard_;
    bool fit_ = true;
    double zoom_ = 1.0;
    Qt::MouseButton dragButton_ = Qt::NoButton;
    QPoint dragStart_;
    QPoint dragScroll_;
    std::function<void()> zoomChanged_;
    std::function<void(bool)> reducedPreview_;
};

Jpeg2000OptionsDialog::Jpeg2000OptionsDialog(PictureView* view, bool jp2, bool embedProfile,
                                             unsigned lossFlags, QWidget* parent,
                                             const Jpeg2000Options& options)
    : QDialog(parent), options_(options), jp2_(jp2)
{
    setObjectName(QStringLiteral("jpeg2000OptionsDialog"));
    setWindowTitle(tr("JPEG 2000 Options"));
    setWindowModality(Qt::WindowModal);
    setSizeGripEnabled(true);
    resize(960, 640);

    auto* root = new QHBoxLayout(this);
    auto* main = new QVBoxLayout;
    preview_ = new Jpeg2000Preview(view, jp2, this);
    main->addWidget(preview_, 1);
    auto* tools = new QHBoxLayout;
    auto* out = new QPushButton(QStringLiteral("−"), this);
    auto* in = new QPushButton(QStringLiteral("+"), this);
    auto* fit = new QPushButton(tr("Fit"), this);
    auto* actual = new QPushButton(tr("1:1"), this);
    out->setObjectName(QStringLiteral("jpeg2000ZoomOut"));
    in->setObjectName(QStringLiteral("jpeg2000ZoomIn"));
    fit->setObjectName(QStringLiteral("jpeg2000ZoomFit"));
    actual->setObjectName(QStringLiteral("jpeg2000ZoomActual"));
    out->setAccessibleName(tr("Zoom Out"));
    in->setAccessibleName(tr("Zoom In"));
    zoom_ = new QComboBox(this);
    zoom_->setObjectName(QStringLiteral("jpeg2000ZoomPreset"));
    zoom_->setAccessibleName(tr("Zoom level"));
    zoom_->setMaxVisibleItems(12);
    zoom_->addItem(tr("Fit"), 0.0);
    for (double step : kZoomSteps) zoom_->addItem(zoomText(step), step);
    preview_->onZoomChanged([this] { updateZoomLabel(); });
    tools->addWidget(out);
    tools->addWidget(in);
    tools->addWidget(zoom_);
    tools->addWidget(fit);
    tools->addWidget(actual);
    tools->addStretch(1);
    auto* sourceLabel = new QLabel(tr("Source preview"), this);
    sourceLabel->setObjectName(QStringLiteral("jpeg2000SourcePreview"));
    sourceLabel->setToolTip(tr("Shows the source image before JPEG 2000 compression."));
    preview_->onReducedPreview([sourceLabel](bool reduced) {
        const QString label = reduced ? tr("Reduced source preview") : tr("Source preview");
        if (sourceLabel->text() != label) sourceLabel->setText(label);
    });
    tools->addWidget(sourceLabel);
    main->addLayout(tools);
    root->addLayout(main, 1);

    auto* rail = new QFrame(this);
    rail->setObjectName(QStringLiteral("jpeg2000Settings"));
    rail->setFrameShape(QFrame::StyledPanel);
    rail->setMinimumWidth(260);
    auto* railLayout = new QVBoxLayout(rail);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, rail);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    railLayout->addWidget(buttons);
    auto* scroll = new QScrollArea(rail);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget(scroll);
    auto* settings = new QVBoxLayout(content);
    settings->setContentsMargins(0, 0, 0, 0);
    scroll->setWidget(content);
    railLayout->addWidget(scroll, 1);
    root->addWidget(rail);

    auto* compression = new QGroupBox(jp2 ? tr("JP2 Settings") : tr("J2K Settings"), content);
    auto* form = new QFormLayout(compression);
    settings->addWidget(compression);
    auto* lossless = new QCheckBox(tr("Lossless"), compression);
    lossless->setObjectName(QStringLiteral("jpeg2000Lossless"));
    lossless->setChecked(options_.lossless);
    form->addRow(lossless);
    auto* qualityBox = new QWidget(compression);
    auto* qualityRow = new QHBoxLayout(qualityBox);
    qualityRow->setContentsMargins(0, 0, 0, 0);
    auto* slider = new QSlider(Qt::Horizontal, qualityBox);
    slider->setRange(0, 100);
    slider->setAccessibleName(tr("Quality"));
    auto* quality = new QSpinBox(qualityBox);
    quality->setObjectName(QStringLiteral("jpeg2000Quality"));
    quality->setAccessibleName(tr("Quality"));
    quality->setRange(0, 100);
    quality->setValue(options_.quality);
    slider->setValue(options_.quality);
    qualityRow->addWidget(slider, 1);
    qualityRow->addWidget(quality);
    connect(slider, &QSlider::valueChanged, quality, &QSpinBox::setValue);
    connect(quality, &QSpinBox::valueChanged, slider, &QSlider::setValue);
    connect(quality, &QSpinBox::valueChanged, this, [this](int value) { options_.quality = value; });
    form->addRow(tr("Quality"), qualityBox);

    auto* target = new QSpinBox(compression);
    target->setObjectName(QStringLiteral("jpeg2000TargetSize"));
    target->setRange(0, 1048576);
    target->setSuffix(tr(" KiB"));
    target->setSpecialValueText(tr("Automatic"));
    target->setToolTip(tr("Approximate codestream size. Container overhead may add to the final file."));
    target->setValue(options_.targetKiB);
    form->addRow(tr("Target size"), target);

    auto* wavelet = new QComboBox(compression);
    wavelet->setObjectName(QStringLiteral("jpeg2000Wavelet"));
    wavelet->addItems({tr("Automatic"), tr("Reversible 5/3"), tr("Irreversible 9/7")});
    wavelet->setCurrentIndex(options_.wavelet);
    form->addRow(tr("Wavelet filter"), wavelet);
    auto* tile = new QComboBox(compression);
    tile->setObjectName(QStringLiteral("jpeg2000TileSize"));
    tile->addItem(tr("Automatic"), 0);
    tile->addItem(tr("Whole image"), 1);
    for (int pixels : {128, 256, 512, 1024, 2048})
        tile->addItem(tr("%1 × %1").arg(pixels), pixels);
    tile->setCurrentIndex(std::max(0, tile->findData(options_.tileSize)));
    options_.tileSize = tile->currentData().toInt();
    form->addRow(tr("Tile size"), tile);
    connect(tile, &QComboBox::currentIndexChanged, this, [this, tile] {
        options_.tileSize = tile->currentData().toInt();
    });
    connect(wavelet, &QComboBox::currentIndexChanged, this, [this](int value) {
        options_.wavelet = value;
    });
    const auto syncCompression = [this, lossless, qualityBox, target, wavelet]() {
        options_.lossless = lossless->isChecked();
        options_.targetKiB = target->value();
        if (options_.lossless && wavelet->currentIndex() == 2) wavelet->setCurrentIndex(0);
        auto* model = qobject_cast<QStandardItemModel*>(wavelet->model());
        if (model) model->item(2)->setEnabled(!options_.lossless);
        target->setEnabled(!options_.lossless);
        qualityBox->setEnabled(!options_.lossless && target->value() == 0);
    };
    connect(lossless, &QCheckBox::toggled, this, syncCompression);
    connect(target, &QSpinBox::valueChanged, this, syncCompression);
    syncCompression();

    if (jp2) {
        auto* inclusion = new QGroupBox(tr("Include in JP2"), content);
        auto* include = new QVBoxLayout(inclusion);
        const auto addCheck = [inclusion, include](const QString& name, const QString& text, bool initial) {
            auto* control = new QCheckBox(text, inclusion);
            control->setObjectName(name);
            control->setChecked(initial);
            include->addWidget(control);
            return control;
        };
        embed_ = addCheck(QStringLiteral("jpeg2000EmbedProfile"), tr("Embed Color Profile"), embedProfile);
        auto* transparency = addCheck(QStringLiteral("jpeg2000Transparency"), tr("Transparency"), options_.transparency);
        auto* xmp = addCheck(QStringLiteral("jpeg2000Xmp"), tr("XMP metadata"), options_.xmp);
        auto* exif = addCheck(QStringLiteral("jpeg2000Exif"), tr("Exif metadata"), options_.exif);
        connect(transparency, &QCheckBox::toggled, this, [this](bool on) {
            options_.transparency = on;
            preview_->setCheckerboard(on);
        });
        preview_->setCheckerboard(options_.transparency);
        connect(xmp, &QCheckBox::toggled, this, [this](bool on) { options_.xmp = on; });
        connect(exif, &QCheckBox::toggled, this, [this](bool on) { options_.exif = on; });
        settings->addWidget(inclusion);
    } else {
        QStringList losses;
        if (lossFlags & 1) losses << tr("The palette will be expanded to colors.");
        if (lossFlags & 2) losses << tr("Any transparency will be flattened against white.");
        if (lossFlags & 4) losses << tr("The color profile will not be embedded.");
        auto* notice = new QLabel(losses.join(QLatin1Char('\n')), content);
        notice->setObjectName(QStringLiteral("jpeg2000LossNotice"));
        notice->setWordWrap(true);
        notice->setVisible(!losses.isEmpty());
        settings->addWidget(notice);
    }

    auto* optimization = new QGroupBox(tr("Optimization"), content);
    auto* optimize = new QFormLayout(optimization);
    auto* progression = new QComboBox(optimization);
    progression->setObjectName(QStringLiteral("jpeg2000Progression"));
    progression->addItem(tr("Automatic"), 0);
    progression->addItem(tr("Quality first (LRCP)"), 5);
    progression->addItem(tr("Resolution first (RLCP)"), 1);
    progression->addItem(tr("Resolution and position (RPCL)"), 2);
    progression->addItem(tr("Position first (PCRL)"), 3);
    progression->addItem(tr("Component first (CPRL)"), 4);
    progression->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    progression->setMinimumContentsLength(12);
    progression->setCurrentIndex(std::max(0, progression->findData(options_.progression)));
    options_.progression = progression->currentData().toInt();
    optimize->addRow(tr("Packet order"), progression);
    connect(progression, &QComboBox::currentIndexChanged, this, [this, progression] {
        options_.progression = progression->currentData().toInt();
    });
    settings->addWidget(optimization);
    settings->addStretch(1);

    connect(fit, &QPushButton::clicked, this, [this] { preview_->fit(); });
    connect(actual, &QPushButton::clicked, this, [this] { preview_->setZoom(1.0); });
    connect(out, &QPushButton::clicked, this, [this] {
        preview_->stepZoom(false, preview_->viewport()->rect().center());
    });
    connect(in, &QPushButton::clicked, this, [this] {
        preview_->stepZoom(true, preview_->viewport()->rect().center());
    });
    connect(zoom_, &QComboBox::activated, this, [this](int index) {
        const double scale = zoom_->itemData(index).toDouble();
        if (scale > 0.0) preview_->setZoom(scale); else preview_->fit();
    });
    addZoomShortcuts(this, in, out);
    updateZoomLabel();
}

void Jpeg2000OptionsDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    if (!placed_ && parentWidget()) {
        placed_ = true;
        QWidget* owner = parentWidget()->window();
        QRect bounds = owner->frameGeometry();
        if (owner->screen()) bounds = bounds.intersected(owner->screen()->availableGeometry());
        if (!bounds.isEmpty()) setGeometry(bounds);
    }
    preview_->fit();
    updateZoomLabel();
}

void Jpeg2000OptionsDialog::updateZoomLabel()
{
    const QSignalBlocker block(zoom_);
    const double zoom = preview_->zoomFactor();
    const int custom = int(std::size(kZoomSteps)) + 1;
    if (zoom_->count() > custom) zoom_->removeItem(custom);
    const int preset = !preview_->fits() ? zoom_->findData(zoom) : -1;
    if (preset >= 0) {
        zoom_->setCurrentIndex(preset);
    } else {
        zoom_->addItem(zoomText(zoom), zoom);
        zoom_->setCurrentIndex(custom);
    }
}
bool Jpeg2000OptionsDialog::embedProfile() const { return embed_ && embed_->isChecked(); }
QSize Jpeg2000OptionsDialog::previewSampleSize() const { return preview_->sampleSize(); }
double Jpeg2000OptionsDialog::zoomFactor() const { return preview_->zoomFactor(); }
} // namespace pictura

#include "moc_jpeg2000_options_dialog.cpp"
