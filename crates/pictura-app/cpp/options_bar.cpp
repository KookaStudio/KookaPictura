#include "options_bar.h"
#include "puppet_warp_editor.h"
#include <QtCore/QCoreApplication>
#include "localization.h"

#include "color_picker_dialog.h"
#include "icons.h"
#include "panels/brush_preset_picker.h"
#include "panels/numeric_field.h"
#include "preset_store.h"
#include "tool_presets.h"

#include "api/paint_bridge.h"
#include "api/engine_bridge.h"

#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtGui/QIcon>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>
#include <QtGui/QColor>
#include <QtGui/QPixmap>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

namespace pictura {

namespace {

struct ModeButton {
    SelectionMode mode;
    const char* label;
    const char* icon;
};

const ModeButton kModes[] = {
    {SelectionMode::New, "New selection", "select.mode.new"},
    {SelectionMode::Add, "Add to selection", "select.mode.add"},
    {SelectionMode::Subtract, "Subtract from selection", "select.mode.subtract"},
    {SelectionMode::Intersect, "Intersect with selection", "select.mode.intersect"},
};

// The vertical rule drawn after the tool icon on every page (D21).
QFrame* toolSeparator(QWidget* parent)
{
    auto* line = new QFrame(parent);
    line->setObjectName(QStringLiteral("optionsToolSeparator"));
    line->setFrameShape(QFrame::VLine);
    line->setFrameShadow(QFrame::Plain);
    line->setFixedWidth(1);
    line->setFixedHeight(18);
    line->setAttribute(Qt::WA_TransparentForMouseEvents);
    return line;
}

} // namespace

NumericFieldConfig OptionsBar::numericConfig(double lo, double hi, double step, int decimals,
                                             const QString& suffix, bool popup,
                                             const QString& name, bool allowFractional)
{
    NumericFieldConfig config;
    config.minimum = lo;
    config.maximum = hi;
    config.step = step;
    config.decimals = decimals;
    config.suffix = suffix;
    config.popup = popup;
    config.objectName = name;
    config.allowFractional = allowFractional;
    return config;
}

OptionsBar::OptionsBar(ToolController* controller, QWidget* parent)
    : QToolBar(QCoreApplication::translate("PicturaUi", "Options"), parent)
    , controller_(controller)
{
    setObjectName(QStringLiteral("optionsBar"));

    if (controller_) {
        paint_ = controller_->optionsFor<PaintOptions>(ToolId::Brush);
        selection_ = controller_->optionsFor<SelectionOptions>(ToolId::Marquee);
        crop_ = controller_->optionsFor<CropOptions>(ToolId::Crop);
        move_ = controller_->optionsFor<MoveGroup>(ToolId::Move);
        eyedropper_ = controller_->optionsFor<EyedropperGroup>(ToolId::Eyedropper);
        healing_ = controller_->optionsFor<HealingGroup>(ToolId::SpotHealingBrush);
        patch_ = controller_->optionsFor<PatchGroup>(ToolId::Patch);
        contentAware_ = controller_->optionsFor<ContentAwareMoveGroup>(ToolId::ContentAwareMove);
        redEye_ = controller_->optionsFor<RedEyeGroup>(ToolId::RedEye);
        colorReplace_ = controller_->optionsFor<ColorReplaceGroup>(ToolId::ColorReplacement);
        mixer_ = controller_->optionsFor<MixerGroup>(ToolId::MixerBrush);
        stamp_ = controller_->optionsFor<StampGroup>(ToolId::CloneStamp);
        eraser_ = controller_->optionsFor<EraserGroup>(ToolId::Eraser);
        backgroundErase_ = controller_->optionsFor<BackgroundEraseGroup>(ToolId::BackgroundEraser);
        magicErase_ = controller_->optionsFor<MagicEraseGroup>(ToolId::MagicEraser);
        artHistory_ = controller_->optionsFor<ArtHistoryGroup>(ToolId::ArtHistoryBrush);
        gradient_ = controller_->optionsFor<GradientGroup>(ToolId::Gradient);
        bucket_ = controller_->optionsFor<BucketGroup>(ToolId::PaintBucket);
        pen_ = controller_->optionsFor<PenGroup>(ToolId::Pen);
        shape_ = controller_->optionsFor<ShapeGroup>(ToolId::Rectangle);
        type_ = controller_->optionsFor<TypeGroup>(ToolId::HorizontalType);
        hand_ = controller_->optionsFor<HandGroup>(ToolId::Hand);
        zoom_ = controller_->optionsFor<ZoomGroup>(ToolId::Zoom);
    }

    stack_ = new QStackedWidget(this);
    // Page order follows allToolIds(), which matches ToolId's integer order, so
    // the stack index is the enum value. The Free Transform page is appended
    // after every tool page; the frame switches to it while a session is active.
    for (ToolId id : allToolIds()) {
        stack_->addWidget(buildPage(id));
    }
    stack_->addWidget(buildTransformPage());
    if (controller_) {
        puppetWarpPage_ = controller_->puppetWarpEditor()->buildOptions(stack_);
        stack_->addWidget(puppetWarpPage_);
    }
    addWidget(stack_);

    // The workspace switcher is a directly-positioned child pinned to the right
    // edge (resizeEvent), not a toolbar item, so a wide tool page can never push
    // it into the overflow `»`. The stack reserves right-side content margin so
    // no tool page renders underneath it.
    workspaceSwitcher_ = new QToolButton(this);
    workspaceSwitcher_->setObjectName(QStringLiteral("workspaceSwitcher"));
    workspaceSwitcher_->setProperty("picturaUserLabel", true);
    workspaceSwitcher_->setPopupMode(QToolButton::MenuButtonPopup);
    workspaceSwitcher_->setToolButtonStyle(Qt::ToolButtonTextOnly);
    workspaceSwitcher_->setAutoRaise(true);
    workspaceSwitcher_->setFocusPolicy(Qt::NoFocus);
    connect(workspaceSwitcher_, &QToolButton::clicked, workspaceSwitcher_, &QToolButton::showMenu);
    if (controller_) {
        showTool(controller_->presentedTool());
        connect(controller_, &ToolController::samplerToolPresentationChanged,
                this, &OptionsBar::showActivePage);
        // A Free Transform session switches the bar to its own page and back.
        // The Move tool's Show Transform Controls box keeps the Move page while
        // idle or mid-gesture; a released changed gesture becomes a pending
        // session, so the same switch shows the transform page. The page's
        // fields re-read the session on every change.
        connect(controller_, &ToolController::transformChanged, this, [this]() {
            showActivePage();
            refreshTransformPage();
        });
    }
}

void OptionsBar::resizeEvent(QResizeEvent* event)
{
    QToolBar::resizeEvent(event);
    layoutRightEdge();
}

void OptionsBar::layoutRightEdge()
{
    if (!workspaceSwitcher_) {
        return;
    }
    constexpr int kMargin = 4;
    // Stylesheet 4 px left + 18 px chevron padding + 1 px border; the macOS hint omits them.
    constexpr int kChrome = 4 + 18 + 2;
    const QSize hint = workspaceSwitcher_->sizeHint();
    const int textWidth = workspaceSwitcher_->fontMetrics().horizontalAdvance(
        workspaceSwitcher_->text());
    const int wanted = qMax(hint.width(), textWidth + kChrome);
    const int switcherWidth = qMin(wanted, qMax(0, width() - 2 * kMargin));
    int left = width() - switcherWidth - kMargin;
    workspaceSwitcher_->setGeometry(left, (height() - hint.height()) / 2, switcherWidth,
                                    hint.height());
    if (trailing_) {
        const QSize size = trailing_->sizeHint();
        left = qMax(0, left - size.width() - kMargin);
        trailing_->setGeometry(left, (height() - size.height()) / 2, size.width(), size.height());
    }
    if (stack_) {
        const int reserve = qMax(0, left - kMargin);
        if (stack_->maximumWidth() != reserve) {
            stack_->setMaximumWidth(reserve);
        }
    }
}

void OptionsBar::setTrailingWidget(QWidget* widget)
{
    if (trailing_ && trailing_ != widget) {
        trailing_->hide();
    }
    trailing_ = widget;
    if (widget) {
        widget->setParent(this);
        widget->show();
    }
    if (isVisible()) {
        layoutRightEdge();
    }
}

void OptionsBar::setWorkspaceMenu(QMenu* menu)
{
    if (workspaceSwitcher_) {
        workspaceSwitcher_->setMenu(menu);
    }
}

void OptionsBar::setActiveWorkspace(const QString& name)
{
    if (workspaceSwitcher_) {
        workspaceSwitcher_->setText(name);
        // Unshown, the bar has no width: a layout would shrink the window's minimum.
        if (isVisible()) {
            layoutRightEdge();
        }
    }
}

QWidget* OptionsBar::buildPage(ToolId id)
{
    QWidget* page = buildPageBody(id);
    if (page) {
        if (auto* layout = qobject_cast<QHBoxLayout*>(page->layout())) {
            layout->insertWidget(1, toolSeparator(page));
        }
    }
    return page;
}
QWidget* OptionsBar::buildPageBody(ToolId id)
{
    switch (id) {
    case ToolId::Lasso:
    case ToolId::PolygonalLasso:
    case ToolId::MagneticLasso:
    case ToolId::Marquee:
    case ToolId::EllipticalMarquee:
    case ToolId::SingleRowMarquee:
    case ToolId::SingleColumnMarquee:
        return buildSelectionPage(id);
    case ToolId::MagicWand:
        return buildWandPage(id);
    case ToolId::Crop:
    case ToolId::Slice:
        return buildCropPage(id);
    case ToolId::PerspectiveCrop:
        return buildPerspectiveCropPage(id);
    case ToolId::Eyedropper:
        return buildEyedropperPage(id);
    case ToolId::ColorSampler:
    case ToolId::Ruler:
    case ToolId::Note:
        return buildAnnotationPage(id);
    case ToolId::Count:
        return buildCountPage(id);
    case ToolId::QuickSelection:
        return buildCombinePage(id, true);
    case ToolId::Brush:
    case ToolId::Pencil:
        return buildPaintPage(id);
    case ToolId::SpotHealingBrush:
    case ToolId::HealingBrush:
        return buildHealingPage(id);
    case ToolId::Patch:
        return buildPatchPage(id);
    case ToolId::ContentAwareMove:
        return buildContentAwareMovePage(id);
    case ToolId::RedEye:
        return buildRedEyePage(id);
    case ToolId::ColorReplacement:
        return buildColorReplacementPage(id);
    case ToolId::MixerBrush:
        return buildMixerBrushPage(id);
    case ToolId::CloneStamp:
    case ToolId::PatternStamp:
        return buildStampPage(id);
    case ToolId::HistoryBrush:
        return buildHistoryBrushPage(id);
    case ToolId::ArtHistoryBrush:
        return buildArtHistoryBrushPage(id);
    case ToolId::Eraser:
        return buildEraserPage(id);
    case ToolId::BackgroundEraser:
        return buildBackgroundEraserPage(id);
    case ToolId::MagicEraser:
        return buildMagicEraserPage(id);
    case ToolId::Blur:
    case ToolId::Sharpen:
    case ToolId::Smudge:
        return buildRetouchPage(id);
    case ToolId::Dodge:
    case ToolId::Burn:
    case ToolId::Sponge:
        return buildTonePage(id);
    case ToolId::Gradient:
        return buildGradientPage(id);
    case ToolId::PaintBucket:
        return buildPaintBucketPage(id);
    case ToolId::Pen:
    case ToolId::FreeformPen:
    case ToolId::PathSelection:
    case ToolId::DirectSelection:
        return buildPenPage(id);
    case ToolId::RotateView:
        return buildRotateViewPage(id);
    case ToolId::Hand:
        return buildHandPage(id);
    case ToolId::Zoom:
        return buildZoomPage(id);
    case ToolId::Move:
        return buildMovePage(id);
    case ToolId::Rectangle:
    case ToolId::RoundedRectangle:
    case ToolId::Ellipse:
    case ToolId::Polygon:
    case ToolId::Line:
    case ToolId::CustomShape:
        return buildShapePage(id);
    case ToolId::HorizontalType:
    case ToolId::VerticalType:
    case ToolId::HorizontalTypeMask:
    case ToolId::VerticalTypeMask:
        return buildTypePage(id);
    default: {
        auto* page = new QWidget(stack_);
        auto* layout = new QHBoxLayout(page);
        layout->setContentsMargins(4, 2, 4, 2);
        layout->addWidget(toolButton(id, page));
        layout->addStretch(1);
        return page;
    }
    }
}

SelectionOptions* OptionsBar::selectionGroupFor(ToolId id) const
{
    if (controller_) {
        if (SelectionOptions* group = controller_->optionsFor<SelectionOptions>(id)) {
            return group;
        }
    }
    return selection_;
}

QWidget* OptionsBar::buildCombinePage(ToolId id, bool withTolerance)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    SelectionOptions* group = selectionGroupFor(id);
    // Quick Selection has no Intersect mode in CS6.
    QButtonGroup* modes = addModeButtons(layout, page, group, id != ToolId::QuickSelection);
    if (id == ToolId::QuickSelection && group) {
        // Keep the Quick Selection page's Add button in step with the tool's
        // New-to-Add switch. QPointer guards the widgets if the bar dies first.
        QPointer<QButtonGroup> modesPtr(modes);
        group->combineModeChanged = [modesPtr](SelectionMode mode) {
            if (!modesPtr) {
                return;
            }
            for (QAbstractButton* button : modesPtr->buttons()) {
                button->setChecked(button->property("selectionMode").toInt() == int(mode));
            }
        };
    }

