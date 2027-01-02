// Image > Adjustments > Match Color (#352): the Source / Layer combos pick
// where the colour statistics come from, the three selection checkboxes and
// the Image Options controls shape the transfer, and OK commits one
// "Match Color" state while Cancel restores the layer exactly.

#include "match_color_dialog.h"
#include "panels/jump_slider.h"
#include "frame.h"
#include "dialogs.h"
#include "api/document_api.h"

#include "api/layers_api.h"
#include "api/layers_bridge.h"

#include "image_view.h"

#include "api/filters_bridge.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QStyleOptionSlider>
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtGui/QStandardItemModel>
#include <QtCore/QFileInfo>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

#include <QtCore/QBuffer>
#include <QtCore/QDataStream>
#include <QtCore/QFile>
#include "protected_output.h"
#include <QtCore/QSignalBlocker>
#include <QtCore/QScopedValueRollback>

namespace pictura {

namespace {

// The combo's synthetic entries, ahead of the real source documents.
constexpr int kNoneSource = 0;
constexpr int kLoadedSource = 1;

constexpr int kLuminanceMin = 1;
constexpr int kLuminanceMax = 200;
constexpr int kFadeMax = 100;

constexpr int kThumbSize = 96;

// Keep JumpSlider's input handling and align the painted pointer to its hit area.
class MatchSlider final : public JumpSlider {
public:
    MatchSlider() : JumpSlider(Qt::Horizontal) { setFixedHeight(21); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        const QRect handle = style()->subControlRect(
            QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
        const int x = handle.center().x();
        const int inset = handle.width() / 2;
        QPainter painter(this);
        painter.fillRect(inset, 7, width() - 2 * inset, 3, palette().mid());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(palette().shadow().color());
        painter.setBrush(hasFocus() || isSliderDown()
                             ? palette().highlight() : palette().windowText());
        const QPoint pointer[] = {{x, 10}, {x + 5, 17}, {x + 5, 19},
                                  {x - 5, 19}, {x - 5, 17}};
        painter.drawPolygon(pointer, 5);
    }
};

// A slider plus its numeric field, moving together.
void bindSlider(QSlider* slider, QSpinBox* spin)
{
    QObject::connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
    QObject::connect(spin, &QSpinBox::valueChanged, slider, &QSlider::setValue);
}

QList<double> statsList(const ::rust::Vec<double>& values)
{
    QList<double> out;
    for (double value : values) {
        out.append(value);
    }
    return out;
}

} // namespace

bool MatchColorDialog::hasOriginalDocument() const
{
    return view_ && view_->has_document() && view_->document_generation() == documentGeneration_;
}

bool MatchColorDialog::hasActiveOrigin() const
{
    if (finished_ || !hasOriginalDocument() || view_->active_layer_path() != targetPath_) {
        return false;
    }
    auto* frame = parentWidget() ? qobject_cast<PicturaMainWindow*>(parentWidget()->window()) : nullptr;
    return !frame || (frame->activeView() == view_ && frame->imageView() == canvas_);
}

MatchColorDialog::MatchColorDialog(PictureView* view, ImageView* canvas,
                                   const QList<Source>& sources, QWidget* parent)
    : QDialog(parent), view_(view), documentGeneration_(view ? view->document_generation() : 0), canvas_(canvas), sources_(sources)
{
    for (Source& source : sources_) {
        source.generation = source.view ? source.view->document_generation() : 0;
    }
    setObjectName(QStringLiteral("matchColorDialog"));
    setWindowTitle(tr("Match Color"));
    targetPath_ = view ? view->active_layer_path() : QString();
    previewTimer_.setSingleShot(true);
    previewTimer_.setInterval(32);
    connect(&previewTimer_, &QTimer::timeout, this, &MatchColorDialog::applyPreview);
    buildUi();
    recomputeStats();
    if (canvas) {
        connect(canvas, &ImageView::viewChanged, this, [this] {
            if (!finished_ && preview_->isChecked()) previewTimer_.start();
        });
        connect(canvas, &QObject::destroyed, this, &MatchColorDialog::reject);
        connect(canvas, &ImageView::filterPreviewChanged, this, [this] {
            if (!finished_ && !updatingPreview_) {
                previewing_ = false;
                reject();
            }
        });
    }
    if (view) {
        connect(view, &QObject::destroyed, this, &MatchColorDialog::reject);
        connect(view, &PictureView::changed, this, &MatchColorDialog::reject);
        connect(view, &PictureView::layerVisibilityChanged, this, &MatchColorDialog::reject);
        connect(view, &PictureView::regionDamaged, this, &MatchColorDialog::reject);
        connect(view, &PictureView::regionBlitted, this, &MatchColorDialog::reject);
        connect(view, &PictureView::historyRestored, this, &MatchColorDialog::reject);
        connect(view, &PictureView::sessionCancelled, this, &MatchColorDialog::reject);
    }
    if (auto* frame = qobject_cast<PicturaMainWindow*>(parent)) {
        for (auto* other : frame->findChildren<ImageView*>()) {
            if (other != canvas && frame->viewForCanvas(other)) other->installEventFilter(this);
        }
    }
    applyPreview();
}

MatchColorDialog::~MatchColorDialog()
{
    cancelPreview();
}

bool MatchColorDialog::eventFilter(QObject* watched, QEvent* event)
{
    // Reject only sampling clicks on another tile before they activate its document.
    if (!finished_ && qobject_cast<ImageView*>(watched)
        && (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease
            || event->type() == QEvent::MouseButtonDblClick)
        && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        return true;
    }
    return QDialog::eventFilter(watched, event);
}

void MatchColorDialog::documentClosing(PictureView* view)
{
    if (view == view_) {
        reject();
        return;
    }
    for (int i = 0; i < sources_.size(); ++i) {
        if (sources_[i].view != view) continue;
        const int row = i + kLoadedSource + 1;
        if (sourceCombo_->currentIndex() == row) sourceCombo_->setCurrentIndex(kNoneSource);
        sources_.removeAt(i);
        sourceCombo_->removeItem(row);
        return;
    }
}

QList<double> MatchColorDialog::readStatistics(QIODevice* device)
{
    QList<double> out;
    QDataStream stream(device);
    stream.setByteOrder(QDataStream::LittleEndian);
    char magic[7] = {};
    if (stream.readRawData(magic, 7) != 7 || qstrncmp(magic, "PCTMCST", 7) != 0) {
        return out;
    }
    quint8 version = 0;
    stream >> version;
    if (version != 1) {
        return out;
    }
    for (int i = 0; i < 6; ++i) {
        double value = 0.0;
        stream >> value;
        out.append(value);
    }
    return stream.status() == QDataStream::Ok ? out : QList<double>();
}

bool MatchColorDialog::writeStatistics(QIODevice* device, const QList<double>& statistics)
{
    if (statistics.size() != 6) {
        return false;
    }
    QDataStream stream(device);
    stream.setByteOrder(QDataStream::LittleEndian);
    if (stream.writeRawData("PCTMCST", 7) != 7) {
        return false;
    }
    stream << quint8(1);
    for (double value : statistics) {
        stream << value;
    }
    return stream.status() == QDataStream::Ok;
}

void MatchColorDialog::buildUi()
{
    auto* destination = new QGroupBox(tr("Destination Image"));
    destination->setObjectName(QStringLiteral("matchColorDestination"));
    auto* destinationLayout = new QVBoxLayout(destination);
    destinationLayout->setContentsMargins(9, 6, 9, 9);
    destinationLayout->setSpacing(7);
    auto* targetRow = new QHBoxLayout;
    targetRow->addWidget(new QLabel(tr("Target:")));
    auto* target = new QLabel;
    target->setObjectName(QStringLiteral("matchColorTarget"));
    target->setTextFormat(Qt::PlainText);
    target->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    if (hasOriginalDocument()) {
        auto* frame = parentWidget() ? qobject_cast<PicturaMainWindow*>(parentWidget()->window()) : nullptr;
        const QString name = frame && frame->activeView() == view_
            ? frame->documentName(frame->activeDocumentIndex())
            : QFileInfo(document_api::filePath(*view_)).fileName();
        const auto active = view_->active_layer_path();
        targetLayer_ = layer_name_for_path(*view_, active);
        targetImage_ = match_color_layer_thumbnail(*view_, active, kThumbSize);
        target->setText(tr("%1 (%2, %3/%4)")
            .arg(name.isEmpty() ? tr("Untitled") : name, targetLayer_,
                 document_api::documentMode(*view_).toUpper(),
                 QString::number(document_api::documentDepthBits(*view_))));
        target->setToolTip(target->text());
    }
    targetRow->addWidget(target, 1);
    destinationLayout->addLayout(targetRow);
    ignoreSelection_ = new QCheckBox(tr("Ignore Selection when Applying Adjustment"));
    ignoreSelection_->setObjectName(QStringLiteral("matchColorIgnoreSelection"));
    ignoreSelection_->setEnabled(hasOriginalDocument() && view_->has_selection());
    auto* ignoreRow = new QHBoxLayout;
    ignoreRow->addSpacing(40);
    ignoreRow->addWidget(ignoreSelection_);
    destinationLayout->addLayout(ignoreRow);

    auto* options = new QGroupBox(tr("Image Options"));
    options->setObjectName(QStringLiteral("matchColorOptions"));
    auto* optionsLayout = new QVBoxLayout(options);
    optionsLayout->setContentsMargins(46, 6, 76, 8);
    optionsLayout->setSpacing(0);
    auto addSliderRow = [optionsLayout](const QString& label, const QString& sliderName,
                                        const QString& spinName, int min, int max,
                                        int value, QSlider*& slider, QSpinBox*& spin) {
        auto* row = new QHBoxLayout;
        slider = new MatchSlider;
        slider->setObjectName(sliderName);
        slider->setAccessibleName(label);
        slider->setRange(min, max);
        slider->setValue(value);
        spin = new QSpinBox;
        spin->setObjectName(spinName);
        spin->setAccessibleName(label);
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spin->setMinimumSize(43, 22);
        spin->setRange(min, max);
        spin->setValue(value);
        bindSlider(slider, spin);
        row->addWidget(new QLabel(label), 1);
        row->addWidget(spin);
        optionsLayout->addLayout(row);
        optionsLayout->addWidget(slider);
        optionsLayout->addStretch(1);
    };
    addSliderRow(tr("Luminance"), QStringLiteral("matchColorLuminanceSlider"),
                 QStringLiteral("matchColorLuminance"), kLuminanceMin, kLuminanceMax, 100,
                 luminanceSlider_, luminanceSpin_);
    addSliderRow(tr("Color Intensity"), QStringLiteral("matchColorColorIntensitySlider"),
                 QStringLiteral("matchColorColorIntensity"), kLuminanceMin, kLuminanceMax, 100,
                 intensitySlider_, intensitySpin_);
    addSliderRow(tr("Fade"), QStringLiteral("matchColorFadeSlider"),
                 QStringLiteral("matchColorFade"), 0, kFadeMax, 0, fadeSlider_, fadeSpin_);
    neutralize_ = new QCheckBox(tr("Neutralize"));
    neutralize_->setObjectName(QStringLiteral("matchColorNeutralize"));
    optionsLayout->addWidget(neutralize_);
    destinationLayout->addWidget(options, 1);

    auto* statistics = new QGroupBox(tr("Image Statistics"));
    statistics->setObjectName(QStringLiteral("matchColorStatistics"));
    auto* grid = new QGridLayout(statistics);
    grid->setContentsMargins(9, 7, 9, 10);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(7);
    grid->setColumnStretch(1, 3);
    grid->setColumnStretch(2, 1);
    grid->setColumnMinimumWidth(2, 12);
    useSourceSelection_ = new QCheckBox(tr("Use Selection in Source to Calculate Colors"));
    useSourceSelection_->setObjectName(QStringLiteral("matchColorUseSourceSelection"));
    useTargetSelection_ = new QCheckBox(tr("Use Selection in Target to Calculate Adjustment"));
    useTargetSelection_->setObjectName(QStringLiteral("matchColorUseTargetSelection"));
    useTargetSelection_->setEnabled(ignoreSelection_->isEnabled());
    grid->addWidget(useSourceSelection_, 0, 1, 1, 3);
    grid->setRowStretch(1, 1);
    grid->addWidget(useTargetSelection_, 2, 1, 1, 3);
    grid->setRowStretch(3, 1);

    sourceCombo_ = new QComboBox;
    sourceCombo_->setObjectName(QStringLiteral("matchColorSource"));
    sourceCombo_->addItem(tr("None"));
    sourceCombo_->addItem(tr("Loaded Statistics"));
    auto* model = qobject_cast<QStandardItemModel*>(sourceCombo_->model());
    model->item(kLoadedSource)->setEnabled(false);
    for (const Source& source : sources_) {
        sourceCombo_->addItem(source.name);
    }
    layerCombo_ = new QComboBox;
    layerCombo_->setObjectName(QStringLiteral("matchColorLayer"));
    for (auto* combo : {sourceCombo_, layerCombo_}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumSize(135, 23);
    }
    grid->addWidget(new QLabel(tr("Source:")), 4, 0, Qt::AlignRight);
    grid->addWidget(sourceCombo_, 4, 1);
    layerLabel_ = new QLabel(tr("Layer:"));
    grid->addWidget(layerLabel_, 5, 0, Qt::AlignRight);
    grid->addWidget(layerCombo_, 5, 1);
    auto* load = new QPushButton(tr("Load Statistics…"));
    auto* save = new QPushButton(tr("Save Statistics…"));
    for (auto* button : {load, save}) {
        button->setMinimumWidth(119);
        button->setAutoDefault(false);
    }
    grid->addWidget(load, 6, 1, Qt::AlignLeft);
    grid->addWidget(save, 7, 1, Qt::AlignLeft);
    thumbnail_ = new QLabel;
    thumbnail_->setObjectName(QStringLiteral("matchColorThumbnail"));
    thumbnail_->setFixedSize(kThumbSize + 2, kThumbSize + 2);
    thumbnail_->setAlignment(Qt::AlignCenter);
    thumbnail_->setFrameShape(QFrame::Box);
    grid->addWidget(thumbnail_, 4, 3, 4, 1, Qt::AlignCenter);

    preview_ = new QCheckBox(tr("Preview"));
    preview_->setObjectName(QStringLiteral("matchColorPreview"));
    preview_->setChecked(true);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Vertical);
    buttons->button(QDialogButtonBox::Ok)->setDefault(true);
    buttons->layout()->setSpacing(11);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* left = new QVBoxLayout;
    left->setSpacing(9);
    left->addWidget(destination, 13);
    left->addWidget(statistics, 10);
    auto* right = new QVBoxLayout;
    right->setSpacing(0);
    right->addSpacing(6);
    right->addWidget(buttons, 0, Qt::AlignRight);
    right->addSpacing(18);
    right->addWidget(preview_);
    right->addStretch(1);
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(11, 10, 11, 10);
    outer->setSpacing(8);
    outer->addLayout(left, 1);
    outer->addLayout(right);
    resize(461, 538);

