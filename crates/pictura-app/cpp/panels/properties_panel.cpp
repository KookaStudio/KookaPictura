#include <QtCore/QCoreApplication>
#include "properties_panel.h"
#include "properties_mask_page.h"
#include "properties_pixel_layer.h"
#include "commands.h"
#include "document_command.h"
#include "api/type_api.h"

#include "adjustment_controls.h"
#include "tools.h"
#include "adjustment_presets.h"
#include "image_view.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include "api/transform_api.h"
#include "icons.h"
#include "api/layers_api.h"
#include "blend_modes.h"
#include "numeric_field.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"

#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QPainter>
#include <QtGui/QShortcut>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <map>
#include <memory>

namespace pictura {

namespace {

// A pause this long after the last live edit (a wheel, arrow keys, or a curve
// drag, none of which has a release to hang the commit on) ends the gesture.
constexpr int kCommitDelayMs = 500;

enum Page { NothingPage, AdjustmentPage, LayerPage };

// CS6's canvas ceiling (Canvas Size / New).
constexpr int kMaxCanvas = 300000;

struct ModeEntry {
    const char* key;
    const char* name;
};

// Image ▸ Mode's order; the keys are `image_mode`'s names.
constexpr ModeEntry kModes[] = {
    {"bitmap", QT_TRANSLATE_NOOP("PicturaUi", "Bitmap")},       {"grayscale", QT_TRANSLATE_NOOP("PicturaUi", "Grayscale")}, {"duotone", QT_TRANSLATE_NOOP("PicturaUi", "Duotone")},
    {"indexed", QT_TRANSLATE_NOOP("PicturaUi", "Indexed Color")}, {"rgb", QT_TRANSLATE_NOOP("PicturaUi", "RGB Color")},     {"cmyk", QT_TRANSLATE_NOOP("PicturaUi", "CMYK Color")},
    {"lab", QT_TRANSLATE_NOOP("PicturaUi", "Lab Color")},       {"multichannel", QT_TRANSLATE_NOOP("PicturaUi", "Multichannel")},
};

QByteArray bytes(const ::rust::Vec<std::uint8_t>& v)
{
    return QByteArray(reinterpret_cast<const char*>(v.data()), qsizetype(v.size()));
}

::rust::Slice<const std::uint8_t> slice(const QByteArray& block)
{
    return {reinterpret_cast<const std::uint8_t*>(block.constData()),
            std::size_t(block.size())};
}

QSpinBox* canvasSpin(QWidget* parent, const QString& name)
{
    auto* spin = new QSpinBox(parent);
    spin->setObjectName(name);
    spin->setRange(1, kMaxCanvas);
    spin->setSuffix(QStringLiteral(" px"));
    spin->setKeyboardTracking(false);
    return spin;
}

void setItemEnabled(QComboBox* combo, int index, bool enabled)
{
    if (auto* model = qobject_cast<QStandardItemModel*>(combo->model())) {
        model->item(index)->setEnabled(enabled);
    }
}

QToolButton* footerButton(QWidget* parent, const QString& iconId, const QString& tip,
                          const QString& name)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setIcon(icon(iconId));
    button->setToolTip(tip);
    button->setAutoRaise(true);
    return button;
}

} // namespace

