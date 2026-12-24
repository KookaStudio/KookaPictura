// The main window's own key handling: Space pan, the tool-hint keycaps, and
// the keys that reach the window rather than a focused widget (moved out of
// frame.cpp unchanged).

#include "frame_includes.h"
#include "shortcut_set_controller.h"
#include "menu_registrar.h"
#include "text_input.h"

#include "panels/channels_panel.h"

#include <QtWidgets/QApplication>

namespace pictura {

namespace {

Qt::KeyboardModifier cursorModifier(int key)
{
    switch (key) {
    case Qt::Key_Shift: return Qt::ShiftModifier;
    case Qt::Key_Alt: return Qt::AltModifier;
    case Qt::Key_Control: return Qt::ControlModifier;
    default: return Qt::NoModifier;
    }
}

// Keycap label for a key event, matching the labels in `toolHintEntries`; empty
// for a key that no hint shows.
QString hintKeyLabel(const QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Shift:
        return QStringLiteral("Shift");
    case Qt::Key_Alt:
        return QStringLiteral("Alt");
    case Qt::Key_Control:
        return QStringLiteral("Ctrl");
    case Qt::Key_BracketLeft:
        return QStringLiteral("[");
    case Qt::Key_BracketRight:
        return QStringLiteral("]");
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
        return QStringLiteral("Arrows");
    default:
        break;
    }
    if (event->key() >= Qt::Key_A && event->key() <= Qt::Key_Z) {
        return QString(QChar(event->key()));
    }
    return QString();
}

} // namespace

bool PicturaMainWindow::armBirdsEyeShortcut()
{
    ImageView* canvas = imageView();
    return toolShortcut(ToolId::Hand) == QLatin1Char('H') && canvas
        && !isTextInput(QApplication::focusWidget())
        && tools_ && !tools_->dragging()
        && (!tools_->transformSessionActive() || tools_->transformControlsSession())
        && canvas->armBirdsEye();
}

