#include "adjustment_dialog.h"
#include "frame.h"
#include "panels/curves_controls.h"

#include "adjustment_presets.h"

#include <QtCore/QDebug>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QStatusBar>

#include "api/document_api.h"
#include "api/document_bridge.h"
#include "busy_job.h"
#include "dialogs.h"
#include "document_window.h"
#include "image_view.h"
#include "tools.h"

#include "panels/adjustment_controls.h"
#include "panels/color_swatch_widget.h"

#include "api/filters_bridge.h"

#include "curves_dialog.h"
#include "exposure_dialog.h"
#include "hue_saturation_dialog.h"
#include "levels_dialog.h"
#include "slider_dialog.h"
#include "black_white_dialog.h"
#include "channel_mixer_dialog.h"
#include "color_balance_dialog.h"
#include "gradient_map_dialog.h"
#include "photo_filter_dialog.h"
#include "panels/ramp_slider.h"

#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <memory>

namespace pictura {

namespace {

::rust::Slice<const std::uint8_t> slice(const QByteArray& bytes)
{
    return {reinterpret_cast<const std::uint8_t*>(bytes.constData()), std::size_t(bytes.size())};
}

QByteArray bytes(const ::rust::Vec<std::uint8_t>& v)
{
    return QByteArray(reinterpret_cast<const char*>(v.data()), qsizetype(v.size()));
}

} // namespace

bool AdjustmentDialog::hasOriginalDocument() const
{
    return view_ && view_->has_document() && view_->document_generation() == documentGeneration_;
}

bool AdjustmentDialog::hasActiveOrigin() const
{
    if (!hasOriginalDocument()) {
        return false;
    }
    auto* frame = parentWidget() ? qobject_cast<PicturaMainWindow*>(parentWidget()->window()) : nullptr;
    return !frame || frame->activeView() == view_;
}

PictureView* AdjustmentDialog::pictureView() const
{
    return hasActiveOrigin() ? view_.data() : nullptr;
}

AdjustmentDialog::AdjustmentDialog(PictureView* view, const QByteArray& block,
                                   const QRect& visible, QWidget* parent)
    : QDialog(parent)
    , view_(view)
    , documentGeneration_(view ? view->document_generation() : 0)
    , block_(block)
    , visible_(visible)
{
    cmyk_ = view_ && image_mode(*view_) == QLatin1String("cmyk");
    setObjectName(QStringLiteral("adjustmentDialog"));
    setUpPreviewTimers();
    // The same frame as the hand-laid-out pages: controls with Preview under
    // them on the left, OK / Cancel down the right.
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(16);
    auto* left = new QVBoxLayout;
    controls_ = new AdjustmentControls(this);
    controls_->setCurveSource(
        [this](int channel) { return QString(image_adjustment_curve(slice(block_), channel)); });
    if (block_.startsWith("shd2")) {
        advancedControls_ = new AdjustmentControls(this);
    }
    reloadFromBlock();
    if (view_) {
        controls_->refreshThresholdHistogram(*view_);
    }
    title_ = controls_->title();
    setWindowTitle(title_);
    addPresetRow(left);
    left->addWidget(controls_);
    if (advancedControls_) {
        auto* disclosure = new QCheckBox(tr("Show More Options"), this);
        disclosure->setObjectName(QStringLiteral("shadowHighlightMoreOptions"));
        left->addWidget(disclosure);
        left->addWidget(advancedControls_);
        advancedControls_->hide();
        connect(disclosure, &QCheckBox::toggled, this, [this](bool expanded) {
            advancedControls_->setVisible(expanded);
            adjustSize();
        });
    }
    left->addStretch(1);
    left->addWidget(previewCheck(), 0, Qt::AlignRight);
    outer->addLayout(left, 1);
    QVBoxLayout* buttons = buttonColumn();
    buttons->addStretch(1);
    outer->addLayout(buttons);
    setMinimumWidth(420);

    const auto editControl = [this](const QString& key, double value) {
        edited(bytes(image_adjustment_set(slice(block_), key, value, cmyk_)));
    };
    connect(controls_, &AdjustmentControls::valueChanged, this, editControl);
    if (advancedControls_) {
        connect(advancedControls_, &AdjustmentControls::valueChanged, this, editControl);
    }
    connect(controls_, &AdjustmentControls::curveChanged, this,
            [this](int channel, const QString& points) {
                edited(bytes(image_adjustment_set_curve(slice(block_), channel, points)));
            });
    preview();
}

AdjustmentDialog::AdjustmentDialog(PictureView* view, const QByteArray& block,
                                   const QRect& visible, const QString& title, QWidget* parent)
    : QDialog(parent)
    , view_(view)
    , documentGeneration_(view ? view->document_generation() : 0)
    , block_(block)
    , visible_(visible)
    , title_(title)
{
    cmyk_ = view_ && image_mode(*view_) == QLatin1String("cmyk");
    setObjectName(QStringLiteral("adjustmentDialog"));
    setWindowTitle(title_);
    setUpPreviewTimers();
    if (adjustmentPresetKind(block_) == QLatin1String("vibrance")) {
        if (view_) {
            vibranceAutoAmount_ = image_adjustment_vibrance_auto(*view_);
        }
    } else {
        takeHistograms();
    }
    // Show the opening block at once, as the generic page does: Black & White
    // and Photo Filter are not the identity at their defaults.
    preview();
}

void AdjustmentDialog::takeHistograms()
{
    if (!view_) {
        return;
    }
    // The largest view-pyramid level at most 1024 px a side: enough samples
    // for a 256-bin shape, cheap on a large document.
    QImage image;
    const QVector<document_api::CanvasSize> levels = document_api::pyramidSizes(*view_);
    for (int level = 0; level < levels.size(); ++level) {
        const document_api::CanvasSize& size = levels.at(level);
        if (size.width <= 1024 && size.height <= 1024) {
            image = view_->display_image(level, 0, 0, size.width, size.height);
            break;
        }
    }
    image = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) == 0) {
                continue;
            }
            const QRgb pixel = qUnpremultiply(line[x]);
            ++histograms_[0][qGray(pixel)];
            ++histograms_[1][qRed(pixel)];
            ++histograms_[2][qGreen(pixel)];
            ++histograms_[3][qBlue(pixel)];
        }
    }
}