    if (withTolerance && controller_ && group) {
        auto* spin = new NumericField(QCoreApplication::translate("PicturaUi", "Tolerance"),
                                      numericConfig(0, 255, 1, 0, QString(), true,
                                                    QStringLiteral("optionsTolerance")),
                                      page);
        spin->setValue(group->tolerance());
        layout->addWidget(spin);
        connect(spin, &NumericField::valueChanged, this,
                [group](double value) { group->setTolerance(qRound(value)); });
    }

    if (id == ToolId::QuickSelection) {
        // ponytail: the brush pop-up and Refine Edge are deferred; Sample All
        // Layers and Auto-Enhance have no engine behind them, so they are shown
        // checked but disabled rather than as silent no-ops.
        auto* sample = new QCheckBox(QCoreApplication::translate("PicturaUi", "Sample All Layers"), page);
        sample->setChecked(true);
        sample->setEnabled(false);
        sample->setToolTip(
            QCoreApplication::translate("PicturaUi", "Not modelled: the wand samples the visible composite."));
        layout->addWidget(sample);
        auto* enhance = new QCheckBox(QCoreApplication::translate("PicturaUi", "Auto-Enhance"), page);
        enhance->setChecked(true);
        enhance->setEnabled(false);
        enhance->setToolTip(
            QCoreApplication::translate("PicturaUi", "Not modelled: Quick Selection has no edge-flow refinement."));
        layout->addWidget(enhance);
    }

