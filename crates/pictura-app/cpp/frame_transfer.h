#pragma once

// Copies dropped from one open document into another (#1770). The layer copy
// is `PicturaMainWindow::copyLayersFromDocument`; the pixels copy and the
// refusal check live here, over the frame's public surface. A copy into another
// color mode or bit depth is converted; a Bitmap, Indexed, Duotone, or
// Multichannel target of another mode refuses, as does a conversion the engine
// cannot make, and the status bar says why. Nothing activates on a refusal.

#include <QtCore/QPoint>
#include <QtCore/QString>

#include "frame_forward.h"

namespace pictura {

class PicturaMainWindow;
class PictureView;

// Copy the pixels the live selection of `source` covers on its active layer
// into `target` as a new `Layer N`, placed by `placement` (`offset` for an
// Offset drop); `target` becomes active. False when nothing is copied.
bool copySelectionFromDocument(PicturaMainWindow& frame, PictureView* source,
                               PictureView* target, DropPlacement placement,
                               const QPoint& offset);

// Whether a drop from `source` onto `target` is refused by mode; a refusal is
// also reported in the status bar.
bool refusesTransfer(PicturaMainWindow& frame, const PictureView& source,
                     const PictureView& target);

// Status-bar note for a refused copy: `key` is a mode key ("indexed", ...) or
// "conversion"; nothing when it is empty.
void reportTransferRefusal(PicturaMainWindow& frame, const QString& key);

} // namespace pictura
