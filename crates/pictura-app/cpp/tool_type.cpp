// The Type tools: Horizontal / Vertical Type and their Type Mask twins. A
// click opens a point-type session at the click; a drag opens a paragraph-type
// session in the dragged box, and an Alt-click (Horizontal / Vertical Type)
// asks for the box size first. The box shows eight handles that resize it and
// reflow the text, with a `+` on the bottom-right one while text overflows.
// Away from the text the pointer is the Move tool's: a drag there moves the
// whole text (a plain click still commits). The session edits like a text field (`TypeTextEdit`): click to place the caret, drag or Shift-click
// to select, double-click a word, arrows / Home / End (Ctrl by word or whole
// text, Shift to extend), Backspace / Delete, Ctrl+A / C / X / V, Enter for a
// new line or column; Ctrl+Enter or keypad Enter commits and Esc cancels. The
// caret stops come from the engine's layout (`type_api::caretStops`), and the
// canvas shows the engine's own render through
// `type_api::preview*`, so what is shown is what commits. Commit adds a type
// layer (`type_api::commitLayer`) or, for the mask tools, merges the type into
// the selection (`type_api::commitMask`). A click elsewhere, a tool switch, or
// a switch to another document commits. Clicking an existing type layer with
// Horizontal or Vertical Type reopens it: the layer is hidden while its text
// is retyped over it, in its own orientation and settings, and the commit
// re-sets it in place (`type_api::EditSession::commit`); the mask tools start new type.
// Ported from photorust's CanvasView type entry (typeKeyPress / commit).
//
// ponytail: no input-method composition, copied text carries no style, and the
// box handles only resize (rotate and skew come from Free Transform on the
// committed layer).

#include "tool_handler.h"
#include "tool_sessions.h"
#include "icons.h"
#include "image_view.h"
#include "paragraph_text_size_dialog.h"
#include "path_overlay.h"
#include "snap.h"
#include "tools.h"
#include "type_action_record.h"
#include "type_fonts.h"
#include "type_frame.h"
#include "type_ink.h"
#include "type_key_filter.h"
#include "type_style_runs.h"
#include "type_text_edit.h"

#include "api/layers_bridge.h"
#include "api/type_api.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QObject>
#include <QtCore/QtMath>
#include <QtCore/QPointer>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include <QtGui/QKeyEvent>
#include <QtGui/QPolygonF>
#include <QtWidgets/QApplication>

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>

namespace pictura {

namespace {

const QString kPlaceholderText = QStringLiteral("Lorem Ipsum Pictura");

// The pointer zones `pointerCursorKind` reports (-1 is the text's I-beam).
constexpr int kCursorArrow = 0;
constexpr int kCursorMove = 1;
constexpr int kCursorHandle = 2;
constexpr int kCursorRotate = 3;
constexpr int kCursorPivot = 4;
constexpr int kCursorTypeOnPath = 5;

class TypeToolHandler : public ToolHandler, public TextSession {
public:
    TypeToolHandler(ToolId id, std::shared_ptr<TypeGroup> type,
                    std::shared_ptr<const bool> placeholder)
        : toolVertical_(id == ToolId::VerticalType || id == ToolId::VerticalTypeMask)
        , mask_(id == ToolId::HorizontalTypeMask || id == ToolId::VerticalTypeMask)
        , type_(std::move(type))
        , placeholder_(std::move(placeholder))
    {
        addOptions(type_.get());
    }

    void onActivate(ToolServices& ctx) override
    {
        ctx_ = &ctx;
        layerPath_.clear();
        loadLayerOptions();
        if (ImageView* canvas = ctx.canvas()) { showWorkPathOverlay(*canvas, ctx.view()); }
    }

    void onDeactivate(ToolServices& ctx) override
    {
        ctx_ = &ctx;
        commitText();
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearPathOverlay();
        }
        ctx_ = nullptr;
    }

    void onSessionCancelled(ToolServices&) override
    {
        if (active_) {
            if (editSession_) {
                editSession_->abandon();
            }
            endSession();
        }
    }

    // Switching documents commits the session into the one it was typed in.
    void onDocumentRefreshed(ToolServices& ctx) override
    {
        ctx_ = &ctx;
        if (active_ && ctx.view() != view_) {
            commitText();
        }
        if (!active_) {
            loadLayerOptions();
        }
        if (ImageView* canvas = ctx.canvas()) { showWorkPathOverlay(*canvas, ctx.view()); }
    }

    // Free Transform and undo can change the layer's size this way.
    void onRegionPresented(ToolServices& ctx) override
    {
        ctx_ = &ctx;
        if (!active_ && !syncing_) {
            syncLayer();
        }
    }