    layout->addStretch(1);
    return page;
}

QWidget* OptionsBar::buildWandPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    SelectionOptions* group = selectionGroupFor(id);
    addModeButtons(layout, page, group, true);

    auto* tolerance = new NumericField(QCoreApplication::translate("PicturaUi", "Tolerance"),
                                       numericConfig(0, 255, 1, 0, QString(), true,
                                                     QStringLiteral("optionsTolerance")),
                                       page);
    tolerance->setValue(group ? group->tolerance() : 32);
    layout->addWidget(tolerance);
    if (controller_ && group) {
        connect(tolerance, &NumericField::valueChanged, this,
                [group](double value) { group->setTolerance(qRound(value)); });
    }

    auto* contiguous = new QCheckBox(QCoreApplication::translate("PicturaUi", "Contiguous"), page);
    contiguous->setChecked(group ? group->contiguous() : true);
    layout->addWidget(contiguous);
    if (controller_ && group) {
        connect(contiguous, &QCheckBox::toggled, this,
                [group](bool on) { group->setContiguous(on); });
    }

    // ponytail: the wand samples the visible composite, so Sample All Layers
    // stays visible but disabled; Anti-alias uses the inferred boundary ramp.
    auto* antiAlias = new QCheckBox(QCoreApplication::translate("PicturaUi", "Anti-alias"), page);
    antiAlias->setObjectName(QStringLiteral("optionsWandAntiAlias"));
    antiAlias->setChecked(group ? group->antiAlias() : true);
    antiAlias->setToolTip(
        QCoreApplication::translate("PicturaUi", "Anti-aliased edge (inferred colour-distance coverage)."));
    layout->addWidget(antiAlias);
    if (controller_ && group) {
        connect(antiAlias, &QCheckBox::toggled, this,
                [group](bool on) { group->setAntiAlias(on); });
    }
    auto* sample = new QCheckBox(QCoreApplication::translate("PicturaUi", "Sample All Layers"), page);
    sample->setObjectName(QStringLiteral("optionsWandSampleAllLayers"));
    sample->setChecked(group ? group->sampleAllLayers() : true);
    sample->setEnabled(false);
    sample->setToolTip(QCoreApplication::translate("PicturaUi", "Not modelled: the wand samples the visible composite."));
    layout->addWidget(sample);

    addRefineEdgeButton(layout, page);
    layout->addStretch(1);
    return page;
}

QButtonGroup* OptionsBar::addModeButtons(QHBoxLayout* layout, QWidget* page,
                                         SelectionOptions* group, bool withIntersect)
{
    auto* buttons = new QButtonGroup(page);
    buttons->setExclusive(true);
    for (const ModeButton& modeButton : kModes) {
        if (!withIntersect && modeButton.mode == SelectionMode::Intersect) {
            continue;
        }
        auto* button = new QToolButton(page);
        button->setIcon(icon(QString::fromLatin1(modeButton.icon)));
        button->setIconSize(QSize(18, 18));
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setToolTip(QString::fromLatin1(modeButton.label));
        button->setCheckable(true);
        button->setProperty("selectionMode", int(modeButton.mode));
        button->setChecked(controller_ && group && group->combineMode() == modeButton.mode);
        buttons->addButton(button);
        layout->addWidget(button);
        if (controller_ && group) {
            connect(button, &QToolButton::clicked, this,
                    [group, modeButton]() { group->setCombineMode(modeButton.mode); });
        }
    }
    return buttons;
}