PropertiesPanel::PropertiesPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    header_ = new QLabel(this);
    header_->setObjectName(QStringLiteral("propertiesHeader"));
    QFont bold = header_->font();
    bold.setBold(true);
    header_->setFont(bold);

    layerTabs_ = new QButtonGroup(this);
    const auto tab = [this](const QString& name, const QString& glyph, const QString& label,
                            AdjustmentTarget target) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setIcon(icon(glyph));
        button->setCheckable(true);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::TabFocus);
        button->setToolTip(label);
        button->setAccessibleName(label);
        button->hide();
        layerTabs_->addButton(button, static_cast<int>(target));
        return button;
    };
    pictureTab_ = tab(QStringLiteral("propertiesPictureTab"), QStringLiteral("layers.kindPixel"),
                      tr("Layer content"), AdjustmentTarget::Content);
    maskTab_ = tab(QStringLiteral("propertiesMaskTab"), QStringLiteral("layers.mask"),
                   tr("Layer mask"), AdjustmentTarget::LayerMask);
    vectorTab_ = tab(QStringLiteral("propertiesVectorMaskTab"), QStringLiteral("layers.kindShape"),
                     tr("Vector mask"), AdjustmentTarget::VectorMask);
    connect(layerTabs_, &QButtonGroup::idClicked, this, [this](int index) {
        if (!adjustmentTabs_) {
            setLayerTab(index);
            return;
        }
        emit adjustmentTargetRequested(path_, static_cast<AdjustmentTarget>(index));
        // A cancelled transform leaves the original page active.
        layerTabs_->button(static_cast<int>(adjustmentTarget_))->setChecked(true);
    });
    auto* headerRow = new QWidget(this);
    auto* headerLayout = new QHBoxLayout(headerRow);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(4);
    headerLayout->addWidget(pictureTab_);
    headerLayout->addWidget(maskTab_);
    headerLayout->addWidget(vectorTab_);
    headerLayout->addWidget(header_);
    headerLayout->addStretch(1);
    layout->addWidget(headerRow);
    // One scroll area for every page, the footer outside it: the panel's
    // minimum size stays small, so it never crowds the panel column.
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
    auto* body = new QWidget(scroll);
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    stack_ = new QStackedWidget(body);
    bodyLayout->addWidget(stack_);
    buildCanvas(bodyLayout);
    bodyLayout->addStretch(1);
    scroll->setWidget(body);
    layout->addWidget(scroll, 1);

    auto* nothing = new QLabel(QCoreApplication::translate("PicturaUi", "No Properties"), stack_);
    nothing->setAlignment(Qt::AlignCenter);
    nothing->setEnabled(false);
    stack_->addWidget(nothing);

    auto* adjustmentPage = new QWidget(stack_);
    auto* adjustmentLayout = new QVBoxLayout(adjustmentPage);
    adjustmentLayout->setContentsMargins(0, 0, 0, 0);
    preset_ = new PresetCombo(adjustmentPage);
    preset_->setObjectName(QStringLiteral("propertiesPreset"));
    preset_->hide();
    adjustmentLayout->addWidget(preset_);
    autoButton_ = makeAutoButton(adjustmentPage);
    adjustmentLayout->addWidget(autoButton_, 0, Qt::AlignRight);
    controls_ = new AdjustmentControls(adjustmentPage);
    controls_->setObjectName(QStringLiteral("propertiesControls"));
    controls_->setCurvesAutoButton(autoButton_);
    connect(controls_, &AdjustmentControls::curvesClippingChanged, this, &PropertiesPanel::setClippingPreview);
    controls_->setCurveSource([this](int channel) {
        return view_ ? QString(adjustment_curve(*view_, path_, channel)) : QString();
    });
    connect(controls_, &AdjustmentControls::valueChanged, this, &PropertiesPanel::push);
    connect(controls_, &AdjustmentControls::valueChanged, this, [this] { if (levelsClipping_) updateLevelsClipping(); });
    connect(controls_, &AdjustmentControls::levelsChannelChanged, this, [this] { if (levelsClipping_) updateLevelsClipping(); });
    connect(controls_, &AdjustmentControls::levelsPickRequested, this, [this](int point) {
        if (!tools_ || !view_ || path_.isEmpty() || tools_->canvasSamplerActive() || tools_->canvasBrushActive()) return;
        const QString path = path_;
        PictureView* const view = view_;
        levelsPicking_ = true;
        tools_->setCanvasSampler([this, path, view, point](const QPointF& pos, Qt::KeyboardModifiers) {
            QTimer::singleShot(0, this, [this] {
                if (levelsPicking_ && tools_) tools_->setCanvasSampler({});
                levelsPicking_ = false;
            });
            if (view_ != view || path_ != path) return;
            const QRgb pixel = adjustment_input_argb(*view, path, int(std::floor(pos.x())), int(std::floor(pos.y())));
            if (!qAlpha(pixel)) return;
            const bool gray = image_mode(*view) == QLatin1String("grayscale");
            const std::array<int, 4> values{qGray(pixel), qRed(pixel), qGreen(pixel), qBlue(pixel)};
            const QStringList prefixes{QString(), QStringLiteral("red."), QStringLiteral("green."), QStringLiteral("blue.")};
            const int first = gray ? 0 : 1;
            const int end = gray ? 1 : 4;
            for (int channel = first; channel < end; ++channel) {
                const int value = values[channel];
                if ((point == 0 && value > 253) || (point == 2 && value < 2)
                    || (point == 1 && (value == 0 || value == 255))) return;
            }
            commit();
            for (int channel = first; channel < end; ++channel) {
                const int value = values[channel];
                const QString name = point == 0 ? QStringLiteral("inputBlack")
                    : point == 2 ? QStringLiteral("inputWhite") : QStringLiteral("gamma");
                const double target = point == 1 ? std::clamp(std::log(value / 255.0) / std::log(0.5), 0.1, 9.99)
                                                 : double(value);
                if (!adjustment_set(*view, path, prefixes[channel] + name, target)) {
                    adjustment_cancel(*view);
                    refresh();
                    return;
                }
            }
            adjustment_commit(*view, title_);
            refresh();
        }, false);
    });
    connect(controls_, &AdjustmentControls::curveChanged, this, [this] { if (levelsClipping_) updateLevelsClipping(); });
    connect(controls_, &AdjustmentControls::curveChanged, this,
            [this](int channel, const QString& points) {
                if (!view_ || path_.isEmpty()) {
                    return;
                }
                pendingCurveChannel_ = channel;
                pendingCurvePoints_ = points;
                pendingCurveValid_ = true;
                dirty_ = true;
                if (!previewTimer_->isActive()) {
                    previewTimer_->start();
                }
                if (!curveGestureActive_) {
                    commitTimer_->start();
                }
            });
    connect(controls_, &AdjustmentControls::curveGestureStarted, this, [this] {
        commit();
        curveGestureActive_ = true;
    });
    connect(controls_, &AdjustmentControls::gestureEnded, this, [this] {
        curveGestureActive_ = false;
        commit();
    });
    connect(controls_, &AdjustmentControls::grayPointPicked, this, [this](const QColor& color) {
        if (view_ && !path_.isEmpty()) {
            applyPresetBlock(curvesGrayPointBlock(bytes(adjustment_block(*view_, path_)), color));
        }
    });
    adjustmentLayout->addWidget(controls_);
    connect(preset_, &PresetCombo::presetChosen, this,
            [this](const QByteArray& block) { applyPresetBlock(block); });
    stack_->addWidget(adjustmentPage);

    // CS6's footer: Clip to Layer, Reset, Toggle Visibility, Delete.
    footer_ = new QWidget(this);
    auto* footer = new QHBoxLayout(footer_);
    footer->setContentsMargins(0, 0, 0, 0);
    clip_ = footerButton(footer_, QStringLiteral("layers.clipMask"),
                         QStringLiteral("This adjustment clips to the layer (click to affect "
                                        "all layers below)"),
                         QStringLiteral("propertiesClip"));
    clip_->setCheckable(true);
    auto* reset = footerButton(footer_, QStringLiteral("edit.undo"),
                               QStringLiteral("Reset to adjustment defaults"),
                               QStringLiteral("propertiesReset"));
    visible_ = footerButton(footer_, QStringLiteral("layers.eyeOn"),
                            QStringLiteral("Toggle layer visibility"),
                            QStringLiteral("propertiesVisible"));
    auto* remove = footerButton(footer_, QStringLiteral("layers.delete"),
                                QStringLiteral("Delete this adjustment layer"),
                                QStringLiteral("propertiesDelete"));
    remove_ = remove;
    footer->addStretch(1);
    for (QToolButton* button : {clip_, reset, visible_, remove_}) {
        footer->addWidget(button);
    }
    layout->addWidget(footer_);

    layerPage_ = new QWidget(stack_);
    auto* layerPageLayout = new QVBoxLayout(layerPage_);
    layerPageLayout->setContentsMargins(0, 0, 0, 0);

    layerBody_ = new QStackedWidget(layerPage_);
    contentPage_ = new QWidget(layerBody_);
    auto* contentLayout = new QVBoxLayout(contentPage_);
    contentLayout->setContentsMargins(0, 0, 0, 0);

    pixelContent_ = new PropertiesPixelLayer(contentPage_);
    contentLayout->addWidget(pixelContent_);
    connect(pixelContent_, &PropertiesPixelLayer::changed, this, &PropertiesPanel::refresh);
    connect(pixelContent_, &PropertiesPixelLayer::alignRequested, this,
            &PropertiesPanel::alignRequested);
    connect(pixelContent_, &PropertiesPixelLayer::distributeRequested, this,
            &PropertiesPanel::distributeRequested);

    summaryPage_ = new QWidget(contentPage_);
    auto* summaryLayout = new QVBoxLayout(summaryPage_);
    summaryLayout->setContentsMargins(0, 0, 0, 0);
    info_ = new QFormLayout();
    summaryLayout->addLayout(info_);
    dynamicText_ = new DynamicTextSection(summaryLayout, [this]() { refresh(); });
    contentLayout->addWidget(summaryPage_);
    layerBody_->addWidget(contentPage_);

    maskPage_ = new PropertiesMaskPage(layerBody_);
    connect(maskPage_, &PropertiesMaskPage::changed, this, &PropertiesPanel::refresh);
    layerBody_->addWidget(maskPage_);
    layerPageLayout->addWidget(layerBody_);

    stack_->addWidget(layerPage_);

    commitTimer_ = new QTimer(this);
    commitTimer_->setSingleShot(true);
    commitTimer_->setInterval(kCommitDelayMs);
    connect(commitTimer_, &QTimer::timeout, this, &PropertiesPanel::commit);

    // Coalesce slider and curve events to one preview per event-loop turn, so a
    // drag composites the presented frame once, not once per input event.
    previewTimer_ = new QTimer(this);
    previewTimer_->setSingleShot(true);
    previewTimer_->setInterval(0);
    connect(previewTimer_, &QTimer::timeout, this, &PropertiesPanel::applyPendingPreview);

    // Esc abandons a live adjustment gesture and restores the pre-gesture frame.
    // Widget-scoped so it never steals Esc from the canvas (free transform).
    auto* cancel = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    cancel->setContext(Qt::WidgetWithChildrenShortcut);
    connect(cancel, &QShortcut::activated, this, [this]() {
        if (!view_) {
            return;
        }
        previewTimer_->stop();
        pendingValueValid_ = false;
        pendingCurveValid_ = false;
        adjustment_cancel(*view_);
        dirty_ = false;
        commitTimer_->stop();
        refresh();
    });

    connect(clip_, &QToolButton::clicked, this, [this]() {
        if (registry_) {
            registry_->dispatch(QString::fromLatin1(command_ids::PanelPropertiesClipToggle));
        }
    });
    connect(reset, &QToolButton::clicked, this, [this]() {
        if (registry_) {
            registry_->dispatch(QString::fromLatin1(command_ids::PanelPropertiesReset));
        }
    });
    connect(visible_, &QToolButton::clicked, this, [this]() {
        if (registry_) {
            registry_->dispatch(QString::fromLatin1(command_ids::PanelPropertiesToggleVisibility));
        }
    });
    connect(remove, &QToolButton::clicked, this, [this]() {
        if (registry_) {
            registry_->dispatch(QString::fromLatin1(command_ids::PanelPropertiesDeleteLayer));
        }
    });
    refresh();
}

