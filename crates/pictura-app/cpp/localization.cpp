#include "localization.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QEvent>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QPair>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QResource>
#include <QtCore/QSaveFile>
#include <QtCore/QSet>
#include <QtCore/QSignalBlocker>
#include <QtCore/QStandardPaths>
#include <QtCore/QThread>
#include <QtCore/QUuid>
#include <QtCore/QXmlStreamReader>
#include <QtGui/QAction>
#include <QtGui/QGuiApplication>
#include <QtGui/QTextDocument>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QWidget>

#include <optional>
#include <utility>

static void initTranslationResources()
{
    static const bool initialized = [] {
        Q_INIT_RESOURCE(pictura_translations);
        return true;
    }();
    Q_UNUSED(initialized);
}

namespace pictura {
namespace {

constexpr qsizetype kMaxCatalogBytes = 8 * 1024 * 1024;
constexpr qsizetype kMaxCatalogEntries = 20000;
constexpr qsizetype kMaxMessageChars = 8192;
constexpr int kMaxXmlDepth = 16;
constexpr char kImportPrefix[] = "import:";

struct MessageKey {
    QString context;
    QString source;
    QString disambiguation;

    bool operator==(const MessageKey& other) const
    {
        return context == other.context && source == other.source
            && disambiguation == other.disambiguation;
    }
};

size_t qHash(const MessageKey& key, size_t seed = 0) noexcept
{
    return qHashMulti(seed, key.context, key.source, key.disambiguation);
}

struct Catalog {
    QLocale language;
    QHash<MessageKey, QString> messages;
};

bool hasPlainTextRendering(const QString& context)
{
    return context == QLatin1String("PicturaCommands")
        || context == QLatin1String("PicturaTools")
        || context == QLatin1String("PicturaFiles")
        || context == QLatin1String("pictura::NewDocumentDialog")
        || context == QLatin1String("pictura::PreferencesDialog")
        || context == QLatin1String("pictura::UpdatePreferencesPage")
        || context == QLatin1String("pictura::AgentControlPage");
}

QString readMessageText(QXmlStreamReader& xml)
{
    QString text;
    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::EndElement) {
            break;
        }
        if (token == QXmlStreamReader::Characters) {
            text += xml.text();
        } else if (token == QXmlStreamReader::StartElement) {
            if (xml.name() != QLatin1String("byte")) {
                xml.raiseError(QStringLiteral("Unexpected element in translation text."));
                break;
            }
            auto encoded = xml.attributes().value(QStringLiteral("value"));
            const bool hex = encoded.startsWith(QLatin1Char('x'));
            if (hex) {
                encoded = encoded.sliced(1);
            }
            bool ok = false;
            const auto value = encoded.toUInt(&ok, hex ? 16 : 10);
            if (!ok || value == 0 || value > 0xff
                || xml.readNext() != QXmlStreamReader::EndElement) {
                xml.raiseError(QStringLiteral("Invalid byte in translation text."));
                break;
            }
            text += QChar(static_cast<ushort>(value));
        }
        if (text.size() > kMaxMessageChars) {
            xml.raiseError(QStringLiteral("Translation text is too long."));
            break;
        }
    }
    return text;
}

void skipMetadata(QXmlStreamReader& xml, int depth)
{
    while (xml.readNextStartElement()) {
        if (depth >= kMaxXmlDepth) {
            xml.raiseError(QStringLiteral("Translation XML is too deeply nested."));
            return;
        }
        skipMetadata(xml, depth + 1);
    }
}