const std::array<int, 256>& AdjustmentDialog::histogram(int channel) const
{
    return histograms_[std::clamp(channel, 0, 3)];
}

bool AdjustmentDialog::autoEndpoints(int channel, int& lo, int& hi) const
{
    return curveAutoEndpoints(histogram(channel), lo, hi);
}

void AdjustmentDialog::applyAuto() {}

QStringList AdjustmentDialog::page() const
{
    return image_adjustment_page(slice(block_), cmyk_);
}

AdjustmentDialog::ParamSpec AdjustmentDialog::paramSpec(const QStringList& page,
                                                        const QString& key)
{
    // slider \t key \t label \t group \t value \t default \t min \t max \t decimals
    for (const QString& row : page) {
        const QStringList cells = row.split(QLatin1Char('\t'));
        if (cells.size() > 8 && cells[0] == QLatin1String("slider") && cells[1] == key) {
            return {cells[6].toDouble(), cells[7].toDouble(), cells[5].toDouble(),
                    cells[8].toInt(), true};
        }
    }
    qWarning("adjustment page has no slider %s", qPrintable(key));
    return {};
}

double AdjustmentDialog::param(const QString& key, double fallback) const
{
    for (const QString& row : page()) {
        const QStringList cells = row.split(QLatin1Char('\t'));
        if (cells.size() > 4 && cells[1] == key) {
            return cells[4].toDouble();
        }
    }
    return fallback;
}

bool AdjustmentDialog::setParam(const QString& key, double value)
{
    return setParams({{key, value}});
}

bool AdjustmentDialog::setParams(const QList<QPair<QString, double>>& edits)
{
    return setParams(block_, edits);
}

bool AdjustmentDialog::setParams(QByteArray next, const QList<QPair<QString, double>>& edits)
{
    for (const auto& [key, value] : edits) {
        next = bytes(image_adjustment_set(slice(next), key, value, cmyk_));
        if (next.isEmpty()) {
            return false;
        }
    }
    edited(next);
    return true;
}