    // While typing, the bar restyles the selected text or what is typed next.
    // Otherwise a change re-sets the selected type layer, as CS6's bar does with
    // a type layer selected: only the field that changed, as one state.
    void onOptionsChanged(ToolServices& ctx) override
    {
        ctx_ = &ctx;
        const TypeOptions now = type_->get();
        const TypeOptions was = std::exchange(known_, now);
        if (syncing_) {
            return;
        }
        const bool justified = now.justification != was.justification;
        if (active_) {
            if (const TypeStyleEdit edit = typeOptionsEdit(was, now, textScale())) {
                edit_.editStyle(edit, oneStyle());
            }
            if (justified) {
                paragraph_.justify = now.justification;
            }
            refreshOverlay();
            return;
        }
        PictureView* v = ctx.view();
        if (!v || layerPath_.isEmpty()) {
            return;
        }
        pictura::type_api::LayerType layer = pictura::type_api::readLayer(*v, layerPath_);
        if (!layer.isType) {
            return;
        }
        const double scale = pictura::type_api::glyphScale(layer.spec.setting);
        const TypeStyleEdit edit = typeOptionsEdit(was, now, scale);
        editTypeStyle(layer.spec, [&edit](TypeStyle& style) {
            if (edit) {
                edit(style);
            }
        });
        if (justified) {
            layer.spec.paragraph.justify = now.justification;
        }
        registerTypeFont(layer.spec.font, layer.spec.character.font_style);
        if (type_action::updateLayer(ctx, *v, layerPath_, layer.spec)
            && !layer.spec.setting.runs.empty()) {
            loadLayerOptions(true);
        } else {
            clearMixed();
        }
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        ctx_ = &ctx;
        PictureView* v = ctx.view();
        const bool doubleClick = lastPress_.isValid()
            && lastPress_.elapsed() < QApplication::doubleClickInterval()
            && QLineF(lastPos_, imagePos).length() * zoom() < 4.0;
        lastPress_.start();
        lastPos_ = imagePos;
        pressPos_ = imagePos;
        // On the box: the reference point drags, a handle resizes (scales with
        // Ctrl, or on point type's Ctrl box), and just outside it rotates. A
        // click in the text (or the box) works it like any text field; one
        // elsewhere moves the text on a drag, or ends the edit.
        if (active_) {
            // A new press ends a box drag whose release was lost.
            if (boxDrag_ && v == view_) {
                settleBoxDrag(ctx);
            }
            if (v == view_ && beginFrameGesture(imagePos, mods)) {
                return true;
            }
            if (v == view_ && (hitsText(imagePos) || insideBox(imagePos))) {
                if (doubleClick) {
                    edit_.selectWord(indexAt(imagePos));
                } else {
                    edit_.moveTo(indexAt(imagePos), mods.testFlag(Qt::ShiftModifier));
                    selecting_ = true;
                }
                refreshOverlay();
                return true;
            }
            // Away from path text: a plain click commits. Away from other
            // type: a drag moves it, a plain click commits (decided on release).
            if (v == view_ && frame_.pathKind == 0) {
                movePending_ = true;
                moveStart_ = imagePos;
                moveOrigin_ = frame_.origin;
                return true;
            }
            commitText();
            return true;
        }
        if (!v || !v->has_document()) {
            return true;
        }
        const QString hit = mask_ ? QString() : pictura::type_api::layerAt(*v, imagePos.x(), imagePos.y());
        // The mask tools keep Alt for selection subtract.
        if (hit.isEmpty() && !mask_ && mods.testFlag(Qt::AltModifier)) {
            altClick_ = true;
            return true;
        }
        QVector<double> path;
        if (hit.isEmpty() && !mods.testFlag(Qt::AltModifier)) {
            path = pictura::type_api::pathAt(*v, imagePos.x(), imagePos.y(), 4.0 / zoom());
        }
        beginSession(ctx, *v, imagePos, mods, hit, path);
        boxDrag_ = editPath_.isEmpty() && frame_.pathKind == 0;
        return true;
    }

    void onMove(ToolServices&, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        if (!active_) {
            return;
        }
        setCtrlBox(mods.testFlag(Qt::ControlModifier));
        if (movePending_) {
            if (!movingText_ && QLineF(moveStart_, imagePos).length() * zoom() <= 3.0) {
                return;
            }
            if (!movingText_) {
                movingText_ = true;
                const pictura::type_api::TypeSpec spec = currentSpec();
                const QRect rect = previewRect(spec);
                const QByteArray rgba =
                    rect.isEmpty() ? QByteArray() : pictura::type_api::previewRgba(spec);
                movingInk_ = typeInkBox(rect, rgba);
                movingBox_ = (frame_.pathKind == 2 ? frame_.pathPolygon : frame_.polygon()).boundingRect();
                movingInkOrigin_ = frame_.origin;
                referenceRects_ = ctx_ && ctx_->view() && ctx_->canvas()
                        && ctx_->canvas()->smartGuidesEnabled()
                    ? smartGuideReferences(*ctx_->view(), {editPath_})
                    : QList<QRectF>();
            }
            const QPointF next = moveOrigin_ + (imagePos - moveStart_);
            SmartGuideResult guides;
            if (ctx_ && ctx_->view() && ctx_->canvas()) {
                PictureView* v = ctx_->view();
                const QPointF offset = next - movingInkOrigin_;
                guides = snapTypeBoxes(movingInk_.translated(offset), movingBox_.translated(offset),
                                       referenceRects_, QSizeF(v->document_width(), v->document_height()),
                                       ctx_->canvas()->zoom(), ctx_->smartGuidePullPx(),
                                       ctx_->canvas()->smartGuidesEnabled(),
                                       ctx_->snapTargets(SnapQuery{{editPath_}, {}, true}));
                ctx_->canvas()->setSmartGuides(guides.lines, guides.gaps);
            }
            const QPointF snapped = next + guides.snap;
            frame_.movePivotBy(snapped - frame_.origin);
            frame_.origin = snapped;
            refreshOverlay();
            return;
        }
        if (frame_.gesture() != TypeFrame::Gesture::None) {
            frame_.drag(imagePos);
            showFrameReadout(imagePos);
            refreshOverlay();
        } else if (boxDrag_) {
            // Past four screen pixels the press becomes a paragraph box.
            if (!frame_.paragraph && QLineF(pressPos_, imagePos).length() * zoom() <= 4.0) {
                return;
            }
            frame_.paragraph = true;
            const QRectF r = QRectF(pressPos_, imagePos).normalized();
            frame_.origin = r.topLeft();
            frame_.box = {0.0, 0.0, qMax(r.width(), 1.0), qMax(r.height(), 1.0)};
            refreshOverlay(false);
        } else if (selecting_) {
            edit_.moveTo(indexAt(imagePos), true);
            refreshOverlay();
        }
    }