void readMessage(QXmlStreamReader& xml, const QString& context, Catalog& catalog,
                 const QTranslator& bundledMessages)
{
    MessageKey key{context, {}, {}};
    QString translation;
    bool finished = false;
    const bool supported = !xml.attributes().hasAttribute(QStringLiteral("id"))
        && xml.attributes().value(QStringLiteral("numerus")) != QLatin1String("yes");
    if (!supported) {
        skipMetadata(xml, 3);
        return;
    }
    while (xml.readNextStartElement()) {
        if (xml.name() == QLatin1String("source")) {
            key.source = readMessageText(xml);
        } else if (xml.name() == QLatin1String("comment")) {
            key.disambiguation = readMessageText(xml);
        } else if (xml.name() == QLatin1String("translation")) {
            finished = xml.attributes().value(QStringLiteral("type")).isEmpty();
            if (finished && !xml.attributes().hasAttribute(QStringLiteral("variants"))) {
                translation = readMessageText(xml);
            } else {
                skipMetadata(xml, 4);
            }
        } else {
            skipMetadata(xml, 4);
        }
    }
    if (xml.hasError() || !finished || translation.isEmpty() || key.source.isEmpty()) {
        return;
    }
    if (bundledMessages.translate(key.context.toUtf8().constData(), key.source.toUtf8().constData(),
                                  key.disambiguation.toUtf8().constData()).isNull()) {
        return;
    }
    if (!hasPlainTextRendering(key.context)
        && (translation.contains(QLatin1Char('<')) || Qt::mightBeRichText(key.source))) {
        return;
    }
    const auto existing = catalog.messages.constFind(key);
    if (existing != catalog.messages.cend()) {
        if (*existing != translation) {
            xml.raiseError(QStringLiteral("Conflicting translations for the same message."));
        }
        return;
    }
    if (catalog.messages.size() >= kMaxCatalogEntries) {
        xml.raiseError(QStringLiteral("Too many translation messages."));
        return;
    }
    catalog.messages.insert(std::move(key), std::move(translation));
}

void readContext(QXmlStreamReader& xml, Catalog& catalog, const QTranslator& bundledMessages)
{
    QString context;
    while (xml.readNextStartElement()) {
        if (xml.name() == QLatin1String("name")) {
            context = readMessageText(xml);
        } else if (xml.name() == QLatin1String("message") && !context.isEmpty()) {
            readMessage(xml, context, catalog, bundledMessages);
        } else {
            skipMetadata(xml, 3);
        }
    }
}

std::optional<Catalog> parseCatalog(const QByteArray& bytes)
{
    QXmlStreamReader xml(bytes);
    while (!xml.atEnd() && !xml.isStartElement()) {
        xml.readNext();
        if (xml.isDTD()
            && (xml.dtdName() != QLatin1String("TS") || !xml.dtdPublicId().isEmpty()
                || !xml.dtdSystemId().isEmpty() || !xml.entityDeclarations().isEmpty()
                || !xml.notationDeclarations().isEmpty() || xml.text().contains(QLatin1Char('[')))) {
            return std::nullopt;
        }
    }
    if (xml.hasError() || xml.name() != QLatin1String("TS") || !xml.namespaceUri().isEmpty()) {
        return std::nullopt;
    }
    const auto version = xml.attributes().value(QStringLiteral("version"));
    if (!version.isEmpty() && version != QLatin1String("2.1") && version != QLatin1String("2.0")) {
        return std::nullopt;
    }
    Catalog catalog{QLocale(xml.attributes().value(QStringLiteral("language")).toString()), {}};
    if (catalog.language.language() == QLocale::C) {
        return std::nullopt;
    }
    initTranslationResources();
    QTranslator bundledMessages;
    if (!bundledMessages.load(QStringLiteral(":/i18n/pictura_de.qm"))) {
        return std::nullopt;
    }
    while (xml.readNextStartElement()) {
        if (xml.name() == QLatin1String("dependencies")) {
            return std::nullopt;
        }
        if (xml.name() == QLatin1String("context")) {
            readContext(xml, catalog, bundledMessages);
        } else {
            skipMetadata(xml, 2);
        }
    }
    while (!xml.atEnd()) {
        xml.readNext();
    }
    if (xml.hasError() || catalog.messages.isEmpty()) {
        return std::nullopt;
    }
    return catalog;
}

QByteArray readCatalogFile(const QString& path)
{
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QByteArray bytes = file.read(kMaxCatalogBytes + 1);
    return bytes.size() <= kMaxCatalogBytes && file.error() == QFile::NoError ? bytes : QByteArray{};
}

class CommunityTranslator final : public QTranslator {
public:
    explicit CommunityTranslator(Catalog catalog) : messages_(std::move(catalog.messages)) {}

    bool isEmpty() const override { return messages_.isEmpty(); }

    QString translate(const char* context, const char* sourceText, const char* disambiguation,
                      int n) const override
    {
        if (n >= 0 || !context || !sourceText) {
            return {};
        }
        MessageKey key{QString::fromUtf8(context), QString::fromUtf8(sourceText),
                       QString::fromUtf8(disambiguation)};
        const auto match = messages_.constFind(key);
        if (match != messages_.cend()) {
            return *match;
        }
        if (!key.disambiguation.isEmpty()) {
            key.disambiguation.clear();
            return messages_.value(key);
        }
        return {};
    }

private:
    QHash<MessageKey, QString> messages_;
};

