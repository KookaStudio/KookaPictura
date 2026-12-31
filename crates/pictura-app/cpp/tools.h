#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QMetaType>
#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <functional>
#include <QtGui/QPolygonF>

#include "tool_options.h"
#include "tool_registry.h"
#include "tool_services.h"
#include "tool_sessions.h"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class QKeyEvent;
class QMenu;
class QTimer;

namespace pictura {

class BrushSizeHud;
class HudColorPicker;
class ImageView;
class PuppetWarpEditor;
class PictureView;

// The CS6 catalogue in frozen table order; the enum order matches the
// engine tool catalogue (`pictura_script::tool_catalogue`), which a Qt Test
// checks.
enum class ToolId {
    Move,
    Marquee,
    EllipticalMarquee,
    Lasso,
    PolygonalLasso,
    MagneticLasso,
    MagicWand,
    QuickSelection,
    Crop,
    PerspectiveCrop,
    Slice,
    SliceSelect,
    Eyedropper,
    ColorSampler,
    Ruler,
    Note,
    Count,
    SpotHealingBrush,
    HealingBrush,
    Patch,
    ContentAwareMove,
    RedEye,
    Brush,
    Pencil,
    ColorReplacement,
    MixerBrush,
    CloneStamp,
    PatternStamp,
    HistoryBrush,
    ArtHistoryBrush,
    Eraser,
    BackgroundEraser,
    MagicEraser,
    Gradient,
    PaintBucket,
    Blur,
    Sharpen,
    Smudge,
    Dodge,
    Burn,
    Sponge,
    Pen,
    FreeformPen,
    AddAnchorPoint,
    DeleteAnchorPoint,
    ConvertPoint,
    HorizontalType,
    VerticalType,
    HorizontalTypeMask,
    VerticalTypeMask,
    PathSelection,
    DirectSelection,
    Rectangle,
    RoundedRectangle,
    Ellipse,
    Polygon,
    Line,
    CustomShape,
    ObjectRotate,
    ObjectRoll,
    ObjectPan,
    ObjectSlide,
    ObjectScale,
    CameraRotate,
    CameraRoll,
    CameraPan,
    CameraWalk,
    CameraZoom,
    Hand,
    RotateView,
    Zoom,
    SingleRowMarquee,
    SingleColumnMarquee
};

struct ToolInfo {
    ToolId id;
    const char* name;
    const char* label;
    QChar shortcut;
    Qt::CursorShape cursor;
    const char* hint;
    int group;
    bool implemented;
    bool extendedOnly;
    int hotspotX;
    int hotspotY;
};

const ToolInfo& toolInfo(ToolId id);
const QList<ToolId>& allToolIds();
bool toolImplemented(ToolId id);
// Present in the selected edition, whether or not it is implemented yet. The
// toolbox keeps an unimplemented member in its flyout so the disabled entry is
// visible; Standard drops the Extended-only tools.
bool toolInEdition(ToolId id);
// Implemented and allowed by the selected edition. Standard hides the
// Extended-only tools (the Count tool and the 3D rig); Extended shows them.
bool toolAvailable(ToolId id);
// Implemented, allowed by the edition, and allowed by the active document:
// Color Replacement is unavailable on Bitmap, Indexed, and Multichannel; the
// toning tools are unavailable at 32 bpc.
bool toolAllowedForDocument(ToolId id, const PictureView* view);
// The painting brushes (the B group, the S stamps, the Y history brushes, the
// Eraser and Background Eraser, and the retouch tools): they share the size ring, the `[` / `]` keys, and the paint
// cursor policy.
bool isBrushTool(ToolId id);
QString selectionModeString(SelectionMode mode);

// Asset base name for a tool ("move", "quickselection"), used for the
// `tool.<name>` icon and cursor ids.
QString toolIdName(ToolId id);

// Cursor asset id for a tool under the given modifiers. The marquee tools swap
// to the `.add` / `.remove` variants for Shift / Alt; every other tool keeps
// its plain `tool.<name>` asset.
QString toolCursorId(ToolId id, Qt::KeyboardModifiers mods);

// The selection tools' canvas menu (Deselect, Inverse, Feather…, Refine Edge…),
// parented to the controller's canvas; null without one.
QMenu* selectionCanvasMenu(ToolServices& ctx, const QPointF& imagePos);

// The tool's effective letter: the user's override (Edit > Keyboard
// Shortcuts) when one is set, else the catalogue's. A null QChar means none.
QChar toolShortcut(ToolId id);
// Override a tool's letter (a null QChar removes it); the catalogue letter
// clears the override. resetToolShortcuts() drops every override.
void setToolShortcut(ToolId id, QChar key);
void resetToolShortcuts();
// Every tool whose letter differs from the catalogue's.
QMap<ToolId, QChar> toolShortcutOverrides();

// The distinct slot letters in catalogue order, and the group a letter maps to
// (0 when no tool carries it). Every letter maps to exactly one group; the
// shortcut editor keeps it so by taking a letter away from other groups.
QList<QChar> toolShortcutKeys();
int toolGroupForKey(QChar key);

// One context hint for the bottom status bar. `key` is the keycap label; when
// `commandId` is set the label is taken from that command's registered shortcut
// instead of the literal `key`.
struct ToolHint {
    QString key;
    QString text;
    const char* commandId = nullptr;
};

// The active tool's keycap hints, contextual per tool; empty when the tool has
// none (the status bar then falls back to the tool's text hint).
QList<ToolHint> toolHintEntries(ToolId id);

// True when the single active layer a tool edit may target carries the `PIXELS`
// lock (`LockFlags::PIXELS` = 0x02). Shared by the paint press path and the
// cursor branch; defined in tools_marquee.cpp with the other cursor helpers.
bool activePixelLocked(PictureView* view);

// Why a Gradient, Paint Bucket, Fill or Stroke was refused when
// `edit_refused_for_memory()` says the memory gate refused it (#1207).
QString fillMemoryRefusalMessage();
// The same for a Move press or commit (#1207); defined in tool_move.cpp.
QString moveMemoryRefusalMessage();
// The same for a Free Transform commit (#1207); defined in tool_transform.cpp.
QString transformMemoryRefusalMessage();

// Routes canvas pointer events to the active tool. Implemented tools dispatch
// through the handler registry; the legacy switch covers the rest.
// The answer to "Apply the transformation?" when a tool switch leaves a pending
// transform: commit it, stay in it (no switch), or drop it.
struct ShapeSpec;
void setShapeSpecAppearance(ShapeSpec& spec, const ShapeOptions& options);
ShapeOptions readShapeLayerOptions(const PictureView& view, ShapeOptions options);

enum class TransformDecision { Apply, Cancel, DontApply };
// The answer to "Crop the image?" when a tool switch leaves a pending crop.
enum class CropDecision { Crop, Cancel, DontCrop };

class ToolController : public QObject, public ToolServices {
    Q_OBJECT

public:
    explicit ToolController(QObject* parent = nullptr);
    ~ToolController() override;