void PropertiesPanel::setTools(ToolController* tools)
{
    tools_ = tools;
    if (pixelContent_) {
        pixelContent_->setTools(tools);
    }
}

void PropertiesPanel::buildCanvas(QVBoxLayout* layout)
{
    canvas_ = new QWidget(this);
    canvas_->setObjectName(QStringLiteral("propertiesCanvas"));
    auto* section = new QVBoxLayout(canvas_);
    section->setContentsMargins(0, 0, 0, 0);
    section->setSpacing(0);
    auto* band = new QWidget(canvas_);
    band->setObjectName(QStringLiteral("propertiesSectionBand"));
    band->setAttribute(Qt::WA_StyledBackground, true);
    auto* bandRow = new QHBoxLayout(band);
    bandRow->setContentsMargins(8, 4, 8, 4);
    auto* title = new QLabel(QCoreApplication::translate("PicturaUi", "Canvas"), band);
    title->setObjectName(QStringLiteral("propertiesSectionTitle"));
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    bandRow->addWidget(title);
    bandRow->addStretch(1);
    section->addWidget(band);

    auto* body = new QWidget(canvas_);
    body->setObjectName(QStringLiteral("propertiesSectionBody"));
    section->addWidget(body);
    auto* grid = new QGridLayout(body);
    grid->setContentsMargins(4, 4, 8, 6);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(3);

    link_ = new QToolButton(body);
    link_->setObjectName(QStringLiteral("propertiesCanvasLink"));
    link_->setIcon(icon(QStringLiteral("layers.link")));
    link_->setToolTip(QCoreApplication::translate("PicturaUi", "Link width and height"));
    link_->setCheckable(true);
    link_->setAutoRaise(true);
    width_ = canvasSpin(body, QStringLiteral("propertiesCanvasWidth"));
    height_ = canvasSpin(body, QStringLiteral("propertiesCanvasHeight"));

    mode_ = new QComboBox(body);
    mode_->setObjectName(QStringLiteral("propertiesCanvasMode"));
    for (const ModeEntry& entry : kModes) {
        mode_->addItem(QCoreApplication::translate("PicturaUi", entry.name), QLatin1String(entry.key));
    }
    depth_ = new QComboBox(body);
    depth_->setObjectName(QStringLiteral("propertiesCanvasDepth"));
    for (int bits : {1, 8, 16, 32}) {
        depth_->addItem(bits == 1 ? QCoreApplication::translate("PicturaUi", "1 Bit/Channel")
                                  : QCoreApplication::translate("PicturaUi", "%1 Bits/Channel").arg(bits),
                        bits);
    }

    // Size on the left, Mode and depth beside it on the same two rows; both
    // keep their natural width and the slack goes to a trailing column.
    grid->addWidget(link_, 0, 0, 2, 1, Qt::AlignVCenter);
    grid->addWidget(new QLabel(QStringLiteral("W"), body), 0, 1);
    grid->addWidget(width_, 0, 2);
    grid->addWidget(new QLabel(QStringLiteral("H"), body), 1, 1);
    grid->addWidget(height_, 1, 2);
    auto* modeLabel = new QLabel(QCoreApplication::translate("PicturaUi", "Mode"), body);
    grid->addWidget(modeLabel, 0, 3, Qt::AlignRight | Qt::AlignVCenter);
    grid->addWidget(mode_, 0, 4);
    grid->addWidget(depth_, 1, 4);
    grid->setColumnMinimumWidth(3, modeLabel->sizeHint().width() + 10);
    grid->setColumnStretch(5, 1);

    resolution_ = new QLabel(body);
    resolution_->setObjectName(QStringLiteral("propertiesCanvasResolution"));
    resolution_->setProperty("propertiesCaption", true);
    grid->addWidget(resolution_, 2, 1, 1, 4);
    layout->addWidget(canvas_);

    // A linked edit keeps the document's aspect; the other field follows as
    // the user types, and Enter or leaving the field resizes.
    connect(width_, &QSpinBox::valueChanged, this, [this](int w) {
        if (link_->isChecked() && view_ && view_->document_width() > 0) {
            const QSignalBlocker block(height_);
            height_->setValue(std::max(
                1, qRound(double(w) * view_->document_height() / view_->document_width())));
        }
    });
    connect(height_, &QSpinBox::valueChanged, this, [this](int h) {
        if (link_->isChecked() && view_ && view_->document_height() > 0) {
            const QSignalBlocker block(width_);
            width_->setValue(std::max(
                1, qRound(double(h) * view_->document_width() / view_->document_height())));
        }
    });
    connect(width_, &QSpinBox::editingFinished, this, &PropertiesPanel::applyCanvasSize);
    connect(height_, &QSpinBox::editingFinished, this, &PropertiesPanel::applyCanvasSize);
    connect(mode_, &QComboBox::activated, this,
            [this](int index) { emit modeRequested(mode_->itemData(index).toString()); });
    connect(depth_, &QComboBox::activated, this,
            [this](int index) { emit depthRequested(depth_->itemData(index).toInt()); });
}