QString importPath(const QString& selection)
{
    if (!selection.startsWith(QLatin1String(kImportPrefix))) {
        return {};
    }
    const QString id = selection.sliced(qsizetype(sizeof(kImportPrefix) - 1));
    const QUuid uuid = QUuid::fromString(id);
    if (uuid.isNull() || uuid.toString(QUuid::WithoutBraces) != id) {
        return {};
    }
    return QDir(uiTranslationsDirectory()).filePath(id + QStringLiteral(".ts"));
}

// ---- Translation lookup tracking and live UI retranslation ----

struct MessageRef {
    QString context;
    QString source;
    QString disambiguation;
};

using TextIndex = QHash<QString, QList<MessageRef>>;

TextIndex g_textIndex;
TextIndex g_pendingIndex;
bool g_hasPendingIndex = false;
std::unique_ptr<QTranslator> g_ownedTranslator;
QPointer<QTranslator> g_activeTranslator;
bool g_runtimeReady = false;

void recordTranslation(const char* context, const char* source, const char* disambiguation,
                       const QString& result)
{
    const auto* app = QCoreApplication::instance();
    // Only GUI-thread lookups can populate the in-place widget text index.
    if (!app || QThread::currentThread() != app->thread()
        || !context || !source || result.isEmpty()) {
        return;
    }
    const QString keyContext = QString::fromUtf8(context);
    const QString keySource = QString::fromUtf8(source);
    const QString keyDisambiguation = disambiguation ? QString::fromUtf8(disambiguation) : QString();
    auto& refs = g_textIndex[result];
    for (const MessageRef& ref : refs) {
        if (ref.context == keyContext && ref.source == keySource
            && ref.disambiguation == keyDisambiguation) {
            return;
        }
    }
    if (refs.size() < 64) {
        refs.append(MessageRef{keyContext, keySource, keyDisambiguation});
    }
}

class RecordingTranslator final : public QTranslator {
public:
    explicit RecordingTranslator(std::unique_ptr<QTranslator> inner)
        : inner_(std::move(inner))
    {
    }

    bool isEmpty() const override { return !inner_ || inner_->isEmpty(); }

    QString translate(const char* context, const char* sourceText, const char* disambiguation,
                      int n) const override
    {
        if (!inner_) {
            return {};
        }
        const QString result = inner_->translate(context, sourceText, disambiguation, n);
        if (!result.isNull() && !result.isEmpty()) {
            recordTranslation(context, sourceText, disambiguation, result);
        }
        return result;
    }

private:
    std::unique_ptr<QTranslator> inner_;
};

class SourceTracker final : public QTranslator {
public:
    bool isEmpty() const override { return false; }

    QString translate(const char* context, const char* sourceText, const char* disambiguation,
                      int n) const override
    {
        Q_UNUSED(n);
        if (context && sourceText) {
            recordTranslation(context, sourceText, disambiguation,
                              QString::fromUtf8(sourceText));
        }
        return {};
    }
};

class LanguageChangeBlocker final : public QObject {
public:
    explicit LanguageChangeBlocker(QObject* application)
        : application_(application)
    {
        if (application_) {
            application_->installEventFilter(this);
        }
    }

    ~LanguageChangeBlocker() override { release(); }

    void release()
    {
        if (application_) {
            if (QCoreApplication::instance() == application_) {
                application_->removeEventFilter(this);
            }
            application_ = nullptr;
        }
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == application_ && event->type() == QEvent::LanguageChange) {
            return true;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QObject* application_ = nullptr;
};

QString substitutePlaceholders(const QString& text, const QHash<QString, QString>& args)
{
    if (args.isEmpty() || text.isEmpty()) {
        return text;
    }
    QString out;
    out.reserve(text.size() + 16);
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) != QLatin1Char('%')) {
            out += text.at(i);
            continue;
        }
        qsizetype j = i + 1;
        if (j < text.size() && text.at(j) == QLatin1Char('L')) {
            ++j;
        }
        if (j >= text.size() || !(text.at(j).isDigit() || text.at(j) == QLatin1Char('n'))) {
            out += text.at(i);
            continue;
        }
        qsizetype start = j;
        if (text.at(j) == QLatin1Char('n')) {
            ++j;
        } else {
            while (j < text.size() && text.at(j).isDigit()) {
                ++j;
            }
        }
        const QString token = text.mid(start, j - start);
        const auto found = args.constFind(token);
        if (found != args.cend()) {
            out += found.value();
        } else {
            out += text.mid(i, j - i);
        }
        i = j - 1;
    }
    return out;
}