QWidget* OptionsBar::buildSelectionPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    SelectionOptions* group = selectionGroupFor(id);
    addModeButtons(layout, page, group, true);

    auto* feather = new NumericField(
        QCoreApplication::translate("PicturaUi", "Feather"),
        numericConfig(0.0, 250.0, 1.0, 1, QStringLiteral("px"), false,
                      QStringLiteral("optionsFeather")),
        page);
    feather->setValue(group ? group->feather() : 0.0);
    layout->addWidget(feather);
    if (controller_ && group) {
        connect(feather, &NumericField::valueChanged, this,
                [group](double value) { group->setFeather(value); });
    }

    const bool isMarquee = id == ToolId::Marquee || id == ToolId::EllipticalMarquee;
    if (isMarquee) {
        layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Style"), page));
        auto* styleCombo = new QComboBox(page);
        styleCombo->addItem(QCoreApplication::translate("PicturaUi", "Normal"), int(MarqueeStyle::Normal));
        styleCombo->addItem(QCoreApplication::translate("PicturaUi", "Fixed Ratio"), int(MarqueeStyle::FixedRatio));
        styleCombo->addItem(QCoreApplication::translate("PicturaUi", "Fixed Size"), int(MarqueeStyle::FixedSize));
        layout->addWidget(styleCombo);

        // ponytail: 1:1 and 100x100 are inferred defaults (CS6 Help does not
        // state shipped values); the in/cm unit combo is deferred, so size is px.
        auto* ratioBox = new QWidget(page);
        auto* ratioLayout = new QHBoxLayout(ratioBox);
        ratioLayout->setContentsMargins(0, 0, 0, 0);
        auto* ratioW = new NumericField(QString(),
                                        numericConfig(0.1, 100.0, 0.1, 1, QString(), true,
                                                      QStringLiteral("optionsRatioW")),
                                        ratioBox);
        ratioW->setValue(group ? group->fixedRatioWidth() : 1.0);
        auto* ratioH = new NumericField(QString(),
                                        numericConfig(0.1, 100.0, 0.1, 1, QString(), true,
                                                      QStringLiteral("optionsRatioH")),
                                        ratioBox);
        ratioH->setValue(group ? group->fixedRatioHeight() : 1.0);
        ratioLayout->addWidget(ratioW);
        ratioLayout->addWidget(new QLabel(QStringLiteral(":"), ratioBox));
        ratioLayout->addWidget(ratioH);
        ratioBox->setToolTip(QCoreApplication::translate("PicturaUi", "Inferred default 1:1."));
        layout->addWidget(ratioBox);

        auto* sizeBox = new QWidget(page);
        auto* sizeLayout = new QHBoxLayout(sizeBox);
        sizeLayout->setContentsMargins(0, 0, 0, 0);
        auto* sizeW = new NumericField(QString(),
                                       numericConfig(1, 10000, 1, 0, QString(), true,
                                                     QStringLiteral("optionsSizeW")),
                                       sizeBox);
        sizeW->setValue(group ? group->fixedSizeWidth() : 100);
        auto* sizeH = new NumericField(QString(),
                                       numericConfig(1, 10000, 1, 0, QString(), true,
                                                     QStringLiteral("optionsSizeH")),
                                       sizeBox);
        sizeH->setValue(group ? group->fixedSizeHeight() : 100);
        sizeLayout->addWidget(sizeW);
        sizeLayout->addWidget(new QLabel(QStringLiteral("x"), sizeBox));
        sizeLayout->addWidget(sizeH);
        sizeBox->setToolTip(
            QCoreApplication::translate("PicturaUi", "Inferred default 100x100 px; non-pixel units are deferred."));
        layout->addWidget(sizeBox);

        if (controller_ && group) {
            connect(ratioW, &NumericField::valueChanged, this, [group, ratioH](double v) {
                group->setFixedRatio(v, ratioH->value());
            });
            connect(ratioH, &NumericField::valueChanged, this, [group, ratioW](double v) {
                group->setFixedRatio(ratioW->value(), v);
            });
            connect(sizeW, &NumericField::valueChanged, this, [group, sizeH](double v) {
                group->setFixedSize(qRound(v), qRound(sizeH->value()));
            });
            connect(sizeH, &NumericField::valueChanged, this, [group, sizeW](double v) {
                group->setFixedSize(qRound(sizeW->value()), qRound(v));
            });
        }

        const auto applyStyleVisibility = [ratioBox, sizeBox](int style) {
            ratioBox->setVisible(style == int(MarqueeStyle::FixedRatio));
            sizeBox->setVisible(style == int(MarqueeStyle::FixedSize));
        };
        const int initialStyle =
            group ? int(group->marqueeStyle()) : int(MarqueeStyle::Normal);
        styleCombo->setCurrentIndex(styleCombo->findData(initialStyle));
        applyStyleVisibility(initialStyle);
        if (controller_ && group) {
            connect(styleCombo, &QComboBox::currentIndexChanged, this,
                    [group, styleCombo, applyStyleVisibility](int) {
                        const int style = styleCombo->currentData().toInt();
                        group->setMarqueeStyle(static_cast<MarqueeStyle>(style));
                        applyStyleVisibility(style);
                    });
        }
    }

    if (id == ToolId::MagneticLasso) {
        addMagneticFields(layout, page, group);
    }

    if (id != ToolId::Marquee && id != ToolId::SingleRowMarquee
        && id != ToolId::SingleColumnMarquee) {
        auto* antiAlias = new QCheckBox(QCoreApplication::translate("PicturaUi", "Anti-alias"), page);
        antiAlias->setObjectName(QStringLiteral("optionsSelectionAntiAlias"));
        antiAlias->setChecked(group ? group->antiAlias() : true);
        antiAlias->setToolTip(QCoreApplication::translate("PicturaUi", "Anti-aliased edge (inferred coverage); set before making the selection."));
        layout->addWidget(antiAlias);
        if (controller_ && group) {
            connect(antiAlias, &QCheckBox::toggled, this,
                    [group](bool on) { group->setAntiAlias(on); });
        }
    }

    addRefineEdgeButton(layout, page);
    layout->addStretch(1);
    return page;
}

void OptionsBar::addRefineEdgeButton(QHBoxLayout* layout, QWidget* page)
{
    auto* button = new QToolButton(page);
    button->setObjectName(QStringLiteral("optionsRefineEdge"));
    button->setText(QCoreApplication::translate("PicturaUi", "Select and Mask…"));
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus);
    button->setToolTip(QCoreApplication::translate("PicturaUi", "Refine Edge (Ctrl+Alt+R)"));
    // The frame enables it when Refine Edge is available (a non-empty
    // selection), matching the Select menu row.
    button->setEnabled(false);
    connect(button, &QToolButton::clicked, this, &OptionsBar::refineEdgeRequested);
    refineEdgeButtons_.push_back(button);
    layout->addWidget(button);
}