    const auto sourceChanged = [this]() {
        rebuildLayerCombo();
        recomputeStats();
        if (preview_->isChecked()) {
            applyPreview();
        }
    };
    connect(sourceCombo_, &QComboBox::currentIndexChanged, this, sourceChanged);
    connect(layerCombo_, &QComboBox::currentIndexChanged, this, [this]() {
        updateThumbnail();
        recomputeStats();
        if (preview_->isChecked()) {
            applyPreview();
        }
    });
    for (QCheckBox* box : {useSourceSelection_, useTargetSelection_}) {
        connect(box, &QCheckBox::toggled, this, [this]() {
            recomputeStats();
            if (preview_->isChecked()) {
                applyPreview();
            }
        });
    }
    const auto rePreview = [this]() {
        if (preview_->isChecked()) {
            applyPreview();
        } else {
            cancelPreview();
        }
    };
    for (QCheckBox* box : {ignoreSelection_, neutralize_, preview_}) {
        connect(box, &QCheckBox::toggled, this, rePreview);
    }
    for (QSpinBox* spin : {luminanceSpin_, intensitySpin_, fadeSpin_}) {
        connect(spin, &QSpinBox::valueChanged, this, [this, rePreview] {
            if (luminanceSlider_->isSliderDown() || intensitySlider_->isSliderDown()
                || fadeSlider_->isSliderDown()) {
                if (!previewTimer_.isActive()) previewTimer_.start();
            } else {
                rePreview();
            }
        });
    }
    for (auto* slider : {luminanceSlider_, intensitySlider_, fadeSlider_}) {
        connect(slider, &QSlider::sliderReleased, this, [this] {
            if (previewTimer_.isActive()) applyPreview();
        });
    }
    connect(save, &QPushButton::clicked, this, [this]() { saveStatistics(); });
    connect(load, &QPushButton::clicked, this, [this]() { loadStatistics(); });

