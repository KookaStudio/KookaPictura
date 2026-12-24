// The healing brushes' options bars: Spot Healing Brush and Healing Brush.
// Part of OptionsBar; split from options_bar.cpp along the page seam.

#include "options_bar.h"

#include "icons.h"
#include "panels/brush_preset_picker.h"
#include "preset_manager.h"
#include "preset_store.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtGui/QAction>
#include <QtGui/QGuiApplication>
#include <QtGui/QIcon>
#include <QtGui/QScreen>
#include <QtGui/QPixmap>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSizeGrip>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <utility>

namespace pictura {

namespace {

QString uiText(const char* text)
{
    return QCoreApplication::translate("PicturaUi", text);
}

QIcon presetPatternIcon(const PresetRow& row)
{
    const int index = row.values.value(QStringLiteral("index")).toInt(-1);
    return index >= 0 ? patternIcon(index) : QIcon(QPixmap::fromImage(row.preview));
}

QWidget* patternChooser(QWidget* parent, HealingGroup* healing)
{
    auto* control = new QWidget(parent);
    control->setObjectName(QStringLiteral("optionsHealingPattern"));
    auto* row = new QHBoxLayout(control);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(1);

    auto* swatch = new QToolButton(control);
    swatch->setObjectName(QStringLiteral("optionsHealingPatternSwatch"));
    swatch->setIconSize(QSize(22, 22));
    swatch->setToolTip(uiText("Choose a healing pattern"));
    swatch->setAccessibleName(swatch->toolTip());
    row->addWidget(swatch);

    auto* arrow = new QToolButton(control);
    arrow->setArrowType(Qt::DownArrow);
    arrow->setToolTip(swatch->toolTip());
    arrow->setAccessibleName(swatch->toolTip());
    row->addWidget(arrow);

    auto* popup = new QDialog(control, Qt::Popup);
    popup->setObjectName(QStringLiteral("healingPatternPopup"));
    popup->setAccessibleName(uiText("Healing patterns"));
    popup->setMinimumSize(200, 150);
    popup->resize(282, 244);
    auto* layout = new QVBoxLayout(popup);

    auto* menuButton = new QToolButton(popup);
    menuButton->setIcon(icon(QStringLiteral("crop.cog")));
    menuButton->setToolTip(uiText("Pattern library options"));
    menuButton->setAccessibleName(menuButton->toolTip());
    auto* menu = new QMenu(menuButton);
    auto* manage = menu->addAction(uiText("Manage Patterns…"));
    QObject::connect(manage, &QAction::triggered, popup, [popup, parent] {
        popup->hide();
        openPresetManager(parent->window(), PresetType::Patterns);
    });
    menuButton->setMenu(menu);
    menuButton->setPopupMode(QToolButton::InstantPopup);
    layout->addWidget(menuButton, 0, Qt::AlignRight);

    const auto section = [popup, layout](const QString& name, const QString& id) {
        auto* heading = new QToolButton(popup);
        heading->setText(name);
        heading->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        heading->setArrowType(Qt::DownArrow);
        heading->setCheckable(true);
        heading->setChecked(true);
        heading->setAutoRaise(true);
        layout->addWidget(heading, 0, Qt::AlignLeft);

        auto* list = new QListWidget(popup);
        list->setObjectName(id);
        list->setAccessibleName(name);
        list->setViewMode(QListView::IconMode);
        list->setIconSize(QSize(32, 32));
        list->setGridSize(QSize(38, 38));
        list->setUniformItemSizes(true);
        list->setResizeMode(QListView::Adjust);
        list->setMovement(QListView::Static);
        layout->addWidget(list, 1);
        QObject::connect(heading, &QToolButton::toggled, list, [heading, list](bool expanded) {
            heading->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
            list->setVisible(expanded);
        });
        return std::pair{heading, list};
    };
    const auto builtins = section(uiText("Built-in Patterns"), QStringLiteral("healingBuiltinPatterns"));
    const auto custom = section(uiText("Custom Patterns"), QStringLiteral("healingCustomPatterns"));
    auto* builtinHeader = builtins.first;
    auto* importedHeader = custom.first;
    auto* builtin = builtins.second;
    auto* imported = custom.second;

    auto* grip = new QSizeGrip(popup);
    grip->setObjectName(QStringLiteral("healingPatternResizeGrip"));
    layout->addWidget(grip, 0, Qt::AlignBottom | Qt::AlignRight);

    auto& store = PresetStore::current();
    const auto rebuild = [=, &store] {
        builtin->clear();
        imported->clear();
        swatch->setIcon(QIcon());
        const HealingOptions selection = healing ? healing->get() : HealingOptions{};
        for (const auto& pattern : store.rows(PresetType::Patterns)) {
            const int index = pattern.values.value(QStringLiteral("index")).toInt(-1);
            QListWidget* list = index < 0 ? imported : builtin;
            auto* item = new QListWidgetItem(presetPatternIcon(pattern), QString(), list);
            item->setData(Qt::UserRole, index);
            if (index < 0) {
                item->setData(Qt::UserRole + 1, pattern.native);
            }
            item->setData(Qt::AccessibleTextRole, pattern.name);
            item->setToolTip(pattern.name);
            const bool selected = index < 0 ? selection.patternPreset == pattern.native
                : selection.patternPreset.isEmpty() && selection.pattern == index;
            if (selected) {
                list->setCurrentItem(item);
                swatch->setIcon(item->icon());
            }
        }
        builtinHeader->setVisible(builtin->count() > 0);
        builtin->setVisible(builtin->count() > 0 && builtinHeader->isChecked());
        importedHeader->setVisible(imported->count() > 0);
        imported->setVisible(imported->count() > 0 && importedHeader->isChecked());
    };
    QObject::connect(&store, &PresetStore::changed, popup, [rebuild](int kind) {
        if (kind == int(PresetType::Patterns)) {
            rebuild();
        }
    });
    rebuild();

    const auto choose = [popup, swatch, healing](QListWidgetItem* item) {
        if (!healing || !item) {
            return;
        }
        HealingOptions options = healing->get();
        options.pattern = item->data(Qt::UserRole).toInt();
        options.patternPreset = item->data(Qt::UserRole + 1).toByteArray();
        swatch->setIcon(item->icon());
        healing->set(options);
        popup->hide();
    };
    for (QListWidget* list : {builtin, imported}) {
        QObject::connect(list, &QListWidget::itemClicked, popup, choose);
        QObject::connect(list, &QListWidget::itemActivated, popup, choose);
    }
    const auto open = [swatch, popup, rebuild] {
        rebuild();
        QPoint pos = swatch->mapToGlobal(QPoint(0, swatch->height()));
        if (const auto* screen = QGuiApplication::screenAt(pos)) {
            const QRect room = screen->availableGeometry();
            pos.setX(qMax(room.left(), qMin(pos.x(), room.right() - popup->width() + 1)));
            pos.setY(qMax(room.top(), qMin(pos.y(), room.bottom() - popup->height() + 1)));
        }
        popup->move(pos);
        popup->show();
    };
    QObject::connect(swatch, &QToolButton::clicked, popup, open);
    QObject::connect(arrow, &QToolButton::clicked, popup, open);
    return control;
}

} // namespace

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