void PropertiesPanel::applyCanvasSize()
{
    if (!view_ || !view_->has_document()) {
        return;
    }
    const int w = width_->value();
    const int h = height_->value();
    if (w == view_->document_width() && h == view_->document_height()) {
        return;
    }
    PictureView* view = view_;
    runDocumentCommand(window(), *view, tr("Canvas Size"),
                       [view, w, h] { view->resize_canvas(QStringLiteral("center"), w, h); });
    refresh();
}

void PropertiesPanel::refreshCanvas()
{
    // A field being typed into keeps its text until the edit finishes.
    if (!width_->hasFocus()) {
        const QSignalBlocker block(width_);
        width_->setValue(view_->document_width());
    }
    if (!height_->hasFocus()) {
        const QSignalBlocker block(height_);
        height_->setValue(view_->document_height());
    }
    resolution_->setText(QCoreApplication::translate("PicturaUi", "Resolution: %1").arg(image_resolution(*view_)));

    const QString mode = image_mode(*view_);
    for (int i = 0; i < mode_->count(); ++i) {
        const QString key = mode_->itemData(i).toString();
        setItemEnabled(mode_, i, key == mode || image_mode_available(*view_, key));
        if (key == mode) {
            mode_->setCurrentIndex(i);
        }
    }
    const int bits = image_depth_bits(*view_);
    for (int i = 0; i < depth_->count(); ++i) {
        const int value = depth_->itemData(i).toInt();
        setItemEnabled(depth_, i, value == bits || image_depth_available(*view_, value));
        if (value == bits) {
            depth_->setCurrentIndex(i);
        }
    }
    canvas_->show();
}

void PropertiesPanel::setPage(int index)
{
    for (int i = 0; i < stack_->count(); ++i) {
        const QSizePolicy::Policy policy =
            i == index ? QSizePolicy::Preferred : QSizePolicy::Ignored;
        // Ignore a hidden page on both axes: its minimum width must not make
        // the current page show a horizontal scrollbar (the pixel-layer page is
        // wider than the adjustment page).
        stack_->widget(i)->setSizePolicy(policy, policy);
    }
    stack_->setCurrentIndex(index);
    // The body is stack, Canvas, stretch: the layer summary and Canvas sit on
    // top; No Properties and an adjustment's controls take the whole panel.
    if (auto* body = qobject_cast<QBoxLayout*>(stack_->parentWidget()->layout())) {
        body->setStretch(0, index == LayerPage ? 0 : 1);
        body->setStretch(2, index == LayerPage ? 1 : 0);
    }
}

QString PropertiesPanel::resolutionForTest() const { return resolution_->text(); }