void OptionsBar::setRefineEdgeEnabled(bool enabled)
{
    for (QToolButton* button : refineEdgeButtons_) {
        button->setEnabled(enabled);
    }
}

void OptionsBar::setWarpTextEnabled(bool enabled)
{
    for (QToolButton* button : warpTextButtons_) {
        button->setEnabled(enabled);
    }
}

void OptionsBar::addMagneticFields(QHBoxLayout* layout, QWidget* page, SelectionOptions* group)
{
    auto* width = new NumericField(QCoreApplication::translate("PicturaUi", "Width"),
                                   numericConfig(1, 256, 1, 0, QStringLiteral("px"), true,
                                                 QStringLiteral("optionsMagneticWidth")),
                                   page);
    auto* contrast = new NumericField(QCoreApplication::translate("PicturaUi", "Contrast"),
                                      numericConfig(1, 100, 1, 0, QStringLiteral("%"), true,
                                                    QStringLiteral("optionsMagneticContrast")),
                                      page);
    auto* frequency = new NumericField(QCoreApplication::translate("PicturaUi", "Frequency"),
                                       numericConfig(0, 100, 1, 0, QString(), true,
                                                     QStringLiteral("optionsMagneticFrequency")),
                                       page);
    layout->addWidget(width);
    layout->addWidget(contrast);
    layout->addWidget(frequency);
    if (controller_ && group) {
        width->setValue(group->magneticWidth());
        contrast->setValue(group->magneticContrast());
        frequency->setValue(group->magneticFrequency());
        connect(width, &NumericField::valueChanged, this,
                [group](double v) { group->setMagneticWidth(qRound(v)); });
        connect(contrast, &NumericField::valueChanged, this,
                [group](double v) { group->setMagneticContrast(qRound(v)); });
        connect(frequency, &NumericField::valueChanged, this,
                [group](double v) { group->setMagneticFrequency(qRound(v)); });
        // `[` / `]` change the width from the keyboard.
        connect(controller_, &ToolController::magneticWidthChanged, width,
                [width](int v) { width->setValue(v); });
    }
    // ponytail: pen pressure is not read, so Stylus Pressure is shown off and
    // disabled rather than as a silent no-op.
    auto* pressure = new QCheckBox(QCoreApplication::translate("PicturaUi", "Stylus Pressure"), page);
    pressure->setEnabled(false);
    pressure->setToolTip(QCoreApplication::translate("PicturaUi", "Not modelled: tablet pressure is not read."));
    layout->addWidget(pressure);
}

QWidget* OptionsBar::buildHealingPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    addBrushTipFields(layout, page);

    const bool spot = id == ToolId::SpotHealingBrush;
    const auto update = [this](auto edit) {
        if (!healing_) return;
        HealingOptions options = healing_->get();
        edit(options);
        healing_->set(options);
    };
    auto* mode = new QComboBox(page);
    mode->setObjectName(spot ? QStringLiteral("optionsSpotHealingMode") : QStringLiteral("optionsHealingMode"));
    for (const char* name : {"Normal", "Replace", "Multiply", "Screen", "Darken", "Lighten", "Color", "Luminosity"})
        mode->addItem(QCoreApplication::translate("PicturaUi", name));
    if (healing_) mode->setCurrentIndex(spot ? healing_->get().spotMode : healing_->get().mode);
    connect(mode, &QComboBox::currentIndexChanged, this, [update, spot](int index) {
        update([spot, index](HealingOptions& o) { (spot ? o.spotMode : o.mode) = index; });
    });
    layout->addWidget(mode);

    if (id == ToolId::SpotHealingBrush) {
        layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Type"), page));
        auto* combo = new QComboBox(page);
        combo->setObjectName(QStringLiteral("optionsSpotHealingType"));
        combo->addItem(QCoreApplication::translate("PicturaUi", "Proximity Match"));
        combo->addItem(QCoreApplication::translate("PicturaUi", "Create Texture"));
        combo->addItem(QCoreApplication::translate("PicturaUi", "Content-Aware"));
        if (controller_) {
            combo->setCurrentIndex(healing_->get().spotType);
            connect(combo, &QComboBox::currentIndexChanged, this,
                    [this](int index) {
                        HealingOptions o = healing_->get();
                        o.spotType = index;
                        healing_->set(o);
                    });
        }
        layout->addWidget(combo);
        auto* all = new QCheckBox(QCoreApplication::translate("PicturaUi", "Sample All Layers"), page);
        all->setObjectName(QStringLiteral("optionsSpotHealingSampleAll"));
        if (healing_) all->setChecked(healing_->get().spotSampleAll);
        connect(all, &QCheckBox::toggled, this, [update](bool on) {
            update([on](HealingOptions& o) { o.spotSampleAll = on; });
        });
        layout->addWidget(all);
    } else {
        auto* source = new QComboBox(page);
        source->setObjectName(QStringLiteral("optionsHealingSource"));
        source->addItem(QCoreApplication::translate("PicturaUi", "Sampled"));
        source->addItem(QCoreApplication::translate("PicturaUi", "Pattern"));
        if (healing_) source->setCurrentIndex(healing_->get().source);
        layout->addWidget(source);
        auto* pattern = new QComboBox(page);
        pattern->setObjectName(QStringLiteral("optionsHealingPattern"));
        pattern->setIconSize(QSize(20, 20));
        auto& store = PresetStore::current();
        auto rebuild = [pattern, this, &store] {
            const QSignalBlocker block(pattern);
            pattern->clear();
            const auto selection = healing_->get();
            int current = -1;
            for (const auto& item : store.rows(PresetType::Patterns)) {
                const int index = item.values.value(QStringLiteral("index")).toInt(-1);
                if ((index >= 0 && selection.patternPreset.isEmpty() && index == selection.pattern)
                    || (index < 0 && selection.patternPreset == item.native)) current = pattern->count();
                pattern->addItem(index >= 0 ? patternIcon(index) : QIcon(QPixmap::fromImage(item.preview)), item.name, index);
                if (index < 0) pattern->setItemData(pattern->count() - 1, item.native, Qt::UserRole + 1);
            }
            pattern->setCurrentIndex(current);
        };
        if (healing_) rebuild();
        connect(&store, &PresetStore::changed, this, [rebuild](int kind) {
            if (kind == int(PresetType::Patterns)) rebuild();
        });
        connect(pattern, &QComboBox::currentIndexChanged, this, [update, pattern](int i) {
            const int index = i < 0 ? -1 : pattern->itemData(i).toInt();
            const auto data = i < 0 ? QByteArray() : pattern->itemData(i, Qt::UserRole + 1).toByteArray();
            update([index, data](HealingOptions& o) { o.pattern = index; o.patternPreset = data; });
        });
        pattern->setEnabled(source->currentIndex() == 1);
        connect(source, &QComboBox::currentIndexChanged, this, [update, pattern](int i) {
            pattern->setEnabled(i == 1);
            update([i](HealingOptions& o) { o.source = i; });
        });
        layout->addWidget(pattern);
        auto* check = new QCheckBox(QCoreApplication::translate("PicturaUi", "Aligned"), page);
        check->setObjectName(QStringLiteral("optionsHealingAligned"));
        if (controller_) {
            check->setChecked(healing_->get().aligned);
            connect(check, &QCheckBox::toggled, this,
                    [this](bool on) {
                        HealingOptions o = healing_->get();
                        o.aligned = on;
                        healing_->set(o);
                    });
        }
        layout->addWidget(check);
        auto* sample = new QComboBox(page);
        sample->setObjectName(QStringLiteral("optionsHealingSample"));
        for (const char* name : {"Current Layer", "Current And Below", "All Layers"})
            sample->addItem(QCoreApplication::translate("PicturaUi", name));
        if (healing_) sample->setCurrentIndex(healing_->get().sample);
        auto* ignore = new QCheckBox(QCoreApplication::translate("PicturaUi", "Ignore Adjustment Layers"), page);
        ignore->setObjectName(QStringLiteral("optionsHealingIgnoreAdjustments"));
        if (healing_) ignore->setChecked(healing_->get().ignoreAdjustments);
        ignore->setEnabled(sample->currentIndex() == 2);
        connect(sample, &QComboBox::currentIndexChanged, this, [update, ignore](int i) {
            ignore->setEnabled(i == 2);
            update([i](HealingOptions& o) { o.sample = i; });
        });
        connect(ignore, &QCheckBox::toggled, this, [update](bool on) {
            update([on](HealingOptions& o) { o.ignoreAdjustments = on; });
        });
        layout->addWidget(sample);
        layout->addWidget(ignore);
    }

    layout->addStretch(1);
    return page;
}