    ToolId activeTool() const { return active_; }
    ToolId presentedTool() const { return showSamplerTool_ ? ToolId::Eyedropper : active_; }
    bool cloneOverlayPendingForTest() const;
    void setActiveTool(ToolId id);
    bool filterMixerNumericShortcut(QKeyEvent* key);
    void resetMixerNumericShortcut() { mixerDigitTime_.invalidate(); }

    // A modal tool session's history changed; the frame re-evaluates the
    // Undo/Redo command enabled state.
    void notifyToolSessionChanged() override;

    void onSessionCancelled();
    void onHistoryRestored();
    // The active view presented a region without a frame refresh.
    void onRegionPresented();

    // The tool's handler; null for an unimplemented row. The options UI uses
    // this to reach the handler's family options port.
    ToolHandler* handlerFor(ToolId id) const { return registry_.forTool(id); }

    // The tool's typed option group, resolved through its handler's port;
    // null when the tool has no options. The group's setters clamp and notify.
    template <typename T> T* optionsFor(ToolId id) const
    {
        ToolHandler* handler = registry_.forTool(id);
        if (!handler) {
            return nullptr;
        }
        for (ToolOptions* group : handler->optionGroups()) {
            if (auto* typed = dynamic_cast<T*>(group)) {
                return typed;
            }
        }
        return nullptr;
    }

    // Re-apply the active tool's cursor using the live keyboard modifiers
    // (Shift / Alt select the marquee add / remove cursor variants).
    void refreshCursor();
    // Resolve the cursor from an explicit modifier state. The live path calls
    // the no-arg overload; the offscreen self-test drives this one to check the
    // transient Alt eyedropper without a platform keyboard state.
    void refreshCursor(Qt::KeyboardModifiers mods);
    void refreshModifierCursor(Qt::KeyboardModifiers mods);
    QString cursorIdForModifiersForTest(ToolId id, int mods) const;

    // Restore persisted crop options without re-emitting the save signal (used
    // during startup, before the workspace store exists).
    void applyCropOptions(bool classic, bool deletePixels, double ratio, int grid);
    // The crop cursor zone under an image point (test hook); -1 when not Crop.
    int cropCursorKindForTest(const QPointF& imagePos, int mods);
    // The crop box centre (image space; test hook); empty without a box.
    QPointF cropCenterForTest();

    // The session-command ports, resolved from a tool handler with
    // `dynamic_cast`; null when the handler does not implement the port.
    // `cropCommitSession` is active-aware (Perspective Crop's quad lives only
    // while its tool is active; Crop's staged box survives a switch);
    // `cropBoxSession` and `perspectiveCropSession` target a fixed tool;
    // `textSession` targets the active type tool.
    CropCommitSession* cropCommitSession() const;
    CropBoxSession* cropBoxSession() const;
    PerspectiveCropSession* perspectiveCropSession() const;
    TextSession* textSession() const;
    // Edit > Preferences > Type: new type starts with selected placeholder
    // text. Shared with the type tools, read when a session opens.
    void setTypePlaceholderText(bool on) { *typePlaceholder_ = on; }
    bool typePlaceholderText() const { return *typePlaceholder_; }

    // The Rotate View tool's canvas rotation in degrees clockwise.
    double viewRotation() const;
    void setViewRotation(double degrees);

    // While set, a left press on the canvas samples for a dialog (Color Range)
    // instead of reaching the active tool, under the eyedropper cursor; clear
    // it with an empty function. A picker can also show the temporary
    // Eyedropper in the toolbox and options bar.
    void setCanvasSampler(std::function<void(const QPointF&, Qt::KeyboardModifiers)> sampler,
                          bool continuous = true, bool showEyedropper = false);
    bool handPanEnabled() const;
    bool canvasSamplerActive() const { return bool(canvasSampler_); }

