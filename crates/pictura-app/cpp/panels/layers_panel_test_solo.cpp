// The mask solo test seam: synthesize an Alt-click on a row's mask thumbnail,
// routed through the same event filter a real user click takes. Kept in its own
// translation unit so layers_panel_test.cpp stays under its size cap.

#include "layers_panel_test_access.h"

#include "layer_row_delegate.h"
#include "layers_tree_view.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QModelIndex>
#include <QtCore/QPoint>
#include <QtCore/QRect>

#include <QtGui/QMouseEvent>

#include <QtWidgets/QTreeView>

namespace pictura {

bool LayersPanelTestAccess::clickMaskThumbWithModifiersForTest(const QString& path,
                                                     Qt::KeyboardModifiers mods)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect mask = panel_.delegate_->maskThumbRect(panel_.tree_->visualRect(index), index);
    if (mask.isEmpty()) {
        return false;
    }
    const QPoint at = mask.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::altClickMaskThumbnailForTest(const QString& path)
{
    return clickMaskThumbWithModifiersForTest(path, Qt::AltModifier);
}

bool LayersPanelTestAccess::ctrlClickMaskThumbnailForTest(const QString& path)
{
    return clickMaskThumbWithModifiersForTest(path, Qt::ControlModifier);
}

bool LayersPanelTestAccess::ctrlShiftClickMaskThumbnailForTest(const QString& path)
{
    return clickMaskThumbWithModifiersForTest(path, Qt::ControlModifier | Qt::ShiftModifier);
}

bool LayersPanelTestAccess::ctrlAltClickMaskThumbnailForTest(const QString& path)
{
    return clickMaskThumbWithModifiersForTest(path, Qt::ControlModifier | Qt::AltModifier);
}

bool LayersPanelTestAccess::ctrlShiftAltClickMaskThumbnailForTest(const QString& path)
{
    return clickMaskThumbWithModifiersForTest(
        path, Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
}

bool LayersPanelTestAccess::altShiftClickMaskThumbnailForTest(const QString& path)
{
    return clickMaskThumbWithModifiersForTest(path, Qt::AltModifier | Qt::ShiftModifier);
}

} // namespace pictura
