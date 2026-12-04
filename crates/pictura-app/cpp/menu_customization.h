#pragma once

#include "menu_sets.h"

#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtWidgets/QWidget>

#include <functional>

class QAction;
class QMenu;

namespace pictura {

// Applies the live menu customization to menus. An action takes part when it
// carries the item key in its kMenuKeyProperty; every other action is left
// alone, so menus that show and hide their own entries keep doing so. A menu
// is prepared as it opens: hidden items are taken out of it (unless Ctrl is held or Show
// All Menu Items reopened it), a submenu whose items are all hidden goes too,
// and a trailing Show All Menu Items is shown while anything is hidden.
// Coloured rows are tinted after the menu paints, so the app style sheet
// stays in charge of the rest of the drawing.
class MenuCustomization : public QObject {
    Q_OBJECT

public:
    static constexpr const char* kMenuKeyProperty = "picturaMenuKey";

    explicit MenuCustomization(QObject* parent = nullptr);

    const MenuItems& items() const { return items_; }
    void setItems(const MenuItems& items);
    bool showColours() const { return showColours_; }
    void setShowColours(bool on);
    MenuItemState state(const QString& key) const;

    // The window a hidden item stays attached to, so its shortcut keeps working.
    void setShortcutHost(QWidget* host);
    // Prepares `menu` on every aboutToShow, and its submenus as they open.
    void attach(QMenu* menu);
    // Applies the customization to `menu` now (attach() calls it on show).
    void prepare(QMenu* menu);

    // The colour a prepared action is drawn with; invalid for none.
    static QColor actionColour(const QAction* action);
    static QAction* showAllAction(const QMenu* menu);
    // Replaces the Ctrl test in prepare(); an empty function restores it.
    static void setModifiersForTest(std::function<Qt::KeyboardModifiers()> provider);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setSubmenuHidden(QAction* menuAction, bool hidden);
    void remove(QMenu* menu, QAction* action);
    void restore(QMenu* menu);
    bool hiddenByCustomization(const QAction* action) const;
    // The menu's actions plus the items it holds out.
    QList<QAction*> itemsOf(const QMenu* menu) const;
    bool hasKeyedItem(const QMenu* menu) const;
    bool hasShownItem(const QMenu* menu) const;
    bool revealing(const QMenu* menu) const;
    void ensureShowAll(QMenu* menu);
    void paintColours(QMenu* menu);

    MenuItems items_;
    bool showColours_ = true;
    QPointer<QWidget> shortcutHost_;
    // Items each menu holds out, in the order they were removed.
    QHash<QMenu*, QList<QPointer<QAction>>> removed_;
};

} // namespace pictura