struct TemplateEntry {
    QRegularExpression regex;
    QList<QPair<QString, int>> captures;
    QList<MessageRef> refs;
};

QList<TemplateEntry> buildTemplates(const TextIndex& index)
{
    QList<TemplateEntry> templates;
    for (auto it = index.cbegin(); it != index.cend(); ++it) {
        const QString& text = it.key();
        bool hasPlaceholder = false;
        for (qsizetype i = 0; i + 1 < text.size(); ++i) {
            if (text.at(i) != QLatin1Char('%')) {
                continue;
            }
            qsizetype j = i + 1;
            if (j < text.size() && text.at(j) == QLatin1Char('L')) {
                ++j;
            }
            if (j < text.size() && (text.at(j).isDigit() || text.at(j) == QLatin1Char('n'))) {
                hasPlaceholder = true;
                break;
            }
        }
        if (!hasPlaceholder) {
            continue;
        }
        QString pattern = QStringLiteral("^");
        QList<QPair<QString, int>> captures;
        int groups = 0;
        for (qsizetype i = 0; i < text.size();) {
            bool placeholder = false;
            if (text.at(i) == QLatin1Char('%')) {
                qsizetype j = i + 1;
                if (j < text.size() && text.at(j) == QLatin1Char('L')) {
                    ++j;
                }
                if (j < text.size() && (text.at(j).isDigit() || text.at(j) == QLatin1Char('n'))) {
                    const qsizetype start = j;
                    if (text.at(j) == QLatin1Char('n')) {
                        ++j;
                    } else {
                        while (j < text.size() && text.at(j).isDigit()) {
                            ++j;
                        }
                    }
                    const QString token = text.mid(start, j - start);
                    if (token == QLatin1String("n") || (token.toInt() > 0 && !token.startsWith(QLatin1Char('0')))) {
                        pattern += token == QLatin1String("n") ? QStringLiteral("(\\d+)")
                                                               : QStringLiteral("(.*?)");
                        captures.append(qMakePair(token, ++groups));
                        i = j;
                        placeholder = true;
                    }
                }
            }
            if (!placeholder) {
                pattern += QRegularExpression::escape(QString(text.at(i)));
                ++i;
            }
        }
        pattern += QLatin1Char('$');
        TemplateEntry entry;
        entry.regex = QRegularExpression(pattern, QRegularExpression::DotMatchesEverythingOption);
        if (!entry.regex.isValid()) {
            continue;
        }
        entry.captures = std::move(captures);
        entry.refs = it.value();
        templates.append(std::move(entry));
    }
    return templates;
}

void collectOutputs(const QList<MessageRef>& refs, const QHash<QString, QString>& args,
                    QSet<QString>& outputs)
{
    for (const MessageRef& ref : refs) {
        const QByteArray context = ref.context.toUtf8();
        const QByteArray source = ref.source.toUtf8();
        const QByteArray disambiguation = ref.disambiguation.toUtf8();
        QString translated = QCoreApplication::translate(
            context.constData(), source.constData(),
            ref.disambiguation.isEmpty() ? nullptr : disambiguation.constData());
        if (!args.isEmpty()) {
            translated = substitutePlaceholders(translated, args);
        }
        if (!translated.isEmpty()) {
            outputs.insert(translated);
        }
    }
}

QString resolveText(const QString& text, const TextIndex& oldIndex,
                    const QList<TemplateEntry>& templates)
{
    if (text.isEmpty()) {
        return text;
    }
    QSet<QString> outputs;
    const auto direct = oldIndex.constFind(text);
    if (direct != oldIndex.cend()) {
        collectOutputs(direct.value(), {}, outputs);
    } else {
        for (const TemplateEntry& entry : templates) {
            const QRegularExpressionMatch match = entry.regex.match(text);
            if (!match.hasMatch()) {
                continue;
            }
            QHash<QString, QString> args;
            for (const auto& capture : entry.captures) {
                if (!args.contains(capture.first)) {
                    args.insert(capture.first, match.captured(capture.second));
                }
            }
            collectOutputs(entry.refs, args, outputs);
            if (outputs.size() > 1) {
                break;
            }
        }
    }
    return outputs.size() == 1 ? *outputs.cbegin() : text;
}