QString AdjustmentDialog::curve(int channel) const
{
    return QString(image_adjustment_curve(slice(block_), channel));
}

bool AdjustmentDialog::setCurve(int channel, const QString& points)
{
    const QByteArray next = bytes(image_adjustment_set_curve(slice(block_), channel, points));
    if (next.isEmpty()) {
        return false;
    }
    edited(next);
    return true;
}

bool AdjustmentDialog::setBlock(const QByteArray& next)
{
    if (next.isEmpty()) {
        return false;
    }
    edited(next);
    reloadFromBlock();
    return true;
}

void AdjustmentDialog::reloadFromBlock()
{
    if (!controls_) {
        return;
    }
    const QStringList rows = page();
    if (!advancedControls_) {
        controls_->setPage(rows);
        return;
    }
    const bool gray = view_ && image_mode(*view_) == QLatin1String("grayscale");
    QStringList basic;
    QStringList advanced;
    for (const QString& row : rows) {
        const QString key = row.section(QLatin1Char('\t'), 1, 1);
        if (!row.startsWith(QLatin1String("slider\t")) || key == QLatin1String("shadowAmount")
            || key == QLatin1String("highlightAmount")) {
            basic.append(row);
        } else if (key != (gray ? QLatin1String("colorCorrection") : QLatin1String("brightness"))) {
            advanced.append(row);
        }
    }
    controls_->setPage(basic);
    advancedControls_->setPage(advanced);
}

PresetCombo* AdjustmentDialog::addPresetRow(QVBoxLayout* layout)
{
    const QString kind = adjustmentPresetKind(block_);
    if (!adjustmentPresetSupportsMenu(kind)) {
        return nullptr;
    }
    auto* combo = new PresetCombo(this);
    combo->setObjectName(QStringLiteral("adjustmentPreset"));
    combo->setBlock(kind, block_);
    layout->addWidget(combo);
    connect(combo, &PresetCombo::presetChosen, this,
            [this](const QByteArray& next) { setBlock(next); });
    preset_ = combo;
    return combo;
}

QCheckBox* AdjustmentDialog::previewCheck()
{
    if (!preview_) {
        preview_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Preview"), this);
        preview_->setObjectName(QStringLiteral("adjustmentPreview"));
        preview_->setChecked(true);
        connect(preview_, &QCheckBox::toggled, this, [this](bool on) {
            if (on) {
                schedulePreview();
            } else {
                cancelPreview();
            }
        });
    }
    return preview_;
}

QVBoxLayout* AdjustmentDialog::buttonColumn(const QStringList& extra)
{
    auto* column = new QVBoxLayout;
    column->setSpacing(6);
    const auto add = [this, column](const QString& text) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(QStringLiteral("adjustmentButton")
                         + QString(text).remove(QLatin1Char('.')).remove(QChar(0x2026)));
        b->setMinimumWidth(84);
        b->setAutoDefault(false);
        column->addWidget(b);
        return b;
    };
    QPushButton* ok = add(QStringLiteral("OK"));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(add(QStringLiteral("Cancel")), &QPushButton::clicked, this, &QDialog::reject);
    for (const QString& text : extra) {
        QPushButton* b = add(text);
        if (text == QLatin1String("Auto")) {
            connect(b, &QPushButton::clicked, this, [this] { applyAuto(); });
        }
    }
    return column;
}

QSpinBox* AdjustmentDialog::addStackedRow(QGridLayout* grid, int row, const QString& label,
                                          const QString& key, int indent,
                                          const QList<QColor>& ramp, const QString& suffix)
{
    const ParamSpec range = spec(paramKey(key));
    const int min = qRound(range.min);
    const int max = qRound(range.max);
    auto* text = new QLabel(label, this);
    text->setIndent(indent);
    auto* spin = new QSpinBox(this);
    spin->setObjectName(key);
    spin->setRange(min, max);
    spin->setFixedWidth(kFieldWidth);
    spin->setSuffix(suffix);
    spin->setValue(qRound(param(paramKey(key))));
    auto* slider = new RampSlider(this);
    slider->setRamp(ramp);
    slider->setObjectName(key + QStringLiteral("Slider"));
    slider->setRange(min, max);
    slider->setValue(spin->value());
    grid->addWidget(text, row, 0);
    grid->addWidget(spin, row, 2);
    grid->addWidget(slider, row + 1, 0, 1, 3);
    connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
    connect(spin, &QSpinBox::valueChanged, slider, &QSlider::setValue);
    connect(spin, &QSpinBox::valueChanged, this,
            [this, key](int value) { setParam(paramKey(key), value); });
    return spin;
}

