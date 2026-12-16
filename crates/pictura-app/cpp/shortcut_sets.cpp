#include "shortcut_sets.h"

#include "command_ids.h"
#include "protected_output.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonParseError>
#include <QtCore/QUrl>

#include <algorithm>

namespace pictura {

namespace {

constexpr qint64 kMaxSetBytes = 1024 * 1024;
constexpr int kMaxNameLength = 64;
const QString kFormat = QStringLiteral("pictura-shortcut-set");
const QString kSuffix = QStringLiteral(".shortcuts.json");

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

QString toHtml(const QString& text) { return text.toHtmlEscaped(); }

} // namespace

QString shortcutSetDirectory()
{
    return configurationDirectory() + QStringLiteral("/shortcuts");
}

QString shortcutSetFilePath(const QString& name)
{
    return shortcutSetDirectory() + QLatin1Char('/')
        + QString::fromLatin1(QUrl::toPercentEncoding(name)) + kSuffix;
}

QStringList shortcutSetNames()
{
    QStringList names;
    const QStringList files =
        QDir(shortcutSetDirectory()).entryList({QLatin1Char('*') + kSuffix}, QDir::Files);
    for (const QString& file : files) {
        const QJsonObject object = readSetObject(shortcutSetDirectory() + QLatin1Char('/') + file);
        if (!object.isEmpty()) {
            names << object.value(QStringLiteral("name")).toString();
        }
    }
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    return names;
}

bool shortcutSetExists(const QString& name)
{
    return !name.isEmpty() && !readSetObject(shortcutSetFilePath(name)).isEmpty();
}

bool loadShortcutSet(const QString& name, ShortcutSet* out)
{
    if (out == nullptr || name.isEmpty()) {
        return false;
    }
    const QJsonObject object = readSetObject(shortcutSetFilePath(name));
    if (object.isEmpty()) {
        return false;
    }
    *out = ShortcutSet{};
    out->name = object.value(QStringLiteral("name")).toString();
    const QJsonObject commands = object.value(QStringLiteral("commands")).toObject();
    for (auto it = commands.constBegin(); it != commands.constEnd(); ++it) {
        QStringList bindings;
        for (const QJsonValue& binding : it.value().toArray()) {
            if (binding.isString()) {
                bindings << binding.toString();
            }
        }
        out->commands.insert(it.key(), bindings);
    }
    const QJsonObject tools = object.value(QStringLiteral("tools")).toObject();
    for (auto it = tools.constBegin(); it != tools.constEnd(); ++it) {
        out->tools.insert(it.key(), it.value().toString());
    }
    return true;
}

bool saveShortcutSet(const ShortcutSet& set, QString* error)
{
    const QString failure = shortcutSetNameError(set.name);
    if (!failure.isEmpty()) {
        if (error) {
            *error = failure;
        }
        return false;
    }
    QJsonObject commands;
    for (auto it = set.commands.cbegin(); it != set.commands.cend(); ++it) {
        commands.insert(it.key(), QJsonArray::fromStringList(it.value()));
    }
    QJsonObject tools;
    for (auto it = set.tools.cbegin(); it != set.tools.cend(); ++it) {
        tools.insert(it.key(), it.value());
    }
    QJsonObject object;
    object.insert(QStringLiteral("format"), kFormat);
    object.insert(QStringLiteral("schemaVersion"), 1);
    object.insert(QStringLiteral("name"), set.name);
    object.insert(QStringLiteral("commands"), commands);
    object.insert(QStringLiteral("tools"), tools);

    const bool ok = QDir().mkpath(shortcutSetDirectory()) && [&]() {
        ProtectedOutput file(shortcutSetFilePath(set.name));
        return file.open(QIODevice::WriteOnly)
            && file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)) >= 0
            && file.commit();
    }();
    if (!ok && error) {
        *error = QCoreApplication::translate("pictura::ShortcutSets",
                                             "The shortcut set could not be written.");
    }
    return ok;
}

bool deleteShortcutSet(const QString& name)
{
    return !name.isEmpty() && QFile::remove(shortcutSetFilePath(name));
}

QString defaultShortcutSetLabel()
{
    return QCoreApplication::translate("pictura::ShortcutSets", "Photoshop Defaults");
}

