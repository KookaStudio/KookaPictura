#include "merge_to_hdr_dialog.h"

#include "localization.h"

#include "api/document_bridge.h"
#include "dialogs.h"
#include "frame.h"
#include "hdr_toning_controls.h"
#include "hdr_toning_curve_page.h"
#include "load_layers_dialog.h"
#include "panels/curve_widget.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QFutureWatcher>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPromise>
#include <QtCore/QSaveFile>
#include <QtCore/QSignalBlocker>
#include <QtCore/QThreadPool>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>
#include <QtGui/QPixmap>
#include <QtGui/QStandardItemModel>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace pictura {
namespace {

constexpr auto kPreviewName = "hdrMergePreview";
constexpr auto kCurveKind = "pictura-hdr-response";
constexpr auto kPresetKind = "pictura-hdr-preset";

QString tr(const char* text)
{
    return QCoreApplication::translate("MergeToHdrDialog", text);
}

::rust::Slice<const double> asSlice(const std::vector<double>& numbers)
{
    return {numbers.data(), numbers.size()};
}

// Draws the current preview pyramid level into the zoomed document rectangle,
// clipped to the exposed viewport, so zooming never materializes a scaled copy.
class HdrPreviewCanvas final : public QLabel {
public:
    using QLabel::QLabel;

protected:
    void paintEvent(QPaintEvent*) override
    {
        const QPixmap source = pixmap();
        if (source.isNull()) {
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(rect(), source);
    }
};

using SharedHdrBracket = std::shared_ptr<const ::rust::Box<HdrBracket>>;

struct HdrPreviewFrame {
    quint64 revision;
    int level;
    QImage pixels;
    std::array<int, 256> bins{};
};

class MergePreview final : public QDialog {
public:
    MergePreview(QWidget* parent, SharedHdrBracket bracket, const QStringList& paths,
                 const std::vector<double>& ev100, bool align, PictureView& target);
    ~MergePreview() override { previewRender_.cancel(); }
    int depth() const { return depth_->currentData().toInt(); }
    bool install(PictureView& view);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void updatePreview();
    void displayPreview();
    QSize documentSize() const;
    double fitZoom() const;
    QSize displaySize() const;
    void startPreviewRender(int level, int edge);
    void finishPreviewRender();
    void zoomTo(bool fit, double factor, const QPointF& anchor);
    void stepZoom(bool zoomIn, const QPointF& anchor);
    void syncZoomCombo();
    QWidget* makeCurvePage();
    QWidget* makeSourcesStrip();
    void updateSourceInclusion();
    void rebuild();
    void exchange(bool saving, bool curve);