// The Count (Extended) options bar: the running total, the count-group dropdown
// with its eye / new / delete controls, Clear, the group colour swatch, and the
// marker and label sizes.
QWidget* OptionsBar::buildCountPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    auto* total = new QLabel(page);
    total->setObjectName(QStringLiteral("optionsCountTotal"));
    layout->addWidget(total);

    auto* group = new QComboBox(page);
    group->setObjectName(QStringLiteral("optionsCountGroup"));
    group->setProperty("picturaUserLabel", true);
    group->setMinimumWidth(130);
    layout->addWidget(group);
    auto* eye = new QToolButton(page);
    eye->setObjectName(QStringLiteral("optionsCountVisible"));
    eye->setCheckable(true);
    eye->setToolTip(QCoreApplication::translate("PicturaUi", "Toggle count group visibility"));
    layout->addWidget(eye);

    auto* addGroup = new QToolButton(page);
    addGroup->setObjectName(QStringLiteral("optionsCountAddGroup"));
    addGroup->setIcon(icon(QStringLiteral("count.newGroup")));
    addGroup->setToolTip(QCoreApplication::translate("PicturaUi", "Create a count group"));
    layout->addWidget(addGroup);

    auto* delGroup = new QToolButton(page);
    delGroup->setObjectName(QStringLiteral("optionsCountDeleteGroup"));
    delGroup->setIcon(icon(QStringLiteral("layers.delete")));
    delGroup->setToolTip(QCoreApplication::translate("PicturaUi", "Delete the count group"));
    layout->addWidget(delGroup);

    auto* clear = new QToolButton(page);
    clear->setObjectName(QStringLiteral("optionsCountClear"));
    clear->setText(QCoreApplication::translate("PicturaUi", "Clear"));
    clear->setToolTip(QCoreApplication::translate("PicturaUi", "Reset the active group's count to 0"));
    layout->addWidget(clear);

    auto* color = new QToolButton(page);
    color->setObjectName(QStringLiteral("optionsCountColor"));
    color->setToolTip(QCoreApplication::translate("PicturaUi", "Count group colour"));
    layout->addWidget(color);

    auto* marker = new NumericField(
        QCoreApplication::translate("PicturaUi", "Marker Size"),
        numericConfig(1, 10, 1, 0, QString(), true, QStringLiteral("optionsCountMarkerSize")),
        page);
    layout->addWidget(marker);
    auto* label = new NumericField(
        QCoreApplication::translate("PicturaUi", "Label Size"),
        numericConfig(8, 72, 1, 0, QString(), true, QStringLiteral("optionsCountLabelSize")),
        page);
    layout->addWidget(label);

    if (controller_) {
        const auto refresh = [this, total, group, eye, addGroup, delGroup, clear, color, marker,
                              label]() {
            PictureView* v = controller_->view();
            const bool have = v && v->has_document();
            const int groups = have ? count_group_count(*v) : 0;
            const int active = have ? count_active_group(*v) : 0;
            {
                const QSignalBlocker block(group);
                group->clear();
                for (int g = 0; g < groups; ++g) {
                    group->addItem(count_group_name(*v, g));
                }
                if (active >= 0 && active < group->count()) {
                    group->setCurrentIndex(active);
                }
            }
            const bool hasGroup = have && active >= 0 && active < groups;
            total->setText(hasGroup
                               ? QCoreApplication::translate("PicturaUi", "Count: %1").arg(count_group_total(*v, active))
                               : QCoreApplication::translate("PicturaUi", "Count:"));
            const bool visible = hasGroup && count_group_visible(*v, active);
            eye->setChecked(visible);
            eye->setIcon(icon(visible ? QStringLiteral("layers.eyeOn")
                                      : QStringLiteral("layers.eyeOff")));
            delGroup->setEnabled(groups > 1);
            clear->setEnabled(hasGroup);
            marker->setEnabled(hasGroup);
            label->setEnabled(hasGroup);
            color->setEnabled(hasGroup);
            if (hasGroup) {
                QPixmap swatch(18, 18);
                swatch.fill(QColor(QRgb(count_group_color(*v, active))));
                color->setIcon(QIcon(swatch));
                const QSignalBlocker b1(marker);
                const QSignalBlocker b2(label);
                marker->setValue(count_group_marker_size(*v, active));
                label->setValue(count_group_label_size(*v, active));
            }
        };

        connect(group, &QComboBox::currentIndexChanged, this, [this, refresh](int index) {
            if (PictureView* v = controller_->view(); v && index >= 0) {
                count_set_active_group(*v, index);
            }
            refresh();
        });
        connect(eye, &QToolButton::toggled, this, [this, refresh](bool on) {
            if (PictureView* v = controller_->view()) {
                count_set_visible(*v, count_active_group(*v), on);
            }
            refresh();
        });
        connect(addGroup, &QToolButton::clicked, this, [this, refresh]() {
            PictureView* v = controller_->view();
            if (!v) {
                return;
            }
            const int n = count_group_count(*v) + 1;
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, QCoreApplication::translate("PicturaUi", "Count Group Name"), QCoreApplication::translate("PicturaUi", "Count Group Name:"),
                QLineEdit::Normal, QStringLiteral("Count Group %1").arg(n), &ok);
            if (ok && !name.isEmpty()) {
                count_add_group(*v, name);
            }
            refresh();
        });
        connect(delGroup, &QToolButton::clicked, this, [this, refresh]() {
            if (PictureView* v = controller_->view()) {
                count_remove_group(*v, count_active_group(*v));
            }
            refresh();
        });
        connect(clear, &QToolButton::clicked, this, [this, refresh]() {
            if (PictureView* v = controller_->view()) {
                count_clear(*v);
            }
            refresh();
        });
        connect(color, &QToolButton::clicked, this, [this, refresh]() {
            PictureView* v = controller_->view();
            if (!v) {
                return;
            }
            const int active = count_active_group(*v);
            const QColor chosen = ColorPickerDialog::getColor(
                QColor(QRgb(count_group_color(*v, active))), this,
                QCoreApplication::translate("PicturaUi", "Count Group Color"));
            if (chosen.isValid()) {
                count_set_color(*v, active, chosen.rgb() & 0xffffff);
            }
            refresh();
        });
        connect(marker, &NumericField::valueChanged, this, [this, refresh](double value) {
            if (PictureView* v = controller_->view()) {
                count_set_marker_size(*v, count_active_group(*v), qRound(value));
            }
            refresh();
        });
        connect(label, &NumericField::valueChanged, this, [this, refresh](double value) {
            if (PictureView* v = controller_->view()) {
                count_set_label_size(*v, count_active_group(*v), qRound(value));
            }
            refresh();
        });
        connect(controller_, &ToolController::countChanged, this, [refresh]() { refresh(); });
        refresh();
    }

    layout->addStretch(1);
    return page;
}