    // While set, hover and left-button canvas input goes to a dialog's
    // refinement brush instead of the active tool. Positions are in image
    // space; clear it with an empty handler.
    enum class CanvasBrushPhase { Hover, Press, Drag, Release };
    using CanvasBrushHandler =
        std::function<void(CanvasBrushPhase, const QPointF&, Qt::KeyboardModifiers)>;
    void setCanvasBrush(CanvasBrushHandler handler);
    bool canvasBrushActive() const { return bool(canvasBrush_); }

    QColor foreground() const override;
    void setForeground(const QColor& color, bool reflected = false);
    QColor background() const override;
    void setBackground(const QColor& color, bool reflected = false);
    double pressure() const override { return pressure_; }
    bool hasTabletPressure() const override { return tabletPressureAvailable_; }
    bool hasTabletWheel() const { return tabletWheelAvailable_; }
    void setTabletPressureAvailable(bool available) { tabletPressureAvailable_ = available; }
    double tiltX() const override { return tiltX_; }
    double tiltY() const override { return tiltY_; }
    double pointerRotation() const override { return rotation_; }
    double stylusWheel() const override { return wheel_; }
    double backgroundEraserWheel() const override { return eraserWheel_; }
    // A tablet event's pressure, or 1.0 from a mouse press.
    void setPressure(double pressure);
    // A tablet event's tilt and rotation; a mouse reports zeros.
    void setPointerPose(double tiltX, double tiltY, double rotation, double wheel);
    // Whether the current FG/BG pair belongs to a mask target. The canvas
    // backdrop and other document chrome keep the image pair while a mask is
    // edited, even though paint and fill use the mask pair.
    void setMaskActive(bool mask);
    void adjustBrushSize(int delta);
    void adjustBrushHardness(int delta);
    // Apply the `[`/`]` brush shortcut by Qt key value or native scan code
    // (evdev 34/35), so it works on EU/Scandinavian layouts. Guarded to the
    // Brush/Pencil tools; returns false when the key is not a brush bracket.
    bool applyBrushShortcut(int key, quint32 nativeScanCode, bool shift);
    // The tone painting-mode quick keys: Dodge/Burn `S`/`M`/`H` select
    // Shadows/Midtones/Highlights, Sponge `S`/`D` select Saturate/Desaturate.
    // False when the active tool is not a toning tool or the key does not apply.
    bool applyToneQuickKey(int key);
    // `Shift+Alt+P`: flip the active tool's Airbrush option. The Brush, Clone
    // Stamp, Pattern Stamp, History Brush, Dodge, and Burn have one; false for
    // every other tool.
    bool toggleAirbrush();

    void bindCanvas(ImageView* canvas);
    void unbindCanvas();
    // The Brush Preset picker opened or closed: while it is open the brush
    // outline stays pinned at the last canvas pointer position (or the canvas
    // centre) and follows Size / Hardness changes; closing clears it.
    void setBrushPickerOpen(bool open);
    bool cancelSingleLineMarquee();
    // Forget a view that is about to be destroyed, so unbinding its canvas
    // never reads a freed pointer.
    void forgetView(PictureView* view);
    ImageView* canvas() const override { return canvas_; }

    // Route a canvas right-click to the active tool's context menu. `canvas` is
    // the document that was clicked; when it is not the bound one, the frame's
    // canvas-activation handler switches to it first so the menu acts on the
    // clicked document. Returns false when the tool offers no canvas menu, so
    // the frame can fall back to the pasteboard colour menu.
    bool routeCanvasContextMenu(ImageView* canvas, const QPointF& imagePos,
                                const QPoint& globalPos);
    // Test hook: build the active tool's canvas menu (no popup), or null when
    // the tool has none.
    QMenu* contextMenuForTest(ImageView* canvas, const QPointF& imagePos);
    // The frame's handler for "a canvas right-click landed on a non-active
    // document": it switches to that document so the menu acts on the clicked
    // one. Unset by default (no cross-document activation).
    void setCanvasActivationHandler(std::function<void(ImageView*)> handler);

    // ToolServices: the shared services a handler receives.
    PictureView* view() const override;
    void sampledForeground(const QColor& color) override;
    void sampledBackground(const QColor& color) override;
    bool dragging() const override { return dragging_; }
    void setDragging(bool dragging) override { dragging_ = dragging; }
    bool dragCommitted() const override { return dragCommitted_; }
    void setDragCommitted(bool committed) override { dragCommitted_ = committed; }
    void ignoreReleaseUntilPress() override { ignoreRelease_ = true; }
    SelectionMode dragMode() const override { return dragMode_; }
    void setDragMode(SelectionMode mode) override { dragMode_ = mode; }
    SelectionMode resolveSelectionMode(Qt::KeyboardModifiers mods,
                                       bool hasExistingSelection) const override;
    void refused(const QString& message) override;
    void notifyLayerCreated(const QString& path) override { emit layerCreated(path); }
    void selectLayer(const QString& path) override { emit layerSelectionRequested(path); }
    void notifyTextEditing(bool active) override { emit textEditingChanged(active); }
    void emitSelectionCommitted() override;
    void setGestureReadout(const GestureReadout& readout) override;
    const GestureReadout& gestureReadout() const { return gesture_; }
    void refreshAnnotations() override;
    int currentNote() const override { return currentNote_; }
    void setCurrentNote(int index) override;
    void notifyRulerChanged() override { emit rulerChanged(); }
    void notifyCountChanged() override { emit countChanged(); }
    // A canvas context menu asks the frame to open the shared widget menu that
    // this controller cannot reach (the toolbox Zoom menu, the options-bar
    // Brush Preset picker) or to enter isolation mode.
    void requestZoomMenu(const QPoint& globalPos) override { emit zoomMenuRequested(globalPos); }
    void requestBrushPicker(const QPoint& globalPos) override
    {
        emit brushPickerRequested(globalPos);
    }
    void requestIsolationMode() override { emit isolationModeRequested(); }
    void notifyToolZoom(double factor, bool allWindows, bool resizeToFit) override
    {
        emit toolZoomed(factor, allWindows, resizeToFit);
    }
    // A tool's canvas menu asks the frame to run a registered command (the
    // selection menu reuses Deselect, Inverse, Feather, and Refine Edge).
    void requestCommand(const QString& id) override { emit commandRequested(id); }
    void recordActionCommand(const QString& id, const QJsonObject& params) override
    {
        emit actionCommandRecorded(id, params);
    }
    // The options bar's Clear for the active Color Sampler, Note, or Ruler tool.
    bool clearAnnotations();

