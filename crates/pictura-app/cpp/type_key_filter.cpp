// Key routing for an open Type session, lifted out of tool_type.cpp.

#include "type_key_filter.h"

#include "text_input.h"
#include "type_text_edit.h"

#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtCore/QEvent>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QWidget>

namespace pictura {

namespace {

bool g_useSmartQuotes = true;
bool g_escCommitsText = false;

bool opensQuote(QChar before)
{
    return before.isNull() || before.isSpace() || before == QLatin1Char('\r')
        || before == QLatin1Char('\n') || QStringLiteral("([{—–-").contains(before);
}

} // namespace

void setUseSmartQuotes(bool on)
{
    g_useSmartQuotes = on;
}

bool useSmartQuotes()
{
    return g_useSmartQuotes;
}

void setEscKeyCommitsText(bool on)
{
    g_escCommitsText = on;
}

bool escKeyCommitsText()
{
    return g_escCommitsText;
}

QString applySmartQuotes(const QString& text, QChar before)
{
    QString result;
    result.reserve(text.size());
    QChar previous = before;
    for (const QChar c : text) {
        if (c == QLatin1Char('"')) {
            result.append(opensQuote(previous) ? QChar(0x201C) : QChar(0x201D));
        } else if (c == QLatin1Char('\'')) {
            result.append(opensQuote(previous) ? QChar(0x2018) : QChar(0x2019));
        } else {
            result.append(c);
        }
        previous = c;
    }
    return result;
}

void insertTypeText(TypeTextEdit& edit, const QString& text)
{
    if (!useSmartQuotes()) {
        edit.insert(text);
        return;
    }
    const int at = edit.selectionStart();
    const QChar before = at > 0 ? edit.text().at(at - 1) : QChar();
    edit.insert(applySmartQuotes(text, before));
}

bool commitKey(const QKeyEvent& key)
{
    const bool enter = key.key() == Qt::Key_Return || key.key() == Qt::Key_Enter;
    return enter
        && (key.modifiers().testFlag(Qt::ControlModifier)
            || key.modifiers().testFlag(Qt::KeypadModifier));
}

bool sessionKey(const QKeyEvent& key)
{
    if (commitKey(key)) {
        return true;
    }
    if (key.modifiers() & Qt::MetaModifier) {
        return false;
    }
    const bool ctrl = key.modifiers() & Qt::ControlModifier;
    switch (key.key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Escape:
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Home:
    case Qt::Key_End:
        return true;
    case Qt::Key_A:
    case Qt::Key_C:
    case Qt::Key_X:
    case Qt::Key_V:
        if (ctrl) {
            return true;
        }
        break;
    default:
        break;
    }
    return !ctrl && !key.text().isEmpty() && key.text().at(0).isPrint();
}

bool TypeKeyFilter::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress) {
        return false;
    }
    auto* widget = qobject_cast<QWidget*>(watched);
    QWidget* window = window_();
    if (!widget || !window || widget->window() != window || isTextInput(widget)) {
        return false;
    }
    auto* key = static_cast<QKeyEvent*>(event);
    if (!sessionKey(*key)) {
        return false;
    }
    if (event->type() == QEvent::ShortcutOverride) {
        event->accept();
    } else {
        key_(*key);
    }
    return true;
}

void typeClipboardKey(TypeTextEdit& edit, int key)
{
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (key == Qt::Key_A) {
        edit.selectAll();
    } else if (key == Qt::Key_V) {
        insertTypeText(edit, clipboard->text());
    } else if (edit.hasSelection()) {
        QString copied = edit.selectedText();
        copied.replace(QLatin1Char('\r'), QLatin1Char('\n'));
        clipboard->setText(copied);
        if (key == Qt::Key_X) {
            edit.insert(QString());
        }
    }
}

} // namespace pictura