void PropertiesPanel::setLayerTab(int index)
{
    showMaskTab_ = index == 1;
    layerBody_->setCurrentIndex(index);
    layerTabs_->button(index)->setChecked(true);
}

void PropertiesPanel::thumbnailActivated(const QString& path, AdjustmentTarget target)
{
    if (!adjustmentTabs_ || path != path_) return;
    if (target != AdjustmentTarget::Content && stack_->currentIndex() == AdjustmentPage)
        finishAdjustment();
    adjustmentTarget_ = target;
    refresh();
}

bool PropertiesPanel::maskSectionVisibleForTest() const
{
    return layerBody_ && layerBody_->currentWidget() == maskPage_ && maskPage_
        && maskPage_->layerMaskVisibleForTest();
}

bool PropertiesPanel::vectorMaskSectionVisibleForTest() const
{
    return layerBody_ && layerBody_->currentWidget() == maskPage_ && maskPage_
        && maskPage_->vectorMaskVisibleForTest();
}

void PropertiesPanel::finishAdjustment()
{
    if (tools_ && tools_->canvas()) tools_->canvas()->clearFilterPreview();
    if (levelsPicking_ && tools_) tools_->setCanvasSampler({});
    levelsPicking_ = false;
    levelsClipping_ = false;
    curveGestureActive_ = false;
    if (auto* curves = controls_->curves()) {
        curves->disarm();
    }
    curveContextPath_.clear();
    commit();
}

void PropertiesPanel::setView(PictureView* view)
{
    if (view != view_) {
        focusNextAdjustment_ = true;
        adjustmentTarget_ = AdjustmentTarget::Content;
        finishAdjustment();
    }
    view_ = view;
    refresh();
}

void PropertiesPanel::scheduleThresholdSelectionRefresh()
{
    if (thresholdSelectionRefreshPending_ || !view_ || dirty_
        || stack_->currentIndex() != AdjustmentPage || !controls_->hasThresholdHistogram()) {
        return;
    }
    thresholdSelectionRefreshPending_ = true;
    QTimer::singleShot(32, this, [this] {
        thresholdSelectionRefreshPending_ = false;
        if (view_ && !dirty_ && stack_->currentIndex() == AdjustmentPage
            && path_ == activePath() && controls_->hasThresholdHistogram()) {
            controls_->refreshThresholdHistogram(*view_, path_);
        }
    });
}

QString PropertiesPanel::activePath() const
{
    if (!view_ || !view_->has_document()) {
        return QString();
    }
    const QString active = layer_selection_anchor(*view_);
    if (!active.isEmpty()
        && pictura::layers_api::rowForPath(*view_, active).path == active) {
        return active;
    }
    return QString();
}

void PropertiesPanel::refresh()
{
    const QString path = activePath();
    const bool pageChanged = path != path_;
    if (pageChanged) {
        adjustmentTarget_ = AdjustmentTarget::Content;
        finishAdjustment();
    }
    path_ = path;
    if (remove_) {
        remove_->setEnabled(view_ && !path_.isEmpty()
                            && layers_can_delete(*view_, QStringList{path_}));
    }
    if (path_.isEmpty()) {
        showNothing();
        return;
    }
    const pictura::layers_api::LayerRow row = pictura::layers_api::rowForPath(*view_, path_);
    if (row.path != path_) {
        showNothing();
        return;
    }
    const QStringList page = adjustment_page(*view_, path_);
    if (page.isEmpty()) {
        kind_.clear();
        showLayer(row);
        return;
    }
    // A reorder can select different content at the same positional path.
    if (stack_->currentIndex() == LayerPage && adjustmentContent_ != row.contentIdentity)
        adjustmentTarget_ = AdjustmentTarget::Content;
    adjustmentContent_ = row.contentIdentity;
    adjustmentTabs_ = true;
    pictureTab_->setIcon(icon(QStringLiteral("layers.kindAdjustment")));
    pictureTab_->setAccessibleName(tr("Adjustment"));
    pictureTab_->setToolTip(pictureTab_->accessibleName());
    pictureTab_->show();
    maskTab_->setVisible(row.hasMask);
    vectorTab_->setVisible(row.hasVectorMask);
    // Creation targets the mask for painting while Properties opens the adjustment.
    // Only an explicit header or thumbnail choice opens a mask editor.
    const bool vector = adjustmentTarget_ == AdjustmentTarget::VectorMask && row.hasVectorMask;
    const bool layerMask = adjustmentTarget_ == AdjustmentTarget::LayerMask && row.hasMask;
    if (vector || layerMask) {
        kind_.clear();
        preset_->hide();
        footer_->hide();
        canvas_->hide();
        stack_->show();
        setPage(LayerPage);
        layerBody_->setCurrentWidget(maskPage_);
        auto maskRow = row;
        maskRow.hasVectorMask = vector;
        maskRow.hasMask = layerMask;
        maskPage_->setTarget(view_, path_, maskRow);
        auto* selected = vector ? vectorTab_ : maskTab_;
        selected->setChecked(true);
        header_->setText(selected->accessibleName());
        return;
    }
    adjustmentTarget_ = AdjustmentTarget::Content;
    pictureTab_->setChecked(true);
    kind_ = row.adjustmentKind;
    clip_->setChecked(row.clipping);
    const QStringList clipPaths{path_};
    clip_->setEnabled(view_
                      && (row.clipping ? pictura::clipping_can_release(*view_, clipPaths)
                                       : pictura::clipping_can_create(*view_, clipPaths)));
    visible_->setIcon(icon(row.visible ? QStringLiteral("layers.eyeOn")
                                       : QStringLiteral("layers.eyeOff")));
    showAdjustment(page);
    if ((pageChanged || focusNextAdjustment_) && autoSelectParameter_) {
        const QString selectedPath = path_;
        QTimer::singleShot(0, this, [this, selectedPath] {
            if (autoSelectParameter_ && path_ == selectedPath
                && stack_->currentIndex() == AdjustmentPage) controls_->focusFirstParameter();
        });
    }
    focusNextAdjustment_ = false;
}

