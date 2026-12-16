#include "menu_sets.h"

#include "command_ids.h"
#include "protected_output.h"
#include "shortcut_sets.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonParseError>
#include <QtCore/QUrl>

#include <algorithm>

namespace pictura {

namespace {

constexpr qint64 kMaxSetBytes = 1024 * 1024;
const QString kFormat = QStringLiteral("pictura-menu-set");
const QString kSuffix = QStringLiteral(".menus.json");

QJsonObject readSetObject(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxSetBytes) {
        return {};
    }
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        return {};
    }
    const QJsonObject object = doc.object();
    if (object.value(QStringLiteral("format")).toString() != kFormat
        || object.value(QStringLiteral("name")).toString().isEmpty()) {
        return {};
    }
    return object;
}

bool knownColour(const QString& id)
{
    return std::any_of(menuColours().cbegin(), menuColours().cend(),
                       [&id](const MenuColour& colour) { return id == QLatin1String(colour.id); });
}

} // namespace

QString appMenuKey(const QString& commandId)
{
    return QStringLiteral("app:") + commandId;
}

QString panelMenuKey(const QString& panel, const QStringList& labels)
{
    return QStringLiteral("panel:") + panel + QLatin1Char('/') + labels.join(QLatin1Char('/'));
}

bool menuItemLocked(const QString& key)
{
    return key == appMenuKey(QString::fromLatin1(command_ids::EditMenus))
        || key == appMenuKey(QString::fromLatin1(command_ids::EditKeyboardShortcuts));
}

const QList<MenuColour>& menuColours()
{
    static const QList<MenuColour> colours = {
        {"red", QT_TRANSLATE_NOOP("pictura::MenuSets", "Red"), QColor(228, 72, 72)},
        {"orange", QT_TRANSLATE_NOOP("pictura::MenuSets", "Orange"), QColor(240, 150, 50)},
        {"yellow", QT_TRANSLATE_NOOP("pictura::MenuSets", "Yellow"), QColor(236, 214, 60)},
        {"green", QT_TRANSLATE_NOOP("pictura::MenuSets", "Green"), QColor(90, 190, 90)},
        {"blue", QT_TRANSLATE_NOOP("pictura::MenuSets", "Blue"), QColor(80, 140, 230)},
        {"violet", QT_TRANSLATE_NOOP("pictura::MenuSets", "Violet"), QColor(160, 100, 220)},
        {"gray", QT_TRANSLATE_NOOP("pictura::MenuSets", "Gray"), QColor(150, 150, 150)},
    };
    return colours;
}

QColor menuColour(const QString& id)
{
    for (const MenuColour& colour : menuColours()) {
        if (id == QLatin1String(colour.id)) {
            return colour.color;
        }
    }
    return {};
}

MenuItems menuItemsFromPreferences(const MenuItemOverrides& stored)
{
    MenuItems items;
    for (auto it = stored.cbegin(); it != stored.cend(); ++it) {
        const QString& value = it.value();
        MenuItemState state;
        state.visible = !value.startsWith(QLatin1Char('0'));
        const QString colour = value.section(QLatin1Char(':'), 1);
        state.colour = knownColour(colour) ? colour : QString();
        if (!state.isDefault()) {
            items.insert(it.key(), state);
        }
    }
    return items;
}

MenuItemOverrides menuItemsToPreferences(const MenuItems& items)
{
    MenuItemOverrides stored;
    for (auto it = items.cbegin(); it != items.cend(); ++it) {
        if (!it.value().isDefault()) {
            stored.insert(it.key(), (it.value().visible ? QStringLiteral("1:") : QStringLiteral("0:"))
                                        + it.value().colour);
        }
    }
    return stored;
}

QString menuSetDirectory()
{
    return configurationDirectory() + QStringLiteral("/menus");
}

QString menuSetFilePath(const QString& name)
{
    return menuSetDirectory() + QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(name))
        + kSuffix;
}

QStringList menuSetNames()
{
    QStringList names;
    const QStringList files =
        QDir(menuSetDirectory()).entryList({QLatin1Char('*') + kSuffix}, QDir::Files);
    for (const QString& file : files) {
        const QJsonObject object = readSetObject(menuSetDirectory() + QLatin1Char('/') + file);
        if (!object.isEmpty()) {
            names << object.value(QStringLiteral("name")).toString();
        }
    }
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    return names;
}

bool menuSetExists(const QString& name)
{
    return !name.isEmpty() && !readSetObject(menuSetFilePath(name)).isEmpty();
}

bool loadMenuSet(const QString& name, MenuSet* out)
{
    if (out == nullptr || name.isEmpty()) {
        return false;
    }
    const QJsonObject object = readSetObject(menuSetFilePath(name));
    if (object.isEmpty()) {
        return false;
    }
    *out = MenuSet{};
    out->name = object.value(QStringLiteral("name")).toString();
    const QJsonObject items = object.value(QStringLiteral("items")).toObject();
    for (auto it = items.constBegin(); it != items.constEnd(); ++it) {
        const QJsonObject entry = it.value().toObject();
        MenuItemState state;
        state.visible = entry.value(QStringLiteral("visible")).toBool(true);
        const QString colour = entry.value(QStringLiteral("colour")).toString();
        state.colour = knownColour(colour) ? colour : QString();
        if (!state.isDefault()) {
            out->items.insert(it.key(), state);
        }
    }
    return true;
}

bool saveMenuSet(const MenuSet& set, QString* error)
{
    const QString failure = shortcutSetNameError(set.name);
    if (!failure.isEmpty()) {
        if (error) {
            *error = failure;
        }
        return false;
    }
    QJsonObject items;
    for (auto it = set.items.cbegin(); it != set.items.cend(); ++it) {
        if (it.value().isDefault()) {
            continue;
        }
        QJsonObject entry;
        entry.insert(QStringLiteral("visible"), it.value().visible);
        if (!it.value().colour.isEmpty()) {
            entry.insert(QStringLiteral("colour"), it.value().colour);
        }
        items.insert(it.key(), entry);
    }
    QJsonObject object;
    object.insert(QStringLiteral("format"), kFormat);
    object.insert(QStringLiteral("schemaVersion"), 1);
    object.insert(QStringLiteral("name"), set.name);
    object.insert(QStringLiteral("items"), items);

    const bool ok = QDir().mkpath(menuSetDirectory()) && [&]() {
        ProtectedOutput file(menuSetFilePath(set.name));
        return file.open(QIODevice::WriteOnly)
            && file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)) >= 0
            && file.commit();
    }();
    if (!ok && error) {
        *error = QCoreApplication::translate("pictura::MenuSets", "The menu set could not be written.");
    }
    return ok;
}

bool deleteMenuSet(const QString& name)
{
    return !name.isEmpty() && QFile::remove(menuSetFilePath(name));
}

QStringList removeItemFromMenuSets(const QString& key)
{
    QStringList failed;
    for (const QString& name : menuSetNames()) {
        MenuSet set;
        if (!loadMenuSet(name, &set) || set.items.remove(key) == 0) {
            continue;
        }
        if (!saveMenuSet(set)) {
            failed.append(name);
        }
    }
    return failed;
}

} // namespace pictura