QString mapDisplayedText(const QString& text, const TextIndex& oldIndex,
                         const QList<TemplateEntry>& templates)
{
    if (text.isEmpty()) {
        return text;
    }
    if (text.startsWith(QLatin1String("<qt>")) && text.endsWith(QLatin1String("</qt>"))) {
        QTextDocument document;
        document.setHtml(text);
        const QString plain = document.toPlainText();
        const QString mappedPlain = resolveText(plain, oldIndex, templates);
        if (mappedPlain != plain) {
            return plainUiTooltip(mappedPlain);
        }
        return text;
    }
    return resolveText(text, oldIndex, templates);
}

QString mapActionText(const QString& text, const TextIndex& oldIndex,
                      const QList<TemplateEntry>& templates)
{
    const QString direct = mapDisplayedText(text, oldIndex, templates);
    if (direct != text) {
        return direct;
    }
    if (text.contains(QLatin1Char('&&'))) {
        QString plain = text;
        plain.replace(QLatin1String("&&"), QLatin1String("&"));
        const QString mapped = mapDisplayedText(plain, oldIndex, templates);
        if (mapped != plain) {
            QString escaped = mapped;
            escaped.replace(QLatin1Char('&'), QLatin1String("&&"));
            return escaped;
        }
    }
    const qsizetype tab = text.lastIndexOf(QLatin1Char('\t'));
    if (tab > 0) {
        const QString base = text.left(tab);
        const QString mapped = mapDisplayedText(base, oldIndex, templates);
        if (mapped != base) {
            return mapped + text.mid(tab);
        }
    }
    return text;
}

void retranslateWidget(QWidget* widget, const TextIndex& oldIndex,
                       const QList<TemplateEntry>& templates)
{
    if (!widget || widget->property("picturaUserLabel").toBool()) {
        return;
    }
    const QSignalBlocker blocker(widget);
    const auto update = [&](const QString& value) {
        return mapDisplayedText(value, oldIndex, templates);
    };
    if (!widget->windowTitle().isEmpty()) {
        const QString mapped = update(widget->windowTitle());
        if (mapped != widget->windowTitle()) {
            widget->setWindowTitle(mapped);
        }
    }
    if (!widget->toolTip().isEmpty()) {
        const QString mapped = update(widget->toolTip());
        if (mapped != widget->toolTip()) {
            widget->setToolTip(mapped);
        }
    }
    if (!widget->whatsThis().isEmpty()) {
        const QString mapped = update(widget->whatsThis());
        if (mapped != widget->whatsThis()) {
            widget->setWhatsThis(mapped);
        }
    }
    if (!widget->statusTip().isEmpty()) {
        const QString mapped = update(widget->statusTip());
        if (mapped != widget->statusTip()) {
            widget->setStatusTip(mapped);
        }
    }
    if (!widget->accessibleName().isEmpty()) {
        const QString mapped = update(widget->accessibleName());
        if (mapped != widget->accessibleName()) {
            widget->setAccessibleName(mapped);
        }
    }
    if (!widget->accessibleDescription().isEmpty()) {
        const QString mapped = update(widget->accessibleDescription());
        if (mapped != widget->accessibleDescription()) {
            widget->setAccessibleDescription(mapped);
        }
    }
    if (auto* menu = qobject_cast<QMenu*>(widget)) {
        if (!menu->title().isEmpty()) {
            const QString mapped = update(menu->title());
            if (mapped != menu->title()) {
                menu->setTitle(mapped);
            }
        }
    }
    if (auto* label = qobject_cast<QLabel*>(widget)) {
        const QString mapped = update(label->text());
        if (mapped != label->text()) {
            label->setText(mapped);
        }
    } else if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
        if (!button->text().isEmpty()) {
            const QString mapped = update(button->text());
            if (mapped != button->text()) {
                button->setText(mapped);
            }
        }
    } else if (auto* group = qobject_cast<QGroupBox*>(widget)) {
        const QString mapped = update(group->title());
        if (mapped != group->title()) {
            group->setTitle(mapped);
        }
    } else if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
        if (!edit->placeholderText().isEmpty()) {
            const QString mapped = update(edit->placeholderText());
            if (mapped != edit->placeholderText()) {
                edit->setPlaceholderText(mapped);
            }
        }
    } else if (auto* spin = qobject_cast<QSpinBox*>(widget)) {
        const QString prefix = update(spin->prefix());
        if (prefix != spin->prefix()) {
            spin->setPrefix(prefix);
        }
        const QString suffix = update(spin->suffix());
        if (suffix != spin->suffix()) {
            spin->setSuffix(suffix);
        }
    } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(widget)) {
        const QString prefix = update(spin->prefix());
        if (prefix != spin->prefix()) {
            spin->setPrefix(prefix);
        }
        const QString suffix = update(spin->suffix());
        if (suffix != spin->suffix()) {
            spin->setSuffix(suffix);
        }
    }
    if (auto* combo = qobject_cast<QComboBox*>(widget)) {
        for (int i = 0; i < combo->count(); ++i) {
            const QString mapped = update(combo->itemText(i));
            if (mapped != combo->itemText(i)) {
                combo->setItemText(i, mapped);
            }
        }
    }
    if (auto* tabs = qobject_cast<QTabWidget*>(widget)) {
        for (int i = 0; i < tabs->count(); ++i) {
            const QString mapped = update(tabs->tabText(i));
            if (mapped != tabs->tabText(i)) {
                tabs->setTabText(i, mapped);
            }
            if (!tabs->tabToolTip(i).isEmpty()) {
                const QString tip = update(tabs->tabToolTip(i));
                if (tip != tabs->tabToolTip(i)) {
                    tabs->setTabToolTip(i, tip);
                }
            }
        }
    }
}