void PropertiesPanel::showNothing()
{
    adjustmentTabs_ = false;
    adjustmentTarget_ = AdjustmentTarget::Content;
    vectorTab_->hide();
    kind_.clear();
    if (preset_) {
        preset_->hide();
    }
    footer_->hide();
    if (pictureTab_) {
        pictureTab_->hide();
    }
    if (maskTab_) {
        maskTab_->hide();
    }
    if (pixelContent_) {
        pixelContent_->clear();
    }
    if (maskPage_) {
        maskPage_->clear();
    }
    if (view_ && view_->has_document()) {
        header_->setText(QCoreApplication::translate("PicturaUi", "Document"));
        setPage(LayerPage);
        stack_->hide();
        refreshCanvas();
        return;
    }
    header_->setText(QCoreApplication::translate("PicturaUi", "No Properties"));
    stack_->show();
    setPage(NothingPage);
    canvas_->hide();
}

void PropertiesPanel::showLayer(const pictura::layers_api::LayerRow& row)
{
    adjustmentTabs_ = false;
    adjustmentTarget_ = AdjustmentTarget::Content;
    vectorTab_->hide();
    kind_.clear();
    if (preset_) {
        preset_->hide();
    }
    stack_->show();
    setPage(LayerPage);
    footer_->hide();
    refreshCanvas();

    const QString kind = pictura::type_api::readLayer(*view_, path_).isType
                             ? QStringLiteral("type")
                             : row.kind;
    const bool pixelKind = kind == QLatin1String("pixel")
        || kind == QLatin1String("background");
    const bool hasMask = row.hasMask || row.hasVectorMask;

    QString title;
    if (kind == QLatin1String("pixel")) {
        title = QCoreApplication::translate("PicturaUi", "Pixel Layer");
    } else if (kind == QLatin1String("background")) {
        title = QCoreApplication::translate("PicturaUi", "Background");
    } else if (kind == QLatin1String("type")) {
        title = QCoreApplication::translate("PicturaUi", "Type Layer");
    } else if (kind == QLatin1String("group")) {
        title = QCoreApplication::translate("PicturaUi", "Group");
    } else {
        title = kind;
    }
    header_->setText(title);

    if (!hasMask) {
        showMaskTab_ = false;
    }
    if (pictureTab_) {
        pictureTab_->setAccessibleName(tr("Layer content"));
        pictureTab_->setToolTip(pictureTab_->accessibleName());
        pictureTab_->setVisible(pixelKind || hasMask);
        const QString tabIcon = kind == QLatin1String("type") ? QStringLiteral("layers.kindType")
            : kind == QLatin1String("group")                     ? QStringLiteral("layers.kindGroup")
            : kind == QLatin1String("shape")                     ? QStringLiteral("layers.kindShape")
                                                                 : QStringLiteral("layers.kindPixel");
        pictureTab_->setIcon(icon(tabIcon));
    }
    if (maskTab_) {
        maskTab_->setVisible(hasMask);
    }
    setLayerTab(showMaskTab_ ? 1 : 0);

    pixelContent_->setVisible(pixelKind);
    summaryPage_->setVisible(!pixelKind);
    if (pixelKind) {
        pixelContent_->setTarget(view_, path_);
        while (info_->rowCount() > 0) {
            info_->removeRow(0);
        }
        dynamicText_->showFor(view_, QString());
    } else {
        pixelContent_->clear();
        while (info_->rowCount() > 0) {
            info_->removeRow(0);
        }
        const std::map<QString, QString> kinds = {
            {QStringLiteral("pixel"), QStringLiteral("Pixel")},
            {QStringLiteral("type"), QStringLiteral("Type")},
            {QStringLiteral("group"), QStringLiteral("Group")},
            {QStringLiteral("background"), QStringLiteral("Background")},
            {QStringLiteral("adjustment"), QStringLiteral("Adjustment")}};
        const auto it = kinds.find(kind);
        info_->addRow(QCoreApplication::translate("PicturaUi", "Kind:"),
                      new QLabel(it != kinds.end() ? it->second : kind, summaryPage_));
        const transform_api::LayerRect rect = transform_api::layerRect(*view_, path_);
        if (rect.valid && kind != QStringLiteral("group")) {
            info_->addRow(QCoreApplication::translate("PicturaUi", "Size:"),
                          new QLabel(QCoreApplication::translate("PicturaUi", "%1 x %2 px")
                                         .arg(rect.width())
                                         .arg(rect.height()),
                                     summaryPage_));
            info_->addRow(QCoreApplication::translate("PicturaUi", "Position:"),
                          new QLabel(QCoreApplication::translate("PicturaUi", "X %1, Y %2")
                                         .arg(rect.left)
                                         .arg(rect.top),
                                     summaryPage_));
        }
        info_->addRow(QCoreApplication::translate("PicturaUi", "Blend Mode:"),
                      new QLabel(blendModeName(row.blend), summaryPage_));
        const auto percent = [](int v) {
            return QStringLiteral("%1%").arg(qRound(v * 100.0 / 255.0));
        };
        info_->addRow(QCoreApplication::translate("PicturaUi", "Opacity:"),
                      new QLabel(percent(row.opacity), summaryPage_));
        info_->addRow(QCoreApplication::translate("PicturaUi", "Fill:"),
                      new QLabel(percent(row.fill), summaryPage_));
        info_->addRow(QCoreApplication::translate("PicturaUi", "Mask:"),
                      new QLabel(row.hasMask ? QStringLiteral("Layer Mask")
                                             : QStringLiteral("None"),
                                 summaryPage_));
        const int lock = row.lockBits;
        QStringList locks;
        if (lock & 0x01) {
            locks << QStringLiteral("Transparency");
        }
        if (lock & 0x02) {
            locks << QStringLiteral("Pixels");
        }
        if (lock & 0x04) {
            locks << QStringLiteral("Position");
        }
        info_->addRow(QCoreApplication::translate("PicturaUi", "Locks:"),
                      new QLabel(locks.isEmpty() ? QStringLiteral("None")
                                                 : locks.join(QStringLiteral(", ")),
                                 summaryPage_));
        dynamicText_->showFor(view_, kind == QLatin1String("type") ? path_ : QString());
    }
    maskPage_->setTarget(view_, path_, row);
}

