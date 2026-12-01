#pragma once

#include <QtCore/QList>
#include <QtCore/QLocale>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QTranslator>
#include <QtCore/Qt>

#include <memory>

namespace pictura {

struct UiLanguageOption {
    QString selection;
    QString label;
};

// A validated, loaded catalog ready to publish. English is a successful result
// with no translator object; failures leave the active language untouched.
struct PreparedUiTranslation {
    bool ok = false;
    QString error;
    QString selection;
    QString resolvedLanguage;
    std::unique_ptr<QTranslator> translator;
    Qt::LayoutDirection direction = Qt::LeftToRight;
};

PreparedUiTranslation prepareUiTranslation(
    const QString& selection, const QStringList& systemLanguages = QLocale::system().uiLanguages());
bool applyPreparedUiTranslation(PreparedUiTranslation prepared);

// Install the runtime's source tracker before widgets are built. Safe to call
// repeatedly; installUiTranslation and the main window call it automatically.
void ensureUiTranslationRuntime();

std::unique_ptr<QTranslator> installUiTranslation(
    const QString& selection, const QStringList& systemLanguages = QLocale::system().uiLanguages());

std::unique_ptr<QTranslator> installStartupUiTranslation(
    const QString& selection, bool selfTest,
    const QStringList& systemLanguages = QLocale::system().uiLanguages());

QString uiTranslationsDirectory();
QList<UiLanguageOption> availableUiLanguages();
QString importUiTranslation(const QString& sourcePath, QString* error);

QLocale uiNumericLocale();

// Some widget APIs auto-detect rich text and provide no plain-text setting.
QString plainUiTooltip(const QString& text);
QString isolateUiData(const QString& text);
QString isolateUiNumber(const QString& text);

} // namespace pictura