void PicturaMainWindow::keyPressEvent(QKeyEvent* event)
{
    if (hintBar_) {
        hintBar_->setPressedKey(hintKeyLabel(event));
    }
    // Shift+Space is Help > Search's key; when unbound it must not start a pan.
    if (!event->isAutoRepeat() && event->key() == Qt::Key_Space
        && !event->modifiers().testFlag(Qt::ShiftModifier)) {
        ImageView* canvas = imageView();
        // A modal transform keeps Space; the Move tool's controls box (on by
        // default) is passive and pans like the bare canvas.
        if (canvas
            && (!tools_ || !tools_->transformSessionActive() || tools_->transformControlsSession())) {
            canvas->setSpacePan(true);
            event->accept();
            return;
        }
    }
    if (const auto modifier = cursorModifier(event->key()); tools_ && modifier != Qt::NoModifier) {
        tools_->refreshModifierCursor(event->modifiers() | modifier);
    }
    if (tools_ && tools_->puppetWarpActive()) {
        // Puppet Warp's canvas and options own their editing keys. Keep
        // viewport command shortcuts available to the workspace.
        if (dispatchCommandKey(event)) {
            return;
        }
        if (event->key() == Qt::Key_Escape && !isTextInput(QApplication::focusWidget())
            && tools_->handleEscape()) {
            event->accept();
            return;
        }
        QMainWindow::keyPressEvent(event);
        return;
    }
    // A focused value input owns Enter: it commits and deactivates itself, so
    // the key must not also apply the active tool.
    const bool editingValue = isTextInput(QApplication::focusWidget());
    if (!event->isAutoRepeat()
        && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        && !editingValue
        && tools_
        && (tools_->activeTool() == ToolId::Crop
            || tools_->activeTool() == ToolId::PerspectiveCrop)) {
        commitCrop();
        return;
    }
    if (!event->isAutoRepeat()
        && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        && !editingValue
        && tools_
        && tools_->handleFinishPath()) {
        return;
    }
    // The tool letters are window shortcuts and normally take P / H / O first
    // (see rebuildToolShortcuts); this covers a letter with no tool shortcut.
    if (!event->isAutoRepeat() && tools_
        && (event->modifiers() & ~Qt::ShiftModifier) == Qt::NoModifier
        && tools_->handleCropKey(event->key(), event->modifiers() & Qt::ShiftModifier)) {
        event->accept();
        return;
    }
    if (dispatchCommandKey(event)) {
        return;
    }
    if (!event->isAutoRepeat() && event->key() == Qt::Key_H
        && event->modifiers() == Qt::NoModifier
        && commandRegistry()->commandForShortcut(QKeySequence(Qt::Key_H)).isEmpty()
        && armBirdsEyeShortcut()) {
        event->accept();
        return;
    }
    if (!event->isAutoRepeat() && event->key() == Qt::Key_Escape && tools_
        && tools_->handleEscape()) {
        return;
    }
    // Escape leaves isolation mode before it leaves a full-screen screen mode.
    if (!event->isAutoRepeat() && event->key() == Qt::Key_Escape && releaseIsolation()) {
        return;
    }
    if (!event->isAutoRepeat() && event->key() == Qt::Key_Escape
        && screenMode_ != ScreenMode::Standard) {
        setScreenMode(ScreenMode::Standard);
        return;
    }
    if (!event->isAutoRepeat() && event->key() == Qt::Key_F) {
        // Space+F cycles the pane colour; bare F (Shift reverses) is the screen
        // mode. A multi-key QShortcut on F would swallow the first press.
        if (ImageView* canvas = imageView(); canvas && canvas->spacePanForTest()) {
            cycleCanvasColor(!(event->modifiers() & Qt::ShiftModifier));
            return;
        }
        requestScreenMode(nextScreenMode(!(event->modifiers() & Qt::ShiftModifier)));
        return;
    }
    // EU/Scandinavian fallback for the `[`/`]` brush shortcuts: the US
    // QShortcuts above consume the event first, so this only runs when the
    // layout produced a different key value; the native scan code still maps.
    if (!event->isAutoRepeat() && tools_
        && tools_->applyBrushShortcut(event->key(), event->nativeScanCode(),
                                      event->modifiers().testFlag(Qt::ShiftModifier))) {
        return;
    }
    if (tools_ && tools_->handleNudgeKey(event->key(), event->modifiers())) {
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void PicturaMainWindow::keyReleaseEvent(QKeyEvent* event)
{
    if (hintBar_) {
        hintBar_->setPressedKey(QString());
    }
    if (!event->isAutoRepeat() && event->key() == Qt::Key_H) {
        if (ImageView* canvas = imageView(); canvas && canvas->releaseBirdsEyeKey() && toolbox_) {
            toolbox_->handleToolKey(QLatin1Char('H'), false);
        }
    }
    if (!event->isAutoRepeat() && event->key() == Qt::Key_Space) {
        if (ImageView* canvas = imageView(); canvas && canvas->spacePanForTest()) {
            canvas->setSpacePan(false);
            canvas->setPanEnabled(tools_ && !tools_->puppetWarpActive()
                                  && tools_->activeTool() == ToolId::Hand);
            if (tools_) {
                tools_->refreshCursor();
            }
        }
    }
    if (const auto modifier = cursorModifier(event->key()); tools_ && modifier != Qt::NoModifier) {
        tools_->refreshModifierCursor(event->modifiers() & ~Qt::KeyboardModifiers(modifier));
    }
    QMainWindow::keyReleaseEvent(event);
}

} // namespace pictura

namespace pictura {

bool PicturaMainWindow::dispatchCommandKey(QKeyEvent* event)
{
    // Typing `+` takes Shift on most layouts, so Zoom In's Ctrl++ arrives as
    // Ctrl+=, Ctrl+Shift+=, or keypad Ctrl++ and misses the menu shortcut;
    // only keys no shortcut or widget took reach the frame.
    const Qt::KeyboardModifiers mods = event->modifiers();
    if ((mods & Qt::ControlModifier) && !(mods & Qt::AltModifier)
        && (event->key() == Qt::Key_Equal || event->key() == Qt::Key_Plus)) {
        commandRegistry()->dispatch(QLatin1String(command_ids::ViewZoomIn));
        event->accept();
        return true;
    }
    // Ctrl+\ selects the active layer's mask channel: it shows the mask on the
    // canvas (the view-only solo) and toggles back to the composite, matching
    // the Channels panel's mask channel row.
    if ((mods & Qt::ControlModifier) && !(mods & Qt::AltModifier)
        && event->key() == Qt::Key_Backslash) {
        PictureView* view = activeView();
        if (view && view->has_document() && layer_mask_present(*view)) {
            const QString path = layer_selection_anchor(*view);
            mask_solo_set(*view, mask_solo_get(*view) == path ? QString() : path);
            refresh();
            event->accept();
            return true;
        }
    }
    // CS6's channel keys: the Channels panel labels its composite and working
    // colour rows Ctrl+2..5 (Ctrl+~ and Ctrl+1..4 with the legacy option), so
    // they toggle those rows from anywhere in the window, not only while the
    // panel has focus.
    if (!event->isAutoRepeat() && (mods & Qt::ControlModifier) && !(mods & Qt::AltModifier)) {
        QString label;
        const bool shifted = mods & Qt::ShiftModifier;
        if (shortcutSets_->legacyChannelShortcuts()) {
            if (event->key() == Qt::Key_AsciiTilde || (!shifted && event->key() == Qt::Key_QuoteLeft)) {
                label = QStringLiteral("Ctrl+~");
            } else if (!shifted && event->key() >= Qt::Key_1 && event->key() <= Qt::Key_4) {
                label = QStringLiteral("Ctrl+%1").arg(event->key() - Qt::Key_0);
            }
        } else if (!shifted && event->key() >= Qt::Key_2 && event->key() <= Qt::Key_5) {
            label = QStringLiteral("Ctrl+%1").arg(event->key() - Qt::Key_0);
        }
        ChannelsPanel* panel = label.isEmpty() || !panels_ ? nullptr : panels_->channelsPanel();
        if (panel && panel->toggleChannelForShortcut(label)) {
            event->accept();
            return true;
        }
    }
    // A top-level floating document forwards keys the canvas did not claim.
    if (event->key() == Qt::Key_Backspace && !isTextInput(QApplication::focusWidget())
        && (mods == Qt::AltModifier || mods == Qt::ControlModifier
            || mods == (Qt::AltModifier | Qt::ShiftModifier)
            || mods == (Qt::ControlModifier | Qt::ShiftModifier))) {
        if (!commandRegistry()->commandForShortcut(QKeySequence(mods | Qt::Key_Backspace)).isEmpty()) {
            return false;
        }
        if (!event->isAutoRepeat()) {
            quickFill(mods.testFlag(Qt::AltModifier), mods.testFlag(Qt::ShiftModifier));
        }
        event->accept();
        return true;
    }
    // CS6: Delete / Backspace clear a selection, else delete the selected
    // layer(s), once no tool has claimed the key.
    if (!event->isAutoRepeat() && mods == Qt::NoModifier
        && (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)) {
        if (handleDeleteKey()) {
            event->accept();
            return true;
        }
    }
    return false;
}

bool PicturaMainWindow::handleDeleteKey()
{
    return menu_ && menu_->handleDeleteKey();
}

} // namespace pictura
