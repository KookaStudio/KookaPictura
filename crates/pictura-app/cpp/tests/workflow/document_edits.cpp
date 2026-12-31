#include "editor.h"

int workflow::Editor::documentEdits()
{
    auto* view = frame.activeView();
    const QImage image = view->image();
    // M5-C2: a wand selection must confine an adjustment to the
    // selected quadrant. Wand the red top-left, Invert it, and require
    // the blue bottom-right to be untouched. Clean up afterwards so the
    // full-frame checks below see the original stack.
    const bool wand = view->magic_wand(2, 2, 10, true, QStringLiteral("new"));
    const bool hasSelection = view->has_selection();
    const int selectedPx = view->selection_count();
    workflow::begin("magic_wand");
    workflow::detail("magic_wand=%d has_selection=%d selected_px=%d", wand ? 1 : 0,
                 hasSelection ? 1 : 0,
                 selectedPx);
    if (!wand || !hasSelection || selectedPx <= 0
        || selectedPx >= image.width() * image.height()) {
        return workflow::fail("wand selection wrong");
    }
    const bool maskedAdded = view->add_adjustment(QStringLiteral("invert"));
    const QImage masked = view->image();
    const QRgb mtl = masked.pixel(2, 2);
    const QRgb mbr = masked.pixel(6, 6);
    workflow::begin("masked_adjustment");
    workflow::detail("masked_adjustment=%d tl=(%d,%d,%d,a%d) "
                 "br=(%d,%d,%d,a%d)", maskedAdded ? 1 : 0,
                 qRed(mtl),
                 qGreen(mtl),
                 qBlue(mtl),
                 qAlpha(mtl),
                 qRed(mbr),
                 qGreen(mbr),
                 qBlue(mbr),
                 qAlpha(mbr));
    const bool maskedCyan = qRed(mtl) < 60 && qGreen(mtl) > 200 && qBlue(mtl) > 200;
    const bool maskedBlue = qBlue(mbr) > 200 && qRed(mbr) < 60 && qGreen(mbr) < 60;
    if (!maskedAdded || !maskedCyan || !maskedBlue) {
        return workflow::fail("masked adjustment not confined");
    }
    view->remove_layer(view->layer_count() - 1);
    view->deselect();
    if (view->has_selection() || view->selection_count() != 0) {
        return workflow::fail("deselect left a selection");
    }

    // M4-C: add an Invert adjustment layer over the stack and verify the
    // composite changed as expected (red -> cyan, blue -> yellow).
    const QImage beforeAdjust = view->image();
    const bool added = view->add_adjustment(QStringLiteral("invert"));
    const QImage adjusted = view->image();
    const int layerCount = view->layer_count();
    workflow::begin("add_adjustment(invert)");
    workflow::detail("add_adjustment(invert)=%d layers=%d last_kind=%s", added ? 1 : 0,
                 layerCount,
                 view->layer_kind(layerCount - 1).toLocal8Bit().constData());
    if (!added || layerCount != 3
        || view->layer_kind(layerCount - 1) != QStringLiteral("adjustment")) {
        return workflow::fail("invert adjustment not added");
    }
    const QRgb atl = adjusted.pixel(2, 2);
    const QRgb abr = adjusted.pixel(6, 6);
    workflow::begin("adjusted_tl");
    workflow::detail("adjusted tl=(%d,%d,%d,a%d) br=(%d,%d,%d,a%d)", qRed(atl),
                 qGreen(atl),
                 qBlue(atl),
                 qAlpha(atl),
                 qRed(abr),
                 qGreen(abr),
                 qBlue(abr),
                 qAlpha(abr));
    const bool cyan = qRed(atl) < 60 && qGreen(atl) > 200 && qBlue(atl) > 200
                      && qAlpha(atl) == 255;
    const bool yellow = qRed(abr) > 200 && qGreen(abr) > 200 && qBlue(abr) < 60
                        && qAlpha(abr) == 255;
    if (!cyan || !yellow) {
        return workflow::fail("invert composite wrong");
    }
    if (beforeAdjust == adjusted) {
        return workflow::fail("adjustment did not change image");
    }

    // Toggle the bottom pixel layer's visibility: the output must change.
    if (!view->layer_visible(0)) {
        return workflow::fail("base layer not visible");
    }
    view->set_layer_visible(0, false);
    const QImage hidden = view->image();
    bool differs = false;
    for (int y = 0; y < hidden.height() && !differs; ++y) {
        for (int x = 0; x < hidden.width(); ++x) {
            if (hidden.pixel(x, y) != adjusted.pixel(x, y)) {
                differs = true;
                break;
            }
        }
    }
    workflow::begin("visibility_change");
    workflow::detail("visibility_change=%d", differs ? 1 : 0);
    if (!differs || view->layer_visible(0)) {
        return workflow::fail("visibility toggle did not change output");
    }
    // The adjustment created above is the target under the creation
    // rule; the filter must edit the topmost pixel layer.
    view->set_active_layer(QStringLiteral("1"));

    // M6-C: a filter must confine its change to the active selection.
    // The topmost pixel layer is the bottom-right blue quadrant; wand
    // that quadrant, apply the fixed-seed Add Noise, and require the
    // selected quadrant to change while the rest is bit-identical.
    view->deselect();
    const bool filterWand = view->magic_wand(6, 6, 10, true, QStringLiteral("new"));
    const bool filterSelected = view->has_selection();
    const int filterSelectedPx = view->selection_count();
    workflow::begin("filter_wand");
    workflow::detail("filter_wand=%d selected_px=%d", filterWand ? 1 : 0,
                 filterSelectedPx);
    if (!filterWand || !filterSelected || filterSelectedPx <= 0
        || filterSelectedPx >= view->image().width() * view->image().height()) {
        return workflow::fail("filter selection wrong");
    }
    const QImage filterBefore = view->image();
    const bool filtered = view->apply_filter(QStringLiteral("add-noise"));
    const QImage filterAfter = view->image();
    int insideChanged = 0;
    int outsideChanged = 0;
    for (int y = 0; y < filterAfter.height(); ++y) {
        for (int x = 0; x < filterAfter.width(); ++x) {
            const bool inside = x >= 4 && x < 8 && y >= 4 && y < 8;
            if (filterAfter.pixel(x, y) == filterBefore.pixel(x, y)) {
                continue;
            }
            if (inside) {
                ++insideChanged;
            } else {
                ++outsideChanged;
            }
        }
    }
    workflow::begin("filter_change");
    workflow::detail("filter_change=%d changed_inside=%d "
                 "changed_outside=%d", filtered ? 1 : 0,
                 insideChanged,
                 outsideChanged);
    if (!filtered || insideChanged == 0 || outsideChanged != 0) {
        return workflow::fail("filter not confined");
    }
    view->deselect();

    // M13: document ops. Earlier checks mutated the stack (hidden
    // layer, active invert, noise), so assert the exact 90 deg CW
    // remap (x,y) -> (7-y,x) on captured pixels, plus that a
    // successful op clears the selection.
    const QImage preRotate = view->image();
    view->select_all();
    const bool rotated = view->rotate_doc(1);
    const QImage rotatedImg = view->image();
    const QRgb rotTr = rotatedImg.pixel(5, 2);
    const QRgb rotBl = rotatedImg.pixel(1, 6);
    workflow::begin("rotate_cw");
    workflow::detail("rotate_cw=%d size=%dx%d "
                 "map_tl=%d map_br=%d corner_a=%d sel=%d", rotated ? 1 : 0,
                 rotatedImg.width(),
                 rotatedImg.height(),
                 rotTr == preRotate.pixel(2, 2) ? 1 : 0,
                 rotBl == preRotate.pixel(6, 6) ? 1 : 0,
                 qAlpha(rotatedImg.pixel(5, 6)),
                 view->selection_count());
    if (!rotated || rotatedImg.width() != 8 || rotatedImg.height() != 8
        || rotTr != preRotate.pixel(2, 2) || rotBl != preRotate.pixel(6, 6)
        || qAlpha(rotatedImg.pixel(5, 6)) != 0 || view->has_selection()
        || view->selection_count() != 0) {
        return workflow::fail("rotate cw wrong");
    }

    // M13: invalid document ops must be rejected and leave pixels put.
    const bool badRotate = view->rotate_doc(0);
    const bool badRotateClean = view->image() == rotatedImg;
    const bool badResize = view->resize_image(QStringLiteral("bicubic"), 0, 8);
    const bool badResizeClean = view->image() == rotatedImg;
    const bool badCanvas = view->resize_canvas(QStringLiteral("nope"), 10, 10);
    const bool badCanvasClean = view->image() == rotatedImg;
    workflow::begin("reject_rotate0");
    workflow::detail("reject rotate0=%d resize_w0=%d "
                 "canvas_bad_anchor=%d unchanged=%d", badRotate ? 1 : 0,
                 badResize ? 1 : 0,
                 badCanvas ? 1 : 0,
                 badRotateClean && badResizeClean && badCanvasClean ? 1 : 0);
    if (badRotate || badResize || badCanvas || !badRotateClean || !badResizeClean
        || !badCanvasClean) {
        return workflow::fail("invalid doc op accepted");
    }

    // M13: CCW must undo CW bit-exactly, then growing the canvas to
    // 10x12 with the bottom-right anchor maps old (x,y) to (x+2,y+4)
    // and leaves the new top-left area transparent.
    const bool restoredOk = view->rotate_doc(3);
    const QImage restored = view->image();
    if (!restoredOk || restored != preRotate) {
        return workflow::fail("rotate ccw did not restore");
    }
    const bool grown = view->resize_canvas(QStringLiteral("bottom-right"), 10, 12);
    const QImage grownImg = view->image();
    workflow::begin("canvas_grow");
    workflow::detail("canvas_grow=%d size=%dx%d "
                 "map_tl=%d map_br=%d corner_a=%d", grown ? 1 : 0,
                 grownImg.width(),
                 grownImg.height(),
                 grownImg.pixel(4, 6) == restored.pixel(2, 2) ? 1 : 0,
                 grownImg.pixel(8, 10) == restored.pixel(6, 6) ? 1 : 0,
                 qAlpha(grownImg.pixel(0, 0)));
    if (!grown || grownImg.width() != 10 || grownImg.height() != 12
        || grownImg.pixel(4, 6) != restored.pixel(2, 2)
        || grownImg.pixel(8, 10) != restored.pixel(6, 6)
        || qAlpha(grownImg.pixel(0, 0)) != 0 || qAlpha(grownImg.pixel(1, 1)) != 0) {
        return workflow::fail("canvas growth wrong");
    }

    // M14: mutating ops capture history; undo/redo must round-trip the
    // pixels bit-exactly.
    const QImage preUndo = view->image();
    const int depthBefore = view->history_depth();
    const bool historyRotated = view->rotate_doc(1);
    const int depthAfterRotate = view->history_depth();
    const bool rotatedCanUndo = view->can_undo();
    const QImage postRotate = view->image();
    const bool undone = view->undo();
    const bool undoIdentical = view->image() == preUndo;
    const bool redone = view->redo();
    const bool redoIdentical = view->image() == postRotate;
    workflow::begin("history_rotate");
    workflow::detail("history rotate=%d depth=%d undo=%d "
                 "undo_ident=%d redo=%d redo_ident=%d", historyRotated ? 1 : 0,
                 depthAfterRotate,
                 undone ? 1 : 0,
                 undoIdentical ? 1 : 0,
                 redone ? 1 : 0,
                 redoIdentical ? 1 : 0);
    if (!historyRotated || depthAfterRotate != depthBefore + 1
        || !rotatedCanUndo || postRotate.width() != 12
        || postRotate.height() != 10 || !undone || !undoIdentical
        || !redone || !redoIdentical) {
        return workflow::fail("undo/redo round-trip wrong");
    }

    // M14: a fresh op invalidates redo; reopening the fixture resets
    // history and an empty-stack undo fails without touching pixels.
    const bool flipped = view->flip_doc(true);
    const bool redoInvalidated = flipped && !view->can_redo();
    const bool reopened = view->open(psdPath);
    const QImage reopenedImg = view->image();
    const bool noUndoAfterOpen = !view->can_undo();
    const bool boundaryUndone = view->undo();
    const bool boundaryIdentical = view->image() == reopenedImg;
    const bool openReset = reopened && noUndoAfterOpen && boundaryIdentical;
    workflow::begin("history_redo_invalid");
    workflow::detail("history redo_invalid=%d open_reset=%d "
                 "boundary_undo=%d", redoInvalidated ? 1 : 0,
                 openReset ? 1 : 0,
                 boundaryUndone ? 1 : 0);
    if (!redoInvalidated || !openReset || boundaryUndone) {
        return workflow::fail("history invalidation wrong");
    }

    // M15: render filters. The topmost pixel layer is the blue
    // quadrant, so a full-frame apply must change pixels only inside
    // the blue rect (4,4)-(8,8); the fixed seed must make a re-apply
    // bit-identical.
    const QImage preClouds = view->image();
    const bool clouded = view->apply_filter(QStringLiteral("clouds"));
    const QImage cloudedImg = view->image();
    int cloudsInside = 0;
    int cloudsOutside = 0;
    for (int y = 0; y < cloudedImg.height(); ++y) {
        for (int x = 0; x < cloudedImg.width(); ++x) {
            if (cloudedImg.pixel(x, y) == preClouds.pixel(x, y)) {
                continue;
            }
            if (x >= 4 && x < 8 && y >= 4 && y < 8) {
                ++cloudsInside;
            } else {
                ++cloudsOutside;
            }
        }
    }
    const bool reapplied = view->apply_filter(QStringLiteral("clouds"));
    const bool reapplyIdentical = reapplied && view->image() == cloudedImg;
    const bool flared = view->apply_filter(QStringLiteral("lens-flare"));
    const QImage flaredImg = view->image();
    int flareOutsideChanged = 0;
    for (int y = 0; y < flaredImg.height(); ++y) {
        for (int x = 0; x < flaredImg.width(); ++x) {
            if (!(x >= 4 && x < 8 && y >= 4 && y < 8)
                && flaredImg.pixel(x, y) != cloudedImg.pixel(x, y)) {
                ++flareOutsideChanged;
            }
        }
    }
    workflow::begin("clouds");
    workflow::detail("clouds=%d confined=%d inside=%d "
                 "reapply_ident=%d flare=%d", clouded ? 1 : 0,
                 cloudsOutside == 0 && flareOutsideChanged == 0 ? 1 : 0,
                 cloudsInside,
                 reapplyIdentical ? 1 : 0,
                 flared && flaredImg != cloudedImg ? 1 : 0);
    if (!clouded || cloudedImg == preClouds || cloudsInside == 0
        || cloudsOutside != 0 || !reapplyIdentical || !flared
        || flaredImg == cloudedImg || flareOutsideChanged != 0) {
        return workflow::fail("clouds/flare wrong");
    }

    pictura::CommandRegistry* registry = frame.registry();

    // M16: document-required commands disable with no document, while
    // File > Open stays enabled.
    view->open(QStringLiteral("/nonexistent-kooka-pictura.psd"));
    registry->refresh();
    QAction* rotateAction =
        registry->action(QString::fromLatin1(pictura::command_ids::ImageRotate90Cw));
    QAction* openAction =
        registry->action(QString::fromLatin1(pictura::command_ids::FileOpen));
    const bool docDisabled = rotateAction && !rotateAction->isEnabled();
    const bool openEnabled = openAction && openAction->isEnabled();
    view->open(psdPath);
    registry->refresh();
    workflow::begin("no_doc_disable");
    workflow::detail("no_doc_disable=%d open_enable=%d", docDisabled ? 1 : 0,
                 openEnabled ? 1 : 0);
    if (!docDisabled || !openEnabled) {
        return workflow::fail("command enablement wrong");
    }

    // M16: brightness levels apply and differ (theme is the source of truth).
    frame.setBrightnessLevel(0);
    const QColor darkWindow = qApp->palette().color(QPalette::Window);
    frame.setBrightnessLevel(3);
    const QColor lightWindow = qApp->palette().color(QPalette::Window);
    const bool brightOk =
        frame.brightnessLevel() == 3 && darkWindow != lightWindow;
    frame.setBrightnessLevel(1);
    workflow::begin("brightness_ok");
    workflow::detail("brightness ok=%d dark=%s light=%s", brightOk ? 1 : 0,
                 darkWindow.name().toLocal8Bit().constData(),
                 lightWindow.name().toLocal8Bit().constData());
    if (!brightOk) {
        return workflow::fail("brightness wrong");
    }

    // M16: screen modes cycle forward and backward.
    using ScreenMode = pictura::PicturaMainWindow::ScreenMode;
    frame.setScreenMode(ScreenMode::Standard);
    frame.cycleScreenMode(true);
    const ScreenMode mode1 = frame.screenMode();
    frame.cycleScreenMode(true);
    const ScreenMode mode2 = frame.screenMode();
    frame.cycleScreenMode(false);
    const ScreenMode mode3 = frame.screenMode();
    const bool modesOk = mode1 == ScreenMode::FullWithMenuBar
                         && mode2 == ScreenMode::Full
                         && mode3 == ScreenMode::FullWithMenuBar;
    frame.setScreenMode(ScreenMode::Standard);
    workflow::begin("screen_modes");
    workflow::detail("screen_modes=%d", modesOk ? 1 : 0);
    if (!modesOk) {
        return workflow::fail("screen mode cycle wrong");
    }

    // M16: verify layout and brightness using the isolated stores.
    frame.setBrightnessLevel(2); frame.saveSession(); frame.setBrightnessLevel(1);
    const pictura::SessionState loaded = pictura::loadSession();
    const bool sessionOk = pictura::loadPreferences().brightnessLevel == 2
                           && loaded.layout == frame.saveState();
    workflow::begin("session_ok");
    workflow::detail("session_ok=%d bytes=%d level=%d", sessionOk ? 1 : 0,
                 loaded.layout.size(),
                 pictura::loadPreferences().brightnessLevel);
    if (!sessionOk) {
        return workflow::fail("session round-trip wrong");
    }

    // M16: duplicate panel objectNames are rejected.
    auto* duplicate = new QDockWidget(QStringLiteral("Duplicate"), &frame);
    duplicate->setObjectName(QStringLiteral("layersPanel"));
    const bool duplicateRejected = !frame.registerPanel(duplicate, Qt::LeftDockWidgetArea);
    delete duplicate;
    workflow::begin("dup_panel_rejected");
    workflow::detail("dup_panel_rejected=%d", duplicateRejected ? 1 : 0);
    if (!duplicateRejected) {
        return workflow::fail("duplicate panel accepted");
    }

    // M16: Tab hides and restores all panels.
    auto* layersPanel = frame.findChild<QWidget*>(QStringLiteral("layersPanel"));
    frame.setPanelsHidden(true);
    const bool panelsHidden = layersPanel && !layersPanel->isVisible();
    frame.setPanelsHidden(false);
    const bool panelsShown = layersPanel && layersPanel->isVisible();
    workflow::begin("hide_all");
    workflow::detail("hide_all=%d restore=%d", panelsHidden ? 1 : 0,
                 panelsShown ? 1 : 0);
    if (!panelsHidden || !panelsShown) {
        return workflow::fail("hide-all wrong");
    }

    // M17: New creates an untitled document with the requested size and
    // a white background.
    const int docsBeforeNew = frame.documentCount();
    const bool created = frame.newDocument(QStringLiteral("Scratch"), 4, 3,
                                           QStringLiteral("rgb"), 8,
                                           QStringLiteral("white"));
    pictura::PictureView* fresh = frame.activeView();
    const bool freshOk = created && frame.documentCount() == docsBeforeNew + 1
                         && fresh && fresh->has_document()
                         && fresh->image().width() == 4 && fresh->image().height() == 3;
    const QRgb whitePixel = fresh ? fresh->image().pixel(1, 1) : 0;
    const bool whiteOk = qRed(whitePixel) == 255 && qGreen(whitePixel) == 255
                         && qBlue(whitePixel) == 255 && qAlpha(whitePixel) == 255;
    workflow::begin("new_doc");
    workflow::detail("new_doc=%d white=%d", freshOk ? 1 : 0, whiteOk ? 1 : 0);
    if (!freshOk || !whiteOk) {
        return workflow::fail("new document wrong");
    }

    // M17: Save As then open round-trips the new document's pixels.
    const QString savePath =
        QDir::tempPath() + QStringLiteral("/kooka-pictura-roundtrip.psd");
    const QImage scratchImg = fresh->image();
    const bool saved = frame.saveActiveAs(savePath);
    const bool reopenedDoc = frame.openPath(savePath);
    pictura::PictureView* reloaded = frame.activeView();
    const bool roundtrip = saved && reopenedDoc && reloaded && reloaded->has_document()
                           && reloaded->image() == scratchImg;
    workflow::begin("roundtrip");
    workflow::detail("roundtrip=%d", roundtrip ? 1 : 0);
    if (!roundtrip) {
        return workflow::fail("save/open round-trip wrong");
    }

    // M17: a mutating command sets dirty; save clears it.
    const bool cleanAfterOpen = !reloaded->is_dirty();
    reloaded->select_all();
    const bool dirtyAfterMutate = reloaded->is_dirty();
    const bool resaved = frame.saveActive();
    const bool cleanAfterSave = !reloaded->is_dirty();
    workflow::begin("dirty_clean");
    workflow::detail("dirty clean=%d set=%d resave=%d cleared=%d", cleanAfterOpen ? 1 : 0, dirtyAfterMutate ? 1 : 0,
                 resaved ? 1 : 0, cleanAfterSave ? 1 : 0);
    if (!cleanAfterOpen || !dirtyAfterMutate || !resaved || !cleanAfterSave) {
        return workflow::fail("dirty state wrong");
    }

    // M17: multiple documents become multiple tabs; switching targets.
    const int totalDocs = frame.documentCount();
    frame.setActiveDocumentIndex(0);
    const bool firstActive = frame.activeDocumentIndex() == 0
                             && frame.imageView() == frame.canvasAt(0);
    frame.setActiveDocumentIndex(totalDocs - 1);
    const bool lastActive = frame.activeDocumentIndex() == totalDocs - 1;
    workflow::begin("tabs");
    workflow::detail("tabs=%d first=%d last=%d", totalDocs, firstActive ? 1 : 0, lastActive ? 1 : 0);
    if (totalDocs < 2 || !firstActive || !lastActive) {
        return workflow::fail("document tabs wrong");
    }

    // M17: closing a modified document honours the prompt: Cancel keeps
    // it, Discard closes it.
    pictura::setUnsavedPromptInteractive(false);
    pictura::setNonInteractiveUnsavedChoice(pictura::UnsavedChoice::Cancel);
    frame.setActiveDocumentIndex(frame.documentCount() - 1);
    frame.activeView()->select_all();
    const int beforeClose = frame.documentCount();
    const bool cancelled = !frame.closeDocument(frame.activeDocumentIndex(), true)
                           && frame.documentCount() == beforeClose;
    pictura::setNonInteractiveUnsavedChoice(pictura::UnsavedChoice::Discard);
    const bool discarded = frame.closeDocument(frame.activeDocumentIndex(), true)
                           && frame.documentCount() == beforeClose - 1;
    pictura::setUnsavedPromptInteractive(true);
    workflow::begin("close_cancel");
    workflow::detail("close_cancel=%d close_discard=%d", cancelled ? 1 : 0, discarded ? 1 : 0);
    if (!cancelled || !discarded) {
        return workflow::fail("unsaved close prompt wrong");
    }

    // M18: the frame's active tool round-trips through the controller.
    frame.setActiveTool(pictura::ToolId::Marquee);
    const bool marqueeOn = frame.activeTool() == pictura::ToolId::Marquee;
    frame.setActiveTool(pictura::ToolId::Lasso);
    const bool lassoOn = frame.activeTool() == pictura::ToolId::Lasso;
    frame.setActiveTool(pictura::ToolId::Eyedropper);
    const bool eyedropOn = frame.activeTool() == pictura::ToolId::Eyedropper;
    frame.setActiveTool(pictura::ToolId::Move);
    const bool moveOn = frame.activeTool() == pictura::ToolId::Move;
    workflow::begin("tool_switch_marquee");
    workflow::detail("tool_switch marquee=%d lasso=%d eyedropper=%d "
                 "move=%d active=%s", marqueeOn ? 1 : 0,
                 lassoOn ? 1 : 0,
                 eyedropOn ? 1 : 0,
                 moveOn ? 1 : 0,
                 pictura::toolInfo(frame.activeTool()).label);
    if (!marqueeOn || !lassoOn || !eyedropOn || !moveOn) {
        return workflow::fail("tool switch wrong");
    }

    // M18: marquee rect/ellipse counts and pixel membership. The 4x4
    // ellipse rasterizes 12 px (pictura-select ellipse test).
    frame.newDocument(QStringLiteral("ToolTest"), 8, 8, QStringLiteral("rgb"), 8,
                      QStringLiteral("white"));
    pictura::PictureView* toolView = frame.activeView();
    const bool rectSel =
        toolView && toolView->select_rect(0, 0, 4, 4, QStringLiteral("new"), 0.0);
    const int rectPx = toolView ? toolView->selection_count() : -1;
    const bool ellipseSel =
        toolView && toolView->select_ellipse(0, 0, 4, 4, QStringLiteral("new"), 0.0);
    const int ellipsePx = toolView ? toolView->selection_count() : -1;
    if (toolView) {
        toolView->select_ellipse(0, 0, 4, 4, QStringLiteral("add"), 0.0);
    }
    const bool addIdempotent = toolView && toolView->selection_count() == ellipsePx;
    if (toolView) {
        toolView->select_ellipse(0, 0, 4, 4, QStringLiteral("new"), 0.0);
        toolView->select_rect(2, 2, 1, 1, QStringLiteral("intersect"), 0.0);
    }
    const bool centreInside = toolView && toolView->selection_count() == 1;
    if (toolView) {
        toolView->select_ellipse(0, 0, 4, 4, QStringLiteral("new"), 0.0);
        toolView->select_rect(0, 0, 1, 1, QStringLiteral("intersect"), 0.0);
    }
    const bool cornerOutside = toolView && toolView->selection_count() == 0;
    workflow::begin("marquee_rect");
    workflow::detail("marquee rect=%d(%d) ellipse=%d(%d) add_same=%d "
                 "centre=%d corner=%d", rectSel ? 1 : 0,
                 rectPx,
                 ellipseSel ? 1 : 0,
                 ellipsePx,
                 addIdempotent ? 1 : 0,
                 centreInside ? 1 : 0,
                 cornerOutside ? 1 : 0);
    if (!rectSel || rectPx != 16 || !ellipseSel || ellipsePx != 12 || !addIdempotent
        || !centreInside || !cornerOutside) {
        return workflow::fail("marquee selection wrong");
    }

    // M18: combine modes union/subtract/intersect on the 8x8 canvas.
    if (toolView) {
        toolView->select_rect(0, 0, 4, 4, QStringLiteral("new"), 0.0);
    }
    const int newPx = toolView ? toolView->selection_count() : -1;
    if (toolView) {
        toolView->select_rect(2, 2, 4, 4, QStringLiteral("add"), 0.0);
    }
    const int addPx = toolView ? toolView->selection_count() : -1;
    if (toolView) {
        toolView->select_rect(0, 0, 4, 4, QStringLiteral("new"), 0.0);
        toolView->select_rect(1, 1, 2, 2, QStringLiteral("subtract"), 0.0);
    }
    const int subPx = toolView ? toolView->selection_count() : -1;
    if (toolView) {
        toolView->select_rect(0, 0, 4, 4, QStringLiteral("new"), 0.0);
        toolView->select_rect(2, 2, 4, 4, QStringLiteral("intersect"), 0.0);
    }
    const int interPx = toolView ? toolView->selection_count() : -1;
    workflow::begin("combine_new");
    workflow::detail("combine new=%d add=%d subtract=%d intersect=%d", newPx,
                 addPx,
                 subPx,
                 interPx);
    if (newPx != 16 || addPx != 28 || subPx != 12 || interPx != 4) {
        return workflow::fail("combine modes wrong");
    }

    // M18: lasso fills a 5x5 square, and a two-point path is rejected
    // without disturbing the existing selection.
    const bool lassoStarted =
        toolView && toolView->begin_lasso(QStringLiteral("new"));
    if (toolView) {
        toolView->lasso_add_point(1, 1);
        toolView->lasso_add_point(6, 1);
        toolView->lasso_add_point(6, 6);
        toolView->lasso_add_point(1, 6);
    }
    const bool lassoEnded = toolView && toolView->end_lasso(0.0);
    const int lassoPx = toolView ? toolView->selection_count() : -1;
    const bool shortStarted =
        toolView && toolView->begin_lasso(QStringLiteral("new"));
    if (toolView) {
        toolView->lasso_add_point(1, 1);
        toolView->lasso_add_point(6, 1);
    }
    const bool shortEnded = toolView && toolView->end_lasso(0.0);
    const bool shortUnchanged = toolView && toolView->selection_count() == lassoPx;
    workflow::begin("lasso_start");
    workflow::detail("lasso start=%d end=%d px=%d short_end=%d "
                 "unchanged=%d", lassoStarted ? 1 : 0,
                 lassoEnded ? 1 : 0,
                 lassoPx,
                 shortEnded ? 1 : 0,
                 shortUnchanged ? 1 : 0);
    if (!lassoStarted || !lassoEnded || lassoPx != 25 || !shortStarted || shortEnded
        || !shortUnchanged) {
        return workflow::fail("lasso selection wrong");
    }

    // M18: quick selection wands a white region and leaves a selection.
    if (toolView) {
        toolView->deselect();
    }
    const bool quickOk =
        toolView && pictura::quick_select(*toolView, 4, 4, 32, QStringLiteral("new"));
    const bool quickSelected = toolView && toolView->has_selection();
    const int quickPx = toolView ? toolView->selection_count() : -1;
    workflow::begin("quick_select");
    workflow::detail("quick_select=%d has=%d px=%d", quickOk ? 1 : 0, quickSelected ? 1 : 0, quickPx);
    if (!quickOk || !quickSelected || quickPx <= 0) {
        return workflow::fail("quick selection wrong");
    }

    // M18: crop the fixture to its blue bottom-right quadrant.
    frame.openPath(psdPath);
    pictura::PictureView* cropView = frame.activeView();
    const bool cropOk = cropView && cropView->crop(4, 4, 4, 4);
    const QImage cropImg = cropView ? cropView->image() : QImage();
    const QRgb cropPx = cropImg.isNull() ? 0 : cropImg.pixel(1, 1);
    const bool cropBlue = qBlue(cropPx) > 200 && qRed(cropPx) < 60 && qGreen(cropPx) < 60;
    workflow::begin("crop");
    workflow::detail("crop=%d size=%dx%d blue=%d", cropOk ? 1 : 0, cropImg.width(), cropImg.height(), cropBlue ? 1 : 0);
    if (!cropOk || cropImg.width() != 4 || cropImg.height() != 4 || !cropBlue) {
        return workflow::fail("crop wrong");
    }

    // M18: move the topmost (blue) layer over the red quadrant.
    frame.openPath(psdPath);
    pictura::PictureView* moveView = frame.activeView(); if (moveView) moveView->set_active_layer(QString::number(moveView->topmost_pixel_layer_index()));
    const bool moved = moveView && moveView->translate_layer(-4, -4);
    const QImage moveImg = moveView ? moveView->image() : QImage();
    const QRgb movePx = moveImg.isNull() ? 0 : moveImg.pixel(2, 2);
    const bool moveBlue = qBlue(movePx) > 200 && qRed(movePx) < 60 && qGreen(movePx) < 60;
    workflow::begin("translate");
    workflow::detail("translate=%d blue=%d", moved ? 1 : 0, moveBlue ? 1 : 0);
    if (!moved || !moveBlue) {
        return workflow::fail("layer move wrong");
    }

    // M18: eyedropper samples the composited red and rejects out-of-bounds.
    frame.openPath(psdPath);
    pictura::PictureView* eyeView = frame.activeView();
    const quint32 redSample = eyeView ? eyeView->sample_argb(2, 2) : 0u;
    const quint32 outSample = eyeView ? eyeView->sample_argb(-1, -1) : 1u;
    if (eyeView) {
        eyeView->deselect();
    }
    const bool eyeDeselected = eyeView && !eyeView->has_selection();
    workflow::begin("eyedropper_red");
    workflow::detail("eyedropper red=%08x out=%08x deselected=%d", static_cast<unsigned>(redSample),
                 static_cast<unsigned>(outSample),
                 eyeDeselected ? 1 : 0);
    if (redSample != 0xFFFF0000u || outSample != 0u || !eyeDeselected) {
        return workflow::fail("eyedropper wrong");
    }

    // M20: layer property getters/setters round-trip and mark dirty.
    frame.openPath(psdPath);
    pictura::PictureView* propView = frame.activeView();
    const int layersCount = propView ? propView->layer_count() : -1;
    const int baseOpacity = propView ? propView->layer_opacity(0) : -1;
    const bool renameOk =
        propView && propView->set_layer_name(0, QStringLiteral("Renamed"));
    const bool renamedOk =
        propView && propView->layer_name(0) == QStringLiteral("Renamed");
    const bool dirtyAfterRename = propView && propView->is_dirty();
    const bool blendOk =
        propView && propView->set_layer_blend(0, QStringLiteral("mul "));
    const bool blendRoundTrip =
        propView && propView->layer_blend(0) == QStringLiteral("mul ");
    const bool badBlendRejected =
        propView && !propView->set_layer_blend(0, QStringLiteral("zzzz"))
        && propView->layer_blend(0) == QStringLiteral("mul ");
    const bool opacityOk = propView && propView->set_layer_opacity(0, 128);
    const int roundTripOpacity = propView ? propView->layer_opacity(0) : -1;
    const bool clampOk = propView && propView->set_layer_opacity(0, 9999);
    const int clampedOpacity = propView ? propView->layer_opacity(0) : -1;
    workflow::begin("layer_count");
    workflow::detail("layer count=%d name=%d blend=%d badblend=%d "
                 "opacity=%d dirty=%d", layersCount,
                 renameOk && renamedOk ? 1 : 0,
                 blendOk && blendRoundTrip ? 1 : 0,
                 badBlendRejected ? 1 : 0,
                 roundTripOpacity,
                 dirtyAfterRename ? 1 : 0);
    if (layersCount != 2 || !renameOk || !renamedOk || !dirtyAfterRename || !blendOk
        || !blendRoundTrip || !badBlendRejected || !opacityOk || roundTripOpacity != 128
        || !clampOk || clampedOpacity != 255) {
        return workflow::fail("layer properties wrong");
    }

    // M20: labeled history, jump restore, and named snapshots.
    const int histBefore = propView ? propView->history_count() : -1;
    const bool histOpenLabel =
        propView && histBefore >= 1 && !propView->history_label(0).isEmpty();
    const bool histMutated = propView && propView->set_layer_opacity(0, 64);
    const int histAfter = propView ? propView->history_count() : -1;
    const bool histGrew = histAfter == histBefore + 1;
    const bool histTopLabel =
        propView && histAfter >= 1 && !propView->history_label(histAfter - 1).isEmpty();
    const bool histAtTop = propView && propView->history_index() == histAfter - 1;
    const bool histJump = propView && propView->history_jump(0);
    const bool histAtZero = propView && propView->history_index() == 0;
    const int restoredOpacity = propView ? propView->layer_opacity(0) : -1;
    const bool opacityRestored = restoredOpacity == baseOpacity;
    const bool histJumpBack = propView && propView->history_jump(histAfter - 1);
    const bool snapAdded =
        propView && propView->history_add_snapshot(QStringLiteral("Checkpoint"));
    const int snapCount = propView ? pictura::history_snapshot_count(*propView) : -1;
    const bool snapLabelOk = propView && snapCount >= 1
        && pictura::history_snapshot_label(*propView, snapCount - 1)
            == QStringLiteral("Checkpoint");
    const bool snapRestored =
        propView && snapCount >= 1 && propView->history_restore_snapshot(snapCount - 1);
    workflow::begin("history_states");
    workflow::detail("history states=%d open_label=%d grew=%d "
                 "jump=%d snapshot=%d", histBefore,
                 histOpenLabel ? 1 : 0,
                 histGrew ? 1 : 0,
                 histJump && histAtZero && opacityRestored && histJumpBack ? 1 : 0,
                 snapAdded && snapCount >= 1 && snapLabelOk && snapRestored ? 1 : 0);
    if (!histOpenLabel || !histMutated || !histGrew || !histTopLabel || !histAtTop
        || !histJump || !histAtZero || !opacityRestored || !histJumpBack || !snapAdded
        || snapCount < 1 || !snapLabelOk || !snapRestored) {
        return workflow::fail("history wrong");
    }
    return 0;
}
