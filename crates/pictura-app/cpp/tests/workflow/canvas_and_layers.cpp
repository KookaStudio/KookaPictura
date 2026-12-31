#include "editor.h"

int workflow::Editor::canvasAndLayers()
{
    // M23: CS6 chrome. 59 stylesheet, 60 toolbox, 61 default dock groups.
    int chromeLevels = 0;
    for (int level = 0; level < pictura::Theme::kLevelCount; ++level) {
        if (!pictura::Theme::styleSheet(level).isEmpty()) {
            ++chromeLevels;
        }
    }
    const bool chromeDistinct =
        pictura::Theme::styleSheet(0) != pictura::Theme::styleSheet(3);
    workflow::begin("stylesheet_applied");
    workflow::detail("stylesheet applied=%d levels=%d distinct=%d", qApp->styleSheet().isEmpty() ? 0 : 1,
                 chromeLevels,
                 chromeDistinct ? 1 : 0);
    if (qApp->styleSheet().isEmpty() || chromeLevels != pictura::Theme::kLevelCount
        || !chromeDistinct) {
        return workflow::fail("stylesheet wrong");
    }

    auto* chromeToolbox = frame.findChild<pictura::Toolbox*>(QStringLiteral("toolsPanel"));
    auto* chromeToolsColumn = frame.toolsColumn();
    const QList<QToolButton*> chromeSlotButtons =
        chromeToolbox ? chromeToolbox->slotButtons() : QList<QToolButton*>();
    const bool chromeTabless =
        chromeToolsColumn && chromeToolsColumn->isToolsColumn()
        && chromeToolsColumn->groups().isEmpty()
        && chromeToolsColumn->toolsContentForTest() == chromeToolbox;
    QToolButton* chromeToggle = chromeToolsColumn
        ? chromeToolsColumn->panelColumnToggleForTest()
        : nullptr;
    const bool toggleDistinct =
        chromeToggle != nullptr && !chromeSlotButtons.contains(chromeToggle);
    const bool chromeFgbg = chromeToolbox
        && chromeToolbox->findChild<pictura::ForegroundBackgroundWidget*>() != nullptr;
    const bool chromeScreenMode = chromeToolbox
        && chromeToolbox->findChild<QToolButton*>(QStringLiteral("screenModeButton")) != nullptr;
    workflow::begin("toolbox_dock");
    workflow::detail("toolbox tabless=%d slots=%d toggle=%d fgbg=%d screen=%d",
                 chromeTabless ? 1 : 0,
                 chromeSlotButtons.size(),
                 toggleDistinct ? 1 : 0,
                 chromeFgbg ? 1 : 0,
                 chromeScreenMode ? 1 : 0);
    if (!chromeToolbox || !chromeTabless || chromeSlotButtons.size() != 21 || !toggleDistinct
        || !chromeFgbg || !chromeScreenMode) {
        return workflow::fail("tools column wrong");
    }

    // M24: CS6 right side. 61 default PanelColumn groups, 62 the new
    // panels, 63 the Window > Panels toggles (the icon rail was removed in
    // M41, so this now proves no PanelRail remains and the toggles work).
    auto* railColumn = frame.panelColumn();
    auto groupOf = [this](const char* name) {
        pictura::PanelColumn* column = frame.columnForPanel(QString::fromLatin1(name));
        return column ? column->groupOfForTest(QString::fromLatin1(name)) : QString();
    };
    QWidget* railProperties = frame.findChild<QWidget*>(QStringLiteral("propertiesPanel"));
    int railGroups = 0;
    railGroups += (!groupOf("colorPanel").isEmpty()
                  && groupOf("colorPanel") == groupOf("swatchesPanel")) ? 1 : 0;
    railGroups += (!groupOf("adjustmentsPanel").isEmpty()
                  && groupOf("adjustmentsPanel") == groupOf("stylesPanel")) ? 1 : 0;
    railGroups += (!groupOf("layersPanel").isEmpty()
                  && groupOf("layersPanel") == groupOf("channelsPanel")
                  && groupOf("layersPanel") == groupOf("pathsPanel")) ? 1 : 0;
    railGroups += (!groupOf("historyPanel").isEmpty()
                  && groupOf("historyPanel") != groupOf("propertiesPanel")) ? 1 : 0;
    railGroups += (!groupOf("navigatorPanel").isEmpty()
                  && groupOf("navigatorPanel") == groupOf("histogramPanel")
                  && groupOf("navigatorPanel") == groupOf("infoPanel")) ? 1 : 0;
    workflow::begin("groups_grouped");
    workflow::detail("groups grouped=%d/5", railGroups);
    if (railGroups != 5) {
        return workflow::fail("panel grouping wrong");
    }

    const QStringList railPanelNames = {
        QStringLiteral("gradientsPanel"),
        QStringLiteral("patternsPanel"),
        QStringLiteral("propertiesPanel"),
        QStringLiteral("adjustmentsPanel"),
        QStringLiteral("notesPanel"),
        QStringLiteral("channelsPanel"),
        QStringLiteral("pathsPanel"),
        QStringLiteral("actionsPanel"),
    };
    int railFound = 0;
    for (const QString& name : railPanelNames) {
        if (frame.findChild<QWidget*>(name)) {
            ++railFound;
        }
    }
    int propsEmpty = 0;
    if (railProperties) {
        for (QLabel* label : railProperties->findChildren<QLabel*>()) {
            if (label->text().contains(QStringLiteral("No Properties"))) {
                propsEmpty = 1;
                break;
            }
        }
    }
    workflow::begin("panels_found");
    workflow::detail("panels found=%d/8 properties_empty=%d", railFound,
                 propsEmpty);
    if (railFound != 8 || propsEmpty != 1) {
        return workflow::fail("panels wrong");
    }

    const QStringList railCommands = {
        QStringLiteral("window.panels.history"),
        QStringLiteral("window.panels.actions"),
        QStringLiteral("window.panels.info"),
        QStringLiteral("window.panels.navigator"),
        QStringLiteral("window.panels.histogram"),
    };
    int railActions = 0;
    for (const QString& id : railCommands) {
        if (frame.registry()->action(id)) {
            ++railActions;
        }
    }
    int railToggled = 0;
    if (railColumn) {
        const QString command = QStringLiteral("window.panels.history");
        const QString panelName = QStringLiteral("historyPanel");
        QAction* action = frame.registry()->action(command);
        const bool before = railColumn->isPanelVisible(panelName);
        if (action) {
            action->setChecked(!before);
            frame.registry()->dispatch(command);
            const bool shown = railColumn->isPanelVisible(panelName) != before;
            action->setChecked(before);
            frame.registry()->dispatch(command);
            const bool hidden = railColumn->isPanelVisible(panelName) == before;
            railToggled = (shown && hidden) ? 1 : 0;
        }
    }
    const bool noRail =
        frame.findChild<QToolBar*>(QStringLiteral("panelRail")) == nullptr;
    workflow::begin("rail_actions");
    workflow::detail("rail actions=%d toggled=%d norail=%d", railActions,
                 railToggled,
                 noRail ? 1 : 0);
    if (railActions < 5 || railToggled != 1 || !noRail) {
        return workflow::fail("rail wrong");
    }

    workflow::begin("canvas_centre_offset");
    pictura::ImageView* canvas = frame.imageView();
    if (!canvas) {
        return workflow::fail("no active canvas");
    }

    // 64: a freshly set image is centred, not pinned to the top-left.
    canvas->setImage(canvas->image());
    const double filterFamiliesZoom = canvas->zoom();
    const double vw = canvas->width();
    const double filterFamiliesVh = canvas->height();
    const double iw = canvas->image().width();
    const double ih = canvas->image().height();
    const QPointF filterFamiliesExpected((vw - iw * filterFamiliesZoom) / 2.0,
                              (filterFamiliesVh - ih * filterFamiliesZoom) / 2.0);
    const QPointF filterFamiliesActual = canvas->offset();
    const bool filterFamiliesCentred = std::abs(filterFamiliesActual.x() - filterFamiliesExpected.x()) < 1e-6
                            && std::abs(filterFamiliesActual.y() - filterFamiliesExpected.y()) < 1e-6;
    const bool smaller = iw < vw && ih < filterFamiliesVh;
    const bool notTopLeft = !smaller || filterFamiliesActual != QPointF(0, 0);
    workflow::detail("canvas_centre offset=(%g,%g) zoom=%g", filterFamiliesActual.x(),
                 filterFamiliesActual.y(),
                 filterFamiliesZoom);
    if (!filterFamiliesCentred || !notTopLeft || filterFamiliesZoom <= 0.0) {
        return workflow::fail("centre wrong");
    }

    // 65: middle-button drag pans regardless of the active tool.
    const QPointF filterFamiliesBefore = canvas->offset();
    QMouseEvent filterFamiliesPress(QEvent::MouseButtonPress,
                         QPointF(200, 150),
                         canvas->mapToGlobal(QPoint(200, 150)),
                         Qt::MiddleButton,
                         Qt::MiddleButton,
                         Qt::NoModifier);
    QApplication::sendEvent(canvas, &filterFamiliesPress);
    QMouseEvent filterFamiliesMove(QEvent::MouseMove,
                        QPointF(230, 165),
                        canvas->mapToGlobal(QPoint(230, 165)),
                        Qt::NoButton,
                        Qt::MiddleButton,
                        Qt::NoModifier);
    QApplication::sendEvent(canvas, &filterFamiliesMove);
    QMouseEvent filterFamiliesRelease(QEvent::MouseButtonRelease,
                           QPointF(230, 165),
                           canvas->mapToGlobal(QPoint(230, 165)),
                           Qt::MiddleButton,
                           Qt::NoButton,
                           Qt::NoModifier);
    QApplication::sendEvent(canvas, &filterFamiliesRelease);
    const QPointF filterFamiliesDelta = canvas->offset() - filterFamiliesBefore;
    const bool panned = std::abs(filterFamiliesDelta.x() - 30.0) < 1e-6
                           && std::abs(filterFamiliesDelta.y() - 15.0) < 1e-6;
    workflow::begin("canvas_middle_pan_delta");
    workflow::detail("canvas_middle_pan delta=(%g,%g)", filterFamiliesDelta.x(),
                 filterFamiliesDelta.y());
    if (!panned) {
        return workflow::fail("middle pan wrong");
    }

    // 66: a live move preview is transient; commit adds exactly one state.
    workflow::begin("canvas_move_preview");
    pictura::PictureView* filterFamiliesView = frame.activeView();
    if (!filterFamiliesView) {
        return workflow::fail("move preview no document");
    }
    const int filterFamiliesHistBefore = filterFamiliesView->history_count();
    const QImage filterFamiliesPre = filterFamiliesView->image();
    const bool previewed = filterFamiliesView->move_preview(3, 2);
    const bool previewChanged = filterFamiliesView->image() != filterFamiliesPre;
    const bool previewNoHistory = filterFamiliesView->history_count() == filterFamiliesHistBefore;
    const bool filterFamiliesCommitted = filterFamiliesView->commit_move();
    const bool commitHistory = filterFamiliesView->history_count() == filterFamiliesHistBefore + 1;
    const bool filterFamiliesDirty = filterFamiliesView->is_dirty();
    filterFamiliesView->undo();
    const bool filterFamiliesUndone = filterFamiliesView->image() == filterFamiliesPre;
    workflow::detail("canvas_move preview=%d hist=%d undo=%d", previewed ? 1 : 0,
                 commitHistory ? 1 : 0,
                 filterFamiliesUndone ? 1 : 0);
    if (!previewed || !previewChanged || !previewNoHistory
        || !filterFamiliesCommitted || !commitHistory || !filterFamiliesDirty || !filterFamiliesUndone) {
        return workflow::fail("move preview wrong");
    }

    // 67: the drag-start cache (base + layer) must not touch history.
    const int cacheHist = filterFamiliesView->history_count();
    const bool filterFamiliesBegan = filterFamiliesView->begin_move_preview();
    const bool baseOk = !filterFamiliesView->move_preview_base().isNull();
    const bool layerOk = !filterFamiliesView->move_preview_layer().isNull();
    const bool cacheHistOk = filterFamiliesView->history_count() == cacheHist;
    filterFamiliesView->end_move_preview();
    const bool histUnchanged = filterFamiliesView->history_count() == cacheHist;
    workflow::begin("canvas_preview_cache_began");
    workflow::detail("canvas_preview_cache began=%d base=%d layer=%d "
                 "hist_unchanged=%d", filterFamiliesBegan ? 1 : 0,
                 baseOk ? 1 : 0,
                 layerOk ? 1 : 0,
                 (cacheHistOk && histUnchanged) ? 1 : 0);
    if (!filterFamiliesBegan || !baseOk || !layerOk || !cacheHistOk || !histUnchanged) {
        return workflow::fail("preview cache wrong");
    }

    // 76: the present path crops a view-pyramid level instead of scaling the
    // full-resolution document. At a fixed view the chosen crop is reused;
    // crossing a level boundary re-crops; a pan re-crops then reuses; and at
    // level 0 the crop present is pixel-identical to a full-resolution draw.
    workflow::begin("present_cache_reused");
    frame.resize(1000, 700);
    QApplication::processEvents();
    const bool pcCreated = frame.newDocument(QStringLiteral("PresentCache"), 520, 120,
                                             QStringLiteral("rgb"), 8,
                                             QStringLiteral("white"));
    canvas = frame.imageView();
    if (!pcCreated || !canvas) {
        return workflow::fail("present cache no canvas");
    }
    const int pcDoc = frame.activeDocumentIndex();
    const QPointF pcCentre(canvas->width() / 2.0, canvas->height() / 2.0);
    canvas->setZoom(0.55, pcCentre);
    QApplication::processEvents();
    QImage pcShot1(canvas->size(), QImage::Format_ARGB32);
    canvas->render(&pcShot1);
    const int pcRebuildsAfterFirst = canvas->presentCacheRebuildCount();
    QImage pcShot2(canvas->size(), QImage::Format_ARGB32);
    canvas->render(&pcShot2);
    const bool pcReused = !canvas->presentCacheRebuiltOnLastPaint()
                          && canvas->presentCacheRebuildCount() == pcRebuildsAfterFirst;
    const bool pcStable = samePixels(pcShot1, pcShot2);
    const bool pcLevel0Size = canvas->presentCacheImageSize() == QSize(520, 120);
    canvas->setPresentLevelCropForTest(false);
    QImage pcDirect(canvas->size(), QImage::Format_ARGB32);
    canvas->render(&pcDirect);
    canvas->setPresentLevelCropForTest(true);
    QImage pcCropped(canvas->size(), QImage::Format_ARGB32);
    canvas->render(&pcCropped);
    const bool pcIdentical = samePixels(pcCropped, pcDirect);
    canvas->setZoom(0.4, pcCentre);
    QImage pcShot3(canvas->size(), QImage::Format_ARGB32);
    canvas->render(&pcShot3);
    const bool pcRebuiltOnZoom = canvas->presentCacheRebuiltOnLastPaint();
    const QSize pcLevel1SizeActual = canvas->presentCacheImageSize();
    const bool pcLevel1Size = pcLevel1SizeActual == QSize(260, 60);
    // A pan over a fully-visible document keeps the same crop (no resample).
    canvas->panBy(QPointF(12.0, 8.0));
    QImage pcPan1(canvas->size(), QImage::Format_ARGB32);
    canvas->render(&pcPan1);
    const bool pcPanReused = !canvas->presentCacheRebuiltOnLastPaint();
    QImage pcPan2(canvas->size(), QImage::Format_ARGB32);
    canvas->render(&pcPan2);
    const bool pcPanStable = !canvas->presentCacheRebuiltOnLastPaint()
                             && samePixels(pcPan1, pcPan2);
    workflow::detail("present_cache reused=%d stable=%d level0=520x120 full_identical=%d "
                 "zoom_rebuild=%d level1=%dx%d pan_reuse=%d pan_stable=%d",
                 pcReused ? 1 : 0, pcStable ? 1 : 0, pcIdentical ? 1 : 0,
                 pcRebuiltOnZoom ? 1 : 0, pcLevel1SizeActual.width(),
                 pcLevel1SizeActual.height(), pcPanReused ? 1 : 0, pcPanStable ? 1 : 0);
    if (!pcReused || !pcStable || !pcLevel0Size || !pcIdentical || !pcRebuiltOnZoom
        || !pcLevel1Size || !pcPanReused || !pcPanStable) {
        return workflow::fail("present cache wrong");
    }
    frame.closeDocument(pcDoc, false);

    // M32: the interactive region paths. A 32x32 layer grown into a 64x64
    // canvas keeps a known sub-rectangle, so hiding it changes only that
    // rectangle.
    // 77: the move-preview base equals the canvas with the layer hidden.
    // 78: a raster visibility toggle equals a full recomposite.
    workflow::begin("region_preview_base");
    const bool interactiveCreated = frame.newDocument(QStringLiteral("Region"), 32, 32,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    pictura::PictureView* interactiveView = frame.activeView();
    if (!interactiveCreated || !interactiveView) {
        return workflow::fail("document");
    }
    const int interactiveDocIndex = frame.activeDocumentIndex();
    if (!interactiveView->resize_canvas(QStringLiteral("top-left"), 64, 64)) {
        return workflow::fail("canvas growth");
    }
    const int topLayer = interactiveView->topmost_pixel_layer_index();
    if (topLayer < 0) {
        return workflow::fail("no pixel layer");
    }
    // Full pixel-by-pixel equality over the small (64x64) canvas.
    const bool interactiveBegan = interactiveView->begin_move_preview();
    const QImage interactiveBase = interactiveView->move_preview_base();
    const QPoint patchAt = pictura::transform_api::previewBaseOrigin(*interactiveView).value_or(QPoint());
    interactiveView->set_layer_visible(topLayer, false);
    const QImage regionHidden = interactiveView->image();
    // Force a full recomposite of the same document state.
    interactiveView->set_gpu_compute(interactiveView->gpu_compute());
    const QImage fullHidden = interactiveView->image();
    const bool baseSame = interactiveBegan && !interactiveBase.isNull()
                             && samePixels(interactiveBase, regionHidden.copy(QRect(patchAt, interactiveBase.size())));
    const bool visibilitySame = samePixels(regionHidden, fullHidden);
    interactiveView->set_layer_visible(topLayer, true);
    interactiveView->end_move_preview();
    frame.closeDocument(interactiveDocIndex, false);

    workflow::detail("region preview_base=%d visibility=%d", baseSame ? 1 : 0,
                 visibilitySame ? 1 : 0);
    if (!baseSame) {
        return workflow::fail("preview base wrong");
    }
    if (!visibilitySame) {
        return workflow::fail("visibility region wrong");
    }

    // M34: composite coherence and cheap undo/redo. A region-path move must
    // leave the stored document composite equal to the displayed image;
    // undo/redo restore from the snapshot composite; and a save after the
    // edit must write that composite to disk.
    workflow::begin("coherent_composite");
    const bool coherenceCreated = frame.newDocument(QStringLiteral("Coherent"), 32, 32,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    pictura::PictureView* coherenceView = frame.activeView();
    if (!coherenceCreated || !coherenceView) {
        return workflow::fail("document");
    }
    const int coherenceDocIndex = frame.activeDocumentIndex();
    const QImage coherencePre = coherenceView->image();
    coherenceView->begin_move_preview();
    const bool coherenceMoved = coherenceView->commit_move(4, 4);
    const QImage post = coherenceView->image();
    const bool coherenceComposite =
        coherenceMoved
        && static_cast<unsigned>(coherenceView->composite_argb(6, 6))
               == static_cast<unsigned>(post.pixel(6, 6))
        && static_cast<unsigned>(coherenceView->composite_argb(2, 2))
               == static_cast<unsigned>(post.pixel(2, 2));
    const bool coherenceUndo = coherenceView->undo() && coherenceView->image() == coherencePre
                         && coherenceView->redo() && coherenceView->image() == post;

    // A full-recomposite edit (add noise) changes the layer's colour; the
    // save must write that edited composite, not the pre-edit merged image.
    const bool coherenceFiltered = coherenceView->apply_filter(QStringLiteral("add-noise"));
    const QImage coherenceEdited = coherenceView->image();
    const bool editChanged = coherenceEdited != post;

    const QString coherenceSavePath =
        QDir::tempPath() + QStringLiteral("/kooka-pictura-roundtrip.psd");
    const bool coherenceSaved = frame.saveActiveAs(coherenceSavePath);
    const bool coherenceReopened = frame.openPath(coherenceSavePath);
    pictura::PictureView* coherenceReloaded = frame.activeView();
    const bool coherenceSave =
        coherenceFiltered && editChanged && coherenceSaved && coherenceReopened && coherenceReloaded
        && coherenceReloaded->has_document()
        && coherenceReloaded->image() == coherenceEdited
        && static_cast<unsigned>(coherenceReloaded->composite_argb(6, 6))
               == static_cast<unsigned>(coherenceEdited.pixel(6, 6));

    workflow::detail("coherent composite=%d undo=%d save=%d", coherenceComposite ? 1 : 0,
                 coherenceUndo ? 1 : 0,
                 coherenceSave ? 1 : 0);
    if (!coherenceComposite) {
        return workflow::fail("composite coherence wrong");
    }
    if (!coherenceUndo) {
        return workflow::fail("undo/redo wrong");
    }
    if (!coherenceSave) {
        return workflow::fail("save round-trip wrong");
    }
    frame.closeDocument(frame.activeDocumentIndex(), false);
    frame.closeDocument(coherenceDocIndex, false);

    // M35: the C++ region path. A region refresh emits regionDamaged
    // (not changed), ImageView::blitRegion overwrites the canvas, and the
    // on-screen canvas equals a full recomposite; image() rebuilds from the
    // composite while dirty; the present cache is patched, not rebuilt.
    // 82: document; 83: blit equality; 84: present cache; 85: large region.
    workflow::begin("region_blit_region");
    const bool blitCreated = frame.newDocument(QStringLiteral("RegionBlit"), 32, 32,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    pictura::PictureView* blitView = frame.activeView();
    pictura::ImageView* blitCanvas = frame.imageView();
    if (!blitCreated || !blitView || !blitCanvas) {
        return workflow::fail("document");
    }
    const int blitDocIndex = frame.activeDocumentIndex();
    if (!blitView->resize_canvas(QStringLiteral("top-left"), 64, 64)) {
        return workflow::fail("canvas growth");
    }
    // Warm the present cache; the second paint at the same zoom must reuse it.
    QImage blitWarm(blitCanvas->size(), QImage::Format_ARGB32);
    blitCanvas->render(&blitWarm);
    blitCanvas->render(&blitWarm);
    const bool reuseBefore = !blitCanvas->presentCacheRebuiltOnLastPaint();

    int regionBlits = 0;
    int blitChanged = 0;
    auto regionConn = QObject::connect(
        blitView, &pictura::PictureView::regionDamaged,
        [&regionBlits](int, int, int, int) { ++regionBlits; });
    auto changedConn = QObject::connect(
        blitView, &pictura::PictureView::changed, [&blitChanged]() { ++blitChanged; });
    const bool blitPreviewed = blitView->begin_move_preview();
    const bool blitMoved = blitView->commit_move(4, 4);
    const QImage blitBlitted = blitCanvas->image();
    const QImage blitRebuilt = blitView->image();
    QObject::disconnect(regionConn);
    QObject::disconnect(changedConn);

    QImage blitShot(blitCanvas->size(), QImage::Format_ARGB32);
    blitCanvas->render(&blitShot);
    // The commit patched the cached crop in place, so this paint needs no new crop.
    const bool cropPatchedAfter = !blitCanvas->presentCacheRebuiltOnLastPaint();
    QImage blitShot2(blitCanvas->size(), QImage::Format_ARGB32);
    blitCanvas->render(&blitShot2);
    const bool cropReusedAfter = !blitCanvas->presentCacheRebuiltOnLastPaint()
                                 && samePixels(blitShot, blitShot2);

    // Force a full recomposite and compare both the blitted canvas and the
    // rebuilt image with it.
    blitView->set_gpu_compute(blitView->gpu_compute());
    const QImage blitFull = blitCanvas->image();
    const bool regionPath = regionBlits >= 1 && blitChanged == 0;
    const bool canvasSame = samePixels(blitBlitted, blitFull);
    const bool rebuiltSame = samePixels(blitRebuilt, blitFull);
    const bool cacheOk = reuseBefore && cropPatchedAfter && cropReusedAfter;
    workflow::detail("region_blit region=%d changed=%d canvas=%d "
                 "rebuilt=%d cache=%d", regionPath ? 1 : 0,
                 blitChanged > 0 ? 1 : 0,
                 canvasSame ? 1 : 0,
                 rebuiltSame ? 1 : 0,
                 cacheOk ? 1 : 0);
    if (!blitPreviewed || !blitMoved || !regionPath || !canvasSame || !rebuiltSame) {
        return workflow::fail("region blit wrong");
    }
    if (!cacheOk) {
        return workflow::fail("present cache wrong");
    }
    frame.closeDocument(blitDocIndex, false);

    // M35 large region: a canvas-sized dirty union takes the C++ blit path
    // and does not recomposite the whole 1024² document.
    workflow::begin("region_large_region");
    const bool blitAltCreated =
        frame.newDocument(QStringLiteral("RegionLarge"), 1024, 1024,
                          QStringLiteral("rgb"), 8, QStringLiteral("white"));
    pictura::PictureView* blitAltView = frame.activeView();
    pictura::ImageView* blitAltCanvas = frame.imageView();
    if (!blitAltCreated || !blitAltView || !blitAltCanvas) {
        return workflow::fail("large document");
    }
    const int blitAltDocIndex = frame.activeDocumentIndex();
    // Run this pass on the CPU compositor to exercise the region-blit path
    // with the non-default backend (the earlier M35 pass used the default).
    blitAltView->set_gpu_compute(false);
    int blitAltRegionBlits = 0;
    int blitAltChanged = 0;
    auto blitAltRegionConn = QObject::connect(
        blitAltView, &pictura::PictureView::regionDamaged,
        [&blitAltRegionBlits](int, int, int, int) { ++blitAltRegionBlits; });
    auto blitAltChangedConn = QObject::connect(
        blitAltView, &pictura::PictureView::changed, [&blitAltChanged]() { ++blitAltChanged; });
    const bool blitAltMoved = blitAltView->commit_move(1, 1);
    const QImage blitAltBlitted = blitAltCanvas->image();
    QObject::disconnect(blitAltRegionConn);
    QObject::disconnect(blitAltChangedConn);
    blitAltView->set_gpu_compute(blitAltView->gpu_compute());
    const QImage blitAltFull = blitAltCanvas->image();
    const bool blitAltRegionPath = blitAltRegionBlits >= 1 && blitAltChanged == 0;
    const bool blitAltCanvasSame = samePixels(blitAltBlitted, blitAltFull);
    workflow::detail("region_large region=%d recomposite=%d canvas=%d", blitAltRegionPath ? 1 : 0,
                 blitAltChanged > 0 ? 1 : 0,
                 blitAltCanvasSame ? 1 : 0);
    if (!blitAltMoved || !blitAltRegionPath || !blitAltCanvasSame) {
        return workflow::fail("large-region blit wrong");
    }
    frame.closeDocument(blitAltDocIndex, false);

    // Move-preview base cache: warm prepare -> begin hit, base reused byte-for-byte, recorded change -> miss. 197: cache.
    const bool mpcCreated = frame.newDocument(QStringLiteral("MovePreviewCache"), 32, 32, QStringLiteral("rgb"), 8, QStringLiteral("white"));
    pictura::PictureView* mpcView = frame.activeView();
    const bool mpcHit = mpcCreated && mpcView && mpcView->prepare_move_preview() && mpcView->begin_move_preview() && mpcView->move_preview_cache_hit();
    const QImage mpcBase = mpcView ? mpcView->move_preview_base() : QImage();
    const bool mpcReuse = mpcView && mpcView->begin_move_preview() && mpcView->move_preview_cache_hit() && !mpcBase.isNull() && samePixels(mpcBase, mpcView->move_preview_base());
    const bool mpcAfterMove = mpcView && mpcView->commit_move(1, 1) && mpcView->begin_move_preview() && mpcView->move_preview_cache_hit(); if (mpcView) mpcView->set_layer_name(0, QStringLiteral("MovePreviewCache Renamed"));
    const bool mpcMiss = mpcView && mpcView->begin_move_preview() && !mpcView->move_preview_cache_hit();
    if (mpcView) mpcView->end_move_preview();
    workflow::begin("move_preview_cache_hit");
    workflow::detail("move_preview_cache hit=%d reuse=%d after_move=%d miss=%d", mpcHit ? 1 : 0, mpcReuse ? 1 : 0, mpcAfterMove ? 1 : 0, mpcMiss ? 1 : 0);
    if (!mpcHit || !mpcReuse || !mpcAfterMove || !mpcMiss) { return workflow::fail("move preview cache wrong"); }
    frame.closeDocument(frame.activeDocumentIndex(), false);
    // Document size accessors: match full-image dims, then track a resize. 198: size.
    const bool dsCreated = frame.newDocument(QStringLiteral("DocSize"), 20, 12, QStringLiteral("rgb"), 8, QStringLiteral("white"));
    pictura::PictureView* dsView = frame.activeView();
    const bool dsMatch = dsCreated && dsView && dsView->document_width() == dsView->image().width() && dsView->document_height() == dsView->image().height();
    const bool dsResized = dsView && dsView->resize_canvas(QStringLiteral("top-left"), 30, 18) && dsView->document_width() == 30 && dsView->document_height() == 18 && dsView->document_width() == dsView->image().width() && dsView->document_height() == dsView->image().height();
    workflow::begin("document_size_match");
    workflow::detail("document_size match=%d resized=%d", dsMatch ? 1 : 0, dsResized ? 1 : 0);
    if (!dsMatch || !dsResized) { return workflow::fail("document size wrong"); }
    frame.closeDocument(frame.activeDocumentIndex(), false);
    // M36: layer attributes through the bridge — fill, lock, color, each one
    // history state and undoable. 86: fill; 87: lock; 88: color; 89: undo.
    workflow::begin("attrs_fill");
    const bool attrsCreated = frame.newDocument(QStringLiteral("Attrs"), 16, 16,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    pictura::PictureView* attrsView = frame.activeView();
    if (!attrsCreated || !attrsView) {
        return workflow::fail("document");
    }
    const int attrsDocIndex = frame.activeDocumentIndex();
    const int histBase = attrsView->history_count();
    const int fillBefore = attrsView->layer_fill(0);
    const bool fillSet = attrsView->set_layer_fill(0, 128);
    const int fillAfter = attrsView->layer_fill(0);
    const bool fillOk = fillBefore == 255 && fillSet && fillAfter == 128
                           && attrsView->history_count() == histBase + 1;
    const bool lockSet =
        attrsView->set_layer_lock(0, QStringLiteral("transparency"), true);
    const int lockAfter = attrsView->layer_lock(0);
    const bool lockOk = lockSet && (lockAfter & 0x01) != 0
                           && attrsView->history_count() == histBase + 2;
    const int colorBefore = attrsView->layer_color(0);
    const bool colorSet = attrsView->set_layer_color(0, 3);
    const int colorAfter = attrsView->layer_color(0);
    const bool colorOk = colorBefore == 0 && colorSet && colorAfter == 3
                            && attrsView->history_count() == histBase + 3;
    // Undo walks each edit back to its prior value; redo restores them.
    const bool attrsUndo = attrsView->undo() && attrsView->layer_color(0) == 0
                         && attrsView->undo() && attrsView->layer_lock(0) == 0
                         && attrsView->undo() && attrsView->layer_fill(0) == 255
                         && attrsView->redo() && attrsView->redo() && attrsView->redo()
                         && attrsView->layer_fill(0) == 128 && attrsView->layer_color(0) == 3;
    workflow::detail("attrs fill=%d lock=%d color=%d undo=%d", fillOk ? 1 : 0,
                 lockOk ? 1 : 0,
                 colorOk ? 1 : 0,
                 attrsUndo ? 1 : 0);
    if (!fillOk) {
        return workflow::fail("fill");
    }
    if (!lockOk) {
        return workflow::fail("lock");
    }
    if (!colorOk) {
        return workflow::fail("color");
    }
    if (!attrsUndo) {
        return workflow::fail("undo restore");
    }
    frame.closeDocument(attrsDocIndex, false);
    // M37: layer creation and grouping. Each op is exactly one history
    // step; a transparent new layer leaves the composite unchanged, and
    // undo restores the original stack.
    workflow::begin("create_new");
    const bool layerOpsCreated = frame.newDocument(QStringLiteral("Create"), 16, 16,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    pictura::PictureView* layerOpsView = frame.activeView();
    if (!layerOpsCreated || !layerOpsView) {
        return workflow::fail("no view");
    }
    const int layerOpsDocIndex = frame.activeDocumentIndex();
    const int layerOpsBaseCount = layerOpsView->layer_count();
    const int layerOpsHistBase = layerOpsView->history_count();
    // (a) New Layer: count grows by one and the transparent layer is inert.
    const QImage layerOpsBefore = layerOpsView->image();
    const int layerOpsAdded = layerOpsView->add_layer(-1);
    const int afterAdd = layerOpsView->layer_count();
    const bool addOk = layerOpsAdded == layerOpsBaseCount && afterAdd == layerOpsBaseCount + 1
                          && layerOpsView->image() == layerOpsBefore
                          && layerOpsView->history_count() == layerOpsHistBase + 1;
    // (b) New Group.
    const int layerOpsGroup = layerOpsView->add_group(-1);
    const bool groupOk = layerOpsGroup == afterAdd
                            && layerOpsView->layer_count() == afterAdd + 1
                            && layerOpsView->layer_kind(layerOpsGroup) == QStringLiteral("group")
                            && layerOpsView->history_count() == layerOpsHistBase + 2;
    // (c) Duplicate: count grows and the copy is named "<name> copy".
    const int dup = layerOpsView->duplicate_layer(layerOpsAdded);
    const QString dupName = dup >= 0 ? layerOpsView->layer_name(dup) : QString();
    const bool dupOk = dup == layerOpsAdded + 1
                          && layerOpsView->layer_count() == afterAdd + 2
                          && dupName.endsWith(QStringLiteral(" copy"))
                          && layerOpsView->history_count() == layerOpsHistBase + 3;

    // (d) Group then ungroup: the wrapped layer keeps its slot and the
    // ungrouped children splice back in order.
    const int layerOpsWrapped = layerOpsView->group_layer(layerOpsAdded);
    const bool layerOpsGrouped = layerOpsWrapped == layerOpsAdded
                            && layerOpsView->layer_kind(layerOpsWrapped) == QStringLiteral("group");
    const bool layerOpsUngrouped = layerOpsView->ungroup_layer(layerOpsWrapped)
                              && layerOpsView->layer_kind(layerOpsWrapped) == QStringLiteral("pixel");
    const bool ungroupOk = layerOpsGrouped && layerOpsUngrouped
                              && layerOpsView->history_count() == layerOpsHistBase + 5;

    // (e) Five undos restore the initial single-layer stack.
    bool undoOk = true;
    for (int i = 0; i < 5; ++i) {
        undoOk = undoOk && layerOpsView->undo();
    }
    undoOk = undoOk && layerOpsView->layer_count() == layerOpsBaseCount;

    workflow::detail("create new=%d group=%d duplicate=%d "
                 "ungroup=%d undo=%d", addOk ? 1 : 0,
                 groupOk ? 1 : 0,
                 dupOk ? 1 : 0,
                 ungroupOk ? 1 : 0,
                 undoOk ? 1 : 0);
    if (!addOk) {
        return workflow::fail("add failed");
    }
    if (!groupOk) {
        return workflow::fail("group failed");
    }
    if (!dupOk) {
        return workflow::fail("duplicate failed");
    }
    if (!ungroupOk) {
        return workflow::fail("ungroup failed");
    }
    if (!undoOk) {
        return workflow::fail("undo failed");
    }
    frame.closeDocument(layerOpsDocIndex, false);
    return 0;
}