    // Guides (tools_guides.cpp): show the document's guides on the canvas, and
    // View > Lock Guides, which stops a press picking one up.
    void refreshGuides();
    void setGuidesLocked(bool on) { guidesLocked_ = on; }
    // View > Snap / Snap To, from the frame (snap.h).
    void setSnapSettings(const SnapSettings& settings);
    const SnapSettings& snapSettings() const { return snap_; }
    const SnapTargets& snapTargets(const SnapQuery& query = {}) override;
    double smartGuidePullPx() const override { return snap_.enabled ? kSnapDistancePx : 0.0; }
    // View > Lock Slices: the Slice and Slice Select tools ignore gestures.
    void setSlicesLocked(bool on);
    bool canCreateSlicesFromGuides() const;
    void createSlicesFromGuides();
    bool slicesLockedForTest() const { return slicesLocked_; }
    bool guideDragActiveForTest() const { return guideDrag_ >= 0; }
    void beginContentMove(PictureView* v, const QPointF& imagePos, bool duplicate) override;

    // Stroke Path (tools_stroke_path.cpp): press, move and release `tool`'s
    // handler along each run in image pixels, reporting each sample's
    // pressure, so the stroke uses the tool's current options. Each run
    // records the tool's own history state; the caller groups them. False
    // during a live drag, without a document or a handler, or when the tool
    // refuses the first press (it reports why through `refused`).
    struct PathStrokeSample {
        QPointF pos;
        double pressure = 1.0;
    };
    bool strokeAlongPath(ToolId tool, const std::vector<std::vector<PathStrokeSample>>& runs);

    void setViewProvider(std::function<PictureView*()> provider);

    bool hasPendingCrop() const
    {
        CropBoxSession* box = cropBoxSession();
        return box && box->hasPendingCrop();
    }
    QRect pendingCropRect() const
    {
        CropBoxSession* box = cropBoxSession();
        return box ? box->pendingCropRect() : QRect();
    }
    // Arrow-key nudge: the active tool first (Crop nudges its box / pans), then
    // the Move tool's layer nudge. True when a key was consumed.
    bool handleNudgeKey(int key, Qt::KeyboardModifiers mods);
    // The active tool's modal session undo/redo, consulted by Edit Undo/Redo
    // before the document history.
    bool toolUndo();
    bool toolRedo();
    bool canToolUndo() const;
    bool canToolRedo() const;
    static SelectionMode selectionModeForModifiers(SelectionMode base, Qt::KeyboardModifiers mods,
                                                   bool hasExistingSelection);
    QRect marqueeRectForTest(const QPointF& a, const QPointF& b, int mods, bool mirror) const;
    int dragModeForTest() const { return static_cast<int>(dragMode_); }
    int dragModsForTest() const
    {
        ToolHandler* h = registry_.forTool(active_);
        return h ? int(h->dragMods()) : 0;
    }
    bool dragMirrorForTest() const
    {
        ToolHandler* h = registry_.forTool(active_);
        return h && h->marqueeMirror();
    }
    // The cursor id a selection-tool drag shows, derived from the mode captured
    // at press (`dragMode_`) rather than the live keyboard state.
    QString dragCursorId() const;
    // The canvas cursor id a selection-tool hover shows under the given live
    // modifiers: the move-selection cursor when neither Shift nor Alt is held
    // and the pointer is over the selection (or Ctrl previews it); otherwise the
    // tool's modifier cursor asset (Shift -> .add, Alt -> .remove). Static so
    // the gate is testable without live keyboard state.
    static QString hoverCursorId(ToolId id, Qt::KeyboardModifiers mods, bool overSelection,
                                 bool ctrlPreview);
    bool contentMoveActiveForTest() const { return contentMove_; }
    // Test seam: restore the source selection and leave the in-canvas move
    // without entering the platform drag loop.
    bool prepareSelectionDocumentDragForTest();
    // The same for a Move-tool drag of selected pixels: the content move is
    // cancelled (pixels and selection restored); false without one.
    bool preparePixelsDocumentDragForTest();

    // The generic keyboard gestures the frame forwards to the active tool:
    // `handleFinishPath` closes the current path (Enter), `handleEscape` cancels
    // the active gesture (Esc) and returns whether anything was discarded,
    // `handleDeletePoint` drops the selected point (Delete).
    bool handleFinishPath();
    bool handleEscape();
    // The Crop tool's own keys, which win over the tool letters while Crop is
    // active: `P` toggles Classic mode, `H` Show Cropped Area (taken as a no-op
    // in Classic), `O` cycles the overlay and `Shift+O` its orientation. True
    // when the key was taken.
    bool handleCropKey(int key, bool shift);
    bool handleDeletePoint();
    bool mergeShapeComponents();
    void refreshPathSelectionContext();
    bool pathSelectionCanEditShape() const;
    int pathSelectedComponentCount() const;
    bool applySelectedPathOperation(int operation);
    bool arrangeSelectedPathComponents(int operation);
    bool alignSelectedPathEdges();