    // An Alt-click asks for the box on release, as the shape tools' Create
    // dialogs do, and opens the box with its top-left at the click.
    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        if (movePending_) {
            const bool moved = movingText_;
            movePending_ = false;
            movingText_ = false;
            ctx_ = &ctx;
            if (ImageView* canvas = ctx.canvas()) {
                canvas->clearSmartGuides();
            }
            if (!moved) {
                commitText();
            }
            return;
        }
        selecting_ = false;
        const bool draggedBox = boxDrag_;
        boxDrag_ = false;
        if (frame_.gesture() != TypeFrame::Gesture::None) {
            frame_.end();
            if (ImageView* canvas = ctx.canvas()) {
                canvas->clearDragSizeHint();
            }
            refreshOverlay();
            return;
        }
        if (!altClick_) {
            // The drag drew only the frame; lay the text out now that it ends.
            if (draggedBox) {
                settleBoxDrag(ctx);
            }
            return;
        }
        altClick_ = false;
        ctx_ = &ctx;
        PictureView* v = ctx.view();
        if (!v || !v->has_document() || !execParagraphTextSizeDialog(boxSize_, ctx.canvas())) {
            return;
        }
        beginSession(ctx, *v, pressPos_, Qt::NoModifier, QString());
        frame_.paragraph = true;
        frame_.box = {0.0, 0.0, boxSize_.width(), boxSize_.height()};
        beginTextEditing(ctx);
        refreshOverlay();
    }

    bool commitText() override
    {
        ToolServices* const ctx = ctx_;
        if (!active_ || !ctx) {
            return false;
        }
        const QPointer<PictureView> v = view_;
        std::optional<pictura::type_api::EditSession> session = std::exchange(editSession_, std::nullopt);
        const bool current = v == ctx->view();
        const SelectionMode mode = mode_;
        const pictura::type_api::TypeSpec spec = currentSpec();
        registerTypeFont(spec.font, spec.character.font_style);
        endSession();
        if (!v) {
            return true;
        }
        if (session) {
            const QString editPath = session->path();
            if (session->commit(spec)) {
                type_action::recordSpec(*ctx, "type.edit.layer", spec);
                if (current) ctx->notifyLayerCreated(editPath);
            }
            return true;
        }
        if (spec.text.trimmed().isEmpty()) {
            return true;
        }
        if (mask_) {
            if (pictura::type_api::commitMask(*v, spec, selectionModeString(mode))) {
                type_action::recordSpec(*ctx, "type.new.mask", spec, QJsonObject{{QStringLiteral("mode"), selectionModeString(mode)}});
                ctx->emitSelectionCommitted();
            }
            return true;
        }
        const QString created = pictura::type_api::commitLayer(*v, spec);
        if (created.isEmpty()) {
            ctx->refused(QStringLiteral("Type layers can only be added to an 8-bit RGB document"));
        } else {
            type_action::recordSpec(*ctx, "type.new.layer", spec);
            if (current) ctx->notifyLayerCreated(created);
        }
        return true;
    }

    bool cancelText() override
    {
        if (!active_) {
            return false;
        }
        std::optional<pictura::type_api::EditSession> session = std::move(editSession_);
        editSession_.reset();
        endSession();
        if (session) {
            session->cancel();
        }
        return true;
    }

    bool textActive() const override { return active_; }

    // While typing, the cursor follows the pointer: the Move tool's away from
    // the text (where a drag moves it), the tool's own I-beam over it.
    bool pointerCursor() const override { return active_; }

    bool hoverCursor(const ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods,
                     QCursor& out) const override
    {
        switch (pointerCursorKind(ctx, imagePos, mods)) {
        case kCursorArrow:
            out = pictura::cursor(Qt::ArrowCursor);
            return true;
        case kCursorTypeOnPath: {
            const QCursor c = cursor(QStringLiteral("cursor.typeOnPath"), 10, 9);
            out = c.pixmap().isNull() ? pictura::cursor(Qt::IBeamCursor) : c;
            return true;
        }
        case kCursorMove: {
            const ToolInfo& info = toolInfo(ToolId::Move);
            const QCursor c = cursor(toolCursorId(ToolId::Move, Qt::NoModifier), info.hotspotX,
                                     info.hotspotY);
            out = c.pixmap().isNull() ? pictura::cursor(info.cursor) : c;
            return true;
        }
        case kCursorHandle: {
            // Corners diagonal, edges along their axis (TL, T, TR, R, BR, B, BL, L).
            static constexpr std::array<Qt::CursorShape, 8> kShapes{
                Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor,
                Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor};
            const int h = qBound(0, frame_.handleAt(imagePos, zoom()), 7);
            out = pictura::cursor(kShapes[h]);
            return true;
        }
        case kCursorRotate:
            if (ImageView* canvas = ctx.canvas()) {
                out = rotateCursor(canvas->imageToWidget(frame_.pivotPoint()),
                                   canvas->imageToWidget(imagePos));
                return true;
            }
            return false;
        case kCursorPivot:
            out = pictura::cursor(Qt::SizeAllCursor);
            return true;
        default:
            return false;
        }
    }

