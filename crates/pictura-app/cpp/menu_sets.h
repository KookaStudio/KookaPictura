#pragma once

#include "preferences.h"

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QColor>

namespace pictura {

// One menu item's customization: shown or hidden, and a colour id from
// menuColours() (empty is None).
struct MenuItemState {
    bool visible = true;
    QString colour;
    bool isDefault() const { return visible && colour.isEmpty(); }
    bool operator==(const MenuItemState& other) const
    {
        return visible == other.visible && colour == other.colour;
    }
    bool operator!=(const MenuItemState& other) const { return !(*this == other); }
};

// Item key -> state, sparse over Photoshop Defaults (every item visible, no
// colour). Application items are "app:<command id>", panel flyout rows
// "panel:<panel object name>/<untranslated label>[/<child label>]".
using MenuItems = QMap<QString, MenuItemState>;

// A named menu set. An empty name is Photoshop Defaults, never written.
struct MenuSet {
    QString name;
    MenuItems items;
};

QString appMenuKey(const QString& commandId);
QString panelMenuKey(const QString& panel, const QStringList& labels);
// Edit > Menus and Edit > Keyboard Shortcuts stay visible, so the dialog
// that brings hidden items back can always be reached.
bool menuItemLocked(const QString& key);

struct MenuColour {
    const char* id;
    const char* label;
    QColor color;
};
// CS6's choices after None: Red, Orange, Yellow, Green, Blue, Violet, Gray.
const QList<MenuColour>& menuColours();
QColor menuColour(const QString& id);

// The preference form: "<1|0>:<colour id>".
MenuItems menuItemsFromPreferences(const MenuItemOverrides& stored);
MenuItemOverrides menuItemsToPreferences(const MenuItems& items);

// <configurationDirectory()>/menus, one <percent-encoded name>.menus.json each.
QString menuSetDirectory();
QString menuSetFilePath(const QString& name);
// Saved set names, case-insensitively sorted; unreadable or oversized files are skipped.
QStringList menuSetNames();
bool menuSetExists(const QString& name);
bool loadMenuSet(const QString& name, MenuSet* out);
bool saveMenuSet(const MenuSet& set, QString* error = nullptr);
bool deleteMenuSet(const QString& name);
// Drops `key` from every saved set that holds it; a set without it is not
// rewritten. Returns the names of the sets that could not be rewritten.
QStringList removeItemFromMenuSets(const QString& key);

} // namespace pictura
