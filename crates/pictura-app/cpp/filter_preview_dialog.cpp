#include "filter_preview_dialog.h"
#include <QtCore/QCoreApplication>
#include "filter_param_controls.h"
#include "dialogs.h"
#include "image_view.h"
#include "panels/jump_slider.h"

#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtCore/QVariant>
#include <QtGui/QColor>
#include <QtGui/QFontMetrics>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtGui/QPen>
#include <QtGui/QPixmap>
#include <QtGui/QResizeEvent>
#include <QtGui/QShowEvent>
#include <QtMath>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSizePolicy>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>

#include "api/filters_bridge.h"
#include "api/layers_bridge.h"

namespace pictura {

namespace {

// More parameter rows than this spill into a second input column, matching CS6's
// 3-column dialogs for the input-heavy filters (Smart Sharpen, Wave, ...).
const int kManyParams = 8;

// A stacked dialog's rows span this width, wider than the preview alone.
const int kStackedRowWidth = 360;

// The bottom preview pane (Shear) re-filters a proxy of this size, so a
// curve drag stays responsive while the whole-layer canvas render waits.
const int kProxySize = 320;

// A Placement pad's picture: a reduced copy at least this size on its long side.
const int kPadImageEdge = 256;

// The reduced copy holds at most this many pixels, whatever the canvas size.
const double kCanvasProxyPixels = 4.0e6;

// CS6 preview zoom steps, as a percentage of the base thumbnail size.
const int kZoomLevels[] = {25, 50, 100, 200, 400};
const int kZoomCount = 5;

// A magnifier zoom button; falls back to a plain +/- glyph on a theme that has
// no zoom icons.
QToolButton* makeZoomButton(bool zoomIn, QWidget* parent)
{
    auto* button = new QToolButton(parent);
    const QIcon icon =
        QIcon::fromTheme(zoomIn ? QStringLiteral("zoom-in") : QStringLiteral("zoom-out"));
    if (!icon.isNull()) {
        button->setIcon(icon);
    } else {
        button->setText(zoomIn ? QStringLiteral("+") : QStringLiteral("\u2212"));
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    }
    button->setAutoRaise(true);
    return button;
}

} // namespace

SpecializedCanvasPreview::SpecializedCanvasPreview(
    PictureView* view, const FilterPreviewView& preview, QCheckBox* indicator, QObject* parent)
    : QObject(parent), view_(view), documentGeneration_(view ? view->document_generation() : 0),
      indicator_(indicator), timer_(new QTimer(this)), padTimer_(new QTimer(this))
{
    if (preview.canvas) { canvases_.append(preview.canvas); }
    for (ImageView* mirror : preview.mirrors) { canvases_.append(mirror); }
    timer_->setInterval(32);
    connect(timer_, &QTimer::timeout, this, [this] { poll(); });
    padTimer_->setInterval(32);
    connect(padTimer_, &QTimer::timeout, this, [this] { pollPad(); });
}

bool SpecializedCanvasPreview::hasOriginalDocument() const
{
    return view_ && view_->has_document() && view_->document_generation() == documentGeneration_;
}

void SpecializedCanvasPreview::request(const QString& kind, const QList<double>& values)
{
    if (!hasOriginalDocument()) { return; }
    if (requested_ && filter_exact_preview_stale(*view_)) { cancel(); }
    if (requested_ && kind_ == kind && values_ == values) { return; }
    region_ = QRect(0, 0, view_->document_width(), view_->document_height());
    const double area = double(region_.width()) * region_.height();
    if (area <= 0.0) { return; }
    const double scale = qMin(1.0, std::sqrt(kCanvasProxyPixels / area));
    if (!filter_exact_preview_start(*view_, kind, values, region_.x(), region_.y(),
                                    region_.width(), region_.height(), scale)) {
        cancel();
        if (indicator_) { indicator_->setToolTip(QCoreApplication::translate("PicturaUi", "Preview unavailable")); }
        return;
    }
    kind_ = kind;
    values_ = values;
    requested_ = true;
    pending_ = true;
    if (indicator_) { indicator_->setToolTip(QString()); }
    timer_->start();
    poll();
}

void SpecializedCanvasPreview::poll()
{
    if (!hasOriginalDocument()) { timer_->stop(); clearCanvas(); return; }
    if (requested_ && filter_exact_preview_stale(*view_)) {
        const auto kind = kind_;
        const auto values = values_;
        cancel();
        request(kind, values);
        return;
    }
    const bool quickMask = filter_exact_preview_is_quick_mask(*view_);
    const QImage image = filter_exact_preview_poll(*view_);
    if (!image.isNull()) {
        pending_ = false;
        if (quickMask) {
            clearCanvas();
        } else {
            const bool filterMask = mask_edit_target_get(*view_).endsWith(QLatin1String("/@sf"));
            for (const auto& canvas : canvases_) {
                if (canvas) { canvas->setFilterPreview(image, region_, filterMask); }
            }
            visible_ = true;
        }
    }
    if (filter_exact_preview_busy(*view_)) { return; }
    if (pending_) {
        cancel();
        if (indicator_) { indicator_->setToolTip(QCoreApplication::translate("PicturaUi", "Preview unavailable")); }
    }
}

void SpecializedCanvasPreview::requestPad(
    const QString& kind, const QList<double>& values, const QByteArray& rgba, const QSize& size,
    std::function<void(const QImage&)> present)
{
    if (!hasOriginalDocument() || rgba.isEmpty() || size.isEmpty()) { return; }
    if (pad_.kind == kind && pad_.values == values && pad_.size == size && pad_.rgba == rgba) {
        return;
    }
    pad_ = {kind, values, rgba, size, std::move(present)};
    padPending_ = true;
    if (padStarted_) {
        filter_gallery_sample_cancel(*view_);
    }
    padTimer_->start();
    pollPad();
}

void SpecializedCanvasPreview::pollPad()
{
    if (!hasOriginalDocument()) { padTimer_->stop(); return; }
    if (filter_gallery_thumbnail_busy(*view_)) { return; }
    if (padStarted_) {
        const QImage image = filter_gallery_thumbnail_poll(*view_);
        padStarted_ = false;
        if (!padPending_) {
            auto present = pad_.present;
            if (image.isNull()) { pad_ = {}; }
            present(image);
        }
    }
    if (padPending_) { startPad(); }
    else { padTimer_->stop(); }
}

void SpecializedCanvasPreview::startPad()
{
    padPending_ = false;
    padStarted_ = filter_gallery_thumbnail_start(*view_, pad_.rgba, pad_.size.width(),
        pad_.size.height(), pad_.kind, pad_.values, 1.0);
    if (!padStarted_) {
        auto present = std::move(pad_.present);
        pad_ = {};
        padTimer_->stop();
        present(QImage());
    }
}

void SpecializedCanvasPreview::cancelPad()
{
    padTimer_->stop();
    if (padStarted_ && view_) { filter_gallery_sample_cancel(*view_); }
    padPending_ = false;
    padStarted_ = false;
    pad_ = {};
}

void SpecializedCanvasPreview::clearCanvas()
{
    if (!visible_) { return; }
    for (const auto& canvas : canvases_) {
        if (canvas) { canvas->clearFilterPreview(); }
    }
    visible_ = false;
}

void SpecializedCanvasPreview::cancel()
{
    timer_->stop();
    if (requested_ && view_) { filter_exact_preview_cancel(*view_); }
    requested_ = false;
    pending_ = false;
    clearCanvas();
}

void SpecializedCanvasPreview::finish(bool accepted)
{
    cancelPad();
    if (accepted) {
        timer_->stop();
    } else {
        cancel();
    }
}

FilterPreviewDialog::FilterPreviewDialog(PictureView* view, const FilterCommandSpec& spec,
                                         const FilterPreviewView& previewView, QWidget* parent)
    : QDialog(parent), view_(view),
      documentGeneration_(view ? view->document_generation() : 0), spec_(spec)
{
    setWindowTitle(spec.label);
    previewTimer_ = new QTimer(this);
    previewTimer_->setSingleShot(true);
    previewTimer_->setInterval(0);
    connect(previewTimer_, &QTimer::timeout, this, &FilterPreviewDialog::runPreview);
    exactTimer_ = new QTimer(this);
    exactTimer_->setInterval(60);
    connect(exactTimer_, &QTimer::timeout, this, &FilterPreviewDialog::pollExactPreview);
    previewVisible_ = previewView.visible;
    canvasZoom_ = previewView.canvasZoom;
    canvas_ = previewView.canvas;
    for (ImageView* mirror : previewView.mirrors) {
        mirrors_.append(mirror);
    }
    devicePixelRatio_ = previewView.devicePixelRatio;
    positional_ = filter_kind_positional(spec.kind);
    // Seed the preview zoom from the canvas zoom, snapped to a preview level.
    const double percent = canvasZoom_ * 100.0;
    int best = 2;
    double bestDelta = std::numeric_limits<double>::max();
    for (int i = 0; i < kZoomCount; ++i) {
        const double delta = qAbs(kZoomLevels[i] - percent);
        if (delta < bestDelta) {
            bestDelta = delta;
            best = i;
        }
    }
    zoom_ = best;

    auto* outer = new QVBoxLayout(this);

    // CS6's columns: preview and the first inputs on the left, any overflow
    // inputs in the middle, OK / Cancel / Preview on the right.
    auto* body = new QHBoxLayout;
    body->setSpacing(12);

    auto* leftColumn = new QVBoxLayout;
    leftColumn->setSpacing(8);
    const bool previewBelow = spec.previewBelow;
    if (spec.previewPane && !previewBelow) {
        thumbnail_ = new QLabel(this);
        thumbnail_->setObjectName(QStringLiteral("filterThumbnail"));
        thumbnail_->setMinimumSize(200, 200);
        thumbnail_->setAlignment(Qt::AlignCenter);
        thumbnail_->setFrameShape(QFrame::StyledPanel);
        // Ignored: the pixmap must not drive the layout back through sizeHint;
        // the label just fills its column and the image is re-rendered to fit.
        thumbnail_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        // Stretch 1: extra dialog height grows the preview, not a blank gap.
        leftColumn->addWidget(thumbnail_, 1);

        auto* zoomRow = new QHBoxLayout;
        auto* zoomOut = makeZoomButton(false, this);
        zoomOut->setObjectName(QStringLiteral("filterZoomOut"));
        auto* zoomIn = makeZoomButton(true, this);
        zoomIn->setObjectName(QStringLiteral("filterZoomIn"));
        zoomLabel_ = new QLabel(this);
        zoomLabel_->setObjectName(QStringLiteral("filterZoomLabel"));
        zoomLabel_->setAlignment(Qt::AlignCenter);
        connect(zoomIn, &QToolButton::clicked, this, [this] {
            zoom_ = qMin(zoom_ + 1, kZoomCount - 1);
            zoomChanged();
        });
        connect(zoomOut, &QToolButton::clicked, this, [this] {
            zoom_ = qMax(zoom_ - 1, 0);
            zoomChanged();
        });
        addZoomShortcuts(this, zoomIn, zoomOut);
        zoomRow->addStretch(1);
        zoomRow->addWidget(zoomOut);
        zoomRow->addWidget(zoomLabel_);
        zoomRow->addWidget(zoomIn);
        zoomRow->addStretch(1);
        leftColumn->addLayout(zoomRow);
    }
    if (previewBelow) {
        // CS6's Shear: the picture under the inputs, no zoom row.
        thumbnail_ = new QLabel(this);
        thumbnail_->setObjectName(QStringLiteral("filterThumbnail"));
        thumbnail_->setMinimumSize(200, 120);
        thumbnail_->setAlignment(Qt::AlignCenter);
        thumbnail_->setFrameShape(QFrame::StyledPanel);
        thumbnail_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    }
    body->addLayout(leftColumn, 1);

    // One self-contained row per parameter, built by addControl; a filter with
    // many inputs spills the overflow into the middle column.
    // Only a Placement pad shows the picture, and only a pad-sized one.
    const bool hasPad = std::any_of(spec_.params.cbegin(), spec_.params.cend(),
                                    [](const FilterParamSpec& param) {
                                        return param.control == FilterControl::Placement;
                                    });
    controls_ = new FilterParamControls(spec_.params, this,
                                        hasPad ? documentPreviewImage(view_, kPadImageEdge)
                                               : QImage());
    connect(controls_, &FilterParamControls::changed, this, &FilterPreviewDialog::valuesChanged);
    connect(controls_, &FilterParamControls::changed, this, &FilterPreviewDialog::updateWarning);
    connect(controls_, &FilterParamControls::changedLive, this, &FilterPreviewDialog::runPanePreview);
    QList<QWidget*> rows = controls_->rows();
    if (view_ && view_->document_depth_bits() == 32 && spec.kind == QLatin1String("smart-sharpen")) {
        for (const auto& key : {QStringLiteral("shadow_amount"), QStringLiteral("shadow_width"),
                                QStringLiteral("shadow_radius"), QStringLiteral("highlight_amount"),
                                QStringLiteral("highlight_width"), QStringLiteral("highlight_radius")}) {
            rows.at(spec.controlIndex(key))->setEnabled(false);
        }
    }
    if (spec.stacked) {
        // Checkboxes trail the column so the sliders run on unbroken.
        QList<QWidget*> checks;
        for (int i = rows.size() - 1; i >= 0; --i) {
            if (spec.params.at(i).control == FilterControl::CheckBox) {
                checks.prepend(rows.takeAt(i));
            }
        }
        rows.append(checks);
        for (QWidget* row : rows) {
            row->setMinimumWidth(kStackedRowWidth);
        }
    }
    QVBoxLayout* middleColumn = nullptr;
    const int split = rows.size() > kManyParams && !spec.stacked ? (rows.size() + 1) / 2
                                                                 : rows.size();
    for (int i = 0; i < rows.size(); ++i) {
        QVBoxLayout* column = leftColumn;
        if (i >= split) {
            if (!middleColumn) {
                middleColumn = new QVBoxLayout;
                middleColumn->setSpacing(8);
                body->addLayout(middleColumn, 1);
            }
            column = middleColumn;
        }
        column->addWidget(rows.at(i));
    }
    if (!spec.previewPane) {
        leftColumn->addStretch(1);
    }
    if (middleColumn) {
        middleColumn->addStretch(1);
    }

    auto* buttonColumn = new QVBoxLayout;
    auto* ok = new QPushButton(QCoreApplication::translate("PicturaUi", "OK"), this);
    ok->setDefault(true);
    auto* cancel = new QPushButton(QCoreApplication::translate("PicturaUi", "Cancel"), this);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    if (!previewBelow && spec.livePreview) {
        preview_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Preview"), this);
        preview_->setObjectName(QStringLiteral("filterPreview"));
        preview_->setChecked(true);
        connect(preview_, &QCheckBox::toggled, this, [this](bool on) {
            if (on) {
                valuesChanged();
            } else {
                discardPreview();
            }
        });
    }
    buttonColumn->addWidget(ok);
    buttonColumn->addWidget(cancel);
    if (preview_) {
        buttonColumn->addSpacing(6);
        buttonColumn->addWidget(preview_);
    }
    // CS6 blinks a line while a preview renders; this bar runs while the
    // exact picture is computed.
    exactBusy_ = new QProgressBar(this);
    exactBusy_->setObjectName(QStringLiteral("filterExactBusy"));
    exactBusy_->setRange(0, 0);
    exactBusy_->setTextVisible(false);
    exactBusy_->setMaximumHeight(6);
    exactBusy_->setToolTip(tr("Rendering the preview at full resolution"));
    exactBusy_->hide();
    buttonColumn->addWidget(exactBusy_);
    previewError_ = new QLabel(tr("Preview unavailable"), this);
    previewError_->setObjectName(QStringLiteral("filterPreviewError"));
    previewError_->setWordWrap(true);
    previewError_->hide();
    buttonColumn->addWidget(previewError_);
    buttonColumn->addStretch(1);
    body->addLayout(buttonColumn);
    outer->addLayout(body);
    warning_ = new QLabel(this);
    warning_->setObjectName(QStringLiteral("filterWarning"));
    warning_->setWordWrap(true);
    warning_->setTextFormat(Qt::PlainText);
    warning_->hide();
    outer->addWidget(warning_);
    if (previewBelow) {
        outer->addWidget(thumbnail_, 1);
    }

    connect(this, &QDialog::rejected, this, &FilterPreviewDialog::discardPreview);
}

FilterPreviewDialog::~FilterPreviewDialog()
{
    exactTimer_->stop();
    // On OK the canvas keeps the preview until the commit lands (the caller
    // clears it), and a finished exact preview is kept for the commit to reuse.
    if (result() != QDialog::Accepted) {
        clearProxy();
    }
    if (hasOriginalDocument()) {
        if (paneWorker_) { filter_gallery_preview_cancel(*view_); }
        filter_canvas_proxy_release(*view_);
    }
    if (view_) {
        filter_smart_source_release(*view_);
    }
}

bool FilterPreviewDialog::hasOriginalDocument() const
{
    return view_ && view_->has_document() && view_->document_generation() == documentGeneration_;
}

void FilterPreviewDialog::applyInitial(const QList<double>& initial)
{
    hiddenValues_ = spec_.kind == QStringLiteral("colored-pencil") ? initial.mid(spec_.slotCount()) : QList<double>();
    controls_->setValues(initial);
    updateWarning();
    runPanePreview();
}

void FilterPreviewDialog::updateWarning()
{
    const QString text = filter_param_warning(spec_.kind, values());
    warning_->setText(text);
    warning_->setVisible(!text.isEmpty());
}

QList<double> FilterPreviewDialog::values() const
{
    QList<double> current = controls_->values();
    current.append(hiddenValues_);
    return resolvedValues(current);
}

QList<double> FilterPreviewDialog::resolvedValues(QList<double> values) const
{
    if (spec_.kind == QStringLiteral("lens-blur") && values.size() == spec_.slotCount() && hasOriginalDocument()) {
        const int source = static_cast<int>(values.at(spec_.slot(QStringLiteral("source"))));
        values[spec_.slot(QStringLiteral("depth_map_id"))] = filter_lens_blur_depth(*view_, source);
    }
    return values;
}

void FilterPreviewDialog::valuesChanged()
{
    if (!spec_.livePreview || (preview_ && !preview_->isChecked())) {
        return;
    }
    previewTimer_->start();
}

void FilterPreviewDialog::runPreview()
{
    if ((preview_ && !preview_->isChecked()) || !hasOriginalDocument()) {
        return;
    }
    const QList<double> current = values();
    prepareExactPreview();
    if (startExactPreview(current)) {
        previewError_->hide();
        updateThumbnail();
        return;
    }
    clearProxy();
    cancelExactPreview();
    previewError_->show();
}

void FilterPreviewDialog::runPanePreview()
{
    if (!spec_.previewBelow || !hasOriginalDocument() || quick_mask_active(*view_)
        || !mask_edit_target_get(*view_).isEmpty()) {
        updateThumbnail();
        return;
    }
    previewTimer_->stop();
    if (startExactPreview(values(), true)) {
        previewError_->hide();
    }
}

QRect FilterPreviewDialog::proxyRegion() const
{
    const QRect document(0, 0, view_->document_width(), view_->document_height());
    if (positional_ || previewVisible_.isEmpty()) {
        return document;
    }
    return previewVisible_.toAlignedRect().intersected(document);
}

void FilterPreviewDialog::clearProxy()
{
    if (!hasOriginalDocument()) {
        proxyShown_ = false;
        return;
    }
    if (proxyShown_ && canvas_) {
        canvas_->clearFilterPreview();
    }
    if (proxyShown_) {
        for (ImageView* mirror : std::as_const(mirrors_)) {
            if (mirror) {
                mirror->clearFilterPreview();
            }
        }
    }
    proxyShown_ = false;
}

bool FilterPreviewDialog::startExactPreview(const QList<double>& values, bool paneOnly)
{
    if (!view_) { return false; }
    const bool usePaneWorker = paneOnly || (spec_.previewBelow && filter_target_smart(*view_));
    if (paneWorker_ != usePaneWorker) { cancelExactPreview(); }
    paneWorker_ = usePaneWorker;
    paneOnly_ = paneOnly;
    const bool started = paneWorker_
        ? filter_pane_preview_start(*view_, spec_.kind, values, kProxySize)
        : filter_exact_preview_start(*view_, spec_.kind, values, proxyArea_.x(),
                                     proxyArea_.y(), proxyArea_.width(),
                                     proxyArea_.height(), proxyScale_);
    if (!started) { return false; }
    exactPending_ = true;
    exactTimer_->start();
    pollExactPreview();
    return true;
}

void FilterPreviewDialog::prepareExactPreview()
{
    QRect region = proxyRegion();
    const QRect document(0, 0, view_->document_width(), view_->document_height());
    if (spec_.previewBelow) {
        region = document;
    } else if (thumbnail_) {
        region = region.united(thumbnailCrop()).intersected(document);
    }
    const double area = double(region.width()) * region.height();
    double scale = qMin(1.0, canvasZoom_ * devicePixelRatio_);
    if (area * scale * scale > kCanvasProxyPixels) {
        scale = std::sqrt(kCanvasProxyPixels / area);
    }
    proxyArea_ = region;
    proxyScale_ = scale;
    // No draft exists for this path; a stale picture must not stand in for it.
    proxyPicture_ = QImage();
    proxyShown_ = true;
}

void FilterPreviewDialog::pollExactPreview()
{
    if (!hasOriginalDocument()) {
        exactTimer_->stop();
        return;
    }
    const bool quickMask = !paneWorker_ && filter_exact_preview_is_quick_mask(*view_);
    const QImage exact = paneWorker_ ? filter_gallery_preview_poll(*view_)
                                         : filter_exact_preview_poll(*view_);
    if (!exact.isNull() && quickMask) {
        exactPending_ = false;
        clearProxy();
        updateThumbnail();
    } else if (!exact.isNull() && (paneOnly_ || proxyShown_)) {
        exactPending_ = false;
        proxyPicture_ = exact;
        if (!paneOnly_) {
            const bool replaceComposite = paneWorker_
                || mask_edit_target_get(*view_).endsWith(QLatin1String("/@sf"));
            if (canvas_) { canvas_->setFilterPreview(exact, proxyArea_, replaceComposite); }
            for (ImageView* mirror : std::as_const(mirrors_)) {
                if (mirror) {
                    mirror->setFilterPreview(exact, proxyArea_, replaceComposite);
                }
            }
        }
        updateThumbnail();
    }
    const bool busy = paneWorker_ ? filter_gallery_preview_busy(*view_)
                                       : filter_exact_preview_busy(*view_);
    exactBusy_->setVisible(busy);
    if (!busy) {
        exactTimer_->stop();
        if (exactPending_) {
            exactPending_ = false;
            // The worker finished without a picture. A reduced draft (if any)
            // still stands; otherwise restore the unpreviewed presentation.
            if (proxyPicture_.isNull()) {
                if (!paneOnly_) { clearProxy(); }
                cancelExactPreview();
                previewError_->show();
                updateThumbnail();
                return;
            }
        }
    }
}

void FilterPreviewDialog::cancelExactPreview()
{
    exactTimer_->stop();
    exactBusy_->hide();
    exactPending_ = false;
    if (hasOriginalDocument()) {
        if (paneWorker_) {
            filter_gallery_preview_cancel(*view_);
        } else {
            filter_exact_preview_cancel(*view_);
        }
    }
    paneWorker_ = false;
    paneOnly_ = false;
}

void FilterPreviewDialog::zoomChanged()
{
    if (view_ && thumbnail_ && proxyShown_ && !proxyArea_.contains(thumbnailCrop())
        && (!preview_ || preview_->isChecked())) {
        previewTimer_->start();
    }
    updateThumbnail();
}

void FilterPreviewDialog::discardPreview()
{
    if (previewError_) { previewError_->hide(); }
    previewTimer_->stop();
    clearProxy();
    cancelExactPreview();
    if (previewShown_ && hasOriginalDocument()) {
        filter_preview_cancel(*view_);
    }
    previewShown_ = false;
}

void FilterPreviewDialog::updateThumbnail()
{
    const int level = kZoomLevels[qBound(0, zoom_, kZoomCount - 1)];
    if (zoomLabel_) {
        zoomLabel_->setText(QStringLiteral("%1%").arg(level));
    }
    if (!thumbnail_ || !hasOriginalDocument() || (exactPending_ && proxyPicture_.isNull())) {
        return;
    }
    const QSize target = thumbnail_->size().expandedTo(thumbnail_->minimumSize());
    const bool quickMask = view_ && filter_exact_preview_is_quick_mask(*view_);
    if (spec_.previewBelow && !quickMask) {
        if (!proxyPicture_.isNull()) {
            thumbnail_->setPixmap(QPixmap::fromImage(proxyPicture_).scaled(
                target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            thumbnail_->clear();
            thumbnail_->setText(QCoreApplication::translate("PicturaUi", "Preview unavailable"));
        }
        return;
    }
    if (!view_ || !view_->has_document()) {
        return;
    }
    const QRect pixels = thumbnailCrop();
    if (pixels.isEmpty()) {
        return;
    }
    QImage section;
    if (proxyShown_ && !proxyPicture_.isNull() && !proxyArea_.isEmpty()) {
        const double sx = double(proxyPicture_.width()) / proxyArea_.width();
        const double sy = double(proxyPicture_.height()) / proxyArea_.height();
        const QRectF source((pixels.x() - proxyArea_.x()) * sx, (pixels.y() - proxyArea_.y()) * sy,
                            pixels.width() * sx, pixels.height() * sy);
        section = proxyPicture_.copy(source.toAlignedRect());
    } else {
        // Only the crop is read, never the full-resolution image.
        section = view_->display_image(0, pixels.x(), pixels.y(), pixels.width(), pixels.height());
    }
    if (section.isNull()) {
        return;
    }
    thumbnail_->setPixmap(
        QPixmap::fromImage(section).scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

QRect FilterPreviewDialog::thumbnailCrop() const
{
    const QRectF document(0, 0, view_->document_width(), view_->document_height());
    if (document.isEmpty()) {
        return QRect();
    }
    // The current canvas section, not the whole image: at 100% the pane shows
    // 200 document pixels 1:1; a higher zoom shows fewer pixels larger.
    const int level = kZoomLevels[qBound(0, zoom_, kZoomCount - 1)];
    const double shown = 200.0 * 100.0 / static_cast<double>(level);
    const QPointF center = previewVisible_.isNull() ? document.center() : previewVisible_.center();
    QRectF crop(center.x() - shown / 2.0, center.y() - shown / 2.0, shown, shown);
    crop = crop.intersected(document);
    return (crop.isEmpty() ? document : crop).toRect();
}

void FilterPreviewDialog::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    // The preview pane grows with the dialog; re-render it at the new size.
    updateThumbnail();
}

void FilterPreviewDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    // Preview on open, as CS6 does. Deferred a turn so the dialog paints before
    // a slow filter runs.
    if (!shownOnce_) {
        shownOnce_ = true;
        QTimer::singleShot(0, this, [this] {
            if (isVisible()) {
                valuesChanged();
            }
        });
    }
}

bool FilterPreviewDialog::get(PictureView* view, const FilterCommandSpec& spec,
                              const FilterPreviewView& previewView, const QList<double>& initial,
                              QList<double>* out, QWidget* parent)
{
    FilterPreviewDialog dialog(view, spec, previewView, parent);
    dialog.applyInitial(initial);
    if (runDialog(dialog, parent) != QDialog::Accepted || !dialog.hasOriginalDocument()) {
        return false;
    }
    *out = dialog.values();
    return true;
}

} // namespace pictura

#include "moc_filter_preview_dialog.cpp"