    // The zone a press at `imagePos` would act on: the text (-1, the I-beam),
    // a move, a box handle, the rotate band, or the reference point.
    int pointerCursorKind(const ToolServices& ctx, const QPointF& imagePos,
                          Qt::KeyboardModifiers) const override
    {
        if (!active_) {
            PictureView* v = ctx.view();
            if (v && v->has_document()
                && pictura::type_api::layerAt(*v, imagePos.x(), imagePos.y()).isEmpty()
                && !pictura::type_api::pathAt(*v, imagePos.x(), imagePos.y(), 4.0 / zoom())
                        .isEmpty()) {
                return kCursorTypeOnPath;
            }
            return -1;
        }
        if (movingText_) {
            return kCursorMove;
        }
        if (frame_.pathKind != 0) {
            const bool onText = hitsText(imagePos) || insideBox(imagePos);
            return onText || selecting_ ? -1 : kCursorArrow;
        }
        switch (frame_.gesture()) {
        case TypeFrame::Gesture::Resize:
        case TypeFrame::Gesture::Scale:
            return kCursorHandle;
        case TypeFrame::Gesture::Rotate:
            return kCursorRotate;
        case TypeFrame::Gesture::Pivot:
            return kCursorPivot;
        case TypeFrame::Gesture::None:
            break;
        }
        if (frame_.onPivot(imagePos, zoom())) {
            return kCursorPivot;
        }
        if (frame_.handleAt(imagePos, zoom()) >= 0) {
            return kCursorHandle;
        }
        if (frame_.inRotateZone(imagePos, zoom())) {
            return kCursorRotate;
        }
        const bool onText = hitsText(imagePos) || insideBox(imagePos);
        return onText || selecting_ ? -1 : kCursorMove;
    }

    void onModifiers(ToolServices& ctx, Qt::KeyboardModifiers mods) override
    {
        ctx_ = &ctx;
        if (active_) {
            setCtrlBox(mods.testFlag(Qt::ControlModifier));
        }
    }

    QList<TypeStyle> textStyles() const override
    {
        return active_ ? shownStyles() : QList<TypeStyle>();
    }

    bool editTextStyle(const TypeStyleEdit& edit) override
    {
        if (active_) {
            edit_.editStyle(edit, oneStyle());
            refreshOverlay();
        }
        return active_;
    }

    double textScale() const override
    {
        TypeSetting s{};
        frame_.store(s);
        return pictura::type_api::glyphScale(s);
    }

    bool textParagraph(ParagraphSetting& paragraph) const override
    {
        if (!active_) {
            return false;
        }
        paragraph = paragraph_;
        return true;
    }

    bool setTextParagraph(const ParagraphSetting& paragraph) override
    {
        if (!active_) {
            return false;
        }
        paragraph_ = paragraph;
        TypeOptions o = type_->get();
        o.justification = paragraph.justify;
        syncOptions(o);
        refreshOverlay();
        return true;
    }

    bool previewTextColor(const QColor& color) override
    {
        if (type_->get().colorMixed) {
            return false;
        }
        if (active_) {
            TypeOptions o = type_->get();
            o.color = color;
            type_->set(o);
            return true;
        }
        PictureView* v = ctx_ ? ctx_->view() : nullptr;
        if (!v || layerPath_.isEmpty()) {
            return false;
        }
        pictura::type_api::LayerType layer = pictura::type_api::readLayer(*v, layerPath_);
        if (!layer.isType) {
            return false;
        }
        editTypeStyle(layer.spec, [&color](TypeStyle& s) { s.character.color = color.rgba(); });
        return pictura::type_api::previewLayer(*v, layerPath_, layer.spec);
    }