    const SharedHdrBracket bracket_;
    const QStringList& paths_;
    const std::vector<double>& ev100_;
    PictureView& target_;
    std::vector<QCheckBox*> sources_;
    std::vector<uint32_t> included_;
    int preferredBase_ = -1;
    QFutureWatcher<HdrPreviewFrame> previewRender_;
    quint64 previewRevision_ = 0;
    quint64 shownRevision_ = 0;
    int requestedLevel_ = -1;
    int shownLevel_ = -1;
    bool previewRunning_ = false;
    bool histogramPending_ = false;
    bool fit_ = true;
    double zoomFactor_ = 1.0;
    QScrollArea* previewScroll_;
    std::shared_ptr<const ::rust::Box<HdrResult>> merged_;
    std::vector<double> response_;
    QLabel* image_;
    QLabel* error_;
    QPushButton* accept_;
    QPushButton* saveCurve_;
    QComboBox* depth_;
    QCheckBox* align_;
    QCheckBox* ghost_;
    QComboBox* base_;
    QDoubleSpinBox* brightness_;
    HdrToningControls* toning_;
    QCheckBox* smooth_;
    QComboBox* method_;
    QComboBox* zoom_;
    HdrToningCurvePage* curve_;
    double legacyCurve_ = 0.0;
    std::vector<double> toneValues() const;
};

MergePreview::MergePreview(QWidget* parent, SharedHdrBracket bracket, const QStringList& paths,
                           const std::vector<double>& ev100, bool align, PictureView& target)
    : QDialog(parent), bracket_(std::move(bracket)), paths_(paths), ev100_(ev100), target_(target)
{
    setObjectName(QString::fromLatin1(kPreviewName));
    setWindowTitle(tr("HDR Merge Preview"));
    setWindowState(windowState() | Qt::WindowFullScreen);
    auto* layout = new QVBoxLayout(this);
    auto* body = new QHBoxLayout;
    layout->addLayout(body, 1);
    auto* left = new QVBoxLayout;
    body->addLayout(left, 1);

    previewScroll_ = new QScrollArea(this);
    previewScroll_->setObjectName(QStringLiteral("hdrMergePreviewScroll"));
    previewScroll_->setLayoutDirection(Qt::LeftToRight);
    previewScroll_->setAlignment(Qt::AlignCenter);
    previewScroll_->setWidgetResizable(false);
    previewScroll_->viewport()->installEventFilter(this);
    previewScroll_->installEventFilter(this);
    image_ = new HdrPreviewCanvas;
    image_->setObjectName(QStringLiteral("hdrMergeImage"));
    image_->setAlignment(Qt::AlignCenter);
    image_->setAttribute(Qt::WA_TransparentForMouseEvents);
    image_->installEventFilter(this);
    previewScroll_->setWidget(image_);
    left->addWidget(previewScroll_, 1);
    zoom_ = new QComboBox(this);
    zoom_->setObjectName(QStringLiteral("hdrMergeZoom"));
    zoom_->addItem(tr("Fit"), 0);
    for (int percent : {6, 12, 25, 50, 100, 200}) {
        zoom_->addItem(tr("%1%").arg(percent), percent);
    }
    zoom_->installEventFilter(this);
    left->addWidget(zoom_, 0, Qt::AlignLeft);
    error_ = new QLabel(this);
    error_->setObjectName(QStringLiteral("hdrMergeError"));
    error_->setWordWrap(true);
    left->addWidget(error_);

    auto* right = new QWidget(this);
    right->setMinimumWidth(250);
    right->setMaximumWidth(430);
    body->addWidget(right);
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    auto* controlScroll = new QScrollArea(right);
    controlScroll->setWidgetResizable(true);
    rightLayout->addWidget(controlScroll, 1);
    auto* controls = new QWidget;
    auto* settings = new QVBoxLayout(controls);
    controlScroll->setWidget(controls);
    layout->addWidget(makeSourcesStrip());

    auto* form = new QFormLayout;
    brightness_ = new QDoubleSpinBox(this);
    brightness_->setObjectName(QStringLiteral("hdrMergeBrightness"));
    brightness_->setRange(-8.0, 8.0);
    brightness_->setSingleStep(0.25);
    brightness_->setSuffix(tr(" EV"));
    form->addRow(tr("Preview exposure"), brightness_);
    depth_ = new QComboBox(this);
    depth_->setObjectName(QStringLiteral("hdrMergeDepth"));
    depth_->addItem(tr("32 bits per channel"), 32);

    form->addRow(tr("Output depth"), depth_);
    align_ = new QCheckBox(tr("Align sources"), this);
    align_->setChecked(align);
    ghost_ = new QCheckBox(tr("Remove ghosts"), this);
    ghost_->setObjectName(QStringLiteral("hdrMergeGhost"));
    base_ = new QComboBox(this);
    base_->setObjectName(QStringLiteral("hdrMergeBase"));
    for (qsizetype i = 0; i < paths.size(); ++i) {
        base_->addItem(QCoreApplication::translate("MergeToHdrDialog", "%1 (%2 EV100)").arg(
            isolateUiData(QFileInfo(paths[i]).fileName()),
            isolateUiNumber(uiNumericLocale().toString(ev100[size_t(i)], 'f', 2))));
        base_->setItemData(int(i), paths[i], Qt::ToolTipRole);
    }
    preferredBase_ = hdr_bracket_base(asSlice(ev100));
    base_->setCurrentIndex(preferredBase_);
    form->addRow(align_);
    form->addRow(ghost_);
    form->addRow(tr("Base exposure"), base_);
    method_ = new QComboBox(this);
    method_->setObjectName(QStringLiteral("hdrMergeToneMethod"));
    method_->addItem(tr("Local Adaptation"));
    method_->addItem(tr("Exposure and Gamma"));
    form->addRow(tr("Tone method"), method_);
    smooth_ = new QCheckBox(tr("Edge smoothness"), this);
    smooth_->setObjectName(QStringLiteral("hdrMergeSmooth"));
    form->addRow(smooth_);
    settings->addLayout(form);
    auto* tabs = new QTabWidget(controls);
    tabs->setObjectName(QStringLiteral("hdrMergeTabs"));
    auto* advanced = new QWidget;
    toning_ = new HdrToningControls(controls, advanced);
    settings->addWidget(toning_);
    tabs->addTab(advanced, tr("Advanced"));
    tabs->addTab(makeCurvePage(), tr("Curve"));
    settings->addWidget(tabs);
    settings->addStretch();
    connect(&previewRender_, &QFutureWatcher<HdrPreviewFrame>::finished,
            this, &MergePreview::finishPreviewRender);
    connect(toning_, &HdrToningControls::edited, this, &MergePreview::updatePreview);
    connect(method_, &QComboBox::currentIndexChanged, this, &MergePreview::updatePreview);
    connect(zoom_, &QComboBox::currentIndexChanged, this, [this](int index) {
        const int percent = zoom_->itemData(index).toInt();
        const QSize viewport = previewScroll_->viewport()->size();
        const QPointF centre(viewport.width() / 2.0, viewport.height() / 2.0);
        if (percent == 0) {
            zoomTo(true, 1.0, centre);
        } else {
            zoomTo(false, percent / 100.0, centre);
        }
    });
    connect(smooth_, &QCheckBox::toggled, this, &MergePreview::updatePreview);

    auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, right);
    accept_ = actions->button(QDialogButtonBox::Ok);
    accept_->setObjectName(QStringLiteral("hdrMergeAccept"));
    auto* presets = new QComboBox(controls);
    presets->setObjectName(QStringLiteral("hdrMergePreset"));
    presets->addItem(tr("Preset"));
    presets->addItem(tr("Load Preset…"));
    presets->addItem(tr("Save Preset…"));
    form->insertRow(0, presets);
    connect(presets, &QComboBox::activated, this, [this, presets](int index) {
        presets->setCurrentIndex(0);
        if (index > 0) {
            exchange(index == 2, false);
        }
    });
    auto* response = new QHBoxLayout;
    auto* loadCurve = new QPushButton(tr("Load Response…"), controls);
    loadCurve->setObjectName(QStringLiteral("hdrMergeLoadCurve"));
    saveCurve_ = new QPushButton(tr("Save Response…"), controls);
    response->addWidget(loadCurve);
    response->addWidget(saveCurve_);
    settings->insertLayout(settings->count() - 1, response);
    connect(loadCurve, &QPushButton::clicked, this, [this] { exchange(false, true); });
    connect(saveCurve_, &QPushButton::clicked, this, [this] { exchange(true, true); });
    rightLayout->addWidget(actions);
    connect(actions, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(brightness_, &QDoubleSpinBox::valueChanged, this, &MergePreview::updatePreview);
    connect(align_, &QCheckBox::toggled, this, &MergePreview::rebuild);
    connect(ghost_, &QCheckBox::toggled, this, &MergePreview::rebuild);
    connect(base_, &QComboBox::currentIndexChanged, this, [this](int index) {
        preferredBase_ = index;
        rebuild();
    });
    updateSourceInclusion();
}

QWidget* MergePreview::makeSourcesStrip()
{
    auto* strip = new QScrollArea(this);
    strip->setObjectName(QStringLiteral("hdrMergeSources"));
    strip->setWidgetResizable(true);
    strip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    strip->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    strip->setFixedHeight(126);
    auto* content = new QWidget;
    auto* thumbnails = new QHBoxLayout(content);
    for (qsizetype i = 0; i < paths_.size(); ++i) {
        auto* item = new QVBoxLayout;
        auto* thumbnail = new QLabel;
        thumbnail->setAlignment(Qt::AlignCenter);
        thumbnail->setFixedSize(116, 66);
        const QImage source = hdr_bracket_thumbnail(**bracket_, uint32_t(i));
        thumbnail->setPixmap(QPixmap::fromImage(source.scaled(thumbnail->size(), Qt::KeepAspectRatio,
                                                              Qt::SmoothTransformation)));
        auto* include = new QCheckBox(tr("%1 EV100").arg(ev100_[size_t(i)], 0, 'f', 2));
        const QString name = QFileInfo(paths_[i]).fileName();
        include->setObjectName(QStringLiteral("hdrMergeSource%1").arg(i));
        include->setAccessibleName(tr("Include %1").arg(name));
        include->setToolTip(name);
        thumbnail->setToolTip(name);
        include->setChecked(true);
        sources_.push_back(include);
        item->addWidget(thumbnail);
        item->addWidget(include);
        thumbnails->addLayout(item);
        connect(include, &QCheckBox::toggled, this, [this, i](bool enabled) {
            target_.set_layer_visible(int(i) + 1, enabled);
            updateSourceInclusion();
        });
    }
    thumbnails->addStretch();
    strip->setWidget(content);
    return strip;
}

void MergePreview::updateSourceInclusion()
{
    included_.clear();
    for (size_t i = 0; i < sources_.size(); ++i) {
        if (sources_[i]->isChecked()) {
            included_.push_back(uint32_t(i));
        }
    }
    for (auto* source : sources_) {
        source->setEnabled(!source->isChecked() || included_.size() > 2);
    }
    rebuild();
}

QWidget* MergePreview::makeCurvePage()
{
    curve_ = new HdrToningCurvePage(QStringLiteral("hdrMerge"));
    curve_->curve()->setShowRamps(true);
    curve_->curve()->setToolTip(tr("Input luminance histogram. Highlights above white share the last bin."));
    connect(curve_, &HdrToningCurvePage::edited, this, &MergePreview::updatePreview);
    connect(curve_, &HdrToningCurvePage::resetClicked, this, [this] { legacyCurve_ = 0.0; });
    return curve_;
}

std::vector<double> MergePreview::toneValues() const
{
    const auto value = toning_->values();
    return {double(value.radius), value.strength, value.gamma, value.exposure,
            double(value.detail), double(value.shadow), double(value.highlight),
            double(value.vibrance), double(value.saturation),
            smooth_->isChecked() ? 1.0 : 0.0, legacyCurve_, double(method_->currentIndex())};
}

QSize MergePreview::documentSize() const
{
    return QSize(qMax(1, target_.document_width()), qMax(1, target_.document_height()));
}

double MergePreview::fitZoom() const
{
    const QSize doc = documentSize();
    const QSize room = previewScroll_->viewport()->size();
    if (doc.isEmpty() || room.isEmpty()) {
        return 1.0;
    }
    const double fit = qMin(double(room.width()) / doc.width(),
                            double(room.height()) / doc.height());
    return qBound(1e-4, fit, 1.0);
}

QSize MergePreview::displaySize() const
{
    const QSize doc = documentSize();
    if (fit_) {
        const QSize room = previewScroll_->viewport()->size();
        if (room.isEmpty()) {
            return {};
        }
        if (doc.width() <= room.width() && doc.height() <= room.height()) {
            return doc;
        }
        const QSize scaled = doc.scaled(room, Qt::KeepAspectRatio);
        return QSize(qMax(1, scaled.width()), qMax(1, scaled.height()));
    }
    return QSize(qMax(1, qRound(doc.width() * zoomFactor_)),
                 qMax(1, qRound(doc.height() * zoomFactor_)));
}

void MergePreview::startPreviewRender(int level, int edge)
{
    auto promise = std::make_shared<QPromise<HdrPreviewFrame>>();
    promise->start();
    previewRunning_ = true;
    previewRender_.setFuture(promise->future());
    // Keep the bracket's memory reservation alive with the worker's inputs.
    QThreadPool::globalInstance()->start(
        [promise, bracket = bracket_, merged = merged_, values = toneValues(), lut = curve_->samples(),
         ev = brightness_->value(), revision = previewRevision_, level, edge] {
            if (!promise->isCanceled()) {
                HdrPreviewFrame frame{revision, level, {}};
                frame.pixels = hdr_result_preview(**bracket, **merged, asSlice(values), asSlice(lut),
                                                  ev, edge, {frame.bins.data(), frame.bins.size()})
                                   .convertToFormat(QImage::Format_ARGB32_Premultiplied);
                promise->addResult(std::move(frame));
            }
            promise->finish();
        });
}

void MergePreview::finishPreviewRender()
{
    auto future = previewRender_.future();
    if (future.resultCount() > 0) {
        auto frame = future.takeResult();
        if (frame.revision == previewRevision_ && frame.level == requestedLevel_) {
            shownRevision_ = frame.revision;
            shownLevel_ = frame.level;
            image_->setPixmap(QPixmap::fromImage(std::move(frame.pixels), Qt::NoOpaqueDetection));
            if (histogramPending_) {
                curve_->curve()->setBins(frame.bins);
                histogramPending_ = false;
            }
        }
    }
    previewRunning_ = false;
    displayPreview();
}

void MergePreview::syncZoomCombo()
{
    const QSignalBlocker block(zoom_);
    const int index = fit_ ? zoom_->findData(0)
                           : zoom_->findData(qRound(zoomFactor_ * 100.0));
    if (index >= 0) {
        zoom_->setCurrentIndex(index);
    }
}

void MergePreview::zoomTo(bool fit, double factor, const QPointF& anchor)
{
    const QSize doc = documentSize();
    QPointF docPoint(doc.width() / 2.0, doc.height() / 2.0);
    if (requestedLevel_ >= 0 && image_->width() > 0 && image_->height() > 0) {
        const QPoint origin = image_->mapTo(previewScroll_->viewport(), QPoint(0, 0));
        docPoint = QPointF((anchor.x() - origin.x()) * doc.width() / image_->width(),
                           (anchor.y() - origin.y()) * doc.height() / image_->height());
    }
    fit_ = fit;
    zoomFactor_ = factor;
    displayPreview();
    syncZoomCombo();
    if (requestedLevel_ < 0 || image_->width() <= 0 || image_->height() <= 0) {
        return;
    }
    const QPoint origin = image_->mapTo(previewScroll_->viewport(), QPoint(0, 0));
    const qreal driftX = origin.x() + docPoint.x() * image_->width() / doc.width() - anchor.x();
    const qreal driftY = origin.y() + docPoint.y() * image_->height() / doc.height() - anchor.y();
    if (auto* bar = previewScroll_->horizontalScrollBar()) {
        bar->setValue(bar->value() + qRound(driftX));
    }
    if (auto* bar = previewScroll_->verticalScrollBar()) {
        bar->setValue(bar->value() + qRound(driftY));
    }
}

void MergePreview::stepZoom(bool zoomIn, const QPointF& anchor)
{
    const double current = fit_ ? fitZoom() : zoomFactor_;
    static constexpr int kZoomPercents[] = {6, 12, 25, 50, 100, 200};
    if (zoomIn) {
        for (int percent : kZoomPercents) {
            const double next = percent / 100.0;
            if (next > current + 1e-6) {
                zoomTo(false, next, anchor);
                return;
            }
        }
        return;
    }
    int next = -1;
    for (int percent : kZoomPercents) {
        if (percent / 100.0 < current - 1e-6) {
            next = percent;
        }
    }
    if (next > 0) {
        zoomTo(false, next / 100.0, anchor);
    }
}

bool MergePreview::eventFilter(QObject* object, QEvent* event)
{
    if (object == previewScroll_ || object == previewScroll_->viewport() || object == image_) {
        if (event->type() == QEvent::Wheel) {
            auto* wheel = static_cast<QWheelEvent*>(event);
            int delta = wheel->angleDelta().y();
            if (delta == 0) {
                delta = wheel->pixelDelta().y();
            }
            if (delta != 0) {
                QPointF anchor = wheel->position();
                if (object != previewScroll_->viewport()) {
                    if (auto* source = qobject_cast<QWidget*>(object)) {
                        anchor = source->mapTo(previewScroll_->viewport(), anchor.toPoint());
                    }
                }
                stepZoom(delta > 0, anchor);
                return true;
            }
        }
    }
    if (object == zoom_ && event->type() == QEvent::Wheel && !zoom_->hasFocus()) {
        return true;
    }
    if (object == previewScroll_->viewport() && event->type() == QEvent::Resize) {
        QTimer::singleShot(0, this, &MergePreview::displayPreview);
    }
    return QDialog::eventFilter(object, event);
}

void MergePreview::displayPreview()
{
    if (!merged_ || !hdr_result_error(**merged_).isEmpty()) {
        return;
    }
    const QSize logical = displaySize();
    if (logical.isEmpty()) {
        return;
    }
    if (image_->size() != logical) {
        image_->setFixedSize(logical);
    }
    const QSize doc = documentSize();
    const int docLong = qMax(doc.width(), doc.height());
    const qreal dpr = qMax<qreal>(1.0, devicePixelRatioF());
    const int displayedLong = qMax(logical.width(), logical.height());
    const int needed = qMin(docLong, qMax(1, qRound(displayedLong * dpr)));
    int level = 0;
    int edge = docLong;
    while (level < 30 && (edge >> 1) >= needed) {
        edge >>= 1;
        ++level;
    }
    requestedLevel_ = level;
    if (!previewRunning_ && (shownRevision_ != previewRevision_ || shownLevel_ != level)) {
        startPreviewRender(level, edge);
    }
}

void MergePreview::updatePreview()
{
    ++previewRevision_;
    if (!merged_ || !hdr_result_error(**merged_).isEmpty()) {
        requestedLevel_ = -1;
        histogramPending_ = false;
        curve_->curve()->setBins(std::array<int, 256>{});
        image_->clear();
        return;
    }
    histogramPending_ = true;
    displayPreview();
}

void MergePreview::rebuild()
{
    std::vector<double> exposures;
    exposures.reserve(included_.size());
    for (uint32_t index : included_) {
        exposures.push_back(ev100_[index]);
    }
    const int median = hdr_bracket_base(asSlice(exposures));
    const auto available = [this](int index) {
        return index >= 0 && std::find(included_.begin(), included_.end(), uint32_t(index))
                                     != included_.end();
    };
    const int selection = available(preferredBase_) ? preferredBase_
        : median >= 0 ? int(included_[size_t(median)]) : -1;
    {
        const QSignalBlocker block(base_);
        base_->setCurrentIndex(selection);
        base_->setEnabled(ghost_->isChecked());
        auto* model = qobject_cast<QStandardItemModel*>(base_->model());
        for (int index = 0; index < base_->count(); ++index) {
            model->item(index)->setEnabled(available(index));
            base_->setItemData(index, ghost_->isChecked() && index == selection
                ? QVariant(QColor(Qt::darkGreen)) : QVariant(), Qt::ForegroundRole);
        }
    }
    const int base = ghost_->isChecked() ? selection : -1;
    merged_.reset();
    merged_ = std::make_shared<const ::rust::Box<HdrResult>>(
        hdr_bracket_merge(**bracket_, asSlice(ev100_), {included_.data(), included_.size()},
                          align_->isChecked(), base, asSlice(response_)));
    const QString error = hdr_result_error(**merged_);
    error_->setText(error);
    accept_->setEnabled(error.isEmpty());
    saveCurve_->setEnabled(error.isEmpty());
    updatePreview();
}

bool MergePreview::install(PictureView& view)
{
    if (!accept_->isEnabled() || !merged_) { return false; }
    previewRender_.cancel();
    const auto values = toneValues();
    const auto lut = curve_->samples();
    auto toned = hdr_result_tone(**bracket_, **merged_, asSlice(values), asSlice(lut));
    return hdr_result_install(view, **bracket_, std::move(toned));
}

void MergePreview::exchange(bool saving, bool curve)
{
    const QString kind = QString::fromLatin1(curve ? kCurveKind : kPresetKind);
    const QString label = curve ? tr("HDR Response Curve") : tr("HDR Merge Preset");
    const QString suffix = curve ? QStringLiteral("phdr-curve") : QStringLiteral("phdr-preset");
    const QStringList filters{tr("%1 (*.%2)").arg(label, suffix)};
    if (saving) {
        QString path = getSaveFileName(this, label, {}, filters, nullptr);
        if (!path.isEmpty() && QFileInfo(path).suffix().isEmpty()) {
            path += QLatin1Char('.') + suffix;
        }
        if (path.isEmpty()) {
            return;
        }
        for (const QString& input : paths_) {
            if (QFileInfo(path).canonicalFilePath() == QFileInfo(input).canonicalFilePath()) {
                QMessageBox::warning(this, label, tr("Choose a new file to protect the exposure."));
                return;
            }
        }
        QJsonObject data{{QStringLiteral("kind"), kind}, {QStringLiteral("version"), 1}};
        if (curve) {
            QJsonArray exponents;
            for (double exponent : hdr_result_curve(**merged_)) {
                exponents.append(exponent);
            }
            data.insert(QStringLiteral("exponents"), exponents);
        } else {
            data.insert(QStringLiteral("align"), align_->isChecked());
            data.insert(QStringLiteral("ghosts"), ghost_->isChecked());
            data.insert(QStringLiteral("depth"), depth());
            data.insert(QStringLiteral("previewEv"), brightness_->value());
            QJsonArray tone;
            for (double value : toneValues()) { tone.append(value); }
            data.insert(QStringLiteral("tone"), tone);
            QJsonArray points;
            for (const QPointF point : curve_->points()) {
                points.append(QJsonArray{point.x(), point.y()});
            }
            data.insert(QStringLiteral("tonePoints"), points);
            QJsonArray corners;
            for (const bool corner : curve_->corners()) {
                corners.append(corner);
            }
            data.insert(QStringLiteral("toneCorners"), corners);
            // Older builds read only the whole-curve flag and refuse a preset
            // without it; a curve with any corner opens there as all corners.
            const auto flags = curve_->corners();
            data.insert(QStringLiteral("toneCorner"), std::any_of(flags.begin(), flags.end(), [](bool c) { return c; }));
        }
        QSaveFile file(path);
        const QByteArray encoded = QJsonDocument(data).toJson();
        if (!file.open(QIODevice::WriteOnly) || file.write(encoded) != encoded.size() || !file.commit()) {
            QMessageBox::warning(this, label, tr("Could not save the settings."));
        }
        return;
    }
    const QString path = getOpenFileName(this, label, {}, filters);
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    constexpr qint64 maxSettingsBytes = 8192;
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.read(maxSettingsBytes + 1) : QByteArray{};
    const QJsonObject data = bytes.size() <= maxSettingsBytes
        ? QJsonDocument::fromJson(bytes).object() : QJsonObject{};
    const auto reject = [&] { QMessageBox::warning(this, label, tr("Invalid or unsupported settings file.")); };
    if (data.value(QStringLiteral("kind")).toString() != kind
        || data.value(QStringLiteral("version")).toDouble() != 1.0) {
        reject();
        return;
    }
    if (curve) {
        const auto exponents = data.value(QStringLiteral("exponents")).toArray();
        if (exponents.size() != 3) {
            reject();
            return;
        }
        std::vector<double> next;
        for (const QJsonValue value : exponents) {
            const double exponent = value.toDouble();
            if (!(exponent >= 0.5 && exponent <= 2.0)) {
                reject();
                return;
            }
            next.push_back(exponent);
        }
        response_ = std::move(next);
        rebuild();
    } else {
        const auto alignment = data.value(QStringLiteral("align"));
        const auto ghosts = data.value(QStringLiteral("ghosts"));
        const auto brightness = data.value(QStringLiteral("previewEv"));
        const int index = depth_->findData(data.value(QStringLiteral("depth")).toInt(-1));
        const double ev = brightness.toDouble();
        if (index < 0 || !alignment.isBool() || !ghosts.isBool()
            || !brightness.isDouble() || ev < -8.0 || ev > 8.0) {
            reject();
            return;
        }
        QVector<QPointF> points{QPointF(0, 0), QPointF(1, 1)};
        QVector<bool> corners;
        if (data.contains(QStringLiteral("tonePoints"))) {
            const auto saved = data.value(QStringLiteral("tonePoints")).toArray();
            // Older presets carry one whole-curve `toneCorner`; it is the
            // same curve as every interior point being a corner.
            const auto savedCorner = data.value(QStringLiteral("toneCorner"));
            const auto savedCorners = data.value(QStringLiteral("toneCorners")).toArray();
            const bool perPoint = data.contains(QStringLiteral("toneCorners"));
            if (saved.size() < 2 || saved.size() > CurveWidget::kMaxPoints
                || (perPoint ? savedCorners.size() != saved.size() : !savedCorner.isBool())
                || std::any_of(savedCorners.begin(), savedCorners.end(),
                               [](const QJsonValue& v) { return !v.isBool(); })) {
                reject();
                return;
            }
            for (qsizetype i = 0; i < saved.size(); ++i) {
                corners.append(perPoint ? savedCorners.at(i).toBool() : savedCorner.toBool());
            }
            points.clear();
            for (const QJsonValue entry : saved) {
                const auto pair = entry.toArray();
                if (pair.size() != 2 || !pair.at(0).isDouble() || !pair.at(1).isDouble()) {
                    reject();
                    return;
                }
                const QPointF point(pair.at(0).toDouble(), pair.at(1).toDouble());
                if (point.x() < 0.0 || point.x() > 1.0 || point.y() < 0.0 || point.y() > 1.0
                    || (!points.isEmpty() && point.x() <= points.constLast().x())) {
                    reject();
                    return;
                }
                points.append(point);
            }
            if (points.constFirst().x() != 0.0 || points.constLast().x() != 1.0) {
                reject();
                return;
            }
        }
        const auto tone = data.value(QStringLiteral("tone")).toArray();
        if (data.contains(QStringLiteral("tone")) && tone.size() != 12) {
            reject();
            return;
        }
        const QSignalBlocker blockAlign(align_);
        const QSignalBlocker blockGhost(ghost_);
        const QSignalBlocker blockBrightness(brightness_);
        align_->setChecked(alignment.toBool());
        ghost_->setChecked(ghosts.toBool());
        brightness_->setValue(ev);
        depth_->setCurrentIndex(index);
        const QSignalBlocker blockSmooth(smooth_);
        const QSignalBlocker blockMethod(method_);
        legacyCurve_ = 0.0;
        if (tone.size() == 12) {
            HdrToningControls::Values values;
            values.radius = tone[0].toInt();
            values.strength = tone[1].toDouble();
            values.gamma = tone[2].toDouble();
            values.exposure = tone[3].toDouble();
            values.detail = tone[4].toInt();
            values.shadow = tone[5].toInt();
            values.highlight = tone[6].toInt();
            values.vibrance = tone[7].toInt();
            values.saturation = tone[8].toInt();
            toning_->setValues(values);
            smooth_->setChecked(tone[9].toDouble() > 0.5);
            legacyCurve_ = std::clamp(tone[10].toDouble(), -1.0, 1.0);
            method_->setCurrentIndex(std::clamp(tone[11].toInt(), 0, method_->count() - 1));
        }
        curve_->setCurve(points, corners);
        rebuild();
    }
}

} // namespace

void showMergeToHdrDialog(PicturaMainWindow& frame, const QStringList& selected)
{
    QStringList open;
    for (int index = 0; index < frame.documentCount(); ++index) {
        const QString path = frame.documentPath(index);
        if (!path.isEmpty() && !frame.isDocumentDirty(index) && isHdrBracketFile(path)) {
            open.append(path);
        }
    }
    LoadLayersDialog picker(open, documentDirectory(frame.activeFilePath()), &frame,
                            LoadLayersDialog::Purpose::HdrBracket);
    picker.addFiles(selected);
    if (picker.exec() != QDialog::Accepted) {
        return;
    }
    const QStringList paths = picker.paths();
    const auto bracket = std::make_shared<const ::rust::Box<HdrBracket>>(hdr_bracket_open(paths));
    if (const QString error = hdr_bracket_error(**bracket); !error.isEmpty()) {
        QMessageBox::warning(&frame, tr("Merge To HDR Pro"), error);
        return;
    }
    const auto estimated = hdr_bracket_exposures(**bracket);
    const std::vector<double> ev(estimated.begin(), estimated.end());
    auto result = std::make_unique<PictureView>(&frame);
    if (!hdr_bracket_install_stack(*result, **bracket, paths)) {
        QMessageBox::warning(&frame, tr("Merge To HDR Pro"), tr("Could not create the HDR document."));
        return;
    }
    const int previous = frame.activeDocumentIndex();
    auto* target = result.release();
    const int index = frame.addDocument(target, QString());
    bool accepted;
    bool installed;
    {
        MergePreview preview(&frame, bracket, paths, ev, picker.alignImages(), *target);
        accepted = preview.exec() == QDialog::Accepted;
        installed = accepted && preview.install(*target);
    }
    if (!installed) {
        frame.closeDocument(index, false);
        if (previous >= 0) {
            frame.setActiveDocumentIndex(previous);
        }
        if (accepted) {
            QMessageBox::warning(&frame, tr("Merge To HDR Pro"), tr("Could not apply the HDR merge."));
        }
        return;
    }
    frame.refresh();
}

} // namespace pictura
