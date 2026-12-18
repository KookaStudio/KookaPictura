// The Layer Style dialog's control bar (#694): the fx menu, the add / move /
// trash instance buttons under the effect list, and each effect page's Make
// Default / Reset to Default. Photoshop CC's bar; CS6 has only the defaults.

#include "layer_style_dialog.h"

#include "api/layers_bridge.h"
#include "icons.h"
#include "layer_style_dialog_keys.h"

#include <QtCore/QSettings>
#include <QtGui/QAction>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <cmath>

namespace pictura {

using namespace layer_style_keys;

namespace {

QString defaultsGroup(const QString& kind)
{
    return QStringLiteral("layerStyle/defaults/") + kind;
}

bool repeatable(const QString& kind)
{
    return kind == QLatin1String("stroke") || kind == QLatin1String("innerShadow")
        || kind == QLatin1String("colorOverlay") || kind == QLatin1String("gradientOverlay")
        || kind == QLatin1String("dropShadow");
}

} // namespace

void LayerStyleDialog::buildControlBar(QVBoxLayout* shell, QVBoxLayout* pageColumn)
{
    auto* footer = new QHBoxLayout;
    footer->setSpacing(2);
    shell->addLayout(footer);
    auto* fx = new QToolButton(this);
    fx->setObjectName(QStringLiteral("layerStyleEffects"));
    fx->setIcon(icon(QStringLiteral("layers.fx")));
    fx->setToolTip(tr("Effects"));
    fx->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(fx);
    fx->setMenu(menu);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] { populateVisibility(menu); });
    footer->addWidget(fx);
    const auto action = [this, footer](const char* iconId, const QString& tip, const char* name,
                                       const char* command) {
        auto* button = new QPushButton(this);
        button->setAutoDefault(false);
        button->setObjectName(QLatin1String(name));
        button->setIcon(icon(QLatin1String(iconId)));
        button->setToolTip(tip);
        footer->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, command] {
            editInstances(QLatin1String(command));
        });
        return button;
    };
    add_ = action("layers.newLayer", tr("Add another instance of this effect"),
                  "layerStyleAddEffect", "add");
    earlier_ = action("chevron.up", tr("Move effect up"), "layerStyleMoveUp", "up");
    later_ = action("chevron.down", tr("Move effect down"), "layerStyleMoveDown", "down");
    remove_ = action("layers.delete", tr("Delete effect"), "layerStyleRemoveEffect", "delete");
    footer->addStretch();

    auto* defaults = new QHBoxLayout;
    defaults->addStretch();
    makeDefault_ = new QPushButton(tr("Make Default"), this);
    makeDefault_->setObjectName(QStringLiteral("layerStyleMakeDefault"));
    resetDefault_ = new QPushButton(tr("Reset to Default"), this);
    resetDefault_->setObjectName(QStringLiteral("layerStyleResetDefault"));
    for (auto* button : {makeDefault_, resetDefault_}) {
        button->setAutoDefault(false);
        defaults->addWidget(button);
    }
    defaults->addStretch();
    pageColumn->addLayout(defaults);
    connect(makeDefault_, &QPushButton::clicked, this, &LayerStyleDialog::makeDefault);
    connect(resetDefault_, &QPushButton::clicked, this, &LayerStyleDialog::resetToDefault);
}

void LayerStyleDialog::refreshFooter()
{
    if (!add_) return;
    const QString key = keys_.value(list_->currentRow());
    const QString kind = effectKind(key);
    const int index = effectIndex(key);
    const bool effectPage = !key.isEmpty() && effectKeys().contains(kind);
    makeDefault_->setVisible(effectPage);
    resetDefault_->setVisible(effectPage);
    const bool repeat = repeatable(kind);
    const int count = repeat && view_ ? layer_style_instance_count(*view_, path_, kind) : -1;
    add_->setEnabled(count >= 0 && count < 10);
    add_->setToolTip(repeat && count < 0 ? tr("This layer has unsupported effect data")
                                         : tr("Add another instance of this effect"));
    earlier_->setEnabled(index > 0 && index < count);
    later_->setEnabled(index + 1 < count);
    remove_->setEnabled(index < count);
}

void LayerStyleDialog::editInstances(const QString& action)
{
    const QString key = keys_.value(list_->currentRow());
    const QString kind = effectKind(key);
    const int index = effectIndex(key);
    const bool first = action == QLatin1String("add")
        && value(instanceKey(kind, 0) + QStringLiteral(".exists")) < 0.5;
    if (!view_ || !layer_style_edit_instances(*view_, path_, kind, index, action)) return;
    dirty_ = true;
    const int count = layer_style_instance_count(*view_, path_, kind);
    // The first instance starts at the stored default; later ones copy the selected.
    if (first) applyDefaults(kind, false);
    int next = index;
    if (action == QLatin1String("add")) next = count - 1;
    if (action == QLatin1String("up")) --next;
    if (action == QLatin1String("down")) ++next;
    next = qBound(0, next, qMax(0, count - 1));
    rebuildPages();
    list_->setCurrentRow(keys_.indexOf(instanceKey(kind, next)));
}