void retranslateAllUi(const TextIndex& oldIndex)
{
    const QList<TemplateEntry> templates = buildTemplates(oldIndex);
    const auto widgets = QApplication::allWidgets();
    QSet<QAction*> actions;
    for (QWidget* widget : widgets) {
        retranslateWidget(widget, oldIndex, templates);
        for (QAction* action : widget->actions()) {
            actions.insert(action);
        }
        for (QAction* action : widget->findChildren<QAction*>(QString(), Qt::FindDirectChildrenOnly)) {
            actions.insert(action);
        }
    }
    for (QAction* action : actions) {
        if (!action || action->property("picturaUserLabel").toBool()) {
            continue;
        }
        const QSignalBlocker blocker(action);
        const QString text = mapActionText(action->text(), oldIndex, templates);
        if (text != action->text()) {
            action->setText(text);
        }
        if (!action->toolTip().isEmpty()) {
            const QString tip = mapDisplayedText(action->toolTip(), oldIndex, templates);
            if (tip != action->toolTip()) {
                action->setToolTip(tip);
            }
        }
        if (!action->whatsThis().isEmpty()) {
            const QString tip = mapDisplayedText(action->whatsThis(), oldIndex, templates);
            if (tip != action->whatsThis()) {
                action->setWhatsThis(tip);
            }
        }
        if (!action->statusTip().isEmpty()) {
            const QString tip = mapDisplayedText(action->statusTip(), oldIndex, templates);
            if (tip != action->statusTip()) {
                action->setStatusTip(tip);
            }
        }
    }
}

class LanguageRelay final : public QObject {
public:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == QCoreApplication::instance() && event->type() == QEvent::LanguageChange
            && g_hasPendingIndex) {
            TextIndex old = std::move(g_pendingIndex);
            g_pendingIndex.clear();
            g_hasPendingIndex = false;
            retranslateAllUi(old);
        }
        return QObject::eventFilter(watched, event);
    }
};

bool bundledLanguageCode(const QString& code)
{
    return code == QLatin1String("en") || code == QLatin1String("de")
        || code == QLatin1String("fi") || code == QLatin1String("ar")
        || code == QLatin1String("he");
}

Qt::LayoutDirection directionForBundledLanguage(const QString& code)
{
    return code == QLatin1String("ar") || code == QLatin1String("he") ? Qt::RightToLeft
                                                                       : Qt::LeftToRight;
}

std::unique_ptr<QTranslator> loadBundledTranslator(const QString& code)
{
    if (code == QLatin1String("en") || code.isEmpty()) {
        return {};
    }
    initTranslationResources();
    auto translator = std::make_unique<QTranslator>();
    if (!translator->load(QStringLiteral(":/i18n/pictura_%1.qm").arg(code))) {
        return {};
    }
    return std::make_unique<RecordingTranslator>(std::move(translator));
}