// CS6's Patch bar, left to right: the selection combine buttons, the Patch
// mode, the Source/Destination pair, Transparent, and Use Pattern. Source,
// Destination, and Transparent describe sampling from the drag, which
// Content-Aware does not do, so they disable together with it.
// ponytail: no Adaptation or Sample All Layers; Use Pattern is shown disabled.
QWidget* OptionsBar::buildPatchPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addModeButtons(layout, page, selectionGroupFor(id), true);

    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Patch:"), page));
    auto* mode = new QComboBox(page);
    mode->setObjectName(QStringLiteral("optionsPatchMode"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Normal"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Content-Aware"));
    layout->addWidget(mode);

    auto* direction = new QButtonGroup(page);
    direction->setExclusive(true);
    auto* source = new QToolButton(page);
    source->setObjectName(QStringLiteral("optionsPatchSource"));
    source->setText(QCoreApplication::translate("PicturaUi", "Source"));
    source->setToolTip(QCoreApplication::translate("PicturaUi", "The selection is the flaw; drag it onto the pixels to "
                                      "repair it with"));
    auto* destination = new QToolButton(page);
    destination->setObjectName(QStringLiteral("optionsPatchDestination"));
    destination->setText(QCoreApplication::translate("PicturaUi", "Destination"));
    destination->setToolTip(QCoreApplication::translate("PicturaUi", "The selection is good material; drag it onto the "
                                           "area to repair"));
    for (QToolButton* button : {source, destination}) {
        button->setCheckable(true);
        button->setAutoRaise(true);
        direction->addButton(button);
        layout->addWidget(button);
    }

    auto* transparent = new QCheckBox(QCoreApplication::translate("PicturaUi", "Transparent"), page);
    transparent->setObjectName(QStringLiteral("optionsPatchTransparent"));
    transparent->setToolTip(QCoreApplication::translate("PicturaUi", "Transfer only the source's texture, keeping the "
                                           "patched area's own colour"));
    layout->addWidget(transparent);

    auto* usePattern = new QToolButton(page);
    usePattern->setText(QCoreApplication::translate("PicturaUi", "Use Pattern"));
    usePattern->setToolTip(QCoreApplication::translate("PicturaUi", "Use Pattern: not implemented yet"));
    usePattern->setEnabled(false);
    layout->addWidget(usePattern);

    const auto syncEnabled = [source, destination, transparent](bool contentAware) {
        source->setEnabled(!contentAware);
        destination->setEnabled(!contentAware);
        transparent->setEnabled(!contentAware);
    };
    if (controller_) {
        mode->setCurrentIndex(patch_->get().contentAware ? 1 : 0);
        (patch_->get().destination ? destination : source)->setChecked(true);
        transparent->setChecked(patch_->get().transparent);
        connect(mode, &QComboBox::currentIndexChanged, this, [this, syncEnabled](int index) {
            PatchOptions o = patch_->get();
            o.contentAware = index == 1;
            patch_->set(o);
            syncEnabled(index == 1);
        });
        connect(destination, &QToolButton::toggled, this, [this](bool on) {
            PatchOptions o = patch_->get();
            o.destination = on;
            patch_->set(o);
        });
        connect(transparent, &QCheckBox::toggled, this, [this](bool on) {
            PatchOptions o = patch_->get();
            o.transparent = on;
            patch_->set(o);
        });
    } else {
        source->setChecked(true);
    }
    syncEnabled(mode->currentIndex() == 1);

    layout->addStretch(1);
    return page;
}