    // Free Transform session. `beginFreeTransform` starts a session on `path`
    // and shows its overlay; commit/cancel end it. While a session is active
    // normal tool input is suspended and routed to the session.
    bool beginFreeTransform(const QString& path);
    PuppetWarpEditor* puppetWarpEditor();
    bool beginPuppetWarp();
    // Load a recorded Action step's params into the open session; false when
    // they cannot apply to its target.
    bool seedPuppetWarp(const QString& params);
    bool commitPuppetWarp();
    void cancelPuppetWarp();
    bool puppetWarpActive() const;
    // Begin a session on `path`: an empty `mode` is Free Transform, "scale" or
    // "rotate" is a constrained session, and the rest are Skew / Distort /
    // Perspective. All show the same overlay.
    bool beginTransformMode(const QString& path, const QString& mode);
    // Restrict the open similarity session to Scale or Rotate gestures.
    bool setTransformMode(const QString& mode);
    // Apply an exact transform op to the open session; `commit` closes it and
    // records `label` as the history state, otherwise the overlay is refreshed.
    bool applyTransformOp(const QString& op, bool commit, const QString& label);
    // Reapply the last committed transform to the open session and commit it as
    // one "Transform Again" state.
    bool repeatTransform();
    void commitFreeTransform();
    // A changed Move tool controls gesture becomes a pending Free Transform
    // session on release (the bar shows Confirm/Reject); an identity gesture
    // cancels instead.
    void promoteControlsTransform(PictureView& v);
    void cancelFreeTransform();
    // Clear the transform overlay and the Move controls box after a history
    // restore or document swap cancelled the session in Rust.
    void resetTransformUi(bool keepPreview = false);
    bool transformSessionActive() const;
    // Whether the Move tool's `Show Transform Controls` box is up: idle, or a
    // handle gesture in progress. A released changed gesture is a pending modal
    // transform (`transformControlsSession()` false), not a controls session.
    // Derived from the idle-box state plus the session flag, which has one
    // owner; see `tool_transform.cpp`.
    bool transformControlsSession() const;
    // Begin the Move tool's controls-box session directly (the entry point a
    // handle press would take).
    bool beginControlsGestureForTest(PictureView* v) { return beginControlsGesture(v); }
    // A modal transform (Free Transform, Transform submenu, Warp, or a Move
    // controls gesture that ended with a change) is open and not yet committed:
    // the Layer menu and Layers panel are locked, and a tool switch asks first.
    // Asked when a tool switch would leave a pending crop; unset (or headless)
    // behaves as Don't Crop.
    void setCropDecisionPrompt(std::function<CropDecision()> prompt)
    {
        cropPrompt_ = std::move(prompt);
    }
    bool transformPending() const
    {
        return puppetWarpActive() || (transformSessionActive() && !transformControlsSession());
    }
    // Asked when a tool switch would leave a pending transform; unset (or
    // headless) behaves as Don't Apply.
    void setTransformDecisionPrompt(std::function<TransformDecision()> prompt)
    {
        transformPrompt_ = std::move(prompt);
    }
    // Settle a pending transform before an action that would leave it behind (a
    // tool switch or a layer change): Apply commits, Don't Apply cancels, Cancel
    // keeps it; false means the action must not proceed.
    bool resolvePendingTransform();
    // The box is shown but no session runs: it is drawn from the layer's
    // content bounds and the layer is untouched until a handle is grabbed.
    bool transformControlsIdleForTest() const { return controlsIdle_; }
    // The active tool's pointer cursor zone at `imagePos` (`pointerCursorKind`).
    int activeCursorKindForTest(const QPointF& imagePos, int mods);
    // Show or hide the controls box for the current tool, checkbox, selection,
    // and active layer; rebuild it when its target or content rect went stale.
    void syncTransformControls();
    // The transform options bar's setters: they write through to the session
    // and refresh the canvas overlay and the bar.
    bool setTransformPivot(double x, double y);
    // Translate the target so the reference point lands at `(x, y)`.
    bool setTransformPosition(double x, double y);
    bool setTransformPivotPreset(int anchor);
    void setTransformShowPivot(bool on);
    bool setTransformWidth(double pct, bool link);
    bool setTransformHeight(double pct, bool link);
    bool setTransformAngle(double degrees);
    bool setTransformSkew(double hDegrees, double vDegrees);
    bool setTransformInterpolation(const QString& id);
    // Begin a Transform Selection session on the live selection border.
    bool beginTransformSelection();
    enum class PathTransformContext { None, Components, Points };
    PathTransformContext pathTransformContext() const;
    bool canPathTransform(bool points, bool repeat = false) const;
    bool beginPathTransform(const QString& mode, bool points = false, bool repeat = false);
    bool repeatPathTransform(bool points);
    bool pathTransformCommitInProgress() const { return pathTransformCommitInProgress_; }
    // Whether the live transform targets the selection border (the Select
    // menu locks while one is pending).
    bool transformSelectionTarget() const;
    // Edit > Transform > Warp: switch the open session into Warp mode, or
    // begin a Free Transform session on `path` first.
    bool beginWarp(const QString& path);
    // Warp mode's options-bar setters (`impl_transform/warp.rs`).
    bool enterTransformWarp();
    bool leaveTransformWarp();
    bool setTransformWarpStyle(const QString& id);
    bool setTransformWarpValues(double bend, double hDistort, double vDistort);
    bool setTransformWarpVertical(bool vertical);

signals:
    void activeToolChanged(ToolId id);
    void samplerToolPresentationChanged();
    void canvasSamplerChanging();
    void brushSizeChanged(int size);
    void magneticWidthChanged(int width);
    void foregroundSampled(const QColor& color);
    void annotationsChanged();
    // The canvas's held modifier keys changed (the Move bar shows Ctrl's
    // Auto-Select flip).
    void modifiersChanged(int modifiers);
    void selectionCommitted();
    void selectionMovePreviewed();
    // A pixel edit was refused because the target layer's pixels are locked.
    void pixelEditRefused(const QString& message);
    // The Ruler's measuring line changed (drawn, edited, cleared, or another
    // document's line is now shown); the options bar re-reads its readout.
    void rulerChanged();
    // The drag in progress's Info readout changed (None when it ended).
    void gestureReadoutChanged(const pictura::GestureReadout& readout);
    // The Note tool placed or picked note `index` (-1: none); the Notes panel
    // shows it.
    void noteActivated(int index);
    // A Count group or mark changed; the Count options bar re-reads its state.
    void countChanged();
    // The Mixer Brush's paint changed (a stroke, Load, Clean, or Alt-click).
    void mixerReservoirChanged(const QColor& color);
    // Hardness or a Brush Tip Shape field changed (size has brushSizeChanged).
    void brushTipChanged();
    void healingOptionsChanged();
    void tabletSizeInputChanged();
    // Opacity, Flow, Mode, or Airbrush changed (a preset applying its defaults,
    // or `Shift+Alt+P`); the options bar and the Brush panel re-read them.
    void paintSettingsChanged();
    // A stamp tool's options changed (the `Shift+Alt+P` Airbrush flip); the
    // stamp options bars re-read their toggles.
    void stampOptionsChanged();
    // A Dodge/Burn/Sponge option changed (a quick key or `Shift+Alt+P`); the
    // toning options bar re-reads its controls.
    void toneOptionsChanged();
    // An Eyedropper option changed (the bar or the canvas context menu); the
    // options bar re-reads its Sample Size / Sample readouts.
    void eyedropperOptionsChanged();
    void backgroundEraserOptionsChanged();
    // The active Clone Source slot or its contents changed.
    void cloneSourceChanged();
    // The foreground or background colour changed.
    void colorsChanged();
    void foregroundSelected(QColor color);
    void backgroundSelected(QColor color);
    // A tool created the layer at `path` (a committed type layer).
    void layerCreated(const QString& path);
    // A tool asks the Layers panel to select the existing layer at `path`.
    void layerSelectionRequested(const QString& path);
    // Text started or stopped being typed; the Type options bar shows Commit
    // and Cancel only while it is.
    void textEditingChanged(bool active);
    // The Type options changed (the bar, or a reopened type layer's settings).
    void typeOptionsChanged();
    // The shape options changed (the bar, or the active shape layer mirrored).
    void shapeOptionsChanged();
    // The Pen options changed (the bar).
    void penOptionsChanged();
    // Rotate View turned the canvas (a drag, the options bar, or Reset View).
    void viewRotationChanged(double degrees);
    // A modal tool session (e.g. Crop) recorded, walked, or discarded a step.
    void toolSessionChanged();
    void sliceAvailabilityChanged();
    void pathTransformContextChanged();
    // A crop option (mode, grid overlay, ratio, delete pixels) changed; the
    // frame persists the session.
    void cropOptionsChanged();
    // A Move option (Auto-Select, Show Transform Controls, Align To) changed;
    // the frame re-evaluates the Align/Distribute enabled state.
    void moveOptionsChanged();
    // A Free Transform session began, ended, or changed (a canvas gesture, a
    // pivot press, or an options-bar setter); the options bar re-reads it.
    void transformChanged();
    // A changed Puppet Warp mesh was applied; `params` is its Action step (JSON).
    void puppetWarpCommitted(const QString& params);
    // The Puppet Warp session ended by Apply, Cancel, or teardown.
    void puppetWarpEnded();
    // A canvas context menu asks the frame to open the toolbox Zoom preset
    // menu, the options-bar Brush Preset picker, or isolation mode.
    void zoomMenuRequested(const QPoint& globalPos);
    void brushPickerRequested(const QPoint& globalPos);
    void isolationModeRequested();
    // The Zoom tool zoomed the bound canvas by `factor` (notifyToolZoom).
    void toolZoomed(double factor, bool allWindows, bool resizeToFit);
    // A canvas menu action asks the frame to dispatch this command id.
    void commandRequested(const QString& id);
    // A tool completed an action that records as a command step.
    void actionCommandRecorded(const QString& id, const QJsonObject& params);

private:
    QElapsedTimer mixerDigitTime_;
    int mixerFirstDigit_ = -1;
    Qt::KeyboardModifiers mixerDigitModifiers_ = Qt::NoModifier;
    void resetToolSession(bool historyRestored);
    void applyToolPolicy();
    void clearCloneOverlaySource();
    void refreshCloneOverlay();
    static bool isSelectionTool(ToolId id);
    // The selection tools that also offer a canvas menu (the seven ids; the
    // marquee handler serves rectangular and elliptical).
    static bool isSelectionMenuTool(ToolId id);
    bool maybeBeginSelectionMove(PictureView* v, const QPointF& imagePos);
    bool ignoreSingleLineRelease() const;
    void cancelSelectionMove(PictureView* target = nullptr);
    void updateSelectionHover(const QPointF& imagePos);
    void dragSelectionMove(const QPointF& imagePos);
    static QRectF selectionBounds(PictureView* v);
    QPointF selectionMoveOffset(const QPointF& imagePos);
    void dragSelectionToDocument();
    // A selected-pixels Move drag reached another document: cancel it and
    // carry the pixels as a drag of their own (#1770).
    void dragPixelsToDocument();
    void releaseSelectionMove(const QPointF& imagePos);
    void handlePressed(const QPointF& imagePos, int button, int modifiers);
    bool sliceEditingBlocked() const;
    // A press while a Free Transform session is live: gesture modifiers,
    // guide snapping, and the Move controls-box handoff.
    bool handleTransformPress(PictureView* v, const QPointF& imagePos,
                              Qt::KeyboardModifiers mods);
    void handleMoved(const QPointF& imagePos);
    // Feed a live transform handle drag the pointer at `imagePos` with `mods`;
    // a modifier change re-runs it at the last drag position, so Alt or Shift
    // switches the gesture without a pointer move.
    void dragTransform(PictureView& v, const QPointF& imagePos, Qt::KeyboardModifiers mods);
    // End a handle drag; a box rotated to a right angle lands on the pixel grid.
    void releaseTransformHandle(PictureView& v);
    void handleModifiers(int modifiers);
    void handleReleased(const QPointF& imagePos);
    QList<int> pathTransformSelection(bool points) const;
    void updateBrushOutline(const QPointF& imagePos);
    // Re-apply the brush outline at the live pointer, for the changes that
    // leave it stale: the Eraser's Mode, the canvas zoom, the brush size.
    void refreshBrushOutline();
    bool cloneSamplingOwnsPointer(Qt::KeyboardModifiers mods) const;
    // The image position the pinned picker preview draws at: the retained
    // pointer position, or the canvas centre when none was recorded.
    QPointF brushPreviewImagePos() const;
    // The Eraser's Mode is Block, whose tip is a square of a screen-space size.
    bool eraserBlockMode() const;
    void updateSamplingRing(const QPointF& imagePos);
    void updateTransformOverlay(PictureView* v);
    void setTransformCursor(const QPointF& imagePos);
    // The pointer a snapped Free Transform drag feeds `transform_move`, and the
    // target lines the dragged handle or box landed on.
    QPointF transformSnapPointer(const QPointF& imagePos);
    void showTransformSnapLines(PictureView& v);
    // The Perspective drag's angle readout beside the pointer; cleared when
    // the drag has none.
    void updateTransformReadout(PictureView* v, const QPointF& imagePos);
    std::function<TransformDecision()> transformPrompt_;
    // Settle a pending Crop / Perspective Crop before a tool switch: Crop
    // commits, Don't Crop drops it, Cancel stays; false means stay.
    bool resolvePendingCrop();
    std::function<CropDecision()> cropPrompt_;
    // Shared begin: resolve the view, start `mode` (empty = Free), then set up
    // the overlay and pan policy. `controls` marks the Move tool's auto-managed
    // box, which the user-command take-over must not cancel.
    bool beginTransformImpl(const QString& path, const QString& mode, bool controls = false);
    // The active tool's canvas-menu handler, after activating the clicked
    // document so the menu acts on it; null when the tool offers no menu.
    ToolHandler* canvasMenuHandler(ImageView* canvas);