PreparedUiTranslation prepareImpl(const QString& selection, const QStringList& systemLanguages,
                                  bool strict)
{
    PreparedUiTranslation result;
    result.selection = selection;
    const auto fail = [&result]() {
        result.ok = false;
        result.error = QCoreApplication::translate(
            "PicturaFiles", "The selected language could not be loaded.");
        return std::move(result);
    };
    const auto succeedWith = [&result](QString resolved, std::unique_ptr<QTranslator> translator,
                                       Qt::LayoutDirection direction) {
        result.ok = true;
        result.error.clear();
        result.resolvedLanguage = std::move(resolved);
        result.translator = std::move(translator);
        result.direction = direction;
        return std::move(result);
    };

    if (selection.startsWith(QLatin1String(kImportPrefix))) {
        const QString path = importPath(selection);
        if (!path.isEmpty()) {
            if (auto catalog = parseCatalog(readCatalogFile(path))) {
                const auto direction = catalog->language.textDirection();
                auto translator = std::make_unique<CommunityTranslator>(std::move(*catalog));
                return succeedWith(selection,
                                   std::make_unique<RecordingTranslator>(std::move(translator)),
                                   direction);
            }
        }
        if (strict) {
            return fail();
        }
    } else if (bundledLanguageCode(selection)) {
        if (selection == QLatin1String("en")) {
            return succeedWith(selection, {}, Qt::LeftToRight);
        }
        if (auto translator = loadBundledTranslator(selection)) {
            return succeedWith(selection, std::move(translator),
                               directionForBundledLanguage(selection));
        }
        if (strict) {
            return fail();
        }
    } else if (selection != QLatin1String("system") && !selection.isEmpty() && strict) {
        return fail();
    }

    for (const auto& tag : systemLanguages) {
        const QString code = QLocale(tag).name().section(QLatin1Char('_'), 0, 0);
        if (!bundledLanguageCode(code)) {
            continue;
        }
        if (code == QLatin1String("en")) {
            return succeedWith(code, {}, Qt::LeftToRight);
        }
        if (auto translator = loadBundledTranslator(code)) {
            return succeedWith(code, std::move(translator), directionForBundledLanguage(code));
        }
    }
    return succeedWith(QStringLiteral("en"), {}, Qt::LeftToRight);
}

bool publishTranslator(QTranslator* candidate, std::unique_ptr<QTranslator> ownedCandidate,
                       Qt::LayoutDirection direction)
{
    QCoreApplication* app = QCoreApplication::instance();
    if (!app) {
        return false;
    }
    ensureUiTranslationRuntime();
    const TextIndex previousIndex = g_textIndex;
    QTranslator* old = g_activeTranslator.data();
    std::unique_ptr<QTranslator> oldOwned = std::move(g_ownedTranslator);
    bool installed = true;
    {
        LanguageChangeBlocker blocker(app);
        if (old) {
            QCoreApplication::removeTranslator(old);
        }
        if (candidate) {
            installed = QCoreApplication::installTranslator(candidate);
            if (!installed && old) {
                QCoreApplication::installTranslator(old);
            }
        }
    }
    if (!installed) {
        g_ownedTranslator = std::move(oldOwned);
        return false;
    }
    g_ownedTranslator = std::move(ownedCandidate);
    g_activeTranslator = candidate;
    if (auto* gui = qobject_cast<QGuiApplication*>(app)) {
        gui->setLayoutDirection(direction);
    }
    g_textIndex.clear();
    g_pendingIndex = previousIndex;
    g_hasPendingIndex = true;
    QEvent event(QEvent::LanguageChange);
    QCoreApplication::sendEvent(app, &event);
    // Qt posts the per-window LanguageChange events to the next loop turn;
    // flush only those now so the transaction leaves surfaces updated before
    // returning without running unrelated posted work.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
    return true;
}

} // namespace

void ensureUiTranslationRuntime()
{
    if (g_runtimeReady) {
        return;
    }
    QCoreApplication* app = QCoreApplication::instance();
    if (!app) {
        return;
    }
    g_runtimeReady = true;
    auto* relay = new LanguageRelay;
    app->installEventFilter(relay);
    auto* tracker = new SourceTracker;
    {
        LanguageChangeBlocker blocker(app);
        app->installTranslator(tracker);
    }
}

PreparedUiTranslation prepareUiTranslation(const QString& selection,
                                           const QStringList& systemLanguages)
{
    ensureUiTranslationRuntime();
    return prepareImpl(selection, systemLanguages, true);
}

bool applyPreparedUiTranslation(PreparedUiTranslation prepared)
{
    if (!prepared.ok) {
        return false;
    }
    QTranslator* raw = prepared.translator.get();
    auto owned = std::move(prepared.translator);
    return publishTranslator(raw, std::move(owned), prepared.direction);
}

QString uiTranslationsDirectory()
{
    const auto xdg = qEnvironmentVariable("XDG_DATA_HOME");
    const auto base = xdg.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        : xdg;
    return QDir(base).filePath(QStringLiteral("kooka-pictura/translations"));
}