    rebuildLayerCombo();
}

bool MatchColorDialog::hasValidSource() const
{
    const int index = sourceCombo_->currentIndex();
    if (index == kNoneSource || index == kLoadedSource) {
        return true;
    }
    const int sourceIndex = index - kLoadedSource - 1;
    if (sourceIndex < 0 || sourceIndex >= sources_.size()) {
        return false;
    }
    const Source& source = sources_.at(sourceIndex);
    return source.view && source.view->has_document()
        && source.view->document_generation() == source.generation;
}

void MatchColorDialog::rebuildLayerCombo()
{
    const QSignalBlocker block(layerCombo_);
    layerCombo_->clear();
    const int index = sourceCombo_->currentIndex();
    const bool realSource = index > kLoadedSource && hasValidSource();
    layerCombo_->setEnabled(realSource);
    layerLabel_->setEnabled(realSource);
    PictureView* source = realSource ? sources_.at(index - kLoadedSource - 1).view.data() : nullptr;
    useSourceSelection_->setEnabled(source && source->has_selection());
    if (!useSourceSelection_->isEnabled()) {
        const QSignalBlocker selectionBlock(useSourceSelection_);
        useSourceSelection_->setChecked(false);
    }
    if (!source) {
        if (index == kNoneSource) {
            layerCombo_->addItem(targetLayer_);
        }
        updateThumbnail();
        return;
    }
    layerCombo_->addItem(tr("Merged"));
    for (const auto& row : layers_api::rows(*source)) {
        if (row.kind != QLatin1String("pixel") && row.kind != QLatin1String("background")
            && row.kind != QLatin1String("type")) {
            continue;
        }
        layerCombo_->addItem(row.name, row.path);
    }
    layerCombo_->setCurrentIndex(0);
    updateThumbnail();
}

void MatchColorDialog::updateThumbnail()
{
    QImage image;
    const int index = sourceCombo_->currentIndex();
    if (index == kNoneSource) {
        image = targetImage_;
    } else if (index > kLoadedSource && hasValidSource()) {
        PictureView* source = sources_.at(index - kLoadedSource - 1).view;
        const QString path = layerCombo_->currentData().toString();
        image = path.isEmpty()
            ? documentPreviewImage(source, kThumbSize).scaled(
                  kThumbSize, kThumbSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)
            : match_color_layer_thumbnail(*source, path, kThumbSize);
    }
    thumbnail_->setPixmap(QPixmap::fromImage(image));
}

void MatchColorDialog::recomputeStats()
{
    if (!hasActiveOrigin() || !hasValidSource()) {
        targetStats_.clear();
        sourceStats_.clear();
        return;
    }
    targetStats_ = statsList(
        match_color_target_stats(*view_, useTargetSelection_->isChecked()));
    const int index = sourceCombo_->currentIndex();
    if (index <= kNoneSource || index == kLoadedSource) {
        sourceStats_ = index == kLoadedSource ? loadedStats_ : targetStats_;
        return;
    }
    PictureView* source = sources_.at(index - kLoadedSource - 1).view;
    if (!source) {
        sourceStats_ = targetStats_;
        return;
    }
    const QString path = layerCombo_->currentData().toString();
    sourceStats_ = statsList(match_color_source_stats(
        *source, path, useSourceSelection_->isChecked()));
    // A source with nothing to read (a missing layer) degrades to a
    // self-match rather than a refused dialog.
    if (sourceStats_.isEmpty()) {
        sourceStats_ = targetStats_;
    }
}

void MatchColorDialog::applyPreview()
{
    previewTimer_.stop();
    if (!hasActiveOrigin() || !hasValidSource() || !canvas_ || !preview_->isChecked()
        || targetStats_.isEmpty() || sourceStats_.isEmpty()) {
        cancelPreview();
        return;
    }
    const QRect document(0, 0, view_->document_width(), view_->document_height());
    const QRect visible = canvas_->visibleDocumentRect().toAlignedRect();
    const QRect area = visible.isEmpty() ? document : visible.intersected(document);
    if (area.isEmpty()) {
        cancelPreview();
        return;
    }
    const auto image = image_match_color_preview(*view_, targetStats_, sourceStats_,
        ignoreSelection_->isChecked(), neutralize_->isChecked(), luminanceSpin_->value(),
        intensitySpin_->value(), fadeSpin_->value(), area.x(), area.y(), area.width(), area.height());
    if (image.isNull()) {
        cancelPreview();
        return;
    }
    const QScopedValueRollback guard(updatingPreview_, true);
    canvas_->setFilterPreview(image.convertToFormat(QImage::Format_RGBA8888_Premultiplied), area,
                              true);
    previewing_ = true;
    emit previewChanged(image, area);
}

void MatchColorDialog::cancelPreview()
{
    previewTimer_.stop();
    if (!previewing_) return;
    previewing_ = false;
    if (canvas_) {
        const QScopedValueRollback guard(updatingPreview_, true);
        canvas_->clearFilterPreview();
    }
    emit previewChanged({}, {});
}

void MatchColorDialog::saveStatistics()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save Statistics"), QString(), tr("Statistics (*.sta)"));
    if (path.isEmpty()) {
        return;
    }
    pictura::ProtectedOutput file(path);
    if (!file.open(QIODevice::WriteOnly) || !writeStatistics(&file, sourceStats_)) {
        file.cancelWriting();
        return;
    }
    file.commit();
}