    bool discardPuppetWarp();
    void refreshPuppetWarpBinding();
    PuppetWarpEditor* puppetWarp_ = nullptr;
    bool puppetWarpCommitting_ = false;
    ToolRegistry registry_;
    friend class BrushSizeHud;
    QPointer<BrushSizeHud> brushSizeHud_;
    friend class HudColorPicker;
    void bindCanvasHuds();
    void unbindCanvasHuds();
    void cancelCanvasHuds();
    bool brushSizeHudActive() const;
    bool canvasHudAvailable() const;
    QColor sampleHudColor(const QPointF& point) const;
    QPointer<HudColorPicker> hudColorPicker_;

    ImageView* canvas_ = nullptr;
    QPointF clonePointer_;
    bool clonePointerValid_ = false;
    QPointer<PictureView> cloneOverlaySource_;
    QMetaObject::Connection cloneOverlayClosed_;
    QMetaObject::Connection cloneOverlayChanged_;
    QTimer* cloneOverlayTimer_ = nullptr;
    QImage cloneOverlayImage_;
    QImage cloneOverlayInverted_;
    quint64 cloneOverlayImageId_ = 0;
    // The view that owns `canvas_`. A tab switch makes `view()` the incoming
    // one before `unbindCanvas` runs, so the outgoing owner is remembered.
    PictureView* boundView_ = nullptr;
    // Set while `unbindCanvas` runs; `bindCanvas` ignores calls made meanwhile.
    bool unbinding_ = false;
    std::function<PictureView*()> viewProvider_;
    std::function<void(ImageView*)> canvasActivationHandler_;
    ToolId active_ = ToolId::Move;
    SelectionMode dragMode_ = SelectionMode::New;

