#include "menu_customization.h"

#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QGuiApplication>
#include <QtGui/QPainter>
#include <QtWidgets/QMenu>
#include <QtWidgets/QWidget>

namespace pictura {

namespace {

constexpr const char* kHiddenProperty = "picturaMenuHidden";
constexpr const char* kColourProperty = "picturaMenuColour";
constexpr const char* kAttachedProperty = "picturaMenuAttached";
constexpr const char* kPreparedProperty = "picturaMenuPrepared";
constexpr const char* kRevealAllProperty = "picturaMenuRevealAll";
constexpr const char* kRevealingProperty = "picturaMenuRevealing";
constexpr const char* kBeforeProperty = "picturaMenuBefore";
const QString kShowAllName = QStringLiteral("showAllMenuItems");
const QString kShowAllSeparatorName = QStringLiteral("showAllMenuItemsSeparator");
// Strong enough to read as the item's colour, light enough to keep the label legible.
constexpr int kTintAlpha = 110;

std::function<Qt::KeyboardModifiers()>& modifiersOverride()
{
    static std::function<Qt::KeyboardModifiers()> provider;
    return provider;
}

Qt::KeyboardModifiers currentModifiers()
{
    return modifiersOverride() ? modifiersOverride()() : QGuiApplication::queryKeyboardModifiers();
}

bool isShowAllEntry(const QAction* action)
{
    return action->objectName() == kShowAllName || action->objectName() == kShowAllSeparatorName;
}

QString keyOf(const QAction* action)
{
    return action->property(MenuCustomization::kMenuKeyProperty).toString();
}

} // namespace

MenuCustomization::MenuCustomization(QObject* parent)
    : QObject(parent)
{
}

void MenuCustomization::setItems(const MenuItems& items)
{
    items_.clear();
    for (auto it = items.cbegin(); it != items.cend(); ++it) {
        if (!it.value().isDefault()) {
            items_.insert(it.key(), it.value());
        }
    }
}

void MenuCustomization::setShowColours(bool on)
{
    showColours_ = on;
}

MenuItemState MenuCustomization::state(const QString& key) const
{
    return items_.value(key);
}

void MenuCustomization::attach(QMenu* menu)
{
    if (!menu || menu->property(kAttachedProperty).toBool()) {
        return;
    }
    menu->setProperty(kAttachedProperty, true);
    connect(menu, &QMenu::aboutToShow, this, [this, menu]() { prepare(menu); });
}

void MenuCustomization::setShortcutHost(QWidget* host)
{
    shortcutHost_ = host;
}

// Hides a submenu for the customization, and shows again only what it hid,
// so submenus their own menu code hides stay hidden.
void MenuCustomization::setSubmenuHidden(QAction* menuAction, bool hidden)
{
    if (hidden) {
        menuAction->setVisible(false);
        menuAction->setProperty(kHiddenProperty, true);
    } else if (menuAction->property(kHiddenProperty).toBool()) {
        menuAction->setVisible(true);
        menuAction->setProperty(kHiddenProperty, false);
    }
}

// A hidden item leaves its menu rather than being made invisible: Qt disables
// an invisible action, which would take its shortcut with it. The item stays
// attached to the window, so its keys and enabled state keep working, and it
// remembers the item it stood before so restore() puts it back in place.
void MenuCustomization::remove(QMenu* menu, QAction* action)
{
    const QList<QAction*> actions = menu->actions();
    const int index = actions.indexOf(action);
    QAction* before = index + 1 < actions.size() ? actions.at(index + 1) : nullptr;
    action->setProperty(kBeforeProperty, QVariant::fromValue(before));
    if (shortcutHost_ && !shortcutHost_->actions().contains(action)) {
        shortcutHost_->addAction(action);
    }
    menu->removeAction(action);
    QList<QPointer<QAction>>& removed = removed_[menu];
    if (removed.isEmpty()) {
        connect(menu, &QObject::destroyed, this, [this, menu]() { removed_.remove(menu); });
    }
    removed.append(action);
}

// Puts every removed item back, last removed first, so an item whose
// successor was also removed finds it in place again.
void MenuCustomization::restore(QMenu* menu)
{
    QList<QPointer<QAction>> removed = removed_.take(menu);
    for (auto it = removed.crbegin(); it != removed.crend(); ++it) {
        QAction* action = *it;
        if (!action) {
            continue;
        }
        auto* before = action->property(kBeforeProperty).value<QAction*>();
        if (!menu->actions().contains(before)) {
            before = menu->findChild<QAction*>(kShowAllSeparatorName, Qt::FindDirectChildrenOnly);
        }
        menu->insertAction(before, action);
    }
}

bool MenuCustomization::hiddenByCustomization(const QAction* action) const
{
    const QString key = keyOf(action);
    return !key.isEmpty() && !menuItemLocked(key) && !items_.value(key).visible;
}

QList<QAction*> MenuCustomization::itemsOf(const QMenu* menu) const
{
    QList<QAction*> items = menu->actions();
    for (const QPointer<QAction>& action : removed_.value(const_cast<QMenu*>(menu))) {
        if (action) {
            items.append(action);
        }
    }
    return items;
}

bool MenuCustomization::hasKeyedItem(const QMenu* menu) const
{
    for (const QAction* action : itemsOf(menu)) {
        if (action->menu() ? hasKeyedItem(action->menu()) : !keyOf(action).isEmpty()) {
            return true;
        }
    }
    return false;
}

bool MenuCustomization::hasShownItem(const QMenu* menu) const
{
    for (const QAction* action : itemsOf(menu)) {
        if (action->isSeparator() || isShowAllEntry(action)) {
            continue;
        }
        if (action->menu()) {
            if (hasShownItem(action->menu())) {
                return true;
            }
        } else if (keyOf(action).isEmpty() ? action->isVisible() : !hiddenByCustomization(action)) {
            return true;
        }
    }
    return false;
}

bool MenuCustomization::revealing(const QMenu* menu) const
{
    if (menu->property(kRevealAllProperty).toBool() || (currentModifiers() & Qt::ControlModifier)) {
        return true;
    }
    const auto* parent = qobject_cast<const QMenu*>(menu->parentWidget());
    return parent && parent->isVisible() && parent->property(kRevealingProperty).toBool();
}

void MenuCustomization::prepare(QMenu* menu)
{
    if (!menu) {
        return;
    }
    if (!menu->property(kPreparedProperty).toBool()) {
        menu->setProperty(kPreparedProperty, true);
        menu->installEventFilter(this);
        connect(menu, &QMenu::aboutToHide, menu,
                [menu]() { menu->setProperty(kRevealAllProperty, false); });
    }
    restore(menu);
    const bool reveal = revealing(menu);
    menu->setProperty(kRevealingProperty, reveal);
    bool anyHidden = false;
    for (QAction* action : menu->actions()) {
        if (action->isSeparator() || isShowAllEntry(action)) {
            continue;
        }
        if (QMenu* submenu = action->menu()) {
            attach(submenu);
            const bool hidden = hasKeyedItem(submenu) && !hasShownItem(submenu);
            anyHidden = anyHidden || hidden;
            setSubmenuHidden(action, hidden && !reveal);
            continue;
        }
        const QString key = keyOf(action);
        if (key.isEmpty()) {
            continue;
        }
        const bool hidden = hiddenByCustomization(action);
        anyHidden = anyHidden || hidden;
        if (hidden && !reveal) {
            remove(menu, action);
            continue;
        }
        const QColor colour = showColours_ ? menuColour(items_.value(key).colour) : QColor();
        action->setProperty(kColourProperty, colour.isValid() ? QVariant(colour) : QVariant());
    }
    // The pair is in the menu only while it holds something back, so a menu
    // with no hidden item is left exactly as its own code built it.
    if (anyHidden && !reveal) {
        ensureShowAll(menu);
    } else if (QAction* showAll = showAllAction(menu)) {
        menu->removeAction(showAll);
        menu->removeAction(
            menu->findChild<QAction*>(kShowAllSeparatorName, Qt::FindDirectChildrenOnly));
    }
}

void MenuCustomization::ensureShowAll(QMenu* menu)
{
    QAction* separator = menu->findChild<QAction*>(kShowAllSeparatorName, Qt::FindDirectChildrenOnly);
    QAction* showAll = showAllAction(menu);
    if (!showAll) {
        separator = new QAction(menu);
        separator->setObjectName(kShowAllSeparatorName);
        separator->setSeparator(true);
        showAll = new QAction(tr("Show All Menu Items"), menu);
        showAll->setObjectName(kShowAllName);
        connect(showAll, &QAction::triggered, menu, [menu]() {
            // The click closes the menu first; reopen it in place, revealed.
            const QPoint at = menu->pos();
            menu->setProperty(kRevealAllProperty, true);
            QTimer::singleShot(0, menu, [menu, at]() {
                menu->setProperty(kRevealAllProperty, true);
                menu->popup(at);
            });
        });
    }
    // Keep the pair last, after anything the menu's own code appended.
    menu->removeAction(separator);
    menu->removeAction(showAll);
    menu->addAction(separator);
    menu->addAction(showAll);
}

QColor MenuCustomization::actionColour(const QAction* action)
{
    return action->property(kColourProperty).value<QColor>();
}

QAction* MenuCustomization::showAllAction(const QMenu* menu)
{
    return menu->findChild<QAction*>(kShowAllName, Qt::FindDirectChildrenOnly);
}

void MenuCustomization::setModifiersForTest(std::function<Qt::KeyboardModifiers()> provider)
{
    modifiersOverride() = std::move(provider);
}

bool MenuCustomization::eventFilter(QObject* watched, QEvent* event)
{
    auto* menu = qobject_cast<QMenu*>(watched);
    if (!menu || event->type() != QEvent::Paint) {
        return QObject::eventFilter(watched, event);
    }
    // Let the menu paint, then tint the coloured rows over it.
    static_cast<QObject*>(menu)->event(event);
    paintColours(menu);
    return true;
}

void MenuCustomization::paintColours(QMenu* menu)
{
    QPainter painter(menu);
    for (QAction* action : menu->actions()) {
        const QColor colour = actionColour(action);
        if (!colour.isValid() || !action->isVisible()) {
            continue;
        }
        QColor tint = colour;
        tint.setAlpha(kTintAlpha);
        painter.fillRect(menu->actionGeometry(action), tint);
    }
}

} // namespace pictura

#include "moc_menu_customization.cpp"