QSpinBox* AdjustmentDialog::addRampRow(QVBoxLayout* layout, const QString& label,
                                       const QString& key, const QList<QColor>& ramp,
                                       const QString& suffix)
{
    const ParamSpec range = spec(paramKey(key));
    const int min = qRound(range.min);
    const int max = qRound(range.max);
    auto* head = new QHBoxLayout;
    head->addWidget(new QLabel(label, this));
    head->addStretch(1);
    auto* spin = new QSpinBox(this);
    spin->setObjectName(key);
    spin->setRange(min, max);
    spin->setSuffix(suffix);
    spin->setFixedWidth(kFieldWidth);
    spin->setValue(qRound(param(paramKey(key))));
    head->addWidget(spin);
    layout->addLayout(head);
    auto* slider = new RampSlider(this);
    slider->setObjectName(key + QStringLiteral("Slider"));
    slider->setRange(min, max);
    slider->setValue(spin->value());
    slider->setRamp(ramp);
    layout->addWidget(slider);
    connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
    connect(spin, &QSpinBox::valueChanged, slider, &QSlider::setValue);
    connect(spin, &QSpinBox::valueChanged, this,
            [this, key](int value) { setParam(paramKey(key), value); });
    return spin;
}

ColorSwatchWidget* AdjustmentDialog::swatch(const QString& name)
{
    auto* button = new ColorSwatchWidget(this);
    button->setObjectName(name);
    button->setFixedSize(40, 24);
    return button;
}

void AdjustmentDialog::paintSwatch(ColorSwatchWidget* button, const QColor& color)
{
    button->setColor(color);
}

QHBoxLayout* AdjustmentDialog::bottomButtons(const QStringList& extra)
{
    auto* row = new QHBoxLayout;
    row->addStretch(1);
    for (const QString& text : extra) {
        auto* b = new QPushButton(text, this);
        b->setObjectName(QStringLiteral("adjustmentButton")
                         + QString(text).remove(QLatin1Char('.')).remove(QChar(0x2026)));
        b->setMinimumWidth(84);
        b->setAutoDefault(false);
        if (text == QLatin1String("Auto")) {
            connect(b, &QPushButton::clicked, this, [this] { applyAuto(); });
        }
        row->addWidget(b);
    }
    auto* cancel = new QPushButton(QCoreApplication::translate("PicturaUi", "Cancel"), this);
    auto* ok = new QPushButton(QCoreApplication::translate("PicturaUi", "OK"), this);
    for (QPushButton* b : {cancel, ok}) {
        b->setObjectName(QStringLiteral("adjustmentButton") + b->text());
        b->setMinimumWidth(84);
        b->setAutoDefault(false);
        row->addWidget(b);
    }
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    return row;
}

QPushButton* AdjustmentDialog::button(const QString& text) const
{
    for (QPushButton* b : findChildren<QPushButton*>()) {
        if (b->text() == text) {
            return b;
        }
    }
    return nullptr;
}

AdjustmentDialog::~AdjustmentDialog()
{
    cancelPreview();
}

void AdjustmentDialog::edited(const QByteArray& next)
{
    // A refused edit (Levels' input black past its white) keeps the last
    // good block; reload the controls to match it.
    if (next.isEmpty()) {
        reloadFromBlock();
        return;
    }
    block_ = next;
    if (preset_) {
        preset_->setBlock(adjustmentPresetKind(block_), block_);
    }
    schedulePreview();
}

void AdjustmentDialog::schedulePreview()
{
    if (!previewSuspended_ && previewTimer_ && (!preview_ || preview_->isChecked())) {
        previewTimer_->start();
    }
}