QString shortcutSetNameError(const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return QCoreApplication::translate("pictura::ShortcutSets", "Enter a name for the set.");
    }
    if (trimmed.size() > kMaxNameLength) {
        return QCoreApplication::translate("pictura::ShortcutSets",
                                           "The set name is limited to %1 characters.")
            .arg(kMaxNameLength);
    }
    if (trimmed.compare(QStringLiteral("Photoshop Defaults"), Qt::CaseInsensitive) == 0
        || trimmed.compare(defaultShortcutSetLabel(), Qt::CaseInsensitive) == 0) {
        return QCoreApplication::translate("pictura::ShortcutSets",
                                           "Photoshop Defaults is reserved; choose another name.");
    }
    if (trimmed != name) {
        return QCoreApplication::translate("pictura::ShortcutSets",
                                           "The set name cannot start or end with a space.");
    }
    return {};
}

QString summarizeShortcutsHtml(const QString& setName,
                               const QList<ShortcutSummarySection>& sections)
{
    QString html;
    html += QStringLiteral("<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">");
    html += QStringLiteral("<title>") + toHtml(setName) + QStringLiteral(" – Keyboard Shortcuts</title>");
    html += QStringLiteral(
        "<style>body{font-family:sans-serif;margin:2em}table{border-collapse:collapse;"
        "width:100%;margin-bottom:2em}td,th{border:1px solid #ccc;padding:2px 8px;"
        "text-align:left;vertical-align:top}tr.group th{background:#eee}</style>");
    html += QStringLiteral("</head><body><h1>") + toHtml(setName) + QStringLiteral("</h1>\n");
    for (const ShortcutSummarySection& section : sections) {
        html += QStringLiteral("<h2>") + toHtml(section.title) + QStringLiteral("</h2>\n");
        html += QStringLiteral("<table><thead><tr><th>Command</th><th>Shortcut</th></tr></thead><tbody>\n");
        QString group;
        for (const ShortcutSummaryRow& row : section.rows) {
            if (!row.group.isEmpty() && row.group != group) {
                group = row.group;
                html += QStringLiteral("<tr class=\"group\"><th colspan=\"2\">") + toHtml(group)
                    + QStringLiteral("</th></tr>\n");
            }
            QStringList keys;
            for (const QString& key : row.shortcuts) {
                keys << toHtml(key);
            }
            html += QStringLiteral("<tr><td>") + toHtml(row.command) + QStringLiteral("</td><td>")
                + keys.join(QStringLiteral("<br>")) + QStringLiteral("</td></tr>\n");
        }
        html += QStringLiteral("</tbody></table>\n");
    }
    html += QStringLiteral("</body></html>\n");
    return html;
}

bool applyLegacyActualPixels(ShortcutBindings* commands, bool legacy,
                             const ShortcutBindings& defaults)
{
    const QString id = QString::fromLatin1(command_ids::ViewActualPixels);
    const QKeySequence actual(Qt::CTRL | Qt::Key_1);
    const QKeySequence moved(Qt::CTRL | Qt::ALT | Qt::Key_0);
    const QKeySequence from = legacy ? actual : moved;
    const QKeySequence to = legacy ? moved : actual;
    if (!commands->value(id).contains(from)) {
        return false;
    }
    for (auto it = commands->begin(); it != commands->end(); ++it) {
        if (it.key() != id) {
            it.value().removeAll(to);
        }
    }
    QList<QKeySequence>& own = (*commands)[id];
    own.removeAll(to);
    own.replace(own.indexOf(from), to);
    if (!legacy) {
        for (auto it = defaults.cbegin(); it != defaults.cend(); ++it) {
            if (it.key() != id && it.value().contains(moved)) {
                QList<QKeySequence>& other = (*commands)[it.key()];
                if (!other.contains(moved)) {
                    other << moved;
                }
            }
        }
    }
    return true;
}

QStringList removeCommandFromShortcutSets(const QString& commandId)
{
    QStringList failed;
    for (const QString& name : shortcutSetNames()) {
        ShortcutSet set;
        if (!loadShortcutSet(name, &set) || set.commands.remove(commandId) == 0) {
            continue;
        }
        if (!saveShortcutSet(set)) {
            failed.append(name);
        }
    }
    return failed;
}

} // namespace pictura