void PropertiesPanel::showAdjustment(const QStringList& page)
{
    if (pixelContent_) {
        pixelContent_->clear();
    }
    if (maskPage_) {
        maskPage_->clear();
    }
    stack_->show();
    setPage(AdjustmentPage);
    canvas_->hide();
    footer_->show();
    const bool supported = adjustmentPresetSupportsMenu(kind_);
    preset_->setVisible(supported);
    if (supported && view_) {
        preset_->setBlock(kind_, bytes(adjustment_block(*view_, path_)));
    } else {
        preset_->setBlock(QString(), QByteArray());
    }
    if (view_ && kind_ == QLatin1String("levels")) {
        std::array<std::array<int, 256>, 4> histograms{};
        const auto source = adjustment_auto_source(*view_, path_);
        for (int channel = 0; channel < 4; ++channel) {
            const auto bins = adjustment_input_histogram(*source, channel);
            for (std::size_t i = 0; i < bins.size() && i < 256; ++i) {
                histograms[channel][i] = int(std::min<std::uint32_t>(bins[i], INT_MAX));
            }
        }
        controls_->setLevelsHistogramSource([histograms](int channel) {
            return histograms.at(std::clamp(channel, 0, 3));
        });
    }
    refreshCurvesContext();
    controls_->setPage(page, dirty_ || curveGestureActive_);
    placeAutoButton();
    if (auto* curves = controls_->curves()) {
        if (!curves->autoAvailable() && levelsClipping_) {
            setClippingPreview(false);
        }
        curves->setClippingPreview(levelsClipping_);
    }
    if (view_ && !dirty_) {
        controls_->refreshThresholdHistogram(*view_, path_);
    }
    if (autoSelectCurves_) {
        if (auto* curves = controls_->curves()) {
            curves->setTargeting(true);
        }
    }
    title_ = controls_->title();
    header_->setText(title_);
}

void PropertiesPanel::applyPresetBlock(const QByteArray& block)
{
    if (!view_ || path_.isEmpty() || block.isEmpty()) {
        return;
    }
    commit();
    if (adjustment_set_block(*view_, path_, slice(block))) {
        dirty_ = true;
        commit();
        refresh();
    } else {
        refresh();
    }
}

void PropertiesPanel::savePreset()
{
    if (!view_ || path_.isEmpty() || !adjustmentPresetCanSave(kind_)) {
        return;
    }
    commit();
    const QByteArray block = bytes(adjustment_block(*view_, path_));
    if (block.isEmpty()) {
        return;
    }
    const QString name = presetNameProvider_
                             ? presetNameProvider_()
                             : QInputDialog::getText(this, QStringLiteral("Save Preset"),
                                                     QStringLiteral("Preset name:"));
    if (name.isEmpty()) {
        return;
    }
    if (!saveAdjustmentPreset(kind_, name, block)) {
        if (!presetNameProvider_) {
            QMessageBox::warning(
                this, QCoreApplication::translate("PicturaUi", "Save Preset"),
                QCoreApplication::translate("PicturaUi", "That preset name is reserved or the preset could not be saved."));
        }
        return;
    }
    if (preset_) {
        preset_->reload();
        preset_->setBlock(kind_, block);
    }
}

void PropertiesPanel::loadPreset()
{
    if (!view_ || path_.isEmpty() || !adjustmentPresetCanSave(kind_)) {
        return;
    }
    const QStringList names = savedPresetNames(kind_);
    if (names.isEmpty()) {
        return;
    }
    const QString name =
        presetPickProvider_ ? presetPickProvider_(names)
                            : QInputDialog::getItem(this, QStringLiteral("Load Preset"),
                                                    QStringLiteral("Preset:"), names, 0, false);
    if (name.isEmpty()) {
        return;
    }
    applyPresetBlock(savedPresetBlock(kind_, name));
}

void PropertiesPanel::performPanelMenuAction(const QString& id)
{
    if (id == QLatin1String("savePreset")) {
        savePreset();
    } else if (id == QLatin1String("loadPreset")) {
        loadPreset();
    } else if (id == QLatin1String("autoOptions")) {
        applyAuto(true);
    } else if (id == QLatin1String("curvesDisplay")) {
        if (auto* curves = controls_->curves(); curves && kind_ == QLatin1String("curves")) {
            curves->openDisplayOptions();
        }
    }
}

