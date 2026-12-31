#include "panels/layers_panel_test_access.h"
#include "editor.h"

int workflow::Editor::toolsAndLayerPanel()
{
    // M38: the frozen 71-tool catalogue, its icons/cursors/hotspots, the
    // 21-slot toolbox (Object/Camera hidden), and the unimplemented-tool
    // guard. Assets are document-independent, so these run with or without a PSD.
    const QList<pictura::ToolId> catalogue = pictura::allToolIds();
    QString missingToolIcon;
    QString missingToolCursor;
    int iconsOk = 1;
    int cursorsOk = 1;
    for (const pictura::ToolId id : catalogue) {
        const pictura::ToolInfo& info = pictura::toolInfo(id);
        const QString assetId = QStringLiteral("tool.") + pictura::toolIdName(id);
        if (pictura::icon(assetId).isNull()) {
            iconsOk = 0;
            if (missingToolIcon.isEmpty()) {
                missingToolIcon = assetId;
            }
        }
        const bool hotspotOk = info.hotspotX >= 0 && info.hotspotX < 24
                               && info.hotspotY >= 0 && info.hotspotY < 24;
        if (!hotspotOk
            || pictura::cursor(assetId, info.hotspotX, info.hotspotY).pixmap().isNull()) {
            cursorsOk = 0;
            if (missingToolCursor.isEmpty()) {
                missingToolCursor = assetId;
            }
        }
    }

    auto* toolsDock = frame.findChild<pictura::Toolbox*>(QStringLiteral("toolsPanel"));
    int slotsOk = 0;
    if (toolsDock) {
        const QList<QToolButton*> slotButtons = toolsDock->slotButtons();
        const QList<int> slotGroups = toolsDock->slotGroupsForTest();
        slotsOk = slotButtons.size() == 21 && slotGroups.size() == slotButtons.size() ? 1 : 0;
        if (slotsOk) {
            for (int i = 0; i < slotButtons.size(); ++i) {
                bool anyImplemented = false;
                for (const pictura::ToolId id : catalogue) {
                    if (pictura::toolInfo(id).group == slotGroups.at(i) && pictura::toolImplemented(id)) {
                        anyImplemented = true;
                    }
                }
                if (slotButtons.at(i)->isEnabled() != anyImplemented) {
                    slotsOk = 0;
                }
            }
        }
    }

    pictura::ToolController probe;
    const pictura::ToolId guardBefore = probe.activeTool();
    probe.setActiveTool(pictura::ToolId::ObjectRotate);
    const bool guardOk = probe.activeTool() == guardBefore;

    workflow::begin("tools_icons");
    workflow::detail("tools icons=%d cursors=%d slots=%d guard=%d", iconsOk,
                 cursorsOk,
                 slotsOk,
                 guardOk ? 1 : 0);
    if (!iconsOk) {
        return workflow::fail("tool icon missing=%s", missingToolIcon.toLocal8Bit().constData());
    }
    if (!cursorsOk) {
        return workflow::fail("tool cursor missing=%s", missingToolCursor.toLocal8Bit().constData());
    }
    if (!slotsOk) {
        return workflow::fail("toolbox slots wrong");
    }
    if (!guardOk) {
        return workflow::fail("unimplemented tool activated");
    }
    // M38 panels: the former rail icon ids now live on the PanelColumn
    // group tabs, plus the Layers action strip and the History snapshot
    // button. Assets are document-independent, so these run with or without
    // a loaded PSD.
    auto sameIcon = [](const QIcon& actual, const QIcon& expected) {
        return !actual.isNull() && !expected.isNull()
               && actual.pixmap(20, 20).toImage() == expected.pixmap(20, 20).toImage();
    };
    const QList<pictura::PanelColumn*> railColumns = frame.panelColumns();
    const QStringList railTitles = {
        QStringLiteral("History"),
        QStringLiteral("Actions"),
        QStringLiteral("Info"),
        QStringLiteral("Navigator"),
        QStringLiteral("Histogram"),
    };
    const QStringList railIds = {
        QStringLiteral("window.panels.history"),
        QStringLiteral("window.panels.actions"),
        QStringLiteral("window.panels.info"),
        QStringLiteral("window.panels.navigator"),
        QStringLiteral("window.panels.histogram"),
    };
    int railIcons = 0;
    QString railMissing;
    for (int i = 0; i < railTitles.size(); ++i) {
        bool matched = false;
        for (pictura::PanelColumn* column : railColumns) {
            for (pictura::PanelGroup* group : column->groups()) {
                matched = matched || (group && sameIcon(
                    group->titleIconForTest(railTitles.at(i)),
                    pictura::icon(railIds.at(i))));
            }
        }
        if (matched) {
            ++railIcons;
        } else if (railMissing.isEmpty()) {
            railMissing = railIds.at(i);
        }
    }
    const bool railOk = !railColumns.isEmpty() && railIcons == railTitles.size();

    const QStringList stripIds = {
        QStringLiteral("link"),           QStringLiteral("fx"),
        QStringLiteral("mask"),           QStringLiteral("fillAdjustment"),
        QStringLiteral("group"),          QStringLiteral("newLayer"),
        QStringLiteral("delete")};
    const QStringList stripObjectNames = {
        QStringLiteral("layersStripLink"),   QStringLiteral("layersStripFx"),
        QStringLiteral("layersStripMask"),   QStringLiteral("layersStripFillAdjustment"),
        QStringLiteral("layersStripGroup"),  QStringLiteral("layersStripNewLayer"),
        QStringLiteral("layersStripDelete")};
    // link and delete follow the layer selection, so only their icons are
    // checked here; the other strip buttons carry their icon while enabled.
    const QSet<QString> stripStateful = {QStringLiteral("link"), QStringLiteral("delete")};
    QWidget* assetsLayers = frame.findChild<QWidget*>(QStringLiteral("layersPanel"));
    int stripOk = 0;
    QString stripWrong;
    for (int i = 0; i < stripIds.size(); ++i) {
        auto* button = assetsLayers
            ? assetsLayers->findChild<QToolButton*>(stripObjectNames.at(i))
            : nullptr;
        const QIcon expected =
            pictura::icon(QStringLiteral("layers.") + stripIds.at(i));
        if (button && sameIcon(button->icon(), expected)
            && (stripStateful.contains(stripIds.at(i)) || button->isEnabled())) {
            ++stripOk;
        } else if (stripWrong.isEmpty()) {
            stripWrong = stripIds.at(i);
        }
    }
    const bool stripPass = stripOk == stripIds.size();

    QWidget* assetsHistory = frame.findChild<QWidget*>(QStringLiteral("historyPanel"));
    auto* assetsSnapshot =
        assetsHistory ? assetsHistory->findChild<QPushButton*>(QStringLiteral("snapshotButton"))
                   : nullptr;
    const bool historyOk =
        assetsSnapshot
        && sameIcon(assetsSnapshot->icon(), pictura::icon(QStringLiteral("history.snapshot")));

    workflow::begin("panels_rail");
    workflow::detail("panels rail=%d strip=%d history=%d", railOk ? 1 : 0,
                 stripPass ? 1 : 0,
                 historyOk ? 1 : 0);
    if (!railOk) {
        return workflow::fail("rail icon missing=%s", railMissing.toLocal8Bit().constData());
    }
    if (!stripPass) {
        return workflow::fail("strip button wrong=%s", stripWrong.toLocal8Bit().constData());
    }
    if (!historyOk) {
        return workflow::fail("snapshot icon wrong");
    }
    // M39: the layers panel's tree projection, multi-selection batches,
    // solo visibility, Tab rename, Panel Options, badges, menus, tooltips,
    // and the seven-button strip. A deterministic fixture is built through
    // the bridge; the panel is read through its M39 test hooks.
    workflow::begin("tree_order");
    auto* anatomyPanel = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    const bool anatomyCreated = frame.newDocument(QStringLiteral("PanelAnatomy"), 16, 16,
                                              QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    pictura::PictureView* anatomyView = frame.activeView();
    if (!anatomyCreated || !anatomyView || !anatomyPanel) {
        return workflow::fail("document/panel");
    }
    anatomyDocIndex = frame.activeDocumentIndex();

    // Fixture: a Background, a group "1" with two pixel children and a
    // nested group "1/2", and a masked adjustment layer "2" on top.
    anatomyView->background_from_layer(QStringLiteral("0"));
    const QString anatomyGroup = anatomyView->add_group_in(QString());
    const QString childA = anatomyView->add_layer_in(anatomyGroup);
    const QString childB = anatomyView->add_layer_in(anatomyGroup);
    const QString anatomyNested = anatomyView->add_group_in(anatomyGroup);
    const QString nestedChild = anatomyView->add_layer_in(anatomyNested);
    // No layer target: the adjustment lands on top; anchored creation is tested elsewhere.
    pictura::clear_layer_target(*anatomyView);
    anatomyView->add_adjustment(QStringLiteral("invert"));
    anatomyPanel->setView(anatomyView);
    anatomyPanel->refresh();

    auto rowOf = [anatomyView](const QString& path) {
        for (int i = 0; i < pictura::layers_api::rowCount(*anatomyView); ++i) {
            if (pictura::layers_api::rowAt(*anatomyView, i).path == path) {
                return i;
            }
        }
        return -1;
    };

    // 8.1 m39_tree (102-103): the depth-first, topmost-first projection,
    // the tree-aware add-inside-group paths, and a nested rename by path.
    const QStringList treePaths = {
        QStringLiteral("2"), QStringLiteral("1"), QStringLiteral("1/2"),
        QStringLiteral("1/2/0"), QStringLiteral("1/1"), QStringLiteral("1/0"),
        QStringLiteral("0")};
    const int treeDepths[] = {0, 0, 1, 2, 1, 1, 0};
    const QStringList treeKinds = {
        QStringLiteral("adjustment"), QStringLiteral("group"), QStringLiteral("group"),
        QStringLiteral("pixel"), QStringLiteral("pixel"), QStringLiteral("pixel"),
        QStringLiteral("background")};
    bool orderOk = pictura::layers_api::rowCount(*anatomyView) == treePaths.size();
    for (int i = 0; orderOk && i < treePaths.size(); ++i) {
        orderOk = pictura::layers_api::rowAt(*anatomyView, i).path == treePaths.at(i)
                     && pictura::layers_api::rowAt(*anatomyView, i).depth == treeDepths[i]
                     && pictura::layers_api::rowAt(*anatomyView, i).kind == treeKinds.at(i);
    }
    const bool anatomyAddOk =
        childA == QStringLiteral("1/0") && childB == QStringLiteral("1/1")
        && anatomyNested == QStringLiteral("1/2")
        && nestedChild == QStringLiteral("1/2/0")
        && pictura::layers_api::rowAt(*anatomyView, rowOf(nestedChild)).depth == 2
        && pictura::layers_api::rowAt(*anatomyView, rowOf(QStringLiteral("1"))).expandable
        && pictura::layers_api::rowAt(*anatomyView, rowOf(anatomyNested)).expandable;
    const int renameBase = anatomyView->history_count();
    const bool treeRenameOk =
        anatomyView->set_layer_name_path(QStringLiteral("1/1"), QStringLiteral("Nested"))
        && pictura::layers_api::rowAt(*anatomyView, rowOf(QStringLiteral("1/1"))).name
               == QStringLiteral("Nested")
        && anatomyView->history_count() == renameBase + 1
        && !anatomyView->set_layer_name_path(QStringLiteral("1/9"), QStringLiteral("Bogus"))
        && anatomyView->history_count() == renameBase + 1;
    workflow::detail("tree order=%d add=%d rename=%d", orderOk ? 1 : 0, anatomyAddOk ? 1 : 0, treeRenameOk ? 1 : 0);
    if (!orderOk) {
        return workflow::fail("projection order");
    }
    if (!anatomyAddOk || !treeRenameOk) {
        return workflow::fail("tree add/nested rename");
    }

    // 8.2 m39_multi (104-105): a batch is one undo step, the Background and
    // a group are skipped per node, and multi group/ungroup is one step.
    const QString anatomyBg = QStringLiteral("0");
    const QString pixA = QStringLiteral("1/1");
    const QString pixB = QStringLiteral("1/0");
    const int blendBase = anatomyView->history_count();
    const int blendChanged =
        anatomyView->set_layers_blend(QStringList{pixA, pixB}, QStringLiteral("mul "));
    const bool batchOk =
        blendChanged == 2 && anatomyView->history_count() == blendBase + 1
        && pictura::layers_api::rowAt(*anatomyView, rowOf(pixA)).blend == QStringLiteral("mul ")
        && pictura::layers_api::rowAt(*anatomyView, rowOf(pixB)).blend == QStringLiteral("mul ");
    const bool batchUndoOk =
        anatomyView->undo()
        && pictura::layers_api::rowAt(*anatomyView, rowOf(pixA)).blend == QStringLiteral("norm")
        && pictura::layers_api::rowAt(*anatomyView, rowOf(pixB)).blend == QStringLiteral("norm")
        && anatomyView->redo()
        && pictura::layers_api::rowAt(*anatomyView, rowOf(pixA)).blend == QStringLiteral("mul ");

    const int skipBase = anatomyView->history_count();
    const int bgChanged =
        anatomyView->set_layers_blend(QStringList{anatomyBg, pixA}, QStringLiteral("scrn"));
    const int fillBase = anatomyView->history_count();
    const int groupFill = anatomyView->set_layers_fill(QStringList{anatomyGroup, pixB}, 128);
    const bool skipOk =
        bgChanged == 1 && fillBase == skipBase + 1
        && pictura::layers_api::rowAt(*anatomyView, rowOf(anatomyBg)).blend == QStringLiteral("norm")
        && pictura::layers_api::rowAt(*anatomyView, rowOf(pixA)).blend == QStringLiteral("scrn")
        && groupFill == 1 && anatomyView->history_count() == fillBase + 1
        && pictura::layers_api::rowAt(*anatomyView, rowOf(anatomyGroup)).fill == 255
        && pictura::layers_api::rowAt(*anatomyView, rowOf(pixB)).fill == 128;

    const int groupBase = anatomyView->history_count();
    const QString anatomyWrapped = anatomyView->group_layers(QStringList{pixA, pixB});
    const bool groupStepOk =
        !anatomyWrapped.isEmpty() && anatomyView->history_count() == groupBase + 1;
    const int ungroupBase = anatomyView->history_count();
    const int anatomyUngrouped = anatomyView->ungroup_layers(QStringList{anatomyWrapped});
    const bool anatomyUngroupOk =
        anatomyUngrouped == 1 && anatomyView->history_count() == ungroupBase + 1;

    workflow::begin("multi_batch");
    workflow::detail("multi batch=%d skip=%d group=%d undo=%d", batchOk ? 1 : 0, skipOk ? 1 : 0,
                 (groupStepOk && anatomyUngroupOk) ? 1 : 0, batchUndoOk ? 1 : 0);
    if (!batchOk || !skipOk || !batchUndoOk) {
        return workflow::fail("multi-selection batch");
    }
    if (!groupStepOk || !anatomyUngroupOk) {
        return workflow::fail("multi group/ungroup");
    }

    // 8.3 m39_solo (106): Alt-solo hides every other row, a second Alt
    // restores the exact prior per-row visibility, and undo restores.
    pictura::history_api::setHistoryOptions(*anatomyView, false, true, false);
    anatomyView->set_layers_visible(QStringList{QStringLiteral("1/1")}, false);
    anatomyPanel->refresh();
    QStringList priorHidden;
    for (int i = 0; i < pictura::layers_api::rowCount(*anatomyView); ++i) {
        if (!pictura::layers_api::rowAt(*anatomyView, i).visible) {
            priorHidden.push_back(pictura::layers_api::rowAt(*anatomyView, i).path);
        }
    }
    const QString soloPath = QStringLiteral("1/0");
    layersTest(*anatomyPanel).toggleSoloForTest(soloPath);
    anatomyPanel->refresh();
    bool soloOk = true;
    for (int i = 0; i < pictura::layers_api::rowCount(*anatomyView); ++i) {
        const QString path = pictura::layers_api::rowAt(*anatomyView, i).path;
        const bool expected = path == soloPath || path == anatomyGroup;
        soloOk = soloOk && pictura::layers_api::rowAt(*anatomyView, i).visible == expected;
    }
    const bool soloUndo = anatomyView->undo();
    anatomyPanel->refresh();
    bool soloUndoOk = soloUndo;
    for (int i = 0; soloUndoOk && i < pictura::layers_api::rowCount(*anatomyView); ++i) {
        soloUndoOk = pictura::layers_api::rowAt(*anatomyView, i).visible
            == !priorHidden.contains(pictura::layers_api::rowAt(*anatomyView, i).path);
    }
    const bool soloRedo = anatomyView->redo();
    anatomyPanel->refresh();
    layersTest(*anatomyPanel).toggleSoloForTest(anatomyGroup);
    anatomyPanel->refresh();
    bool soloRestoreOk = soloRedo;
    for (int i = 0; soloRestoreOk && i < pictura::layers_api::rowCount(*anatomyView); ++i) {
        soloRestoreOk = pictura::layers_api::rowAt(*anatomyView, i).visible
            == !priorHidden.contains(pictura::layers_api::rowAt(*anatomyView, i).path);
    }
    workflow::begin("solo_solo");
    workflow::detail("solo solo=%d restore=%d undo=%d", soloOk ? 1 : 0, soloRestoreOk ? 1 : 0, soloUndoOk ? 1 : 0);
    if (!soloOk || !soloRestoreOk || !soloUndoOk) {
        return workflow::fail("solo visibility");
    }

    // 8.4 m39_rename (107): Tab commits and moves down, Shift+Tab up, and
    // the ends do not wrap. The key is delivered to the delegate's own
    // event filter (its role on the inline editor); headless focus routing
    // makes QApplication::sendEvent to the editor unreliable, so the
    // delegate is invoked directly and the view still performs the move.
    QCoreApplication::processEvents();
    anatomyPanel->refresh();
    QCoreApplication::processEvents();
    auto anatomyEdit = [anatomyPanel](const QString& path, const QString& text, int key) {
        QLineEdit* editor = layersTest(*anatomyPanel).openRenameEditorForTest(path);
        QObject* delegate = layersTest(*anatomyPanel).itemDelegateForTest();
        if (!editor || !delegate) {
            return false;
        }
        editor->setText(text);
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
        delegate->eventFilter(editor, &event);
        QCoreApplication::processEvents();
        anatomyPanel->refresh();
        return true;
    };
    const QString firstRow = QStringLiteral("2");
    const QString lastRow = QStringLiteral("0");
    // A row whose neighbour is a top-level row, open groups or not.
    const QString middleRow = QStringLiteral("1");
    const bool downSent = anatomyEdit(firstRow, QStringLiteral("TopAdj"), Qt::Key_Tab);
    const bool downMoved =
        downSent
        && pictura::layers_api::rowAt(*anatomyView, rowOf(firstRow)).name == QStringLiteral("TopAdj")
        && anatomyPanel->currentPath() == QStringLiteral("1");
    // The commit is exactly one undoable step: one undo restores the prior
    // name and one redo reapplies it.
    const bool downUndoOk =
        anatomyView->undo()
        && pictura::layers_api::rowAt(*anatomyView, rowOf(firstRow)).name == QStringLiteral("Invert")
        && anatomyView->redo()
        && pictura::layers_api::rowAt(*anatomyView, rowOf(firstRow)).name == QStringLiteral("TopAdj");
    const bool downOk = downMoved && downUndoOk;
    const bool upOk =
        anatomyEdit(middleRow, QStringLiteral("Bottom"), Qt::Key_Backtab)
        && pictura::layers_api::rowAt(*anatomyView, rowOf(middleRow)).name == QStringLiteral("Bottom")
        && anatomyPanel->currentPath() == firstRow;
    const bool noWrapFirst =
        anatomyEdit(firstRow, QStringLiteral("First"), Qt::Key_Backtab)
        && pictura::layers_api::rowAt(*anatomyView, rowOf(firstRow)).name == QStringLiteral("First")
        && anatomyPanel->currentPath() == firstRow;
    const bool noWrapLast =
        anatomyEdit(lastRow, QStringLiteral("Last"), Qt::Key_Tab)
        && pictura::layers_api::rowAt(*anatomyView, rowOf(lastRow)).name == QStringLiteral("Last")
        && anatomyPanel->currentPath() == lastRow;
    const bool nowrapOk = noWrapFirst && noWrapLast;
    workflow::begin("rename_down");
    workflow::detail("rename down=%d up=%d nowrap=%d", downOk ? 1 : 0, upOk ? 1 : 0, nowrapOk ? 1 : 0);
    if (!downOk || !upOk || !nowrapOk) {
        return workflow::fail("Tab rename");
    }

    // 8.5 m39_options (108): the defaults are Medium / Entire Document /
    // on, and a session save/load round-trip preserves a changed triple.
    const pictura::SessionState anatomyFresh = pictura::loadSession();
    const bool defaultsOk =
        anatomyFresh.layersThumbSize == 2 && anatomyFresh.layersThumbContents == 0
        && anatomyFresh.layersExpandNewEffects
        && layersTest(*anatomyPanel).thumbSizeIndexForTest() == 2
        && layersTest(*anatomyPanel).thumbContentsForTest() == 0
        && layersTest(*anatomyPanel).expandNewEffectsForTest();
    layersTest(*anatomyPanel).setOptionsForTest(3, 1, false);
    const pictura::SessionState anatomySaved = pictura::loadSession();
    auto* anatomyReloaded = new pictura::LayersPanel();
    const bool roundtripOk =
        anatomySaved.layersThumbSize == 3 && anatomySaved.layersThumbContents == 1
        && !anatomySaved.layersExpandNewEffects
        && layersTest(*anatomyReloaded).thumbSizeIndexForTest() == 3
        && layersTest(*anatomyReloaded).thumbContentsForTest() == 1
        && !layersTest(*anatomyReloaded).expandNewEffectsForTest();
    delete anatomyReloaded;
    workflow::begin("options_defaults");
    workflow::detail("options defaults=%d roundtrip=%d", defaultsOk ? 1 : 0, roundtripOk ? 1 : 0);
    if (!defaultsOk || !roundtripOk) {
        return workflow::fail("panel options");
    }

    // 8.6 m39_badges (109): the mask and adjustment badge data reaches the
    // model. No bridge op creates a clipped layer, so `clip` verifies the
    // clip role is plumbed consistently (and the group expand indicator).
    const bool badgeMask =
        pictura::layers_api::rowAt(*anatomyView, rowOf(QStringLiteral("2"))).hasMask
        && layersTest(*anatomyPanel).rowHasMaskForTest(QStringLiteral("2"));
    const bool badgeFx =
        pictura::layers_api::rowAt(*anatomyView, rowOf(QStringLiteral("2"))).hasAdjustment
        && layersTest(*anatomyPanel).rowHasAdjustmentForTest(QStringLiteral("2"));
    bool badgeClip = layersTest(*anatomyPanel).rowExpandableForTest(QStringLiteral("1"))
                        && layersTest(*anatomyPanel).rowExpandableForTest(QStringLiteral("1/2"));
    for (int i = 0; i < pictura::layers_api::rowCount(*anatomyView); ++i) {
        const QString path = pictura::layers_api::rowAt(*anatomyView, i).path;
        badgeClip = badgeClip
                       && layersTest(*anatomyPanel).rowClippingForTest(path)
                              == pictura::layers_api::rowAt(*anatomyView, i).clipping
                       && !layersTest(*anatomyPanel).rowClipBaseForTest(path);
    }
    workflow::begin("badges_mask");
    workflow::detail("badges mask=%d fx=%d clip=%d", badgeMask ? 1 : 0, badgeFx ? 1 : 0, badgeClip ? 1 : 0);
    if (!badgeMask || !badgeFx || !badgeClip) {
        return workflow::fail("row badges");
    }

    // m39_tooltip (111): every row's tooltip is "<name> (<kind>)".
    const QString groupTip = layersTest(*anatomyPanel).rowToolTipForTest(QStringLiteral("1"));
    const QString pixelTip = layersTest(*anatomyPanel).rowToolTipForTest(QStringLiteral("1/1"));
    const QString adjTip = layersTest(*anatomyPanel).rowToolTipForTest(QStringLiteral("2"));
    const bool tipOk =
        groupTip
            == QStringLiteral("%1 (group)")
                   .arg(pictura::layers_api::rowAt(*anatomyView, rowOf(QStringLiteral("1"))).name)
        && pixelTip
               == QStringLiteral("%1 (pixel)")
                      .arg(pictura::layers_api::rowAt(*anatomyView, rowOf(QStringLiteral("1/1"))).name)
        && adjTip
               == QStringLiteral("%1 (adjustment)")
                      .arg(pictura::layers_api::rowAt(*anatomyView, rowOf(QStringLiteral("2"))).name);
    workflow::begin("tooltip_ok");
    workflow::detail("tooltip ok=%d", tipOk ? 1 : 0);
    if (!tipOk) {
        return workflow::fail("row tooltip");
    }

    // m39_strip (112): exactly the seven CS6 strip buttons, no Move text
    // buttons (reordering lives in the menus).
    const QStringList stripNames = {
        QStringLiteral("layersStripLink"), QStringLiteral("layersStripFx"),
        QStringLiteral("layersStripMask"), QStringLiteral("layersStripFillAdjustment"),
        QStringLiteral("layersStripGroup"), QStringLiteral("layersStripNewLayer"),
        QStringLiteral("layersStripDelete")};
    QWidget* anatomyDock = frame.findChild<QWidget*>(QStringLiteral("layersPanel"));
    int stripFound = 0;
    for (const QString& name : stripNames) {
        if (anatomyDock && anatomyDock->findChild<QToolButton*>(name)) {
            ++stripFound;
        }
    }
    bool noMoveButtons = true;
    if (anatomyDock) {
        const QList<QAbstractButton*> anatomyButtons =
            anatomyDock->findChildren<QAbstractButton*>();
        for (QAbstractButton* button : anatomyButtons) {
            if (button->text().contains(QStringLiteral("Move"))) {
                noMoveButtons = false;
            }
        }
    }
    const bool anatomyStripOk =
        stripFound == stripNames.size() && noMoveButtons;
    workflow::begin("strip_seven");
    workflow::detail("strip seven=%d", anatomyStripOk ? 1 : 0);
    if (!anatomyStripOk) {
        return workflow::fail("action strip");
    }
    // M40: the tools panel — one/two columns, the flyout indicator, opening,
    // and keys, Shift-key cycling, the standalone dock, and session v4.
    // Exit codes 113–119.
    toolsPanelToolbox = frame.findChild<pictura::Toolbox*>(QStringLiteral("toolsPanel"));
    const QList<QToolButton*> toolsPanelSlots =
        toolsPanelToolbox ? toolsPanelToolbox->slotButtons() : QList<QToolButton*>();

    // m40_columns (113/114): default one column; two columns reflow the 21
    // slots row-major and widen the dock; toggling back restores one column;
    // the colour control and the Screen Mode button stay below the slots in
    // both layouts.
    QCoreApplication::processEvents();
    auto pinnedBelow = [this, &toolsPanelSlots]() {
        if (!toolsPanelToolbox || toolsPanelSlots.isEmpty()) {
            return false;
        }
        int slotBottom = 0;
        for (QToolButton* button : toolsPanelSlots) {
            slotBottom = qMax(
                slotBottom, button->mapTo(toolsPanelToolbox, QPoint(0, button->height())).y());
        }
        auto* fgbg = toolsPanelToolbox->findChild<pictura::ForegroundBackgroundWidget*>();
        auto* screenMode =
            toolsPanelToolbox->findChild<QToolButton*>(QStringLiteral("screenModeButton"));
        return fgbg != nullptr && screenMode != nullptr
               && fgbg->mapTo(toolsPanelToolbox, QPoint(0, 0)).y() > slotBottom
               && screenMode->mapTo(toolsPanelToolbox, QPoint(0, 0)).y() > slotBottom;
    };
    const bool toolsPanelDefault =
        toolsPanelToolbox != nullptr && toolsPanelToolbox->columns() == 1 && toolsPanelSlots.size() == 21;
    const int toolsPanelMin1 = toolsPanelToolbox ? toolsPanelToolbox->minimumWidth() : 0;
    const int toolsPanelWidth1 = toolsPanelToolbox ? toolsPanelToolbox->width() : 0;
    const bool pinned1 = pinnedBelow();
    if (toolsPanelToolbox) {
        toolsPanelToolbox->setColumns(2);
    }
    QCoreApplication::processEvents();
    const int toolsPanelMin2 = toolsPanelToolbox ? toolsPanelToolbox->minimumWidth() : 0;
    const int toolsPanelWidth2 = toolsPanelToolbox ? toolsPanelToolbox->width() : 0;
    bool rowMajor = toolsPanelSlots.size() == 21;
    for (int i = 0; i + 2 < toolsPanelSlots.size() && rowMajor; ++i) {
        const QPoint a = toolsPanelSlots.at(i)->mapTo(toolsPanelToolbox, QPoint(0, 0));
        const QPoint b = toolsPanelSlots.at(i + 2)->mapTo(toolsPanelToolbox, QPoint(0, 0));
        if (a.x() != b.x() || a.y() >= b.y()) {
            rowMajor = false;
        }
    }
    for (int i = 0; i + 1 < toolsPanelSlots.size() && rowMajor; i += 2) {
        const QPoint a = toolsPanelSlots.at(i)->mapTo(toolsPanelToolbox, QPoint(0, 0));
        const QPoint b = toolsPanelSlots.at(i + 1)->mapTo(toolsPanelToolbox, QPoint(0, 0));
        if (a.y() != b.y() || a.x() >= b.x()) {
            rowMajor = false;
        }
    }
    const bool pinned2 = pinnedBelow();
    if (toolsPanelToolbox) {
        toolsPanelToolbox->setColumns(1);
    }
    QCoreApplication::processEvents();
    const bool toolsPanelRestored = toolsPanelToolbox != nullptr && toolsPanelToolbox->columns() == 1;
    const bool toolsPanelWidened = toolsPanelMin2 > toolsPanelMin1 && toolsPanelWidth2 >= toolsPanelWidth1;
    const bool columnsOk = toolsPanelDefault && toolsPanelRestored && rowMajor && toolsPanelWidened;
    const bool pinnedOk = pinned1 && pinned2;
    workflow::begin("columns_default");
    workflow::detail("columns default=%d two=%d pinned=%d", toolsPanelDefault ? 1 : 0,
                 (toolsPanelRestored && rowMajor && toolsPanelWidened) ? 1 : 0,
                 pinnedOk ? 1 : 0);
    if (!columnsOk) {
        return workflow::fail("column layout");
    }
    if (!pinnedOk) {
        return workflow::fail("pinned controls");
    }

    // m40_flyout (115): a multi-member group shows the triangle and opens a
    // menu of its members beside the button (right, flipped left); a
    // single-member group shows no triangle.
    const bool triMulti = toolsPanelToolbox && toolsPanelToolbox->hasFlyoutTriangleForTest(2);
    const bool singleTri = toolsPanelToolbox && toolsPanelToolbox->hasFlyoutTriangleForTest(1);
    const bool triSingle = toolsPanelToolbox && !singleTri;
    bool menuActions = false;
    if (toolsPanelToolbox) {
        const QList<QAction*> actions = toolsPanelToolbox->slotMenuActionsForTest(2);
        QList<pictura::ToolId> members;
        for (pictura::ToolId id : pictura::allToolIds()) {
            if (pictura::toolInfo(id).group == 2) {
                members << id;
            }
        }
        menuActions = actions.size() == members.size() && !members.isEmpty();
        for (int i = 0; menuActions && i < members.size(); ++i) {
            const pictura::ToolInfo& info = pictura::toolInfo(members.at(i));
            if (actions.at(i)->text() != QString::fromLatin1(info.label)
                || actions.at(i)->isEnabled() != info.implemented) {
                menuActions = false;
            }
        }
    }
    bool toolsPanelBeside = false;
    if (toolsPanelToolbox) {
        toolsPanelToolbox->openSlotFlyoutForTest(2);
        QCoreApplication::processEvents();
        QMenu* menu = toolsPanelToolbox->slotMenuForTest(2);
        QToolButton* button = toolsPanelSlots.value(1);
        if (menu && button && menu->isVisible()) {
            const QPoint btnTopLeft = button->mapToGlobal(QPoint(0, 0));
            const int btnRight = btnTopLeft.x() + button->width();
            // Beside the button, never over it: right edge or flipped left.
            toolsPanelBeside = menu->pos().x() >= btnRight || menu->pos().x() + menu->width() <= btnTopLeft.x();
        }
        if (menu) {
            menu->close();
            QCoreApplication::processEvents();
        }
    }
    const bool flyoutOk = triMulti && triSingle && menuActions && toolsPanelBeside;
    workflow::begin("flyout_tri");
    workflow::detail("flyout tri=%d/%d menu=%d beside=%d", triMulti ? 1 : 0,
                 singleTri ? 1 : 0,
                 menuActions ? 1 : 0,
                 toolsPanelBeside ? 1 : 0);
    if (!flyoutOk) {
        return workflow::fail("flyout");
    }

    // m40_keys (116): every flyout action carries the group's letter, visible
    // in the context menu; a disabled member stays disabled, keeps its tooltip
    // and still shows the key.
    bool keysShown = toolsPanelToolbox != nullptr;
    bool keysDisabled = false;
    if (toolsPanelToolbox) {
        // The K group (the 3D object tools, out of scope) stays disabled.
        const QList<QAction*> actions = toolsPanelToolbox->slotMenuActionsForTest(19);
        for (QAction* action : actions) {
            const bool keyShown =
                action->shortcut() == QKeySequence(QStringLiteral("K"))
                && action->isShortcutVisibleInContextMenu();
            if (!keyShown) {
                keysShown = false;
            }
            if (!action->isEnabled()) {
                const bool disabledOk =
                    action->shortcut() == QKeySequence(QStringLiteral("K"))
                    && action->toolTip().contains(QStringLiteral("not implemented yet"));
                keysDisabled = keysDisabled || disabledOk;
                if (!disabledOk) {
                    keysShown = false;
                }
            }
        }
    }
    const bool keysOk = keysShown && keysDisabled;
    workflow::begin("keys_shown");
    workflow::detail("keys shown=%d disabled=%d", keysShown ? 1 : 0,
                 keysDisabled ? 1 : 0);
    if (!keysOk) {
        return workflow::fail("flyout keys");
    }

    // m40_shift (117): drive the real QShortcut path by synthesizing a key
    // press on the window. Preference on: the plain letter activates the
    // slot's current member and Shift+letter cycles the implemented members;
    // an all-unimplemented group is a no-op; preference off: the plain letter
    // cycles.
    frame.activateWindow();
    QCoreApplication::processEvents();
    auto sendKey = [this](int key, Qt::KeyboardModifiers mods, const QString& text) {
        QKeyEvent event(QEvent::KeyPress, key, mods, text);
        QApplication::sendEvent(&frame, &event);
    };
    frame.setActiveTool(pictura::ToolId::Move);
    QCoreApplication::processEvents();
    sendKey(Qt::Key_B, Qt::NoModifier, QStringLiteral("b"));
    const bool toolsPanelPlain = frame.activeTool() == pictura::ToolId::Brush;
    sendKey(Qt::Key_B, Qt::ShiftModifier, QStringLiteral("B"));
    const bool toolsPanelShift = frame.activeTool() == pictura::ToolId::Pencil;
    sendKey(Qt::Key_B, Qt::ShiftModifier, QStringLiteral("B"));
    const bool bReplace = frame.activeTool() == pictura::ToolId::ColorReplacement;
    sendKey(Qt::Key_B, Qt::ShiftModifier, QStringLiteral("B"));
    const bool bMixer = bReplace && frame.activeTool() == pictura::ToolId::MixerBrush;
    sendKey(Qt::Key_B, Qt::ShiftModifier, QStringLiteral("B"));
    const bool toolsPanelWrap = bMixer && frame.activeTool() == pictura::ToolId::Brush;
    sendKey(Qt::Key_J, Qt::NoModifier, QStringLiteral("j"));
    const bool jPlain = frame.activeTool() == pictura::ToolId::SpotHealingBrush;
    sendKey(Qt::Key_J, Qt::ShiftModifier, QStringLiteral("J"));
    const bool jHealing = frame.activeTool() == pictura::ToolId::HealingBrush;
    sendKey(Qt::Key_J, Qt::ShiftModifier, QStringLiteral("J"));
    const bool jPatch = jHealing && frame.activeTool() == pictura::ToolId::Patch;
    sendKey(Qt::Key_J, Qt::ShiftModifier, QStringLiteral("J"));
    const bool jMove = jPatch && frame.activeTool() == pictura::ToolId::ContentAwareMove;
    sendKey(Qt::Key_J, Qt::ShiftModifier, QStringLiteral("J"));
    const bool jShift = jMove && frame.activeTool() == pictura::ToolId::RedEye;
    sendKey(Qt::Key_J, Qt::ShiftModifier, QStringLiteral("J"));
    const bool jWrap = frame.activeTool() == pictura::ToolId::SpotHealingBrush;
    sendKey(Qt::Key_S, Qt::NoModifier, QStringLiteral("s"));
    const bool sPlain = frame.activeTool() == pictura::ToolId::CloneStamp;
    sendKey(Qt::Key_S, Qt::ShiftModifier, QStringLiteral("S"));
    const bool sPattern = sPlain && frame.activeTool() == pictura::ToolId::PatternStamp;
    sendKey(Qt::Key_S, Qt::ShiftModifier, QStringLiteral("S"));
    const bool sWrap = sPattern && frame.activeTool() == pictura::ToolId::CloneStamp;
    // Shift+Y reaches the Art History Brush, E the Eraser; K (unimplemented) is a no-op.
    sendKey(Qt::Key_Y, Qt::NoModifier, QStringLiteral("y"));
    const bool yPlain = frame.activeTool() == pictura::ToolId::HistoryBrush;
    sendKey(Qt::Key_Y, Qt::ShiftModifier, QStringLiteral("Y"));
    const bool yArt = yPlain && frame.activeTool() == pictura::ToolId::ArtHistoryBrush;
    sendKey(Qt::Key_E, Qt::NoModifier, QStringLiteral("e"));
    const bool yShift = yArt && frame.activeTool() == pictura::ToolId::Eraser;
    sendKey(Qt::Key_K, Qt::NoModifier, QStringLiteral("k"));
    const bool noImpl = frame.activeTool() == pictura::ToolId::Eraser;
    if (toolsPanelToolbox) {
        toolsPanelToolbox->setShiftKeyForToolSwitch(false);
    }
    sendKey(Qt::Key_B, Qt::NoModifier, QStringLiteral("b"));
    const bool toolsPanelOff = frame.activeTool() == pictura::ToolId::Pencil;
    if (toolsPanelToolbox) {
        toolsPanelToolbox->setShiftKeyForToolSwitch(true);
    }
    const bool shiftOk = toolsPanelPlain && toolsPanelShift && toolsPanelWrap && jPlain
        && jShift && jWrap && sWrap && yShift && noImpl && toolsPanelOff;
    workflow::begin("shift_plain");
    workflow::detail("shift plain=%d shift=%d j=%d/%d/%d s=%d y=%d noimpl=%d off=%d",
            toolsPanelPlain ? 1 : 0, (toolsPanelShift && toolsPanelWrap) ? 1 : 0,
            jPlain ? 1 : 0, jShift ? 1 : 0, jWrap ? 1 : 0, sWrap ? 1 : 0, yShift ? 1 : 0,
            noImpl ? 1 : 0, toolsPanelOff ? 1 : 0);
    if (!shiftOk) {
        return workflow::fail("shift cycling");
    }

    // m40_atomic (118): the Tools panel is a tabless, atomic column, so a
    // widget panel dragged over it resolves no in-column target and never
    // joins it. The tools column is a normal splitter pane (never a dock).
    pictura::PanelColumn* toolsAtomicColumn = frame.toolsColumn();
    pictura::PanelColumn* toolsAtomicPrimary = frame.columnForPanel(QStringLiteral("layersPanel"));
    bool toolsAtomicNoTab = false;
    bool toolsAtomicReject = false;
    if (toolsAtomicColumn && toolsAtomicPrimary) {
        toolsAtomicNoTab = toolsAtomicColumn->isToolsColumn()
                           && toolsAtomicColumn->groups().isEmpty();
        const QPoint over(toolsAtomicColumn->mapToGlobal(toolsAtomicColumn->rect().center()));
        const bool began = toolsAtomicPrimary->beginTabDragForTest(QStringLiteral("layersPanel"));
        toolsAtomicPrimary->dragToForTest(over);
        toolsAtomicReject = began && !toolsAtomicColumn->dropIndicatorVisibleForTest();
        toolsAtomicPrimary->cancelDragForTest();
        QCoreApplication::processEvents();
    }
    const bool dockOk = toolsAtomicNoTab && toolsAtomicReject;
    workflow::begin("dock_areas");
    workflow::detail("dock tabless=%d atomic=%d", toolsAtomicNoTab ? 1 : 0,
                 toolsAtomicReject ? 1 : 0);
    if (!dockOk) {
        return workflow::fail("atomic tools column");
    }

    pictura::SessionState toolsPanelState = pictura::loadSession();
    toolsPanelState.toolsColumns = 2;
    auto toolsPrefs = pictura::loadPreferences();
    toolsPrefs.useShiftKeyForToolSwitch = false;
    const bool toolsPanelSaved = pictura::saveSession(toolsPanelState)
        && pictura::savePreferences(pictura::loadPreferences(), toolsPrefs);
    const pictura::SessionState toolsPanelReloaded = pictura::loadSession();
    const bool toolsPanelRoundtrip = toolsPanelSaved && toolsPanelReloaded.toolsColumns == 2
                              && !pictura::loadPreferences().useShiftKeyForToolSwitch;
    if (QFile legacy(pictura::sessionFilePath()); legacy.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        legacy.write("{\"schemaVersion\":3,\"brightnessLevel\":2}");
    }
    const bool toolsPanelDefaults = pictura::loadSession().toolsColumns == 1
                                    && pictura::defaultPreferences().useShiftKeyForToolSwitch;
    workflow::begin("session_roundtrip");
    workflow::detail("session roundtrip=%d defaults=%d", toolsPanelRoundtrip ? 1 : 0,
                 toolsPanelDefaults ? 1 : 0);
    if (!toolsPanelRoundtrip || !toolsPanelDefaults) {
        return workflow::fail("session v4");
    }
    return 0;
}
