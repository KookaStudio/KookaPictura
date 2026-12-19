// The healing brushes' options bars: Spot Healing Brush and Healing Brush.
// Part of OptionsBar; split from options_bar.cpp along the page seam.

#include "options_bar.h"

#include "icons.h"
#include "panels/brush_preset_picker.h"
#include "preset_store.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtGui/QIcon>
#include <QtGui/QPixmap>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

namespace pictura {

namespace {

QString uiText(const char* text)
{
    return QCoreApplication::translate("PicturaUi", text);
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
        sourceIcon->setIcon(icon(QStringLiteral("window.panels.cloneSource")));
        sourceIcon->setIconSize(QSize(18, 18));
        sourceIcon->setAutoRaise(true);
        sourceIcon->setToolTip(uiText("Toggle the Clone Source panel"));
        layout->addWidget(sourceIcon);
        connect(sourceIcon, &QToolButton::clicked, this,
                [this] { emit panelToggleRequested(QStringLiteral("cloneSourcePanel")); });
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

        auto* pattern = new QComboBox(page);
        pattern->setObjectName(QStringLiteral("optionsHealingPattern"));
        pattern->setToolTip(uiText("Healing pattern"));
        pattern->setIconSize(QSize(20, 20));
        auto& store = PresetStore::current();
        auto rebuild = [pattern, this, &store] {
            const QSignalBlocker block(pattern);
            pattern->clear();
            const auto selection = healing_ ? healing_->get() : HealingOptions{};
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
        auto* ignore = new QCheckBox(uiText("Ignore Adjustment Layers"), page);
        ignore->setObjectName(QStringLiteral("optionsHealingIgnoreAdjustments"));
        ignore->setToolTip(uiText("Exclude adjustment layers when sampling All Layers"));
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

} // namespace pictura