void PropertiesPanel::updatePanelMenu(QMenu* menu)
{
    if (!menu) {
        return;
    }
    const bool hasLayer = !path_.isEmpty();
    for (QAction* action : menu->actions()) {
        const QString id = action->data().toString();
        if (id == QLatin1String("properties.autoParameter")) {
            action->setEnabled(hasLayer && !kind_.isEmpty());
            action->setChecked(autoSelectParameter_);
            if (!action->property("propertiesConnected").toBool()) {
                action->setProperty("propertiesConnected", true);
                connect(action, &QAction::triggered, this, [this](bool enabled) {
                    autoSelectParameter_ = enabled;
                    if (enabled) controls_->focusFirstParameter();
                });
            }
        } else if (id == QLatin1String(command_ids::PanelPropertiesCurvesDisplay)) {
            action->setEnabled(hasLayer && kind_ == QLatin1String("curves"));
        } else if (id == QLatin1String("properties.autoTarget")) {
            action->setEnabled(hasLayer && kind_ == QLatin1String("curves"));
            action->setChecked(autoSelectCurves_);
            if (!action->property("propertiesConnected").toBool()) {
                action->setProperty("propertiesConnected", true);
                connect(action, &QAction::triggered, this, [this](bool enabled) {
                    autoSelectCurves_ = enabled;
                    if (auto* curves = controls_->curves()) {
                        curves->setTargeting(enabled);
                    }
                });
            }
        } else if (id == QLatin1String("properties.deletePreset")) {
            const bool saved = preset_ && savedPresetNames(kind_).contains(preset_->currentText());
            action->setText(kind_ == QLatin1String("curves") ? tr("Delete Current Curves Preset") : tr("Delete Current Levels Preset"));
            action->setEnabled(hasLayer && saved);
            if (!action->property("propertiesConnected").toBool()) {
                action->setProperty("propertiesConnected", true);
                connect(action, &QAction::triggered, this, [this] {
                    if (preset_ && deleteAdjustmentPreset(kind_, preset_->currentText())) {
                        preset_->reload();
                        refresh();
                    }
                });
            }
        } else if (id == QLatin1String("properties.reset")) {
            action->setText(kind_ == QLatin1String("curves") ? tr("Reset Curves") : tr("Reset Levels"));
            action->setEnabled(hasLayer && (kind_ == QLatin1String("levels") || kind_ == QLatin1String("curves")));
            if (!action->property("propertiesConnected").toBool()) {
                action->setProperty("propertiesConnected", true);
                connect(action, &QAction::triggered, this, [this] {
                    if (registry_) registry_->dispatch(QString::fromLatin1(command_ids::PanelPropertiesReset));
                });
            }
        } else if (id == QLatin1String("properties.showClipping")) {
            const auto* curves = controls_->curves();
            const bool available = hasLayer && (kind_ == QLatin1String("levels") || (curves && curves->autoAvailable()));
            action->setEnabled(available);
            action->setChecked(available && levelsClipping_);
            if (!action->property("propertiesClippingConnected").toBool()) {
                action->setProperty("propertiesClippingConnected", true);
                connect(action, &QAction::triggered, this, &PropertiesPanel::setClippingPreview);
            }
        } else if (id == QLatin1String(command_ids::PanelPropertiesAutoOptions)) {
            action->setEnabled(canAutoCorrect());
        } else if (id == QLatin1String("panel.properties.savePreset")) {
            action->setText(kind_ == QLatin1String("levels") ? tr("Save Levels Preset…")
                            : kind_ == QLatin1String("curves") ? tr("Save Curves Preset…")
                            : tr("Save Preset…"));
            action->setEnabled(hasLayer && adjustmentPresetCanSave(kind_));
        } else if (id == QLatin1String("panel.properties.loadPreset")) {
            action->setText(kind_ == QLatin1String("levels") ? tr("Load Levels Preset…")
                            : kind_ == QLatin1String("curves") ? tr("Load Curves Preset…")
                            : tr("Load Preset…"));
            action->setEnabled(hasLayer && adjustmentPresetCanSave(kind_)
                               && !savedPresetNames(kind_).isEmpty());
        }
    }
}

bool PropertiesPanel::canSavePresetForTest() const
{
    return !path_.isEmpty() && adjustmentPresetCanSave(kind_);
}

void PropertiesPanel::push(const QString& key, double value)
{
    if (!view_ || path_.isEmpty()) {
        return;
    }
    pendingKey_ = key;
    pendingValue_ = value;
    pendingValueValid_ = true;
    dirty_ = true;
    if (!previewTimer_->isActive()) {
        previewTimer_->start();
    }
    commitTimer_->start();
}

void PropertiesPanel::applyPendingPreview()
{
    if (!view_ || path_.isEmpty()) {
        pendingValueValid_ = false;
        pendingCurveValid_ = false;
        return;
    }
    while (pendingValueValid_ || pendingCurveValid_) {
        if (pendingValueValid_) {
            const QString key = pendingKey_;
            const double value = pendingValue_;
            pendingValueValid_ = false;
            if (adjustment_set(*view_, path_, key, value)) {
                edited();
            }
            continue;
        }
        const int channel = pendingCurveChannel_;
        const QString points = pendingCurvePoints_;
        pendingCurveValid_ = false;
        if (adjustment_set_curve(*view_, path_, channel, points)) {
            edited();
        }
    }
}

void PropertiesPanel::flushPendingPreview()
{
    if (previewTimer_) {
        previewTimer_->stop();
    }
    applyPendingPreview();
}

void PropertiesPanel::edited()
{
    dirty_ = true;
    if (preset_ && !preset_->isHidden() && view_ && !path_.isEmpty()) {
        preset_->setBlock(kind_, bytes(adjustment_block(*view_, path_)));
    }
    if (!curveGestureActive_) {
        commitTimer_->start();
    }
}

void PropertiesPanel::commit()
{
    if (autoDialogOpen_) {
        return;
    }
    // A slider release can beat the 0 ms preview timer; apply the latest value
    // before the exact commit so the recorded state is the one on screen.
    flushPendingPreview();
    commitTimer_->stop();
    if (!dirty_) {
        return;
    }
    dirty_ = false;
    if (view_) {
        adjustment_commit(*view_, title_);
    }
    // Monochrome and Colorize change the page's controls; rebuild after the
    // checkbox's own signal has returned, so its widget is not deleted mid-emit.
    if (pendingKey_ == QLatin1String("monochrome")
        || pendingKey_ == QLatin1String("colorize")) {
        QTimer::singleShot(0, this, [this] { refresh(); });
    }
}

QString PropertiesPanel::messageForTest() const { return header_->text(); }

QWidget* PropertiesPanel::controlForTest(const QString& key) const
{
    return controls_->controlForTest(key);
}

} // namespace pictura

#include "moc_properties_panel.cpp"