    bool insertText(const QString& text) override
    {
        if (!active_) {
            return false;
        }
        edit_.insert(text);
        refreshOverlay();
        return true;
    }

private:
    // Open a session at `pos`: new type, or the type layer `hit` reopened in
    // its own orientation, box, and settings.
    void beginSession(ToolServices& ctx, PictureView& v, const QPointF& pos,
                      Qt::KeyboardModifiers mods, const QString& hit,
                      const QVector<double>& path = QVector<double>())
    {
        active_ = true;
        view_ = &v;
        frame_ = TypeFrame();
        frame_.origin = pos;
        paragraph_ = pictura::type_api::defaultParagraphSetting();
        paragraph_.justify = type_->get().justification;
        TypeStyle style{type_->get().family, pictura::type_api::defaultCharacterSetting()};
        style.character.size = std::clamp(type_->get().size, kMinTypeSize, kMaxTypeSize);
        style.character.color = type_->get().color.rgba();
        style.character.anti_alias = type_->get().antialias;
        // New type starts with its placeholder selected, so typing replaces
        // it (Photoshop CC, not CS6); the mask tools make selections, not
        // layers, and start empty.
        if (!mask_ && placeholder_ && *placeholder_) {
            edit_.reset(kPlaceholderText, 0, TypeStyleRuns(style, int(kPlaceholderText.size())));
            edit_.selectAll();
        } else {
            edit_.reset(QString(), 0, TypeStyleRuns(style, 0));
        }
        vertical_ = toolVertical_;
        mode_ = ctx.resolveSelectionMode(mods, v.has_selection());
        if (!hit.isEmpty()) {
            editSession_ = pictura::type_api::EditSession::begin(v, hit);
        }
        if (editSession_) {
            editPath_ = hit;
            const pictura::type_api::TypeSpec layer = pictura::type_api::readLayer(v, hit).spec;
            edit_.reset(layer.text, 0, TypeStyleRuns(layer));
            paragraph_ = layer.paragraph;
            vertical_ = layer.setting.vertical;
            frame_.load(layer.setting);
            TypeOptions o = type_->get();
            o.justification = layer.paragraph.justify;
            syncOptions(o);
        }
        if (frame_.pathKind == 0 && !path.isEmpty()) {
            applyPathHit(path);
        }
        const TypeOptions bar = type_->get();
        const TypeOptions fresh = typeOptionsFor(bar, shownStyles(), textScale());
        if (editSession_ || typeOptionsEdit(bar, fresh, 1.0)) {
            syncedStyles_.clear();
            syncStyles();
        } else {
            // Nothing to show, and telling the panels would load the font
            // before a new box is dragged out.
            known_ = bar;
            syncedStyles_ = shownStyles();
            syncedScale_ = textScale();
        }
        filter_ = std::make_unique<TypeKeyFilter>(
            [this]() { return ctx_ && ctx_->canvas() ? ctx_->canvas()->window() : nullptr; },
            [this](const QKeyEvent& key) { keyPressed(key); });
        qApp->installEventFilter(filter_.get());
        const bool frameOnly = editPath_.isEmpty() && frame_.pathKind == 0;
        if (!frameOnly) {
            beginTextEditing(ctx);
        }
        refreshOverlay(!frameOnly);
        if (!editPath_.isEmpty()) {
            edit_.moveTo(indexAt(pos), false);
            selecting_ = true;
            refreshOverlay();
        }
    }

    // Vertical, warped, path and Dynamic Text type holds one style.
    bool oneStyle() const
    {
        return vertical_ || frame_.pathKind != 0 || !frame_.warpStyle.isEmpty()
            || frame_.dynamicShape != 0;
    }

    QList<TypeStyle> shownStyles() const
    {
        return oneStyle() ? QList<TypeStyle>{edit_.styles().at(0)} : edit_.selectedStyles();
    }

    // Show the selection's or the caret's styles in the bar and the panels, at
    // the size they measure on the canvas.
    void syncStyles()
    {
        const QList<TypeStyle> styles = shownStyles();
        const double scale = textScale();
        if (styles == syncedStyles_ && scale == syncedScale_) {
            return;
        }
        syncedStyles_ = styles;
        syncedScale_ = scale;
        syncOptions(typeOptionsFor(type_->get(), styles, scale));
    }

    void applyPathHit(const QVector<double>& hit)
    {
        if (hit.size() < 4) {
            return;
        }
        frame_.pathKind = int(hit.at(0));
        frame_.pathClosed = hit.at(1) != 0.0;
        frame_.pathStart = hit.at(2);
        frame_.pathHasEnd = false;
        frame_.pathFlip = false;
        frame_.pathPoints = typePathPointString(hit);
        frame_.pathPolygon = typePathPolygon(frame_.pathPoints);
        if (frame_.pathKind == 2) {
            frame_.paragraph = true;
            const QRectF box = frame_.pathPolygon.boundingRect();
            frame_.origin = box.topLeft();
            frame_.box = {0.0, 0.0, box.width(), box.height()};
        } else {
            frame_.paragraph = false;
            frame_.box = {0.0, 0.0, 0.0, 0.0};
        }
    }

    bool insideBox(const QPointF& pos) const
    {
        if (frame_.pathKind == 2) {
            return frame_.pathPolygon.containsPoint(pos, Qt::OddEvenFill);
        }
        return frame_.paragraph && frame_.polygon().containsPoint(pos, Qt::OddEvenFill);
    }

    // Start a box gesture at `pos` when it lands on the reference point, a
    // handle, or the rotate band.
    bool beginFrameGesture(const QPointF& pos, Qt::KeyboardModifiers mods)
    {
        if (frame_.pathKind != 0) {
            return false;
        }
        setCtrlBox(mods.testFlag(Qt::ControlModifier));
        if (!frame_.frameBox()) {
            return false;
        }
        using Gesture = TypeFrame::Gesture;
        if (frame_.onPivot(pos, zoom())) {
            frame_.begin(Gesture::Pivot, -1, pos);
            return true;
        }
        if (const int handle = frame_.handleAt(pos, zoom()); handle >= 0) {
            const bool resize = frame_.paragraph && !mods.testFlag(Qt::ControlModifier);
            frame_.begin(resize ? Gesture::Resize : Gesture::Scale, handle, pos);
            return true;
        }
        if (frame_.inRotateZone(pos, zoom())) {
            frame_.begin(Gesture::Rotate, -1, pos);
            return true;
        }
        return false;
    }