void LayerStyleDialog::editList(const QString& action)
{
    if (!view_ || !layer_style_edit_list(*view_, path_, action)) return;
    dirty_ = true;
    rebuildPages();
}

void LayerStyleDialog::populateVisibility(QMenu* menu)
{
    menu->clear();
    const bool styled = view_ && layer_style_has(*view_, path_);
    const bool masterOn = value(QStringLiteral("fx.visible")) >= 0.5;
    auto* master = menu->addAction(tr("Show Effects"));
    master->setCheckable(true);
    master->setChecked(masterOn);
    master->setEnabled(styled);
    connect(master, &QAction::triggered, this, [this](bool visible) {
        setValue(QStringLiteral("fx.visible"), visible ? 1.0 : 0.0);
    });
    menu->addSeparator();
    bool anyOff = false;
    bool extraOff = false;
    for (int row = 0; row < keys_.size(); ++row) {
        const QString key = keys_.at(row);
        if (enabledKey(key).isEmpty()) continue;
        // "Bevel & Emboss": a bare & would mark a mnemonic.
        auto* action = menu->addAction(
            list_->item(row)->text().trimmed().replace(QLatin1Char('&'), QLatin1String("&&")));
        action->setCheckable(true);
        action->setChecked(list_->item(row)->checkState() == Qt::Checked);
        connect(action, &QAction::triggered, this, [this, row](bool visible) {
            list_->item(row)->setCheckState(visible ? Qt::Checked : Qt::Unchecked);
        });
        if (key.startsWith(QLatin1Char('@'))) continue;
        if (value(key + QStringLiteral(".exists")) >= 0.5 && value(key + QStringLiteral(".on")) < 0.5) {
            anyOff = true;
            extraOff |= effectIndex(key) > 0;
        }
    }
    menu->addSeparator();
    const auto command = [this, menu](const QString& label, const char* name, const char* id,
                                      bool enabled) {
        auto* action = menu->addAction(label);
        action->setObjectName(QLatin1String(name));
        action->setEnabled(enabled);
        connect(action, &QAction::triggered, this, [this, id] { editList(QLatin1String(id)); });
    };
    command(tr("Show All Effects"), "layerStyleShowAll", "showAll",
            anyOff || (styled && !masterOn));
    command(tr("Delete Hidden Effects"), "layerStyleDeleteHidden", "deleteHidden", anyOff);
    command(tr("Reset to Default List"), "layerStyleResetList", "resetList", extraOff);
}

void LayerStyleDialog::makeDefault()
{
    const QString key = keys_.value(list_->currentRow());
    const QString kind = effectKind(key);
    QSettings settings;
    settings.beginGroup(defaultsGroup(kind));
    settings.remove(QString());
    for (const QString& field : layer_style_field_names(kind)) {
        const double v = value(key + QLatin1Char('.') + field);
        if (std::isfinite(v)) settings.setValue(field, v);
    }
}

void LayerStyleDialog::resetToDefault()
{
    const QString key = keys_.value(list_->currentRow());
    // An effect the style does not carry yet keeps its absence: writing its
    // fields would add it, hidden, for Show All Effects to turn on later.
    if (value(key + QStringLiteral(".exists")) < 0.5) return;
    applyDefaults(key, true);
    rebuildPages();
}

bool LayerStyleDialog::applyDefaults(const QString& key, bool factory)
{
    const QString kind = effectKind(key);
    QSettings settings;
    settings.beginGroup(defaultsGroup(kind));
    bool any = false;
    for (const QString& field : layer_style_field_names(kind)) {
        bool stored = false;
        double v = settings.value(field).toDouble(&stored);
        stored = stored && std::isfinite(v);
        any |= stored;
        if (!stored) {
            if (!factory) continue;
            v = layer_style_field_default(kind, field);
        }
        if (std::isfinite(v)) setValue(key + QLatin1Char('.') + field, v);
    }
    return any;
}

bool LayerStyleDialog::seedNewEffect(const QString& key)
{
    if (!effectKeys().contains(effectKind(key)) || value(key + QStringLiteral(".exists")) >= 0.5) {
        return false;
    }
    return applyDefaults(key, false);
}

} // namespace pictura
