#include "editor.h"

int workflow::Editor::assetsPaintAndFilters()
{
    const bool docTabReorderOk = frame.reorderDocumentsForTest();
    workflow::begin("doc_tab_reorder_aligned");
    workflow::detail("doc_tab_reorder aligned=%d", docTabReorderOk ? 1 : 0);
    if (!docTabReorderOk) {
        return workflow::fail("document tab reorder desync");
    }

    // M19: every documented asset id resolves from the Qt resource
    // bundle; unknown ids must be inert rather than crash. Assets are
    // document-independent, so these run with or without a loaded PSD.
    const QStringList expectedIcons = {
        QStringLiteral("app"),
        QStringLiteral("tool.move"),
        QStringLiteral("tool.marquee"),
        QStringLiteral("tool.lasso"),
        QStringLiteral("tool.quickselection"),
        QStringLiteral("tool.crop"),
        QStringLiteral("tool.eyedropper"),
        QStringLiteral("tool.hand"),
        QStringLiteral("tool.zoom"),
        QStringLiteral("file.new"),
        QStringLiteral("file.open"),
        QStringLiteral("file.save"),
        QStringLiteral("file.saveAs"),
        QStringLiteral("file.revert"),
        QStringLiteral("file.close"),
        QStringLiteral("file.closeAll"),
        QStringLiteral("file.exit"),
        QStringLiteral("edit.undo"),
        QStringLiteral("edit.redo"),
        QStringLiteral("edit.stepForward"),
        QStringLiteral("edit.stepBackward"),
        QStringLiteral("image.rotate90cw"),
        QStringLiteral("image.rotate90ccw"),
        QStringLiteral("image.rotate180"),
        QStringLiteral("image.flipHorizontal"),
        QStringLiteral("image.flipVertical"),
        QStringLiteral("image.crop"),
        QStringLiteral("select.all"),
        QStringLiteral("select.deselect"),
        QStringLiteral("view.zoomIn"),
        QStringLiteral("view.zoomOut"),
        QStringLiteral("view.fitOnScreen"),
        QStringLiteral("view.actualPixels"),
        QStringLiteral("view.screenMode.standard"),
        QStringLiteral("view.screenMode.fullWithMenuBar"),
        QStringLiteral("view.screenMode.full"),
        QStringLiteral("view.options"),
        QStringLiteral("window.panels.layers"),
        QStringLiteral("window.panels.tools"),
        QStringLiteral("help.about"),
    };
    int iconsResolved = 0;
    QString missingIcon;
    for (const QString& id : expectedIcons) {
        if (pictura::icon(id).isNull()) {
            if (missingIcon.isEmpty()) {
                missingIcon = id;
            }
        } else {
            ++iconsResolved;
        }
    }
    const bool unknownIconNull = pictura::icon(QStringLiteral("no.such.icon")).isNull();
    workflow::begin("icons");
    workflow::detail("icons=%d unknown_null=%d", iconsResolved,
                 unknownIconNull ? 1 : 0);
    if (iconsResolved != expectedIcons.size() || !unknownIconNull) {
        return workflow::fail("icon missing=%s unknown_null=%d", missingIcon.toLocal8Bit().constData(),
                     unknownIconNull ? 1 : 0);
    }

    // M19: the eight tool cursors must render; an unknown cursor id must
    // collapse to the default cursor without crashing.
    const QStringList expectedCursors = {
        QStringLiteral("tool.move"),
        QStringLiteral("tool.marquee"),
        QStringLiteral("tool.lasso"),
        QStringLiteral("tool.quickselection"),
        QStringLiteral("tool.crop"),
        QStringLiteral("tool.eyedropper"),
        QStringLiteral("tool.hand"),
        QStringLiteral("tool.zoom"),
    };
    int cursorsResolved = 0;
    QString missingCursor;
    for (const QString& id : expectedCursors) {
        if (pictura::cursor(id).pixmap().isNull()) {
            if (missingCursor.isEmpty()) {
                missingCursor = id;
            }
        } else {
            ++cursorsResolved;
        }
    }
    pictura::cursor(QStringLiteral("no.such.cursor"));
    workflow::begin("cursors");
    workflow::detail("cursors=%d", cursorsResolved);
    if (cursorsResolved != expectedCursors.size()) {
        return workflow::fail("cursor missing=%s", missingCursor.toLocal8Bit().constData());
    }

    // M19: the window icon must be set from the app asset.
    const bool windowIconSet = !QApplication::windowIcon().isNull();
    workflow::begin("window_icon");
    workflow::detail("window_icon=%d", windowIconSet ? 1 : 0);
    if (!windowIconSet) {
        return workflow::fail("window icon not set");
    }

    // M20: the seven panel docks are registered and their menu actions
    // toggle them on and off.
    const QStringList expectedPanelDocks = {
        QStringLiteral("layersPanel"),
        QStringLiteral("historyPanel"),
        QStringLiteral("navigatorPanel"),
        QStringLiteral("colorPanel"),
        QStringLiteral("swatchesPanel"),
        QStringLiteral("infoPanel"),
        QStringLiteral("histogramPanel"),
    };
    const QSet<QString>& registeredPanels = frame.panelObjectNames();
    int panelsRegistered = 0;
    for (const QString& name : expectedPanelDocks) {
        if (registeredPanels.contains(name)) {
            ++panelsRegistered;
        }
    }

    const QStringList panelCommands = {
        QStringLiteral("window.panels.layers"),
        QStringLiteral("window.panels.navigator"),
        QStringLiteral("window.panels.history"),
        QStringLiteral("window.panels.color"),
        QStringLiteral("window.panels.swatches"),
        QStringLiteral("window.panels.info"),
        QStringLiteral("window.panels.histogram"),
    };
    int panelsToggled = 0;
    for (const QString& id : panelCommands) {
        QAction* action = frame.registry()->action(id);
        const QString objectName =
            id.section(QLatin1Char('.'), -1) + QStringLiteral("Panel");
        QWidget* panel = frame.findChild<QWidget*>(objectName);
        pictura::PanelColumn* layersColumn = frame.columnForPanel(objectName);
        if (!action || !panel || !layersColumn) {
            continue;
        }
        const bool before = layersColumn->isPanelVisible(objectName);
        action->setChecked(!before);
        frame.registry()->dispatch(id);
        const bool toggled = layersColumn->isPanelVisible(objectName) != before;
        action->setChecked(!layersColumn->isPanelVisible(objectName));
        frame.registry()->dispatch(id);
        const bool restored = layersColumn->isPanelVisible(objectName) == before;
        if (toggled && restored) {
            ++panelsToggled;
        }
    }
    workflow::begin("panels_registered");
    workflow::detail("panels registered=%d toggled=%d", panelsRegistered,
                 panelsToggled);
    if (panelsRegistered != expectedPanelDocks.size()
        || panelsToggled != panelCommands.size()) {
        return workflow::fail("panels wrong");
    }

    // M21: painting. A fresh transparent document keeps these checks
    // independent of any loaded PSD; every behaviour is read from pixels.
    workflow::begin("stroke_ended");
    const bool paintDoc = frame.newDocument(QStringLiteral("Paint"), 32, 32,
                                            QStringLiteral("rgb"), 8,
                                            QStringLiteral("transparent"));
    pictura::PictureView* pv = frame.activeView();
    if (!paintDoc || !pv) {
        return workflow::fail("paint document");
    }

    // 53: a stroke marks pixels, dirties the document, and adds one state.
    const int paintHistBefore = pv->history_count();
    pv->begin_paint(0xFFFF0000u, 0xFFFFFFFFu, 8, 100, 100, 0, 100, 100, 25,
                    QStringLiteral("normal"), false, false);
    pv->paint_dab(6, 16, 1.0);
    pv->paint_dab(12, 16, 1.0);
    pv->paint_dab(18, 16, 1.0);
    pv->paint_dab(24, 16, 1.0);
    const bool paintEnded = pv->end_paint();
    const QImage paintStroke = pv->image();
    int paintPainted = 0;
    for (int y = 0; y < paintStroke.height(); ++y) {
        for (int x = 0; x < paintStroke.width(); ++x) {
            if (qAlpha(paintStroke.pixel(x, y)) > 0) {
                ++paintPainted;
            }
        }
    }
    workflow::detail("stroke ended=%d painted=%d dirty=%d hist=%d", paintEnded ? 1 : 0,
                 paintPainted,
                 pv->is_dirty() ? 1 : 0,
                 pv->history_count());
    if (!paintEnded || !pv->is_dirty() || pv->history_count() != paintHistBefore + 1
        || paintPainted < 20) {
        return workflow::fail("stroke wrong");
    }

    // 54: opacity caps one stroke and a second stroke adds coverage. A fresh
    // transparent canvas keeps the sampled point clear of the 53 stroke.
    workflow::begin("opacity_a1");
    const bool opacityDoc = frame.newDocument(QStringLiteral("PaintOpacity"), 32, 32,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("transparent"));
    pv = frame.activeView();
    if (!opacityDoc || !pv) {
        return workflow::fail("opacity document");
    }
    pv->begin_paint(0xFF00FF00u, 0xFFFFFFFFu, 12, 100, 100, 0, 33, 100, 0,
                    QStringLiteral("normal"), false, false);
    for (int i = 0; i < 40; ++i) {
        pv->paint_dab(16, 16, 1.0);
    }
    pv->end_paint();
    const int paintA1 = qAlpha(pv->sample_argb(16, 16));
    pv->begin_paint(0xFF00FF00u, 0xFFFFFFFFu, 12, 100, 100, 0, 33, 100, 0,
                    QStringLiteral("normal"), false, false);
    for (int i = 0; i < 40; ++i) {
        pv->paint_dab(16, 16, 1.0);
    }
    pv->end_paint();
    const int paintA2 = qAlpha(pv->sample_argb(16, 16));
    workflow::detail("opacity a1=%d a2=%d", paintA1, paintA2);
    if (!(paintA1 >= 78 && paintA1 <= 92) || !(paintA2 > paintA1 && paintA2 < 255)) {
        return workflow::fail("opacity wrong");
    }

    // 55: Pencil edges are aliased; Brush edges are anti-aliased.
    const bool pencilDoc = frame.newDocument(QStringLiteral("PaintPencil"), 32, 32,
                                             QStringLiteral("rgb"), 8,
                                             QStringLiteral("transparent"));
    pictura::PictureView* pencilView = frame.activeView();
    const bool pencilBegun =
        pencilDoc && pencilView
        && pencilView->begin_paint(0xFFFF0000u, 0xFFFFFFFFu, 10, 100, 100, 0, 100, 100, 25,
                                   QStringLiteral("normal"), true, false);
    if (pencilView) {
        for (int x = 4; x <= 28; x += 2) {
            pencilView->paint_dab(x, 16, 1.0);
        }
    }
    const bool pencilEnded = pencilView && pencilView->end_paint();
    const QImage pencilImg = pencilView ? pencilView->image() : QImage();
    bool pencilBinary = !pencilImg.isNull();
    int pencilCovered = 0;
    for (int y = 0; y < pencilImg.height() && pencilBinary; ++y) {
        for (int x = 0; x < pencilImg.width(); ++x) {
            const int a = qAlpha(pencilImg.pixel(x, y));
            if (a == 0) {
                continue;
            }
            ++pencilCovered;
            if (a != 255) {
                pencilBinary = false;
                break;
            }
        }
    }

    const bool brushDoc = frame.newDocument(QStringLiteral("PaintBrush"), 32, 32,
                                            QStringLiteral("rgb"), 8,
                                            QStringLiteral("transparent"));
    pictura::PictureView* brushView = frame.activeView();
    const bool brushBegun =
        brushDoc && brushView
        && brushView->begin_paint(0xFFFF0000u, 0xFFFFFFFFu, 10, 100, 100, 0, 100, 100, 25,
                                  QStringLiteral("normal"), false, false);
    if (brushView) {
        for (int x = 4; x <= 28; x += 2) {
            brushView->paint_dab(x, 16, 1.0);
        }
    }
    const bool brushEnded = brushView && brushView->end_paint();
    const QImage brushImg = brushView ? brushView->image() : QImage();
    bool brushSoft = false;
    int brushCovered = 0;
    for (int y = 0; y < brushImg.height() && !brushSoft; ++y) {
        for (int x = 0; x < brushImg.width(); ++x) {
            const int a = qAlpha(brushImg.pixel(x, y));
            if (a > 0) {
                ++brushCovered;
                if (a < 255) {
                    brushSoft = true;
                    break;
                }
            }
        }
    }
    const bool pencilOk =
        pencilBegun && pencilEnded && pencilBinary && pencilCovered > 0;
    const bool brushOk = brushBegun && brushEnded && brushCovered > 0 && brushSoft;
    workflow::begin("aliased_pencil_ok");
    workflow::detail("aliased pencil_ok=%d brush_aa=%d", pencilOk ? 1 : 0, brushOk ? 1 : 0);
    if (!pencilOk || !brushOk) {
        return workflow::fail("aliasing wrong");
    }

    // 56: undo restores the touched pixels of the brush document.
    const QImage paintPre = brushView->image();
    brushView->begin_paint(0xFF0000FFu, 0xFFFFFFFFu, 10, 100, 100, 0, 100, 100, 25,
                           QStringLiteral("normal"), false, false);
    for (int x = 4; x <= 28; x += 2) {
        brushView->paint_dab(x, 20, 1.0);
    }
    const bool paintChanged = brushView->end_paint() && brushView->image() != paintPre;
    const bool paintRestored = brushView->undo() && brushView->image() == paintPre;
    workflow::begin("undo_changed");
    workflow::detail("undo changed=%d restored=%d", paintChanged ? 1 : 0, paintRestored ? 1 : 0);
    if (!paintChanged || !paintRestored) {
        return workflow::fail("undo wrong");
    }

    // M22: the 15 Artistic filters. A fresh white document exercises each
    // mapping end to end, and the seeded ones must reproduce bit-for-bit.
    workflow::begin("applied_applied");
    const bool artDoc = frame.newDocument(QStringLiteral("Art"), 24, 24,
                                          QStringLiteral("rgb"), 8,
                                          QStringLiteral("white"));
    pictura::PictureView* av = frame.activeView();
    if (!artDoc || !av) {
        return workflow::fail("artistic document");
    }

    // 57: every Artistic kind maps, applies, and changes the image.
    const QStringList artisticKinds = {
        QStringLiteral("colored-pencil"),
        QStringLiteral("cutout"),
        QStringLiteral("dry-brush"),
        QStringLiteral("film-grain"),
        QStringLiteral("fresco"),
        QStringLiteral("neon-glow"),
        QStringLiteral("paint-daubs"),
        QStringLiteral("palette-knife"),
        QStringLiteral("plastic-wrap"),
        QStringLiteral("poster-edges"),
        QStringLiteral("rough-pastels"),
        QStringLiteral("smudge-stick"),
        QStringLiteral("sponge"),
        QStringLiteral("underpainting"),
        QStringLiteral("watercolor"),
    };
    int artisticApplied = 0;
    for (const QString& kind : artisticKinds) {
        const QImage before = av->image();
        const bool ok = av->apply_filter(kind);
        if (ok && av->image() != before) {
            ++artisticApplied;
        }
    }
    workflow::detail("applied applied=%d/%d", artisticApplied,
                 static_cast<int>(artisticKinds.size()));
    if (artisticApplied != artisticKinds.size()) {
        return workflow::fail("artistic apply wrong");
    }

    // 58: a fixed seed makes a stochastic Artistic filter deterministic
    // across undo and reapply.
    while (av->can_undo()) {
        av->undo();
    }
    av->apply_filter(QStringLiteral("film-grain"));
    const QImage artisticFirst = av->image();
    av->undo();
    av->apply_filter(QStringLiteral("film-grain"));
    const bool artisticDeterministic = av->image() == artisticFirst;
    workflow::begin("deterministic");
    workflow::detail("deterministic=%d", artisticDeterministic ? 1 : 0);
    if (!artisticDeterministic) {
        return workflow::fail("artistic determinism wrong");
    }

    // M25: the 29 new filter kinds. A clouds-filled document gives every
    // filter structured content; a pure-white source is a no-op for some.
    workflow::begin("filterFamilies_applied_applied");
    const bool filterDoc = frame.newDocument(QStringLiteral("Filters"), 32, 32,
                                                QStringLiteral("rgb"), 8,
                                                QStringLiteral("white"));
    pictura::PictureView* filterFamiliesActiveView = frame.activeView();
    if (!filterDoc || !filterFamiliesActiveView || !filterFamiliesActiveView->apply_filter(QStringLiteral("clouds"))) {
        return workflow::fail("filter document");
    }

    // 68: every M25 kind maps, applies, and changes the image.
    const QStringList filterFamiliesKinds = {
        QStringLiteral("accented-edges"),
        QStringLiteral("angled-strokes"),
        QStringLiteral("crosshatch"),
        QStringLiteral("dark-strokes"),
        QStringLiteral("ink-outlines"),
        QStringLiteral("spatter"),
        QStringLiteral("sprayed-strokes"),
        QStringLiteral("sumi-e"),
        QStringLiteral("bas-relief"),
        QStringLiteral("chalk-charcoal"),
        QStringLiteral("charcoal"),
        QStringLiteral("chrome"),
        QStringLiteral("conte-crayon"),
        QStringLiteral("graphic-pen"),
        QStringLiteral("halftone-pattern"),
        QStringLiteral("note-paper"),
        QStringLiteral("photocopy"),
        QStringLiteral("plaster"),
        QStringLiteral("reticulation"),
        QStringLiteral("stamp"),
        QStringLiteral("torn-edges"),
        QStringLiteral("water-paper"),
        QStringLiteral("craquelure"),
        QStringLiteral("grain"),
        QStringLiteral("mosaic-tiles"),
        QStringLiteral("patchwork"),
        QStringLiteral("stained-glass"),
        QStringLiteral("texturizer"),
        QStringLiteral("oil-paint"),
    };
    int filterFamiliesApplied = 0;
    for (const QString& kind : filterFamiliesKinds) {
        const QImage before = filterFamiliesActiveView->image();
        const bool ok = filterFamiliesActiveView->apply_filter(kind);
        if (ok && filterFamiliesActiveView->image() != before) {
            ++filterFamiliesApplied;
        }
        // Undo so every kind is compared against the same structured source
        // and the scratch history stays well under its 20-state cap.
        filterFamiliesActiveView->undo();
    }
    workflow::detail("applied applied=%d/%d", filterFamiliesApplied,
                 static_cast<int>(filterFamiliesKinds.size()));
    if (filterFamiliesApplied != filterFamiliesKinds.size()) {
        return workflow::fail("filter apply wrong");
    }

    // 69: a fixed seed makes the seeded M25 filter deterministic across
    // undo and reapply.
    filterFamiliesActiveView->apply_filter(QStringLiteral("grain"));
    const QImage filterFamiliesFirst = filterFamiliesActiveView->image();
    filterFamiliesActiveView->undo();
    filterFamiliesActiveView->apply_filter(QStringLiteral("grain"));
    const bool filterFamiliesDeterministic = filterFamiliesActiveView->image() == filterFamiliesFirst;
    workflow::begin("filterFamilies_deterministic");
    workflow::detail("deterministic=%d", filterFamiliesDeterministic ? 1 : 0);
    if (!filterFamiliesDeterministic) {
        return workflow::fail("filter determinism wrong");
    }

    // 70: the M26 default follows candidate availability; the toggle flips to CPU and restores.
    workflow::begin("gpu_available");
    pictura::PictureView* gpuView = frame.activeView();
    if (!gpuView) {
        return workflow::fail("no active view");
    }
    const bool avail = gpuView->gpu_available();
    const bool defaultOn = gpuView->gpu_compute();
    const bool candidateDefault = avail || pictura::gpuChainHasResetPath();
    const QString onBackend = gpuView->active_backend();
    const bool onOk = avail ? onBackend == QStringLiteral("GPU")
                                  : onBackend == QStringLiteral("CPU (no GPU)");
    gpuView->set_gpu_compute(false);
    const QString offBackend = gpuView->active_backend();
    // With no GPU the label is "CPU (no GPU)" whether or not compute is on;
    // with a GPU, disabling it drops the label to "CPU".
    const bool offCpu = avail ? offBackend == QStringLiteral("CPU")
                              : offBackend == QStringLiteral("CPU (no GPU)");
    gpuView->set_gpu_compute(defaultOn);
    const bool gpuRestored = gpuView->active_backend() == onBackend;
    workflow::detail("gpu available=%d default_on=%d off_cpu=%d on_back=%d", avail ? 1 : 0,
                 defaultOn ? 1 : 0,
                 offCpu ? 1 : 0,
                 gpuRestored ? 1 : 0);
    if (defaultOn != candidateDefault || !onOk || !offCpu || !gpuRestored) {
        return workflow::fail("gpu backend wrong");
    }

    // 71: the requested GPU preference round-trips and defaults to on.
    const bool framePref = gpuView->gpu_compute();
    auto gpuState = pictura::loadPreferences();
    gpuState.gpuCompute = false;
    const bool savedOff = pictura::savePreferences(pictura::loadPreferences(), gpuState);
    const bool offRound = !pictura::loadPreferences().gpuCompute;
    gpuState.gpuCompute = true;
    const bool savedOn = pictura::savePreferences(pictura::loadPreferences(), gpuState);
    const bool onRound = pictura::loadPreferences().gpuCompute;
    const bool gpuDefault = pictura::defaultPreferences().gpuCompute;
    gpuState.gpuCompute = framePref;
    pictura::savePreferences(pictura::loadPreferences(), gpuState);
    workflow::begin("session_gpu_off");
    workflow::detail("session gpu_off=%d gpu_on=%d default=%d", (savedOff && offRound) ? 1 : 0,
                 (savedOn && onRound) ? 1 : 0,
                 gpuDefault ? 1 : 0);
    if (!savedOff || !offRound || !savedOn || !onRound || !gpuDefault) {
        return workflow::fail("session persistence wrong");
    }

    // M27: the GPU filter path. A supported filter must produce the same
    // image through the GPU and CPU backends (the accelerated kernels are
    // byte-exact), and the gpuCompute preference is restored afterwards.
    // 72: gaussian-blur is byte-identical through both backends.
    workflow::begin("filter_byte_identical");
    pictura::PictureView* gpuAccelView = frame.activeView();
    if (!gpuAccelView) {
        return workflow::fail("no active view");
    }
    gpuAccelView->set_gpu_compute(true);
    gpuAccelView->apply_filter(QStringLiteral("gaussian-blur"));
    const QImage gpuAccelGpu = gpuAccelView->image();
    gpuAccelView->undo();
    gpuAccelView->set_gpu_compute(false);
    gpuAccelView->apply_filter(QStringLiteral("gaussian-blur"));
    const QImage cpu = gpuAccelView->image();
    gpuAccelView->set_gpu_compute(true);
    const bool gpuAccelIdentical = gpuAccelGpu == cpu;
    workflow::detail("filter byte_identical=%d", gpuAccelIdentical ? 1 : 0);
    if (!gpuAccelIdentical) {
        return workflow::fail("filter byte-identity wrong");
    }

    // M28: the heavy deterministic kernels. Surface Blur and Median must
    // produce the same image through the GPU and CPU backends (the M28
    // kernels are byte-exact, like the M27 set).
    // 73: both kinds match across backends.
    workflow::begin("heavy_byte_identical");
    pictura::PictureView* gpuHeavyView = frame.activeView();
    if (!gpuHeavyView) {
        return workflow::fail("no active view");
    }
    const QStringList gpuHeavyKinds = {
        QStringLiteral("surface-blur"),
        QStringLiteral("median"),
    };
    gpuHeavyView->set_gpu_compute(true);
    QList<QImage> gpuHeavyGpu;
    bool gpuHeavyHeavy = true;
    for (const QString& kind : gpuHeavyKinds) {
        const QImage gpuHeavyBefore = gpuHeavyView->image();
        const bool gpuHeavyOk = gpuHeavyView->apply_filter(kind);
        const QImage gpuHeavyAfter = gpuHeavyView->image();
        gpuHeavyHeavy = gpuHeavyHeavy && gpuHeavyOk && gpuHeavyAfter != gpuHeavyBefore;
        gpuHeavyGpu.append(gpuHeavyAfter);
        gpuHeavyView->undo();
    }
    gpuHeavyView->set_gpu_compute(false);
    for (int i = 0; i < gpuHeavyKinds.size(); ++i) {
        const bool gpuHeavyOk = gpuHeavyView->apply_filter(gpuHeavyKinds.at(i));
        const QImage gpuHeavyAfter = gpuHeavyView->image();
        gpuHeavyHeavy = gpuHeavyHeavy && gpuHeavyOk && gpuHeavyAfter == gpuHeavyGpu.at(i);
        // Keep the last CPU result applied: a dangling redo state would
        // shrink `canvas_move`'s history count.
        if (i + 1 < gpuHeavyKinds.size()) {
            gpuHeavyView->undo();
        }
    }
    gpuHeavyView->set_gpu_compute(true);
    workflow::detail("heavy byte_identical=%d", gpuHeavyHeavy ? 1 : 0);
    if (!gpuHeavyHeavy) {
        return workflow::fail("heavy byte-identity wrong");
    }

    // M30: canvas transparency display and document-rect clipping.
    // 74: an all-transparent document reveals the checkerboard, and a moved
    // layer is cropped to the document rect (no red on the canvas area).
    workflow::begin("canvas_checker");
    const bool canvasCreated = frame.newDocument(QStringLiteral("Alpha"), 64, 64,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("transparent"));
    pictura::ImageView* canvasCanvas = frame.imageView();
    if (!canvasCreated || !canvasCanvas) {
        return workflow::fail("transparent document");
    }
    const int docIndex = frame.activeDocumentIndex();
    if (canvasCanvas->width() <= 0 || canvasCanvas->height() <= 0) {
        frame.resize(800, 600);
        QApplication::processEvents();
    }

    const QColor canvasCanvasColor = canvasCanvas->canvasColor();
    const QColor canvasA = pictura::ImageView::transparencyColorA();
    const QColor canvasB = pictura::ImageView::transparencyColorB();
    const QRectF docRect(canvasCanvas->offset(),
                            QSizeF(64.0 * canvasCanvas->zoom(), 64.0 * canvasCanvas->zoom()));

    QImage shot(canvasCanvas->size(), QImage::Format_ARGB32);
    canvasCanvas->render(&shot);

    bool sawA = false;
    bool sawB = false;
    bool sawCanvas = false;
    const QRect docPx = docRect.toAlignedRect();
    for (int y = docPx.top() + 2; y <= docPx.bottom() - 2; y += 3) {
        for (int x = docPx.left() + 2; x <= docPx.right() - 2; x += 3) {
            if (x < 0 || y < 0 || x >= shot.width() || y >= shot.height()) {
                continue;
            }
            const QColor c = shot.pixelColor(x, y);
            if (c.rgb() == canvasA.rgb()) {
                sawA = true;
            } else if (c.rgb() == canvasB.rgb()) {
                sawB = true;
            } else if (c.rgb() == canvasCanvasColor.rgb()) {
                sawCanvas = true;
            }
        }
    }
    const QPoint outsidePx = docRect.topLeft().toPoint() - QPoint(4, 4);
    const bool outsideOk = outsidePx.x() >= 0 && outsidePx.y() >= 0
                              && outsidePx.x() < shot.width()
                              && outsidePx.y() < shot.height()
                              && shot.pixelColor(outsidePx).rgb() == canvasCanvasColor.rgb();
    const bool canvasChecker = sawA && sawB && !sawCanvas && outsideOk;

    QImage canvasRed(64, 64, QImage::Format_RGBA8888);
    canvasRed.fill(QColor(255, 0, 0));
    canvasCanvas->beginMovePreview(canvasCanvas->image(), canvasRed, QPointF(-32.0, -32.0), 1.0);
    QImage clipShot(canvasCanvas->size(), QImage::Format_ARGB32);
    canvasCanvas->render(&clipShot);
    canvasCanvas->endMovePreview();

    // The layer at (-32,-32) covers the document's top-left quadrant; probe
    // the few pixels around the centre on the covered side.
    const QPoint canvasCentre = docRect.center().toPoint();
    bool centreRed = false;
    for (int dy = -2; dy <= 0 && !centreRed; ++dy) {
        for (int dx = -2; dx <= 0 && !centreRed; ++dx) {
            const QPoint q = canvasCentre + QPoint(dx, dy);
            if (q.x() >= 0 && q.y() >= 0 && q.x() < clipShot.width()
                && q.y() < clipShot.height()
                && clipShot.pixelColor(q).rgb() == QColor(255, 0, 0).rgb()) {
                centreRed = true;
            }
        }
    }
    const QPoint overflowPx = docRect.topLeft().toPoint() - QPoint(4, 4);
    const bool overflowOk = overflowPx.x() >= 0 && overflowPx.y() >= 0
                               && overflowPx.x() < clipShot.width()
                               && overflowPx.y() < clipShot.height()
                               && clipShot.pixelColor(overflowPx).rgb()
                                      == canvasCanvasColor.rgb();
    const bool canvasClipped = centreRed && overflowOk;

    workflow::detail("canvas checker=%d clipped=%d", canvasChecker ? 1 : 0,
                 canvasClipped ? 1 : 0);
    if (!canvasChecker || !canvasClipped) {
        return workflow::fail("transparency/clipping wrong");
    }
    // Restore the previously active document so later checks are undisturbed.
    frame.closeDocument(docIndex, false);


    // M31: dirty-region canvas refresh. Grow a seeded document so a small
    // white layer sits in a larger transparent canvas, then Move it by a
    // known offset. The layer's pixels must land at the new location, a
    // sample far outside the dirty union must be untouched, and undo must
    // restore the pre-move image.
    // 75: region move.
    workflow::begin("region_moved");
    const bool regionCreated = frame.newDocument(QStringLiteral("Region"), 32, 32,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    pictura::PictureView* regionView = frame.activeView();
    if (!regionCreated || !regionView) {
        return workflow::fail("document");
    }
    const int regionDocIndex = frame.activeDocumentIndex();
    const bool regionGrown =
        regionView->resize_canvas(QStringLiteral("top-left"), 128, 128);
    if (!regionGrown) {
        return workflow::fail("canvas growth");
    }
    const QImage regionBefore = regionView->image();
    const QRgb regionSrc = regionBefore.pixel(5, 5);         // inside the layer
    const QRgb newBefore = regionBefore.pixel(38, 38); // shape's new home
    const QRgb regionFar = regionBefore.pixel(100, 100);     // outside dirty union
    const bool regionPreview = regionView->begin_move_preview();
    const bool regionMoved = regionView->commit_move(8, 8);
    const QImage regionAfter = regionView->image();
    const bool appeared = regionAfter.pixel(38, 38) == regionSrc
                             && newBefore != regionSrc;
    const bool regionVacated = regionAfter.pixel(2, 2) != regionSrc;
    const bool regionOutside = regionAfter.pixel(100, 100) == regionFar;
    const bool regionUndone = regionView->undo() && regionView->image() == regionBefore;
    workflow::detail("region moved=%d outside_unchanged=%d undo=%d", (regionMoved && appeared && regionVacated) ? 1 : 0,
                 regionOutside ? 1 : 0,
                 regionUndone ? 1 : 0);
    if (!regionPreview || !regionMoved || !appeared || !regionVacated || !regionOutside
        || !regionUndone) {
        return workflow::fail("region move wrong");
    }
    // Leave the frame as M30 did: close the scratch document.
    frame.closeDocument(regionDocIndex, false);

    // M31 large region: with the per-pixel blit budget gone, a canvas-sized
    // dirty union (a 1024² canvas moved by (1,1) makes `old ∪ new` the whole
    // canvas) takes the region-blit path in C++ and must NOT trigger a
    // full-document recomposite. `regionDamaged` fires; `changed` (emitted
    // only by a full recomposite) does not. The on-screen canvas must still
    // equal a full recomposite.
    workflow::begin("region_large_moved");
    const bool regionAltCreated =
        frame.newDocument(QStringLiteral("RegionLarge"), 1024, 1024,
                          QStringLiteral("rgb"), 8, QStringLiteral("white"));
    pictura::PictureView* regionAltView = frame.activeView();
    pictura::ImageView* regionAltCanvas = frame.imageView();
    if (!regionAltCreated || !regionAltView || !regionAltCanvas) {
        return workflow::fail("large document");
    }
    const int regionAltDocIndex = frame.activeDocumentIndex();
    const QImage regionAltBefore = regionAltView->image();
    const QRgb regionAltOrigin = regionAltBefore.pixel(0, 0);
    int regionAltRegionBlits = 0;
    int regionAltChanged = 0;
    auto regionAltRegionConn = QObject::connect(
        regionAltView, &pictura::PictureView::regionDamaged,
        [&regionAltRegionBlits](int, int, int, int) { ++regionAltRegionBlits; });
    auto regionAltChangedConn = QObject::connect(
        regionAltView, &pictura::PictureView::changed, [&regionAltChanged]() { ++regionAltChanged; });
    const bool regionAltMoved = regionAltView->commit_move(1, 1);
    const QImage regionAltBlitted = regionAltCanvas->image();
    QObject::disconnect(regionAltRegionConn);
    QObject::disconnect(regionAltChangedConn);
    // Force a full recomposite and compare the blitted canvas with it.
    regionAltView->set_gpu_compute(regionAltView->gpu_compute());
    const QImage regionAltFull = regionAltCanvas->image();
    const bool regionAltVacated = regionAltBlitted.pixel(0, 0) != regionAltOrigin;
    const bool regionAltRegionPath = regionAltRegionBlits >= 1 && regionAltChanged == 0;
    const bool regionAltCanvasSame = samePixels(regionAltBlitted, regionAltFull);
    const bool regionAltUndone = regionAltView->undo() && regionAltView->image() == regionAltBefore;
    workflow::detail("region_large moved=%d vacated=%d undo=%d "
                 "region=%d recomposite=%d canvas=%d", regionAltMoved ? 1 : 0,
                 regionAltVacated ? 1 : 0,
                 regionAltUndone ? 1 : 0,
                 regionAltRegionPath ? 1 : 0,
                 regionAltChanged > 0 ? 1 : 0,
                 regionAltCanvasSame ? 1 : 0);
    if (!regionAltMoved || !regionAltVacated || !regionAltUndone || !regionAltRegionPath || !regionAltCanvasSame) {
        return workflow::fail("large-region blit wrong");
    }
    frame.closeDocument(regionAltDocIndex, false);
    return 0;
}