    if (!spot) {
        auto* sourceIcon = new QToolButton(page);
        sourceIcon->setObjectName(QStringLiteral("optionsHealingSourceIcon"));
        sourceIcon->setIcon(icon(QStringLiteral("options.cloneSource")));
        sourceIcon->setIconSize(QSize(18, 18));
        sourceIcon->setAutoRaise(true);
        sourceIcon->setToolTip(uiText("Toggle the Clone Source panel"));
        layout->addWidget(sourceIcon);
        connect(sourceIcon, &QToolButton::clicked, this,
                [this] { emit panelPresentationToggleRequested(QStringLiteral("cloneSourcePanel")); });
    }

    auto* modeLabel = new QLabel(uiText("Mode:"), page);
    modeLabel->setObjectName(spot ? QStringLiteral("optionsSpotHealingModeLabel")
                                  : QStringLiteral("optionsHealingModeLabel"));
    layout->addWidget(modeLabel);
    auto* mode = new QComboBox(page);
    mode->setObjectName(spot ? QStringLiteral("optionsSpotHealingMode")
                             : QStringLiteral("optionsHealingMode"));
    mode->setToolTip(uiText("Blend mode for the healed pixels"));
    for (const char* name : {"Normal", "Replace", "Multiply", "Screen", "Darken", "Lighten", "Color", "Luminosity"})
        mode->addItem(uiText(name));
    if (healing_) mode->setCurrentIndex(spot ? healing_->get().spotMode : healing_->get().mode);
    connect(mode, &QComboBox::currentIndexChanged, this, [update, spot](int index) {
        update([spot, index](HealingOptions& o) { (spot ? o.spotMode : o.mode) = index; });
    });
    layout->addWidget(mode);