void AdjustmentDialog::setPreviewSuspended(bool suspended)
{
    if (previewSuspended_ == suspended) {
        return;
    }
    previewSuspended_ = suspended;
    if (suspended) {
        cancelPreview();
    } else {
        schedulePreview();
    }
}

void AdjustmentDialog::preview()
{
    if (!hasActiveOrigin()) {
        return;
    }
    if (image_adjust_preview_start(*view_, slice(block_))) {
        previewing_ = true;
        previewPollTimer_->start();
        return;
    }
    // A layer-mask target keeps the mask-sized synchronous path.
    previewing_ = image_adjust_preview(*view_, slice(block_), visible_.x(), visible_.y(),
                                       visible_.width(), visible_.height())
        || previewing_;
}

void AdjustmentDialog::pollPreview()
{
    if (!hasActiveOrigin()) {
        previewPollTimer_->stop();
        return;
    }
    if (image_adjust_preview_poll(*view_)) {
        previewing_ = true;
    }
    if (!image_adjust_preview_busy(*view_)) {
        previewPollTimer_->stop();
    }
}

void AdjustmentDialog::cancelPreview()
{
    if (previewTimer_) {
        previewTimer_->stop();
    }
    if (previewPollTimer_) {
        previewPollTimer_->stop();
    }
    if (hasOriginalDocument()) {
        image_adjust_preview_cancel(*view_);
    }
    previewing_ = false;
}

void AdjustmentDialog::setUpPreviewTimers()
{
    previewTimer_ = new QTimer(this);
    previewTimer_->setSingleShot(true);
    previewTimer_->setInterval(0);
    connect(previewTimer_, &QTimer::timeout, this, &AdjustmentDialog::preview);
    previewPollTimer_ = new QTimer(this);
    previewPollTimer_->setInterval(16);
    connect(previewPollTimer_, &QTimer::timeout, this, &AdjustmentDialog::pollPreview);
}

QColor AdjustmentDialog::originalColorAt(const QPoint& pos)
{
    if (!hasActiveOrigin() || pos.x() < 0 || pos.y() < 0 || pos.x() >= view_->document_width()
        || pos.y() >= view_->document_height()) {
        return {};
    }
    // ponytail: lifts and re-applies the whole preview for one pixel; a click
    // costs two section refreshes.
    const bool previewed = previewing_;
    cancelPreview();
    const QColor color = QColor::fromRgb(view_->sample_argb(pos.x(), pos.y()));
    if (previewed && previewTimer_) {
        previewTimer_->start();
    }
    return color;
}

void AdjustmentDialog::setPreviewArea(const QRect& visible)
{
    if (visible == visible_) {
        return;
    }
    visible_ = visible;
    schedulePreview();
}

void AdjustmentDialog::accept()
{
    // The commit re-applies to the whole layer from the pre-preview pixels.
    const bool mayApply = hasActiveOrigin();
    cancelPreview();
    if (!mayApply) {
        QDialog::reject();
        return;
    }
    if (runBusyJob(this, title_,
                           tr("Applying %1…").arg(title_),
                           [this] { return hasOriginalDocument() && image_adjust_apply_start(*view_, slice(block_), title_); },
                           [this] { return hasOriginalDocument() && filter_commit_running(*view_); },
                           [this] { return hasOriginalDocument() && filter_commit_finish(*view_); })) {
        previewing_ = false;
        QDialog::accept();
        return;
    }
    if (hasOriginalDocument()) {
        const auto status = OperationStatus(filter_commit_status(*view_));
        if (status != OperationStatus::Cancelled) {
            const QString reason = filter_last_error(*view_);
            const QString message = status == OperationStatus::Panic
                ? tr("Could not apply %1. The operation stopped unexpectedly.").arg(title_)
                : reason.isEmpty()
                    ? tr("Could not apply %1.").arg(title_)
                    : tr("Could not apply %1: %2").arg(title_, reason);
            if (auto* parent = parentWidget()) {
                if (auto* window = qobject_cast<QMainWindow*>(parent->window())) {
                    window->statusBar()->showMessage(message, 6000);
                }
            }
        }
    }
    QDialog::reject();
}