// CS6's Content-Aware Move bar: the selection combine buttons, Mode (Move /
// Extend), Adaptation (Very Strict … Very Loose, default Medium), and Sample
// All Layers.
// ponytail: Sample All Layers is shown disabled; the active layer is sampled.
QWidget* OptionsBar::buildContentAwareMovePage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addModeButtons(layout, page, selectionGroupFor(id), true);

    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Mode:"), page));
    auto* mode = new QComboBox(page);
    mode->setObjectName(QStringLiteral("optionsContentAwareMoveMode"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Move"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Extend"));
    layout->addWidget(mode);

    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Adaptation:"), page));
    auto* adaptation = new QComboBox(page);
    adaptation->setObjectName(QStringLiteral("optionsContentAwareAdaptation"));
    for (const char* level : {"Very Strict", "Strict", "Medium", "Loose", "Very Loose"}) {
        adaptation->addItem(QString::fromLatin1(level));
    }
    adaptation->setToolTip(QCoreApplication::translate("PicturaUi", "How closely the fill reflects the existing image "
                                          "patterns"));
    layout->addWidget(adaptation);

    auto* sampleAll = new QCheckBox(QCoreApplication::translate("PicturaUi", "Sample All Layers"), page);
    sampleAll->setToolTip(QCoreApplication::translate("PicturaUi", "Sample All Layers: not implemented yet"));
    sampleAll->setEnabled(false);
    layout->addWidget(sampleAll);

    if (controller_) {
        mode->setCurrentIndex(contentAware_->get().extend ? 1 : 0);
        adaptation->setCurrentIndex(contentAware_->get().adaptation);
        connect(mode, &QComboBox::currentIndexChanged, this,
                [this](int index) {
                    ContentAwareMoveOptions o = contentAware_->get();
                    o.extend = index == 1;
                    contentAware_->set(o);
                });
        connect(adaptation, &QComboBox::currentIndexChanged, this,
                [this](int index) {
                    ContentAwareMoveOptions o = contentAware_->get();
                    o.adaptation = index;
                    contentAware_->set(o);
                });
    } else {
        adaptation->setCurrentIndex(2);
    }

    layout->addStretch(1);
    return page;
}

QToolButton* OptionsBar::toolButton(ToolId id, QWidget* parent)
{
    auto* button = new QToolButton(parent);
    button->setIcon(icon(QStringLiteral("tool.") + toolIdName(id)));
    button->setIconSize(QSize(18, 18));
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    button->setToolTip(QString::fromLatin1(toolInfo(id).label));
    button->setObjectName(QStringLiteral("optionsToolPreset-") + toolIdName(id));
    auto* menu = new QMenu(button);
    const bool brush = id == ToolId::Brush || id == ToolId::Pencil;
    if (brush) {
        for (int i = 0; i < BrushPresetPicker::additionalPresetCount(); ++i) {
            auto* action = menu->addAction(QIcon(BrushPresetPicker::additionalPresetIcon(i, 16)),
                                           BrushPresetPicker::additionalPresetName(i));
            connect(action, &QAction::triggered, this,
                    [this, i] { brushPicker()->chooseAdditionalPreset(i); });
        }
    }
    connect(menu, &QMenu::aboutToShow, this, [this, menu, id, brush] {
        for (auto* action : menu->actions()) {
            if (action->property("libraryToolPreset").toBool()
                || action->property("emptyToolPreset").toBool()) {
                menu->removeAction(action);
                action->deleteLater();
            }
        }
        int matches = 0;
        for (const auto& preset : PresetStore::current().rows(PresetType::Tools)) {
            if (!toolPresetMatches(preset.values, id)) {
                continue;
            }
            auto* action = menu->addAction(preset.name);
            action->setProperty("picturaUserLabel", true);
            action->setProperty("libraryToolPreset", true);
            connect(action, &QAction::triggered, this, [this, values = preset.values] {
                if (controller_) {
                    applyToolPreset(*controller_, values);
                }
            });
            ++matches;
        }
        if (matches == 0 && !brush) {
            auto* empty = menu->addAction(tr("No Tool Presets"));
            empty->setEnabled(false);
            empty->setProperty("emptyToolPreset", true);
        }
    });
    button->setMenu(menu);
    button->setPopupMode(QToolButton::InstantPopup);
    return button;
}

void OptionsBar::showTool(ToolId id)
{
    if (!stack_) {
        return;
    }
    refreshDocumentFacts();
    stack_->setCurrentIndex(static_cast<int>(id));
    auto* group = controller_ ? controller_->optionsFor<SelectionOptions>(id) : nullptr;
    if (group) {
        QWidget* page = stack_->currentWidget();
        for (QToolButton* button : page->findChildren<QToolButton*>()) {
            const QVariant mode = button->property("selectionMode");
            if (mode.isValid()) {
                button->setChecked(mode.toInt() == int(group->combineMode()));
            }
        }
        if (auto* feather = page->findChild<NumericField*>(QStringLiteral("optionsFeather"))) {
            feather->setValue(group->feather());
        }
    }
    updateStackPolicies();
    // Re-seed the Crop W/H fields for their mode (ratio values or pixels).
    if (id == ToolId::Crop) {
        syncCropFields();
    }
    // The Perspective Crop Apply/Cancel buttons follow the staged quad.
    if (id == ToolId::PerspectiveCrop) {
        syncPerspectiveButtons();
    }
}

void OptionsBar::showPage(QWidget* page)
{
    if (!stack_ || !page) {
        return;
    }
    if (stack_->indexOf(page) < 0) {
        stack_->addWidget(page);
    }
    stack_->setCurrentWidget(page);
    updateStackPolicies();
}

// A stacked widget reserves the widest page's minimum; ignore the hidden pages
// so only the active page sets the bar's (and window's) minimum width.
void OptionsBar::updateStackPolicies()
{
    if (!stack_) {
        return;
    }
    for (int i = 0; i < stack_->count(); ++i) {
        stack_->widget(i)->setSizePolicy(i == stack_->currentIndex() ? QSizePolicy::Preferred
                                                                     : QSizePolicy::Ignored,
                                         QSizePolicy::Preferred);
    }
    stack_->updateGeometry();
}

QWidget* OptionsBar::pageForTest(ToolId id) const
{
    return stack_ ? stack_->widget(static_cast<int>(id)) : nullptr;
}

QWidget* OptionsBar::currentPageForTest() const
{
    return stack_ ? stack_->currentWidget() : nullptr;
}

} // namespace pictura
#include "moc_options_bar.cpp"