    // Point type shows its box while Ctrl is held (paragraph type always has
    // one); the box is the text's own bounds in its frame.
    void setCtrlBox(bool held)
    {
        if (frame_.pathKind != 0 || held == ctrlHeld_
            || frame_.gesture() != TypeFrame::Gesture::None) {
            return;
        }
        ctrlHeld_ = held;
        if (!frame_.paragraph) {
            refreshOverlay();
        }
    }

    // The readout by the pointer during a box gesture: W / H, the angle, or
    // the reference point's X / Y, in the rulers' unit.
    void showFrameReadout(const QPointF& pos)
    {
        ImageView* canvas = ctx_ ? ctx_->canvas() : nullptr;
        if (!canvas) {
            return;
        }
        QString text;
        switch (frame_.gesture()) {
        case TypeFrame::Gesture::Resize:
        case TypeFrame::Gesture::Scale:
            text = canvas->measureReadout(QStringLiteral("W"), frame_.width(), QStringLiteral("H"),
                                          frame_.height());
            break;
        case TypeFrame::Gesture::Rotate:
            text = QStringLiteral("∠: %1°").arg(frame_.angleDegrees(), 0, 'f', 1);
            break;
        case TypeFrame::Gesture::Pivot: {
            const QPointF p = frame_.pivotPoint();
            text = canvas->measureReadout(QStringLiteral("X"), p.x(), QStringLiteral("Y"), p.y());
            break;
        }
        case TypeFrame::Gesture::None:
            break;
        }
        canvas->setDragSizeHint(text, pos);
    }

    void keyPressed(const QKeyEvent& key)
    {
        // The first key after a lost release settles the box and notifies the shell.
        if (boxDrag_ && ctx_) {
            settleBoxDrag(*ctx_);
        }
        if (commitKey(key)) {
            commitText();
            return;
        }
        const bool extend = key.modifiers() & Qt::ShiftModifier;
        const bool ctrl = key.modifiers() & Qt::ControlModifier;
        switch (key.key()) {
        case Qt::Key_Escape:
            if (escKeyCommitsText()) commitText(); else cancelText();
            return;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            edit_.insert(QStringLiteral("\r"));
            break;
        case Qt::Key_Backspace:
            edit_.backspace();
            break;
        case Qt::Key_Delete:
            edit_.deleteForward();
            break;
        case Qt::Key_Left:
        case Qt::Key_Right:
        case Qt::Key_Up:
        case Qt::Key_Down: {
            // The arrows follow the text: along the line for horizontal type,
            // down the column for vertical, the crosswise pair stepping
            // between lines. Vertical columns run right to left, so Left is
            // the next one.
            const bool along = vertical_
                ? (key.key() == Qt::Key_Up || key.key() == Qt::Key_Down)
                : (key.key() == Qt::Key_Left || key.key() == Qt::Key_Right);
            int direction = (key.key() == Qt::Key_Right || key.key() == Qt::Key_Down) ? 1 : -1;
            if (vertical_ && !along) {
                direction = -direction;
            }
            if (along) {
                edit_.step(direction, ctrl, extend);
            } else {
                edit_.stepLine(direction, extend);
            }
            break;
        }
        case Qt::Key_Home:
            edit_.home(ctrl, extend);
            break;
        case Qt::Key_End:
            edit_.end(ctrl, extend);
            break;
        case Qt::Key_A:
        case Qt::Key_C:
        case Qt::Key_X:
        case Qt::Key_V:
            if (ctrl) {
                typeClipboardKey(edit_, key.key());
                break;
            }
            [[fallthrough]];
        default:
            insertTypeText(edit_, key.text());
            break;
        }
        refreshOverlay();
    }

    double zoom() const
    {
        return ctx_ && ctx_->canvas() ? qMax(ctx_->canvas()->zoom(), 1e-6) : 1.0;
    }

    // The caret stop nearest `pos`: the near half of a letter puts the caret
    // before it, the far half after it.
    int indexAt(const QPointF& pos) const
    {
        int nearest = 0;
        double shortest = -1.0;
        for (int i = 0; i < stops_.size(); ++i) {
            const double d = typeDistanceToSegment(pos, stops_.at(i));
            if (shortest < 0.0 || d < shortest) {
                shortest = d;
                nearest = i;
            }
        }
        return nearest;
    }

    // Within the box the caret stops span, give or take four screen pixels.
    bool hitsText(const QPointF& pos) const
    {
        QRectF box;
        for (const QLineF& stop : stops_) {
            box |= QRectF(stop.p1(), stop.p2()).normalized().adjusted(-0.5, -0.5, 0.5, 0.5);
        }
        const double slack = 4.0 / zoom();
        return box.adjusted(-slack, -slack, slack, slack).contains(pos);
    }

