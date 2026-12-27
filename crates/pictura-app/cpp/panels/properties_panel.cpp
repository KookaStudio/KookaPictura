#include <QtCore/QCoreApplication>
#include "properties_panel.h"
#include "properties_mask_page.h"
#include "properties_pixel_layer.h"
#include "commands.h"
#include "document_command.h"
#include "api/type_api.h"

#include "adjustment_controls.h"
#include "adjustment_catalogue.h"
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

QByteArray bytes(const ::rust::Vec<std::uint8_t>& v)
{
    return QByteArray(reinterpret_cast<const char*>(v.data()), qsizetype(v.size()));
}

::rust::Slice<const std::uint8_t> slice(const QByteArray& block)
{
    return {reinterpret_cast<const std::uint8_t*>(block.constData()),
            std::size_t(block.size())};
}

QToolButton* footerButton(QWidget* parent, const QString& iconId, const QString& tip,
                          const QString& name)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setIcon(icon(iconId));
    button->setToolTip(tip);
    button->setAccessibleName(tip);
    button->setIconSize(QSize(20, 20));
    button->setFixedSize(28, 24);
    button->setAutoRaise(true);
    return button;
}

} // namespace

PropertiesPanel::PropertiesPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    header_ = new QLabel(this);
    header_->setObjectName(QStringLiteral("propertiesHeader"));
    header_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layerTabs_ = new QButtonGroup(this);
    const auto tab = [this](const QString& name, const QString& glyph, const QString& label,
                            AdjustmentTarget target) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setIcon(icon(glyph));
        button->setFixedSize(23, 23);
        button->setIconSize(QSize(22, 22));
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
                   tr("Masks"), AdjustmentTarget::LayerMask);
    connect(pictureTab_, &QToolButton::clicked, this, [this] {
        requestTarget(AdjustmentTarget::Content);
    });
    connect(maskTab_, &QToolButton::clicked, this, [this] {
        if (!view_ || path_.isEmpty()) return;
        const auto row = layers_api::rowForPath(*view_, path_);
        requestTarget(row.hasMask ? AdjustmentTarget::LayerMask
                      : row.hasVectorMask ? AdjustmentTarget::VectorMask
                                          : AdjustmentTarget::EmptyMasks);
    });
    auto* headerRow = new QWidget(this);
    auto* headerLayout = new QHBoxLayout(headerRow);
    headerLayout->setContentsMargins(9, 4, 8, 4);
    headerLayout->setSpacing(1);
    headerLayout->addWidget(pictureTab_);
    headerLayout->addWidget(maskTab_);
    headerLayout->addSpacing(4);
    headerLayout->addWidget(header_, 1);
    layout->addWidget(headerRow);
    auto* divider = new QFrame(this);
    divider->setObjectName(QStringLiteral("propertiesDivider"));
    divider->setFixedHeight(1);
    layout->addWidget(divider);
    // One scroll area for every page, the footer outside it: the panel's
    // minimum size stays small, so it never crowds the panel column.
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("propertiesScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
    auto* body = new QWidget(scroll);
    body->setObjectName(QStringLiteral("propertiesBody"));
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setSpacing(0);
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
    adjustmentLayout->setContentsMargins(9, 8, 8, 4);
    adjustmentLayout->setSpacing(6);
    presetRow_ = new QWidget(adjustmentPage);
    auto* presetLayout = new QHBoxLayout(presetRow_);
    presetLayout->setContentsMargins(0, 0, 0, 0);
    presetLayout->addWidget(new QLabel(tr("Preset"), presetRow_));
    preset_ = new PresetCombo(presetRow_);
    preset_->setObjectName(QStringLiteral("propertiesPreset"));
    preset_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    presetLayout->addWidget(preset_, 1);
    presetRow_->hide();
    adjustmentLayout->addWidget(presetRow_);
    autoButton_ = makeAutoButton(adjustmentPage);
    adjustmentLayout->addWidget(autoButton_, 0, Qt::AlignRight);
    controls_ = new AdjustmentControls(adjustmentPage);
    controls_->setPropertiesMode();
    connect(controls_, &AdjustmentControls::gradientChanged, this, &PropertiesPanel::applyPresetBlock);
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
    footer->setContentsMargins(6, 2, 12, 2);
    footer->setSpacing(2);
    clip_ = footerButton(footer_, QStringLiteral("layers.clipMask"),
                         QStringLiteral("This adjustment clips to the layer (click to affect "
                                        "all layers below)"),
                         QStringLiteral("propertiesClip"));
    clip_->setCheckable(true);
    auto* reset = footerButton(footer_, QStringLiteral("layers.reset"),
                               QStringLiteral("Reset to adjustment defaults"),
                               QStringLiteral("propertiesReset"));
    visible_ = footerButton(footer_, QStringLiteral("layers.eyeOn"),
                            QStringLiteral("Toggle layer visibility"),
                            QStringLiteral("propertiesVisible"));
    auto* remove = footerButton(footer_, QStringLiteral("layers.delete"),
                                QStringLiteral("Delete this adjustment layer"),
                                QStringLiteral("propertiesDelete"));
    remove_ = remove;
    auto* previous = footerButton(footer_, QStringLiteral("properties.previous"),
        tr("Previous state preview is unavailable"), QStringLiteral("propertiesPrevious"));
    previous->setEnabled(false);
    footer->addStretch(1);
    for (QToolButton* button : {clip_, previous, reset, visible_, remove_}) {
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
    connect(maskPage_, &PropertiesMaskPage::maskColorRangeRequested,
            this, &PropertiesPanel::maskColorRangeRequested);
    connect(maskPage_, &PropertiesMaskPage::changed, this, &PropertiesPanel::refresh);
    connect(maskPage_, &PropertiesMaskPage::targetRequested, this, &PropertiesPanel::requestTarget);
    connect(maskPage_, &PropertiesMaskPage::commandRequested, this, [this](const QString& id) {
        if (registry_) registry_->dispatch(id);
    });
    layout->addWidget(maskPage_->footer());
    layerBody_->addWidget(maskPage_);
    layerPageLayout->addWidget(layerBody_);

    stack_->addWidget(layerPage_);

    commitTimer_ = new QTimer(this);
    commitTimer_->setSingleShot(true);
    commitTimer_->setInterval(kCommitDelayMs);
    connect(commitTimer_, &QTimer::timeout, this, [this] {
        // A drag that pauses is still one edit; it commits after the release.
        if (QGuiApplication::mouseButtons() & Qt::LeftButton) {
            commitTimer_->start();
            return;
        }
        commit();
    });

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
    // The mask page owns its trailing stretch. A second stretch outside the
    // stack can compress it to the old, cleared page's height during a switch.
    if (auto* body = qobject_cast<QBoxLayout*>(stack_->parentWidget()->layout())) {
        const bool summary = index == LayerPage && adjustmentTarget_ == AdjustmentTarget::Content;
        body->setStretch(0, summary ? 0 : 1);
        body->setStretch(2, summary ? 1 : 0);
    }
}

QString PropertiesPanel::resolutionForTest() const { return resolution_->text(); }

void PropertiesPanel::requestTarget(AdjustmentTarget target)
{
    if (!view_ || path_.isEmpty() || stack_->isHidden()) return;
    emit adjustmentTargetRequested(path_, target);
    // A cancelled transform leaves the original page active.
    (adjustmentTarget_ == AdjustmentTarget::Content ? pictureTab_ : maskTab_)->setChecked(true);
    maskPage_->restoreSelection();
}

void PropertiesPanel::thumbnailActivated(const QString& path, AdjustmentTarget target)
{
    if (path != path_) return;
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
    if (pageChanged) finishAdjustment();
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
    if (row.kind == QLatin1String("background") && !row.hasMask && !row.hasVectorMask) {
        showNothing();
        return;
    }
    const bool moved = pageChanged && layerIdentity_ == row.layerIdentity;
    if (layerIdentity_ != row.layerIdentity) adjustmentTarget_ = AdjustmentTarget::Content;
    layerIdentity_ = row.layerIdentity;
    const QStringList page = row.shape ? QStringList() : adjustment_page(*view_, path_);
    const bool adjustment = !page.isEmpty();
    const bool pixel = row.kind == QLatin1String("pixel") || row.kind == QLatin1String("background");
    pictureTab_->setEnabled(true);
    pictureTab_->setVisible(!row.shape && (pixel || adjustment || row.hasMask || row.hasVectorMask));
    maskTab_->setVisible(pixel || adjustment || row.shape || row.hasMask || row.hasVectorMask);
    if (adjustment) {
        QString glyph = QStringLiteral("layers.kindAdjustment");
        for (const auto& entry : adjustmentCatalogue()) {
            if (entry.kind == row.adjustmentKind && !entry.panelIcon.isEmpty()) {
                glyph = entry.panelIcon;
                break;
            }
        }
        pictureTab_->setIcon(icon(glyph));
        pictureTab_->setAccessibleName(tr("Adjustment"));
    } else if (!row.shape) {
        const auto glyph = row.smartObject ? QStringLiteral("layers.kindSmartObject")
            : row.kind == QLatin1String("type") ? QStringLiteral("layers.kindType")
            : row.kind == QLatin1String("group") ? QStringLiteral("layers.kindGroup")
            : row.hasAdjustment ? QStringLiteral("layers.kindAdjustment")
            : QStringLiteral("layers.kindPixel");
        pictureTab_->setIcon(icon(glyph));
        pictureTab_->setAccessibleName(tr("Layer content"));
    }
    pictureTab_->setToolTip(pictureTab_->accessibleName());
    if (row.shape && adjustmentTarget_ == AdjustmentTarget::Content)
        adjustmentTarget_ = AdjustmentTarget::VectorMask;
    const bool masks = adjustmentTarget_ != AdjustmentTarget::Content && !maskTab_->isHidden();
    if (masks || adjustment) dynamicText_->showFor(nullptr, QString());
    maskPage_->footer()->setVisible(masks);
    if (masks) {
        const auto previous = adjustmentTarget_;
        if (previous != AdjustmentTarget::VectorMask || !row.hasVectorMask)
            adjustmentTarget_ = row.hasMask ? AdjustmentTarget::LayerMask
                : row.hasVectorMask ? AdjustmentTarget::VectorMask : AdjustmentTarget::EmptyMasks;
        // A move clears the old edit path. Conversion can also leave the
        // editor on a surviving mask whose thumbnail was never selected.
        if ((moved || previous != adjustmentTarget_) && previous != AdjustmentTarget::EmptyMasks
            && adjustmentTarget_ != AdjustmentTarget::EmptyMasks && selected_layer_paths(*view_).size() == 1) {
            const auto target = adjustmentTarget_;
            adjustmentTarget_ = AdjustmentTarget::Content;
            requestTarget(target);
            if (adjustmentTarget_ == AdjustmentTarget::Content) refresh();
            return;
        }
        kind_.clear();
        presetRow_->hide();
        footer_->hide();
        canvas_->hide();
        maskPage_->setTarget(view_, path_, row, adjustmentTarget_);
        contentPage_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        maskPage_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        layerBody_->setCurrentWidget(maskPage_);
        setPage(LayerPage);
        stack_->show();
        maskTab_->setChecked(true);
        header_->setText(tr("Masks"));
        return;
    }
    adjustmentTarget_ = AdjustmentTarget::Content;
    pictureTab_->setChecked(true);
    if (!adjustment) {
        showLayer(row);
        return;
    }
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
    dynamicText_->showFor(nullptr, QString());
    adjustmentTarget_ = AdjustmentTarget::Content;
    maskPage_->footer()->hide();
    kind_.clear();
    if (preset_) {
        presetRow_->hide();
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
        pictureTab_->setIcon(icon(QStringLiteral("properties.document")));
        pictureTab_->setChecked(true);
        pictureTab_->setAccessibleName(tr("Document"));
        pictureTab_->setToolTip(tr("Document"));
        pictureTab_->show();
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
    adjustmentTarget_ = AdjustmentTarget::Content;
    maskPage_->footer()->hide();
    kind_.clear();
    if (preset_) {
        presetRow_->hide();
    }
    stack_->show();
    setPage(LayerPage);
    footer_->hide();
    canvas_->hide();

    const QString kind = pictura::type_api::readLayer(*view_, path_).isType
                             ? QStringLiteral("type")
                             : row.kind;
    const bool pixelKind = kind == QLatin1String("pixel")
        || kind == QLatin1String("background");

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

    layerBody_->setCurrentWidget(contentPage_);
    contentPage_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    maskPage_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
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
    maskPage_->setTarget(view_, path_, row, AdjustmentTarget::Content);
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
    presetRow_->setVisible(supported);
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
    if (kind_ == QLatin1String("gradient-map"))
        controls_->setGradientBlock(bytes(adjustment_block(*view_, path_)));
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
    if (preset_ && !presetRow_->isHidden() && view_ && !path_.isEmpty()) {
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