    if (spot) {
        auto* typeLabel = new QLabel(uiText("Type:"), page);
        typeLabel->setObjectName(QStringLiteral("optionsSpotHealingTypeLabel"));
        layout->addWidget(typeLabel);
        auto* combo = new QComboBox(page);
        combo->setObjectName(QStringLiteral("optionsSpotHealingType"));
        combo->addItem(uiText("Proximity Match"));
        combo->addItem(uiText("Create Texture"));
        combo->addItem(uiText("Content-Aware"));
        if (controller_ && healing_) {
            combo->setCurrentIndex(healing_->get().spotType);
            connect(combo, &QComboBox::currentIndexChanged, this,
                    [this](int index) {
                        HealingOptions o = healing_->get();
                        o.spotType = index;
                        healing_->set(o);
                    });
        }
        layout->addWidget(combo);

        auto* legacy = new QCheckBox(uiText("Use Legacy"), page);
        legacy->setObjectName(QStringLiteral("optionsSpotHealingUseLegacy"));
        legacy->setToolTip(uiText("Use the legacy healing solver"));
        if (healing_) legacy->setChecked(healing_->get().spotUseLegacy);
        connect(legacy, &QCheckBox::toggled, this,
                [update](bool on) { update([on](HealingOptions& o) { o.spotUseLegacy = on; }); });
        layout->addWidget(legacy);

        auto* all = new QCheckBox(uiText("Sample All Layers"), page);
        all->setObjectName(QStringLiteral("optionsSpotHealingSampleAll"));
        all->setToolTip(uiText("Sample every visible layer instead of the active layer"));
        if (healing_) all->setChecked(healing_->get().spotSampleAll);
        connect(all, &QCheckBox::toggled, this, [update](bool on) {
            update([on](HealingOptions& o) { o.spotSampleAll = on; });
        });
        layout->addWidget(all);
    } else {
        auto* sourceLabel = new QLabel(uiText("Source:"), page);
        sourceLabel->setObjectName(QStringLiteral("optionsHealingSourceLabel"));
        layout->addWidget(sourceLabel);

        auto* sourceWidget = new QWidget(page);
        sourceWidget->setObjectName(QStringLiteral("optionsHealingSource"));
        auto* sourceLayout = new QHBoxLayout(sourceWidget);
        sourceLayout->setContentsMargins(0, 0, 0, 0);
        sourceLayout->setSpacing(2);
        auto* sourceGroup = new QButtonGroup(sourceWidget);
        sourceGroup->setExclusive(true);
        const auto addSource = [&](const QString& text, const QString& name, int value,
                                   const QString& tip) {
            auto* button = new QToolButton(sourceWidget);
            button->setObjectName(name);
            button->setText(text);
            button->setToolTip(tip);
            button->setAccessibleName(text);
            button->setCheckable(true);
            button->setAutoRaise(true);
            button->setToolButtonStyle(Qt::ToolButtonTextOnly);
            sourceGroup->addButton(button, value);
            sourceLayout->addWidget(button);
            return button;
        };
        auto* sampled = addSource(uiText("Sampled"), QStringLiteral("optionsHealingSourceSampled"), 0,
                                  uiText("Sample pixels from the image"));
        auto* patternSource =
            addSource(uiText("Pattern"), QStringLiteral("optionsHealingSourcePattern"), 1,
                      uiText("Use a pattern as the source"));
        const int initialSource = healing_ ? healing_->get().source : 0;
        (initialSource == 1 ? patternSource : sampled)->setChecked(true);
        layout->addWidget(sourceWidget);

        QWidget* pattern = patternChooser(page, healing_);
        pattern->setEnabled(initialSource == 1);
        connect(sourceGroup, &QButtonGroup::idClicked, this, [update, pattern](int i) {
            pattern->setEnabled(i == 1);
            update([i](HealingOptions& o) { o.source = i; });
        });
        layout->addWidget(pattern);

        auto* check = new QCheckBox(uiText("Aligned"), page);
        check->setObjectName(QStringLiteral("optionsHealingAligned"));
        check->setToolTip(uiText("Keep the sample offset continuous across strokes"));
        if (controller_ && healing_) {
            check->setChecked(healing_->get().aligned);
            connect(check, &QCheckBox::toggled, this,
                    [this](bool on) {
                        HealingOptions o = healing_->get();
                        o.aligned = on;
                        healing_->set(o);
                    });
        }
        layout->addWidget(check);

        auto* legacy = new QCheckBox(uiText("Use Legacy"), page);
        legacy->setObjectName(QStringLiteral("optionsHealingUseLegacy"));
        legacy->setToolTip(uiText("Use the legacy healing solver"));
        if (healing_) legacy->setChecked(healing_->get().useLegacy);
        connect(legacy, &QCheckBox::toggled, this,
                [update](bool on) { update([on](HealingOptions& o) { o.useLegacy = on; }); });
        layout->addWidget(legacy);

        auto* sampleLabel = new QLabel(uiText("Sample:"), page);
        sampleLabel->setObjectName(QStringLiteral("optionsHealingSampleLabel"));
        layout->addWidget(sampleLabel);
        auto* sample = new QComboBox(page);
        sample->setObjectName(QStringLiteral("optionsHealingSample"));
        sample->setToolTip(uiText("Layers sampled by Healing Brush"));
        for (const char* name : {"Current Layer", "Current And Below", "All Layers"})
            sample->addItem(uiText(name));
        if (healing_) sample->setCurrentIndex(healing_->get().sample);
        auto* ignore = new QToolButton(page);
        ignore->setObjectName(QStringLiteral("optionsHealingIgnoreAdjustments"));
        ignore->setIcon(icon(QStringLiteral("options.ignoreAdjustments")));
        ignore->setAutoRaise(true);
        ignore->setCheckable(true);
        ignore->setAccessibleName(uiText("Ignore Adjustment Layers"));
        ignore->setToolTip(uiText("Exclude adjustment layers when sampling All Layers"));
        if (healing_) ignore->setChecked(healing_->get().ignoreAdjustments);
        ignore->setEnabled(sample->currentIndex() == 2);
        connect(sample, &QComboBox::currentIndexChanged, this, [update, ignore](int i) {
            ignore->setEnabled(i == 2);
            update([i](HealingOptions& o) { o.sample = i; });
        });
        connect(ignore, &QToolButton::toggled, this, [update](bool on) {
            update([on](HealingOptions& o) { o.ignoreAdjustments = on; });
        });
        layout->addWidget(sample);
        layout->addWidget(ignore);

        auto* angle = new QSpinBox(page);
        angle->setObjectName(QStringLiteral("optionsHealingAngle"));
        angle->setRange(-180, 180);
        angle->setSuffix(QStringLiteral("°"));
        angle->setToolTip(uiText("Brush angle"));
        angle->setAccessibleName(angle->toolTip());
        angle->setValue(paint_ ? paint_->tipAngle() : 0);
        auto* angleIcon = new QLabel(page);
        angleIcon->setPixmap(icon(QStringLiteral("options.brushAngle")).pixmap(16, 16));
        angleIcon->setBuddy(angle);
        angleIcon->setToolTip(angle->toolTip());
        layout->addWidget(angleIcon);
        layout->addWidget(angle);
        connect(angle, &QSpinBox::valueChanged, page, [this](int value) {
            if (paint_) {
                paint_->setTipAngle(value);
            }
        });

        auto* sizePressure = new QToolButton(page);
        sizePressure->setObjectName(QStringLiteral("optionsHealingPressureSize"));
        sizePressure->setIcon(icon(QStringLiteral("options.pressureSize")));
        sizePressure->setToolTip(uiText("Always use pen pressure for size"));
        sizePressure->setAccessibleName(sizePressure->toolTip());
        sizePressure->setCheckable(true);
        sizePressure->setAutoRaise(true);
        sizePressure->setChecked(paint_ && paint_->pressureSize());
        layout->addWidget(sizePressure);
        connect(sizePressure, &QToolButton::toggled, page, [this](bool on) {
            if (paint_) {
                paint_->setPressureSize(on);
            }
        });
        if (controller_) {
            connect(controller_, &ToolController::brushTipChanged, angle, [this, angle] {
                const QSignalBlocker block(angle);
                angle->setValue(paint_->tipAngle());
            });
            connect(controller_, &ToolController::paintSettingsChanged, sizePressure, [this, sizePressure] {
                const QSignalBlocker block(sizePressure);
                sizePressure->setChecked(paint_->pressureSize());
            });
        }

        auto* diffusionLabel = new QLabel(uiText("Diffusion:"), page);
        auto* diffusion = new QSpinBox(page);
        diffusion->setObjectName(QStringLiteral("optionsHealingDiffusion"));
        diffusion->setRange(1, 7);
        diffusion->setToolTip(uiText("Smooth the healed texture"));
        diffusionLabel->setBuddy(diffusion);
        diffusion->setValue(healing_ ? healing_->get().diffusion : 5);
        diffusion->setEnabled(!legacy->isChecked());
        connect(legacy, &QCheckBox::toggled, diffusion, &QSpinBox::setDisabled);
        connect(diffusion, &QSpinBox::valueChanged, page, [update](int value) {
            update([value](HealingOptions& o) { o.diffusion = value; });
        });
        layout->addWidget(diffusionLabel);
        layout->addWidget(diffusion);
    }

    layout->addStretch(1);
    return page;
}

} // namespace pictura