    // Show the selected type layer's styles and alignment in the bar (once per
    // selection, or when `reload`), without re-setting it.
    void loadLayerOptions(bool reload = false)
    {
        PictureView* v = ctx_ ? ctx_->view() : nullptr;
        const QString path = v ? layer_selection_anchor(*v) : QString();
        if (path == layerPath_ && !reload) {
            syncLayer();
            return;
        }
        layerPath_ = path;
        const pictura::type_api::LayerType layer =
            path.isEmpty() ? pictura::type_api::LayerType{} : pictura::type_api::readLayer(*v, path);
        if (!layer.isType) {
            clearMixed();
            known_ = ctx_ ? type_->get() : TypeOptions{};
            return;
        }
        TypeOptions o = typeOptionsFor(type_->get(), typeStyles(layer.spec),
                                       pictura::type_api::glyphScale(layer.spec.setting));
        o.justification = layer.spec.paragraph.justify;
        layerSize_ = o.size;
        layerMixed_ = !layer.spec.setting.runs.empty();
        layerHistory_ = v->history_index();
        syncOptions(o);
    }

    void clearMixed()
    {
        TypeOptions o = type_->get();
        if (o.familyMixed || o.sizeMixed || o.colorMixed) {
            o.familyMixed = o.sizeMixed = o.colorMixed = false;
            syncOptions(o);
        }
    }

    void syncOptions(const TypeOptions& o)
    {
        syncing_ = true;
        type_->set(o);
        syncing_ = false;
        known_ = type_->get();
    }

    // The selected layer's size or runs changed under the bar (Free Transform,
    // undo).
    void syncLayer()
    {
        PictureView* v = ctx_ ? ctx_->view() : nullptr;
        if (!v || layerPath_.isEmpty() || !v->layer_is_type(layerPath_)) {
            return;
        }
        // Undo can bring runs back or take them away.
        if (v->history_index() != layerHistory_) {
            layerHistory_ = v->history_index();
            if (layerMixed_ || !pictura::type_api::readLayer(*v, layerPath_).spec.setting.runs.empty()) {
                loadLayerOptions(true);
                return;
            }
        }
        const double shown = pictura::type_api::layerCharacterSetting(*v, layerPath_).size
            * pictura::type_api::layerGlyphScale(*v, layerPath_);
        // The file format keeps about five decimals of a size.
        constexpr double kSame = 1e-3;
        if (qAbs(shown - layerSize_) <= kSame) {
            return;
        }
        layerSize_ = shown;
        TypeOptions o = type_->get();
        if (qAbs(shown - o.size) > kSame) {
            o.size = shown;
            syncOptions(o);
        }
    }

    // Tell the shell the session is editing; a new box waits until its drag ends.
    void beginTextEditing(ToolServices& ctx)
    {
        if (!notified_) {
            ctx.notifyTextEditing(true);
            notified_ = true;
        }
    }

    // A new box's drag ends: clear it, tell the shell, and lay the text out.
    void settleBoxDrag(ToolServices& ctx)
    {
        boxDrag_ = false;
        beginTextEditing(ctx);
        refreshOverlay();
    }

    void endSession()
    {
        const bool was = active_;
        if (filter_) {
            qApp->removeEventFilter(filter_.get());
            filter_.reset();
        }
        active_ = false;
        view_ = nullptr;
        editPath_.clear();
        editSession_.reset();
        syncedStyles_.clear();
        layerHistory_ = -1;
        edit_.reset(QString(), 0);
        stops_.clear();
        selecting_ = false;
        boxDrag_ = false;
        frame_ = TypeFrame();
        ctrlHeld_ = false;
        if (ctx_ && ctx_->canvas()) {
            ctx_->canvas()->clearDragSizeHint();
        }
        movePending_ = false;
        movingText_ = false;
        referenceRects_.clear();
        movingInk_ = QRectF();
        if (ctx_ && ctx_->canvas()) {
            ctx_->canvas()->clearSmartGuides();
            ctx_->canvas()->clearTypeOverlay();
        }
        if (was) {
            clearMixed();
        }
        if (was && notified_ && ctx_) {
            ctx_->notifyTextEditing(false);
        }
        notified_ = false;
    }

    pictura::type_api::TypeSpec currentSpec() const
    {
        pictura::type_api::TypeSpec spec{};
        spec.text = edit_.text();
        spec.paragraph = paragraph_;
        spec.setting.vertical = vertical_;
        frame_.store(spec.setting);
        edit_.styles().store(spec);
        return spec;
    }

    QRect previewRect(const pictura::type_api::TypeSpec& spec) const
    {
        const QVector<int> r = pictura::type_api::previewRect(spec);
        return r.size() == 4 ? QRect(r[0], r[1], r[2], r[3]) : QRect();
    }

