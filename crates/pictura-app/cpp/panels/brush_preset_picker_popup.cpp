#include "brush_preset_picker.h"
#include "brush_picker_sections.h"

#include <QtCore/QEvent>
#include <QtGui/QHideEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QShowEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>

#include <algorithm>

namespace pictura {

void BrushPresetPicker::popUpUnder(QWidget* anchor)
{
    sync();
    adjustSize();
    const QPoint where = anchor ? anchor->mapToGlobal(QPoint(0, anchor->height()))
                                : mapToGlobal(QPoint(0, 0));
    moveWithinParent(where);
    raise();
    show();
}

void BrushPresetPicker::popUpAt(const QPoint& globalPos)
{
    sync();
    adjustSize();
    // A small offset keeps the pointer off the overlay, so the canvas brush ring
    // stays visible at once.
    moveWithinParent(globalPos + QPoint(12, 12));
    raise();
    show();
}

void BrushPresetPicker::moveWithinParent(const QPoint& globalTopLeft)
{
    QWidget* host = parentWidget();
    if (!host) {
        move(globalTopLeft);
        return;
    }
    const QPoint local = host->mapFromGlobal(globalTopLeft);
    move(std::clamp(local.x(), 0, std::max(0, host->width() - width())),
         std::clamp(local.y(), 0, std::max(0, host->height() - height())));
}

void BrushPresetPicker::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    emit opened();
}

void BrushPresetPicker::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    emit closed();
}

void BrushPresetPicker::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        if (grid_) {
            buildGrid();
        }
        if (grid_ && paint_) {
            sync();
        }
    }
}

bool BrushPresetPicker::eventFilter(QObject* watched, QEvent* event)
{
    if (!isVisible()) {
        return QWidget::eventFilter(watched, event);
    }
    // A menu or dialog the picker opened takes its own clicks and Escape.
    if (QApplication::activePopupWidget()) {
        return QWidget::eventFilter(watched, event);
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::NonClientAreaMouseButtonPress: {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        const QRect frame(mapToGlobal(QPoint(0, 0)), size());
        const QPoint where = mouse->globalPosition().toPoint();
        if (!frame.contains(where) && !qobject_cast<QDialog*>(QApplication::topLevelAt(where))) {
            // Hide without consuming: the press reaches the widget under the
            // pointer, so a press on the canvas starts the stroke.
            hide();
        }
        break;
    }
    case QEvent::KeyPress:
        if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape
            && !qobject_cast<QDialog*>(QApplication::activeWindow())) {
            hide();
            return true;
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace pictura
