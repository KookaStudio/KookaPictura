#pragma once

#include "gesture_readout.h"
#include "snap.h"
#include "tool_options.h"

#include <QtCore/QJsonObject>
#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtCore/QtMath>
#include <QtGui/QColor>

namespace pictura {

class ImageView;
class PictureView;

// The document pixel under an image-space point: pixel n covers [n, n + 1), as
// the Info panel reads it.
inline QPoint pixelAt(const QPointF& imagePos)
{
    return {qFloor(imagePos.x()), qFloor(imagePos.y())};
}

// The shared services a tool handler may use, implemented by `ToolController`.
// Options are not here: each handler owns or shares its family's
// `ToolOptions` group and reads it directly.
struct ToolServices {
    virtual ~ToolServices() = default;

    virtual PictureView* view() const = 0;
    virtual ImageView* canvas() const = 0;
    virtual void sampledForeground(const QColor& color) = 0;
    virtual void sampledBackground(const QColor& color) = 0;

    virtual QColor foreground() const = 0;
    virtual QColor background() const = 0;
    // The current pointer pressure (0..1): a tablet event's pressure, or 1.0
    // for a mouse.
    virtual double pressure() const = 0;
    virtual bool hasTabletPressure() const = 0;
    // The current pointer tilt (degrees) and rotation (degrees); zero for a
    // mouse.
    virtual double tiltX() const = 0;
    virtual double tiltY() const = 0;
    virtual double pointerRotation() const = 0;
    virtual double stylusWheel() const = 0;
    virtual double backgroundEraserWheel() const { return 1.0; }

    // A modal tool session's history changed; the frame re-evaluates commands.
    virtual void notifyToolSessionChanged() = 0;
    // Re-resolve the canvas cursor from the tool's current state and the live
    // pointer (a handler's `hoverCursor`).
    virtual void refreshCursor() = 0;
    // The Rotate View tool's canvas rotation in degrees clockwise.
    virtual double viewRotation() const = 0;
    virtual void setViewRotation(double degrees) = 0;

    // The controller's selection-move service: start a mask/content translate
    // from `imagePos`. The Move handler and the selection pre-block share it.
    virtual void beginContentMove(PictureView* v, const QPointF& imagePos, bool duplicate) = 0;

    virtual bool dragging() const = 0;
    virtual void setDragging(bool dragging) = 0;
    virtual void ignoreReleaseUntilPress() = 0;
    virtual bool dragCommitted() const = 0;
    virtual void setDragCommitted(bool committed) = 0;
    virtual SelectionMode dragMode() const = 0;
    virtual void setDragMode(SelectionMode mode) = 0;
    virtual SelectionMode resolveSelectionMode(Qt::KeyboardModifiers mods,
                                               bool hasExistingSelection) const = 0;

    // Annotations: re-read the document's color samplers and notes onto the
    // canvas; the note shown in the Notes panel (-1 none); the Ruler's line
    // changed, so its readouts must update.
    virtual void refreshAnnotations() = 0;
    virtual int currentNote() const = 0;
    virtual void setCurrentNote(int index) = 0;
    virtual void notifyRulerChanged() = 0;
    // A Count group or mark changed; the options bar re-reads its state.
    virtual void notifyCountChanged() = 0;

    virtual void refused(const QString& message) = 0;
    // A tool created the layer at `path`; the Layers panel selects it.
    virtual void notifyLayerCreated(const QString& path) = 0;
    // The Layers panel selects the existing layer at `path` (the Move tool's
    // Auto-Select hit).
    virtual void selectLayer(const QString& path) = 0;
    // A Type tool started or stopped taking keystrokes.
    virtual void notifyTextEditing(bool active) = 0;
    virtual void emitSelectionCommitted() = 0;
    // The drag in progress's geometry for the Info panel; the controller clears
    // it when the drag ends, so a tool only publishes.
    virtual void setGestureReadout(const GestureReadout& readout) = 0;

    // Canvas context-menu requests a handler raises; the frame wires them to the
    // widget that owns the menu, which the controller cannot reach.
    virtual void requestZoomMenu(const QPoint& globalPos) = 0;
    virtual void requestBrushPicker(const QPoint& globalPos) = 0;
    virtual void requestIsolationMode() = 0;

    // The Zoom tool changed the canvas zoom by `factor`: the frame applies the
    // same factor to every other document window when `allWindows`, and fits a
    // floating window to the zoomed image when `resizeToFit`.
    virtual void notifyToolZoom(double factor, bool allWindows, bool resizeToFit) = 0;

    // Run the registered command `id` (the selection canvas menu reuses the
    // Select commands this way).
    virtual void requestCommand(const QString& id) = 0;
    // Report a completed tool action as a recorded command step.
    virtual void recordActionCommand(const QString& id, const QJsonObject& params) = 0;

    // View > Snap (#305): the targets for the current press, collected on first
    // use and kept until the next press; empty with Snap off.
    virtual const SnapTargets& snapTargets(const SnapQuery& query = {}) = 0;
    // Smart Guides' pull in screen pixels: 8 with Snap on, 0 (draw only on an
    // exact alignment) with it off.
    virtual double smartGuidePullPx() const = 0;
};

} // namespace pictura