    // `textPreview` false draws only the frame, so a drag never waits on the font.
    void refreshOverlay(bool textPreview = true)
    {
        ImageView* canvas = ctx_ ? ctx_->canvas() : nullptr;
        if (!view_ || !canvas) {
            return;
        }
        // Keep a new box off the font load until its drag ends.
        textPreview = textPreview && notified_;
        if (textPreview && frame_.gesture() == TypeFrame::Gesture::None) {
            syncStyles();
        }
        const pictura::type_api::TypeSpec spec = currentSpec();
        ImageView::TypeOverlay overlay;
        overlay.active = true;
        overlay.mask = mask_;
        overlay.pathKind = frame_.pathKind;
        overlay.canvas = QSize(view_->document_width(), view_->document_height());
        stops_.clear();
        frame_.pointBox.reset();
        if (textPreview) {
            registerTypeFont(spec.font, spec.character.font_style);
            const QVector<double> stops = pictura::type_api::caretStops(spec);
            for (int i = 0; i + 3 < stops.size(); i += 4) {
                stops_.append(QLineF(stops[i], stops[i + 1], stops[i + 2], stops[i + 3]));
            }
            const QRect rect = previewRect(spec);
            const QByteArray rgba = rect.isEmpty()
                ? QByteArray()
                : pictura::type_api::previewRgba(spec);
            overlay.image = typePreviewImage(rect, rgba, mask_);
            overlay.topLeft = overlay.image.isNull() ? QPoint() : rect.topLeft();
            if (edit_.caret() < stops_.size()) {
                overlay.caret = stops_.at(edit_.caret());
            }
            overlay.selection = typeSelectionShapes(edit_, stops_);
            overlay.lightInk = typeDarkUnder(*view_, overlay.caret);
            const QVector<double> lines = pictura::type_api::baselines(spec);
            for (int i = 0; i + 3 < lines.size(); i += 4) {
                overlay.baselines.append(QLineF(lines[i], lines[i + 1], lines[i + 2], lines[i + 3]));
            }
            if (!frame_.paragraph && ctrlHeld_) {
                const QVector<double> b = pictura::type_api::localBounds(spec);
                if (b.size() == 4) {
                    frame_.pointBox = std::array<double, 4>{b[0], b[1], b[2], b[3]};
                }
            }
            if (frame_.paragraph || frame_.pathKind == 1) {
                overlay.overflow = pictura::type_api::overflows(spec);
            }
            if (frame_.pathKind == 1) {
                const QVector<double> point = pictura::type_api::pathOverflowPoint(spec);
                if (point.size() == 2) {
                    overlay.hasOverflowPoint = true;
                    overlay.overflowPoint = QPointF(point[0], point[1]);
                }
            }
        }
        overlay.hasPlacement = !frame_.paragraph && frame_.pathKind == 0;
        overlay.placement = frame_.origin;
        overlay.box = frame_.pathKind == 2 ? frame_.pathPolygon : frame_.polygon();
        if (!overlay.box.isEmpty() && frame_.pathKind == 0) {
            overlay.hasPivot = true;
            overlay.pivot = frame_.pivotPoint();
        }
        canvas->setTypeOverlay(overlay);
    }

    const bool toolVertical_;
    const bool mask_;
    ToolServices* ctx_ = nullptr;
    bool active_ = false;
    // Guarded: the document may close while text is being typed.
    QPointer<PictureView> view_;
    // The reopened type layer, empty for new type, and its open edit session.
    QString editPath_;
    std::optional<pictura::type_api::EditSession> editSession_;
    bool vertical_ = false;
    // Where the text sits, its transform, paragraph type's box, the Ctrl box,
    // and the reference point, with the box gestures on them.
    TypeFrame frame_;
    TypeTextEdit edit_;
    // The caret segment at every UTF-16 boundary, from the last refresh.
    QList<QLineF> stops_;
    // True while a press in the text drags out a selection.
    bool selecting_ = false;
    // The press that opened new type, which a drag turns into a box; the box
    // handle being dragged (-1 none); an Alt-click waiting for its release.
    QPointF pressPos_;
    bool boxDrag_ = false;
    // True once the shell knows the session is editing; a new box waits for release.
    bool notified_ = false;
    // Ctrl is held: point type shows its transform box.
    bool ctrlHeld_ = false;
    bool altClick_ = false;
    QSizeF boxSize_{200.0, 100.0};
    // A press away from the text: armed until release (a click commits), and
    // `movingText_` once it drags, carrying the origin from `moveOrigin_` by
    // the pointer's travel from `moveStart_`.
    bool movePending_ = false;
    bool movingText_ = false;
    QPointF moveStart_;
    QPointF moveOrigin_;
    // The text's ink box when the move began, and the origin it was measured
    // at; the reference boxes gathered then.
    QRectF movingInk_;
    QRectF movingBox_; // the dashed type box at the press
    QPointF movingInkOrigin_;
    QList<QRectF> referenceRects_;
    QElapsedTimer lastPress_;
    QPointF lastPos_;
    SelectionMode mode_ = SelectionMode::New;
    // The selected layer the bar last showed, and the options it last saw, so
    // a bar change applies only what changed.
    QString layerPath_;
    TypeOptions known_;
    // That layer's size on the canvas when the bar last followed it.
    double layerSize_ = 0.0;
    // Whether that layer holds several styles, and the state it was read at.
    bool layerMixed_ = false;
    int layerHistory_ = -1;
    // The session's styles as the bar and the panels last showed them.
    QList<TypeStyle> syncedStyles_;
    double syncedScale_ = 0.0;
    ParagraphSetting paragraph_{};
    bool syncing_ = false;
    std::unique_ptr<TypeKeyFilter> filter_;
    std::shared_ptr<TypeGroup> type_;
    std::shared_ptr<const bool> placeholder_;
};

} // namespace

std::unique_ptr<ToolHandler> makeTypeToolHandler(ToolId id, std::shared_ptr<TypeGroup> type,
                                                 std::shared_ptr<const bool> placeholder)
{
    return std::make_unique<TypeToolHandler>(id, std::move(type), std::move(placeholder));
}

} // namespace pictura