void AdjustmentDialog::reject()
{
    cancelPreview();
    QDialog::reject();
}

QWidget* AdjustmentDialog::controlForTest(const QString& key) const
{
    if (key == QLatin1String("preset") && preset_) {
        return preset_;
    }
    if (controls_) {
        if (QWidget* basic = controls_->controlForTest(key)) {
            return basic;
        }
    }
    return advancedControls_ ? advancedControls_->controlForTest(key) : nullptr;
}

std::unique_ptr<AdjustmentDialog> makeAdjustmentDialog(const QString& kind, PictureView* view,
                                                       const QByteArray& block,
                                                       const QRect& visible, QWidget* parent)
{
    std::unique_ptr<AdjustmentDialog> dialog;
    if (kind == QLatin1String("brightness-contrast")) {
        dialog = std::make_unique<SliderDialog>(
            view, block, visible, QStringLiteral("Brightness/Contrast"),
            QVector<SliderDialog::Row>{
                {QStringLiteral("Brightness:"), QStringLiteral("brightness")},
                {QStringLiteral("Contrast:"), QStringLiteral("contrast")}},
            QStringList{QStringLiteral("Auto")}, parent);
    } else if (kind == QLatin1String("vibrance")) {
        dialog = std::make_unique<SliderDialog>(
            view, block, visible, QStringLiteral("Vibrance"),
            QVector<SliderDialog::Row>{
                {QStringLiteral("Vibrance:"), QStringLiteral("vibrance")},
                {QStringLiteral("Saturation:"), QStringLiteral("saturation")}},
            QStringList{QStringLiteral("Auto")}, parent);
    } else if (kind == QLatin1String("exposure")) {
        dialog = std::make_unique<ExposureDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("hue-saturation")) {
        dialog = std::make_unique<HueSaturationDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("color-balance")) {
        dialog = std::make_unique<ColorBalanceDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("black-white")) {
        dialog = std::make_unique<BlackWhiteDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("gradient-map")) {
        dialog = std::make_unique<GradientMapDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("photo-filter")) {
        dialog = std::make_unique<PhotoFilterDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("channel-mixer")) {
        dialog = std::make_unique<ChannelMixerDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("levels")) {
        dialog = std::make_unique<LevelsDialog>(view, block, visible, parent);
    } else if (kind == QLatin1String("curves")) {
        dialog = std::make_unique<CurvesDialog>(view, block, visible, parent);
    } else {
        dialog = std::make_unique<AdjustmentDialog>(view, block, visible, parent);
    }
    return dialog;
}

bool runAdjustmentDialog(QWidget* parent, PictureView* view, const QString& kind,
                         ToolController* tools, ImageView* canvas, const QByteArray& initial)
{
    if (!view || !tools) {
        return false;
    }
    const QByteArray block = !initial.isEmpty() ? initial : bytes(image_adjustment_default(
        kind, tools->foreground().rgb() & 0xffffffu, tools->background().rgb() & 0xffffffu,
        view && image_mode(*view) == QLatin1String("cmyk")));
    if (block.isEmpty()) {
        return false;
    }
    const QRect visible = canvas ? canvas->visibleDocumentRect().toAlignedRect() : QRect();
    const auto dialog = makeAdjustmentDialog(kind, view, block, visible, parent);
    dialog->setCanvasSampling(tools);
    if (canvas) {
        if (auto* levels = qobject_cast<LevelsDialog*>(dialog.get())) {
            levels->setClippingCanvas(canvas);
        }
        // A drag reports every step; re-preview once the view settles.
        auto* settle = new QTimer(dialog.get());
        settle->setSingleShot(true);
        settle->setInterval(120);
        QObject::connect(canvas, &ImageView::viewChanged, settle, qOverload<>(&QTimer::start));
        QObject::connect(settle, &QTimer::timeout, dialog.get(), [canvas, d = dialog.get()]() {
            d->setPreviewArea(canvas->visibleDocumentRect().toAlignedRect());
        });
    }
    return runDialog(*dialog, parent) == QDialog::Accepted;
}

} // namespace pictura

#include "moc_adjustment_dialog.cpp"