void MatchColorDialog::loadStatistics()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Load Statistics"), QString(), tr("Statistics (*.sta)"));
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QList<double> loaded = readStatistics(&file);
    if (loaded.size() != 6) {
        return;
    }
    loadedStats_ = loaded;
    auto* model = qobject_cast<QStandardItemModel*>(sourceCombo_->model());
    model->item(kLoadedSource)->setEnabled(true);
    if (sourceCombo_->currentIndex() != kLoadedSource) {
        sourceCombo_->setCurrentIndex(kLoadedSource);
        return;
    }
    recomputeStats();
    if (preview_->isChecked()) {
        applyPreview();
    }
}

void MatchColorDialog::accept()
{
    if (!hasActiveOrigin() || !hasValidSource() || targetStats_.isEmpty() || sourceStats_.isEmpty()) {
        reject();
        return;
    }
    finished_ = true;
    cancelPreview();
    if (image_match_color_apply(*view_, targetStats_, sourceStats_,
                                ignoreSelection_->isChecked(), neutralize_->isChecked(),
                                luminanceSpin_->value(), intensitySpin_->value(),
                                fadeSpin_->value())) {
        QDialog::accept();
    } else {
        QDialog::reject();
    }
}

void MatchColorDialog::reject()
{
    if (finished_) return;
    finished_ = true;
    cancelPreview();
    QDialog::reject();
}

} // namespace pictura

#include "moc_match_color_dialog.cpp"