QList<UiLanguageOption> availableUiLanguages()
{
    QList<UiLanguageOption> options{
        {QStringLiteral("system"), QCoreApplication::translate("PicturaFiles", "System")},
        {QStringLiteral("en"), QStringLiteral("English")},
        {QStringLiteral("de"), QStringLiteral("Deutsch")},
        {QStringLiteral("fi"), QStringLiteral("Suomi")},
    };
    initTranslationResources();
    if (QFile::exists(QStringLiteral(":/i18n/pictura_ar.qm"))) {
        options.push_back({QStringLiteral("ar"), QString::fromUtf8("العربية")});
    }
    if (QFile::exists(QStringLiteral(":/i18n/pictura_he.qm"))) {
        options.push_back({QStringLiteral("he"), QString::fromUtf8("עברית")});
    }
    QHash<QString, int> labelCounts;
    const auto files = QDir(uiTranslationsDirectory()).entryInfoList(
        {QStringLiteral("*.ts")}, QDir::Files, QDir::Time | QDir::Reversed);
    for (const auto& file : files) {
        const QString id = QLatin1String(kImportPrefix) + file.completeBaseName();
        if (const auto path = importPath(id); !path.isEmpty()) {
            if (const auto catalog = parseCatalog(readCatalogFile(path))) {
                const auto native = catalog->language.nativeLanguageName();
                const auto base = native.isEmpty() ? catalog->language.name() : native;
                const int count = ++labelCounts[base];
                const auto label = count == 1
                    ? QCoreApplication::translate("PicturaFiles", "%1 (Community)").arg(base)
                    : QCoreApplication::translate("PicturaFiles", "%1 (Community %2)").arg(base).arg(count);
                options.push_back({id, label});
            }
        }
    }
    return options;
}

QString importUiTranslation(const QString& sourcePath, QString* error)
{
    if (error) {
        error->clear();
    }
    const auto bytes = sourcePath.endsWith(QLatin1String(".ts"), Qt::CaseInsensitive)
        ? readCatalogFile(sourcePath) : QByteArray{};
    if (!parseCatalog(bytes)) {
        if (error) {
            *error = QCoreApplication::translate(
                "PicturaFiles", "The file is not a compatible Qt Linguist translation.");
        }
        return {};
    }
    const auto id = QStringLiteral("import:") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    QSaveFile output(importPath(id));
    if (!QDir().mkpath(uiTranslationsDirectory()) || !output.open(QIODevice::WriteOnly)
        || output.write(bytes) != bytes.size() || !output.commit()) {
        if (error) {
            *error = QCoreApplication::translate("PicturaFiles", "The translation could not be saved.");
        }
        return {};
    }
    return id;
}

std::unique_ptr<QTranslator> installUiTranslation(const QString& selection,
                                                  const QStringList& systemLanguages)
{
    ensureUiTranslationRuntime();
    PreparedUiTranslation prepared = prepareImpl(selection, systemLanguages, false);
    if (!prepared.ok) {
        return {};
    }
    if (!prepared.translator) {
        QCoreApplication* app = QCoreApplication::instance();
        if (!app) {
            return {};
        }
        publishTranslator(nullptr, {}, prepared.direction);
        return {};
    }
    QTranslator* raw = prepared.translator.get();
    if (!publishTranslator(raw, {}, prepared.direction)) {
        return {};
    }
    return std::move(prepared.translator);
}

std::unique_ptr<QTranslator> installStartupUiTranslation(
    const QString& selection, bool selfTest, const QStringList& systemLanguages)
{
    if (selfTest) {
        QGuiApplication::setLayoutDirection(Qt::LeftToRight);
        return {};
    }
    return installUiTranslation(selection, systemLanguages);
}

QLocale uiNumericLocale()
{
    QLocale locale;
    locale.setNumberOptions(locale.numberOptions() | QLocale::OmitGroupSeparator
                            | QLocale::RejectGroupSeparator);
    return locale;
}

QString isolateUiData(const QString& text)
{
    if (QGuiApplication::layoutDirection() != Qt::RightToLeft || text.isEmpty()) {
        return text;
    }
    return QChar(0x2068) + text + QChar(0x2069);
}

QString isolateUiNumber(const QString& text)
{
    if (QGuiApplication::layoutDirection() != Qt::RightToLeft || text.isEmpty()) {
        return text;
    }
    return QChar(0x2066) + text + QChar(0x2069);
}

QString plainUiTooltip(const QString& text)
{
    return Qt::mightBeRichText(text) ? QStringLiteral("<qt>%1</qt>").arg(text.toHtmlEscaped())
                                    : text;
}

} // namespace pictura