    // The family option groups. The handlers own them (they hold the
    // shared_ptr the constructor handed out); these are the controller's
    // non-owning references for signal wiring and its own reads.
    PaintOptions* paint_ = nullptr;
    SelectionOptions* selection_ = nullptr;
    CropOptions* crop_ = nullptr;
    CloneSourceOptions* clone_ = nullptr;
    MoveGroup* move_ = nullptr;
    TypeGroup* type_ = nullptr;
    std::shared_ptr<bool> typePlaceholder_ = std::make_shared<bool>(true);
    MixerGroup* mixer_ = nullptr;
    EyedropperGroup* eyedropper_ = nullptr;
    PenGroup* pen_ = nullptr;
    ShapeGroup* shape_ = nullptr;

    std::function<void(const QPointF&, Qt::KeyboardModifiers)> canvasSampler_;
    bool canvasSamplerContinuous_ = true;
    bool showSamplerTool_ = false;
    // True while a press with an armed `canvasSampler_` has the left button
    // down, so `handleMoved` samples on every move and `handleReleased` ends it.
    bool canvasSampling_ = false;
    bool temporarySampling_ = false;
    bool outlinePointerInside_ = false;
    QPointF outlinePointerWidgetPos_;
    // The last image-space pointer position seen inside the canvas; the picker
    // preview draws there while the pointer is on the picker.
    QPointF lastHoverImagePos_;
    bool lastHoverValid_ = false;
    bool brushPickerOpen_ = false;
    Qt::KeyboardModifiers outlineModifiers_ = Qt::NoModifier;
    bool temporaryEyedropperTool() const;
    bool temporaryEyedropperOwnsPointer(Qt::KeyboardModifiers mods) const;
    CanvasBrushHandler canvasBrush_;
    // True while an armed `canvasBrush_` has the left button down.
    bool canvasBrushDragging_ = false;
    QColor foreground_{Qt::black};
    QColor background_{Qt::white};
    double pressure_ = 1.0;
    bool tabletPressureAvailable_ = false;
    bool tabletWheelAvailable_ = false;
    double tiltX_ = 0.0;
    double tiltY_ = 0.0;
    double rotation_ = 0.0;
    double wheel_ = 0.0;
    double eraserWheel_ = 1.0;
    bool maskActive_ = false;

    bool dragging_ = false;
    bool dragCommitted_ = false;
    bool movingSelection_ = false;
    bool selectionMoveDragged_ = false;
    bool ignoreRelease_ = false;
    bool contentMove_ = false;
    bool contentDuplicate_ = false;
    // True while a duplicate content move is showing the pre-cloned pixel
    // preview on the canvas; cleared on release/cancel/tool switch.
    bool contentPreviewActive_ = false;
    bool cursorOverSelection_ = false;
    // The active handler's cursor suffix last applied by refreshCursor.
    QString cursorVariant_;
    // The press point for a selection/content move, owned by the controller
    // because the routing is cross-cutting; a tool handler's own drag anchor is
    // private to that handler.
    QPointF selectionMoveAnchor_;
    GestureReadout gesture_;
    // The selection's bounds when the move began; empty without a selection.
    QRectF selectionMoveBounds_;

    // View > Snap for a Free Transform drag (tool_transform.cpp): the press
    // point, the grabbed handle's press-time position, or for a move the box's
    // press-time bounds, and the transformed layers left out of the targets.
    QPointF transformPressPos_;
    QPointF transformDragPos_;
    QPointF transformStartCorner_;
    QRectF transformStartBounds_;
    int transformSnapHit_ = -1;
    SnapQuery transformSnapQuery_;
    bool pathTransformCommitInProgress_ = false;
    bool transformSnap_ = false;
    // The box is up with no session (`controlsIdle_`): on `controlsPath_`,
    // last built for `controlsKey_` (path, rect, history step).
    bool controlsIdle_ = false;
    QString controlsPath_;
    QString controlsKey_;
    QRect controlsBox_;
    // `controls_box_hit_test` on the idle box at `imagePos`.
    int controlsHit(const QPointF& imagePos) const;
    // The pointer shows an idle box handle's cursor.
    bool controlsHandleCursor_ = false;
    void clearControlsBox();
    // A press grabbed an idle box's handle: start its per-gesture session
    // (Free Transform's, which trims the layer to the box). Releasing a
    // changed gesture promotes it to pending; an identity gesture cancels.
    // False if it cannot.
    bool beginControlsGesture(PictureView* v);
    void setHandleCursor(int hit, const QPointF& imagePos, const QPointF& centre);
    int currentNote_ = -1;

    // The guide a press would pick up at `imagePos` (Move tool, or Ctrl with
    // any tool; guides shown and unlocked), or -1.
    int guideAt(const QPointF& imagePos, Qt::KeyboardModifiers mods) const;
    bool beginGuideDrag(const QPointF& imagePos, Qt::KeyboardModifiers mods);
    double guideDragPosition(const QPointF& imagePos);
    void dragGuide(const QPointF& imagePos);
    void releaseGuide(const QPointF& imagePos);
    // Show the split cursor over a guide the Move tool would pick up.
    void updateGuideHover(const QPointF& imagePos);
    int guideDrag_ = -1;
    bool guideDragVertical_ = false;
    double guideDragStart_ = 0.0;
    bool guidesLocked_ = false;
    SnapSettings snap_;
    // The targets collected for the current press and the query they answer.
    std::optional<std::pair<SnapQuery, SnapTargets>> snapCache_;
    bool slicesLocked_ = false;
    bool guideHover_ = false;
};

} // namespace pictura

Q_DECLARE_METATYPE(pictura::ToolId)
