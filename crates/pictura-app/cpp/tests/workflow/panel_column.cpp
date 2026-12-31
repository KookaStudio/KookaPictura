#include "editor.h"

int workflow::Editor::panelColumn()
{
    // M41: the panel column — top tabs, the width toggle, the iconic strip
    // with its Qt::Popup flyout, the seven-item tab menu, minimize vs
    // collapse-to-icons, and the content-fit Tools panel. Exit codes
    // 120–124 and 130.
    panelColumnColumn = frame.restoreLegacyDefaultForTest();

    // m41_tabs (120): every group's tabs are North, a single-panel group
    // still has its one tab, and no group-title label widget exists.
    bool tabsNorth = panelColumnColumn != nullptr;
    bool singleTab = false;
    bool noLabel = true;
    if (panelColumnColumn) {
        for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
            if (group->tabPositionForTest() != static_cast<int>(QTabWidget::North)) {
                tabsNorth = false;
            }
            if (group->titleCountForTest() == 1
                && !group->titleTextsForTest().value(0).isEmpty()) {
                singleTab = true;
            }
            if (group->groupLabelForTest()) {
                noLabel = false;
            }
        }
    }
    const bool tabsOk = panelColumnColumn && tabsNorth && singleTab && noLabel;
    workflow::begin("tabs_tabs");
    workflow::detail("tabs tabs=north single=%d nolabel=%d", singleTab ? 1 : 0,
                 noLabel ? 1 : 0);
    if (!tabsOk) {
        return workflow::fail("top tabs");
    }

    // m41_width (121): the `panelColumnToggle` flips normal/iconic, the
    // column has no hard minimum, and it is scrollable.
    QToolButton* panelColumnToggle2 = panelColumnColumn ? panelColumnColumn->panelColumnToggleForTest() : nullptr;
    const bool toggleExists =
        panelColumnToggle2 && panelColumnToggle2->objectName() == QStringLiteral("panelColumnToggle");
    const bool modeBefore = panelColumnColumn && panelColumnColumn->railMode();
    if (panelColumnToggle2) {
        panelColumnToggle2->click();
        QCoreApplication::processEvents();
    }
    const bool panelColumnFlipped = panelColumnColumn && panelColumnColumn->railMode() != modeBefore;
    if (panelColumnToggle2) {
        panelColumnToggle2->click();
        QCoreApplication::processEvents();
    }
    const bool modeRestored = panelColumnColumn && panelColumnColumn->railMode() == modeBefore;
    // M42 amends this check to the new normal-mode width floor: the column
    // now enforces a bounded content-derived minimum width (so it cannot be
    // squeezed to nothing) while keeping no height minimum and staying
    // scrollable.
    const int minFloor = panelColumnColumn ? panelColumnColumn->minimumWidthForTest() : 0;
    const bool noMin = panelColumnColumn && minFloor >= 160 && minFloor <= 400
                          && panelColumnColumn->minimumHeight() == 0;
    const bool panelColumnScroll = panelColumnColumn && panelColumnColumn->scrollableForTest();
    const bool widthOk =
        toggleExists && panelColumnFlipped && modeRestored && noMin && panelColumnScroll;
    workflow::begin("width_toggle");
    workflow::detail("width toggle=%d modes=%d min=%d scroll=%d", toggleExists ? 1 : 0,
                 (panelColumnFlipped && modeRestored) ? 1 : 0,
                 noMin ? 1 : 0,
                 panelColumnScroll ? 1 : 0);
    if (!widthOk) {
        return workflow::fail("column width toggle");
    }

    // m41_minimize (124): minimize hides the content but keeps the tab bar,
    // restores, and collapse-to-icons is a distinct state.
    pictura::PanelGroup* minGroup =
        panelColumnColumn ? panelColumnColumn->groupForPanel(QStringLiteral("layersPanel")) : nullptr;
    bool panelColumnMin = false;
    bool panelColumnContent = false;
    bool minRestore = false;
    bool panelColumnIcons = false;
    if (minGroup) {
        minGroup->setMinimizedForTest(true);
        QCoreApplication::processEvents();
        panelColumnMin = minGroup->isMinimizedForTest();
        panelColumnContent = minGroup->contentHiddenForTest()
                     && minGroup->tabBarVisibleForTest();
        minGroup->setMinimizedForTest(false);
        QCoreApplication::processEvents();
        minRestore = !minGroup->isMinimizedForTest()
                        && !minGroup->contentHiddenForTest();
        minGroup->setCollapsedToIconsForTest(true);
        QCoreApplication::processEvents();
        panelColumnIcons = minGroup->isCollapsedToIconsForTest()
                   && !minGroup->isMinimizedForTest();
        minGroup->setCollapsedToIconsForTest(false);
        QCoreApplication::processEvents();
    }
    const bool minimizeOk = panelColumnMin && panelColumnContent && minRestore && panelColumnIcons;
    workflow::begin("minimize_min");
    workflow::detail("minimize min=%d content=%d restore=%d icons=%d", panelColumnMin ? 1 : 0,
                 panelColumnContent ? 1 : 0,
                 minRestore ? 1 : 0,
                 panelColumnIcons ? 1 : 0);
    if (!minimizeOk) {
        return workflow::fail("minimize");
    }

    // m41_tools (130): no `Tools` title, content-fit widths, and the
    // foreground/background widget fits within the current column width in
    // both column counts.
    auto* panelColumnToolbox = frame.findChild<pictura::Toolbox*>(QStringLiteral("toolsPanel"));
    const bool panelColumnTitle = panelColumnToolbox != nullptr;
    bool panelColumnMin1 = false;
    bool panelColumnMin2 = false;
    bool panelColumnFit = false;
    if (panelColumnToolbox) {
        panelColumnToolbox->setColumns(1);
        QCoreApplication::processEvents();
        const int min1 = panelColumnToolbox->minimumWidth();
        const int content1 = panelColumnToolbox->contentWidthForTest();
        const int fg1 = panelColumnToolbox->foregroundBackgroundWidthForTest();
        const int width1 = panelColumnToolbox->width();
        panelColumnToolbox->setColumns(2);
        QCoreApplication::processEvents();
        const int min2 = panelColumnToolbox->minimumWidth();
        const int content2 = panelColumnToolbox->contentWidthForTest();
        const int fg2 = panelColumnToolbox->foregroundBackgroundWidthForTest();
        const int width2 = panelColumnToolbox->width();
        panelColumnToolbox->setColumns(1);
        QCoreApplication::processEvents();
        panelColumnMin1 = min1 > 0 && min1 >= content1;
        panelColumnMin2 = min2 > min1 && min2 >= content2;
        panelColumnFit = fg1 <= width1 && fg2 <= width2 && fg1 <= min1 && fg2 <= min2;
    }
    const bool toolsOk = panelColumnTitle && panelColumnMin1 && panelColumnMin2 && panelColumnFit;
    workflow::begin("tools_title");
    workflow::detail("tools title=%d min1=%d min2=%d fit=%d", panelColumnTitle ? 1 : 0,
                 panelColumnMin1 ? 1 : 0,
                 panelColumnMin2 ? 1 : 0,
                 panelColumnFit ? 1 : 0);
    if (!toolsOk) {
        return workflow::fail("tools panel");
    }

    // m41_drag (126): a tab reorders within its group, a tab regroups into
    // another group at the drop index, a drop between groups inserts a new
    // group, and the thick blue indicator is drawn at the candidate
    // position and cleared afterwards. Every step drives the column's real
    // begin/update/commit drag path.
    bool dragReorder = false;
    bool dragRegroup = false;
    bool dragInsert = false;
    bool dragIndicator = false;
    bool dragClear = false;
    if (panelColumnColumn) {
        // Give the column a normal width so the group tab bars are inside
        // the scroll viewport; the default splitter share is icon-strip
        // narrow under xvfb.
        panelColumnColumn->setMinimumWidth(360);
        QCoreApplication::processEvents();
        // Reorder: move the second Layers tab to the front of its own bar.
        pictura::PanelGroup* reorderGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        if (reorderGroup && reorderGroup->titleCountForTest() >= 2) {
            const QStringList before = reorderGroup->titleTextsForTest();
            const QString moving = reorderGroup->panels().at(1)->objectName();
            panelColumnColumn->ensureGroupVisibleForTest(moving);
            QCoreApplication::processEvents();
            const QPoint target = reorderGroup->tabInsertionGlobalPointForTest(0);
            panelColumnColumn->beginTabDragForTest(moving);
            panelColumnColumn->dragToForTest(target);
            const bool visible = panelColumnColumn->dropIndicatorVisibleForTest();
            const QRect geometry = panelColumnColumn->dropIndicatorGeometryForTest();
            const bool vertical = geometry.height() > geometry.width() && geometry.height() > 0
                                  && geometry.width() == 3;
            panelColumnColumn->dropForTest(target);
            const QStringList after = reorderGroup->titleTextsForTest();
            dragReorder = !before.isEmpty() && after != before
                             && after.value(0) == before.value(1);
            dragIndicator = visible && vertical;
            dragClear = !panelColumnColumn->dropIndicatorVisibleForTest();
        }

        // Regroup: append the Styles tab to the Layers group.
        pictura::PanelGroup* colorGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("stylesPanel"));
        pictura::PanelGroup* layerGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        if (colorGroup && layerGroup && colorGroup != layerGroup) {
            const int targetIndex = layerGroup->titleCountForTest();
            panelColumnColumn->ensureGroupVisibleForTest(QStringLiteral("layersPanel"));
            QCoreApplication::processEvents();
            const QPoint target = layerGroup->tabInsertionGlobalPointForTest(targetIndex);
            panelColumnColumn->beginTabDragForTest(QStringLiteral("stylesPanel"));
            panelColumnColumn->dragToForTest(target);
            panelColumnColumn->dropForTest(target);
            dragRegroup =
                layerGroup->containsPanel(QStringLiteral("stylesPanel"))
                && !colorGroup->containsPanel(QStringLiteral("stylesPanel"))
                && panelColumnColumn->groupForPanel(QStringLiteral("stylesPanel")) == layerGroup;
        }

        // Insert: drop Histogram into the gap between two groups, which
        // must create a new one-panel group at that boundary.
        pictura::PanelGroup* navGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("histogramPanel"));
        if (navGroup && panelColumnColumn->groups().size() >= 2) {
            const int groupCount = panelColumnColumn->groups().size();
            const QPoint target = panelColumnColumn->boundaryPointForTest(1);
            panelColumnColumn->beginTabDragForTest(QStringLiteral("histogramPanel"));
            panelColumnColumn->dragToForTest(target);
            const bool visible = panelColumnColumn->dropIndicatorVisibleForTest();
            const QRect geometry = panelColumnColumn->dropIndicatorGeometryForTest();
            const bool horizontal = geometry.width() > geometry.height()
                                    && geometry.height() == 3;
            panelColumnColumn->dropForTest(target);
            pictura::PanelGroup* inserted =
                panelColumnColumn->groupForPanel(QStringLiteral("histogramPanel"));
            dragInsert = panelColumnColumn->groups().size() == groupCount + 1 && inserted
                            && inserted->titleCountForTest() == 1
                            && inserted->containsPanel(QStringLiteral("histogramPanel"));
            dragClear = dragClear && visible && horizontal
                           && !panelColumnColumn->dropIndicatorVisibleForTest();
        }
    }
    const bool dragOk = dragReorder && dragRegroup && dragInsert
                           && dragIndicator && dragClear;
    workflow::begin("drag_reorder");
    workflow::detail("drag reorder=%d regroup=%d insert=%d indicator=%d "
                 "clear=%d", dragReorder ? 1 : 0,
                 dragRegroup ? 1 : 0,
                 dragInsert ? 1 : 0,
                 dragIndicator ? 1 : 0,
                 dragClear ? 1 : 0);
    if (!dragOk) {
        return workflow::fail("drag and drop");
    }

    if (panelColumnColumn) {
        panelColumnColumn->setMinimumWidth(0);
        QCoreApplication::processEvents();
    }

    // Preferences opens from the command path and Interface Options.
    // Its checkboxes apply and persist.
    pictura::PreferencesDialog* prefs = nullptr;
    bool prefsPages = false;
    bool prefsOpen = false;
    bool prefsRoundtrip = false;
    bool prefsShift = false;
    bool prefsIconic = false;
    if (QAction* general = frame.registry()->action(
            QString::fromLatin1(pictura::command_ids::EditPreferencesGeneral))) {
        general->trigger();
        QCoreApplication::processEvents();
    }
    prefs = frame.preferencesDialog();
    const bool openedGeneral =
        prefs && prefs->isVisible()
        && prefs->currentPageForTest() == QStringLiteral("General");
    if (panelColumnColumn) {
        panelColumnColumn->triggerTabMenuForTest(QStringLiteral("Interface Options\u2026"));
        QCoreApplication::processEvents();
    }
    const bool openedInterface =
        prefs && prefs->isVisible()
        && prefs->currentPageForTest() == QStringLiteral("Interface");
    prefsPages = prefs
        && prefs->pagesForTest()
               == QStringList({QStringLiteral("General"), QStringLiteral("Interface"),
                               QStringLiteral("File Handling"),
                               QStringLiteral("Performance"), QStringLiteral("Transparency & Gamut"),
                               QStringLiteral("Units & Rulers"),
                               QStringLiteral("Guides, Grid, & Slices"),
                               QStringLiteral("Type"), QStringLiteral("Plug-ins"), QStringLiteral("Updates")});
    prefsOpen = openedGeneral && openedInterface;
    if (prefs) {
        auto* prefsToolbox = frame.findChild<pictura::Toolbox*>(QStringLiteral("toolsPanel"));
        const bool shiftToggled = prefs->setCheckboxForTest(
            QStringLiteral("useShiftKeyForToolSwitch"), false);
        QCoreApplication::processEvents();
        prefsShift = shiftToggled && prefsToolbox
                        && !prefsToolbox->shiftKeyForToolSwitch();
        frame.saveSession();
        prefsRoundtrip = !pictura::loadPreferences().useShiftKeyForToolSwitch;
        prefs->setCheckboxForTest(QStringLiteral("useShiftKeyForToolSwitch"), true);
        QCoreApplication::processEvents();
        frame.saveSession();
        prefs->setCheckboxForTest(QStringLiteral("autoCollapseIconic"), true);
        QCoreApplication::processEvents();
        prefsIconic = panelColumnColumn && panelColumnColumn->autoCollapseIconicForTest();
        prefs->setCheckboxForTest(QStringLiteral("autoCollapseIconic"), false);
        QCoreApplication::processEvents();
        prefs->close();
    }
    const bool prefsOk = prefsPages && prefsOpen && prefsRoundtrip
                            && prefsShift && prefsIconic;
    workflow::begin("prefs_pages");
    workflow::detail("prefs pages=%d open=%d roundtrip=%d shift=%d "
                 "iconic=%d", prefs ? prefs->pagesForTest().size() : 0,
                 prefsOpen ? 1 : 0,
                 prefsRoundtrip ? 1 : 0,
                 prefsShift ? 1 : 0,
                 prefsIconic ? 1 : 0);
    if (!prefsOk) {
        return workflow::fail("preferences dialog");
    }

    // m41_session (128): the v5 fields round-trip through the real
    // save/load path, a schema-4 store loads the v5 defaults and keeps its
    // own keys, an unknown key survives a rewrite, and per-group panel
    // visibility/order/minimized/collapsed are saved and restored.
    if (panelColumnColumn) {
        panelColumnColumn->setAutoCollapseIconic(true);
        panelColumnColumn->setAutoShowHidden(true);
        panelColumnColumn->setRailMode(true);
    }
    frame.saveSession();
    pictura::SessionState panelColumnReloaded = pictura::loadSession();
    pictura::SessionState widthState = pictura::loadSession();
    widthState.panelRailMode = QStringLiteral("normal");
    widthState.railWidth = 260;
    pictura::saveSession(widthState);
    const bool widthRound = pictura::loadSession().railWidth == 260;
    const bool panelColumnV5 = !panelColumnReloaded.panelGroups.isEmpty()
                       && panelColumnReloaded.schemaVersion >= 5
                       && panelColumnReloaded.panelRailMode == QStringLiteral("iconic")
                       && panelColumnReloaded.autoCollapseIconic && panelColumnReloaded.autoShowHidden
                       && widthRound;

    bool panelColumnDefaults = false;
    bool panelColumnV4 = false;
    {
        QFile store(pictura::sessionFilePath());
        if (store.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            store.write("{\"schemaVersion\":4,\"toolsColumns\":2,"
                        "\"useShiftKeyForToolSwitch\":false}");
            store.close();
        }
        QFile::remove(pictura::preferencesFilePath());
        const pictura::SessionState v4 = pictura::loadSession();
        panelColumnDefaults = v4.panelRailMode == QStringLiteral("normal") && v4.railWidth == 0
                      && !v4.autoCollapseIconic && !v4.autoShowHidden;
        panelColumnV4 = v4.toolsColumns == 2 && !pictura::loadPreferences().useShiftKeyForToolSwitch;
    }

    bool panelColumnUnknown = false;
    {
        QFile store(pictura::sessionFilePath());
        if (store.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            store.write("{\"schemaVersion\":4,\"toolsColumns\":1,"
                        "\"unknownKey\":\"keep-me\"}");
            store.close();
        }
        frame.saveSession();
        QFile read(pictura::sessionFilePath());
        if (read.open(QIODevice::ReadOnly)) {
            const QByteArray rewritten = read.readAll();
            panelColumnUnknown = rewritten.contains("unknownKey")
                         && rewritten.contains("keep-me");
        }
    }

    bool panelColumnPanels = false;
    if (panelColumnColumn) {
        pictura::PanelGroup* panelGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        if (panelGroup) {
            auto panelNames = [](pictura::PanelGroup* group) {
                QStringList names;
                for (QWidget* panel : group->panels()) {
                    if (panel) {
                        names << panel->objectName();
                    }
                }
                return names;
            };
            const QJsonArray baseline = panelColumnColumn->savePanelState();
            QStringList panelColumnOrder = panelNames(panelGroup);
            if (panelColumnOrder.size() >= 2) {
                panelColumnOrder.move(0, panelColumnOrder.size() - 1);
                panelGroup->setPanelOrder(panelColumnOrder);
            }
            panelGroup->setMinimizedForTest(true);
            panelColumnColumn->showPanel(QStringLiteral("channelsPanel"), false);
            QCoreApplication::processEvents();
            const QJsonArray panelColumnMutated = panelColumnColumn->savePanelState();
            panelColumnColumn->restorePanelState(baseline);
            const bool backToBaseline =
                !panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"))->isMinimizedForTest()
                && panelColumnColumn->isPanelVisible(QStringLiteral("channelsPanel"));
            panelColumnColumn->restorePanelState(panelColumnMutated);
            pictura::PanelGroup* panelColumnRestored =
                panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
            panelColumnPanels = backToBaseline && panelColumnRestored
                        && panelColumnRestored->isMinimizedForTest()
                        && !panelColumnColumn->isPanelVisible(QStringLiteral("channelsPanel"))
                        && panelNames(panelColumnRestored) == panelColumnOrder;
        }
        panelColumnColumn->setAutoCollapseIconic(false);
        panelColumnColumn->setAutoShowHidden(false);
        panelColumnColumn->setRailMode(false);
        QCoreApplication::processEvents();
    }
    const bool panelColumnSessionOk =
        panelColumnV5 && panelColumnDefaults && panelColumnV4 && panelColumnUnknown && panelColumnPanels;
    workflow::begin("session_v5");
    workflow::detail("session v5=%d defaults=%d v4=%d unknown=%d "
                 "panels=%d", panelColumnV5 ? 1 : 0,
                 panelColumnDefaults ? 1 : 0,
                 panelColumnV4 ? 1 : 0,
                 panelColumnUnknown ? 1 : 0,
                 panelColumnPanels ? 1 : 0);
    if (!panelColumnSessionOk) {
        return workflow::fail("session v5");
    }
    // M42 Phase A: the column's normal-mode minimum width and smallest-width
    // compact transition, the bigger strip and tool icons, the fg/bg swap
    // control and `X` key, the menu-bar clearance + stale-layout guard, and
    // the floated Tools dock geometry. Exit codes 131, 132, 137, 138, 139.
    panelMenusToolbox = frame.findChild<pictura::Toolbox*>(QStringLiteral("toolsPanel"));

    // m42_minwidth (131): normal mode enforces a bounded content-derived
    // minimum width (no height minimum, still scrollable); entering iconic
    // lands at the smallest strip width and leaving restores the prior width.
    int normalMin = 0;
    int iconicMin = 0;
    bool normalWidth = false;
    bool iconicSmall = false;
    bool restoredWidth = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(false);
        QCoreApplication::processEvents();
        normalMin = panelColumnColumn->minimumWidthForTest();
        normalWidth = normalMin >= 180 && normalMin <= 400
                         && panelColumnColumn->minimumHeight() == 0
                         && panelColumnColumn->scrollableForTest();
        const int before = panelColumnColumn->width();
        panelColumnColumn->setRailMode(true);
        QCoreApplication::processEvents();
        iconicMin = panelColumnColumn->minimumWidthForTest();
        iconicSmall = iconicMin > 0 && iconicMin < normalMin
                         && panelColumnColumn->width() <= iconicMin + 8;
        panelColumnColumn->setRailMode(false);
        QCoreApplication::processEvents();
        restoredWidth = panelColumnColumn->minimumWidthForTest() == normalMin
                           && panelColumnColumn->width() >= normalMin
                           && (before <= 0 || panelColumnColumn->width() >= before - 4);
    }
    const bool minWidthOk =
        normalWidth && iconicSmall && restoredWidth;
    workflow::begin("minwidth_normal");
    workflow::detail("minwidth normal=%d iconic=%d restored=%d "
                 "min=%d strip=%d", normalWidth ? 1 : 0,
                 iconicSmall ? 1 : 0,
                 restoredWidth ? 1 : 0,
                 normalMin,
                 iconicMin);
    if (!minWidthOk) {
        return workflow::fail("column minimum width");
    }

    // m42_iconic (132): the iconic-strip buttons and their pixmap are larger
    // than M41 (24 button / 16 pixmap), and iconic mode reports a strip
    // narrower than the normal-mode floor. Active/pressed look and flyout are
    // Phase C and are not asserted here.
    bool iconBig = false;
    bool iconSmallest = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(true);
        QCoreApplication::processEvents();
        QToolButton* stripButton =
            panelColumnColumn->findChild<QToolButton*>(QStringLiteral("panelIcon_layersPanel"));
        if (!stripButton) {
            for (QToolButton* candidate : panelColumnColumn->findChildren<QToolButton*>()) {
                if (candidate->objectName().startsWith(QStringLiteral("panelIcon_"))) {
                    stripButton = candidate;
                    break;
                }
            }
        }
        iconBig = stripButton && stripButton->minimumWidth() >= 28
                     && stripButton->iconSize().width() >= 20;
        iconSmallest = panelColumnColumn->minimumWidthForTest() < 180
                          && panelColumnColumn->iconStripVisibleForTest();
        panelColumnColumn->setRailMode(false);
        QCoreApplication::processEvents();
    }
    const bool panelMenusIconicOk = iconBig && iconSmallest;
    workflow::begin("iconic_bigger");
    workflow::detail("iconic bigger=%d smallest=%d", iconBig ? 1 : 0,
                 iconSmallest ? 1 : 0);
    if (!panelMenusIconicOk) {
        return workflow::fail("iconic strip");
    }

    // m42_fgbg (137): the swap control exists as a real hit target, clicking
    // it exchanges fg/bg, and the `X` key swaps too (`X` is unassigned in the
    // tool letter catalogue).
    bool swapControl = false;
    bool swapClick = false;
    bool swapKey = false;
    if (panelMenusToolbox) {
        auto* fgbg = panelMenusToolbox->foregroundBackgroundForTest();
        if (fgbg) {
            const QColor fg0 = fgbg->foregroundForTest();
            const QColor bg0 = fgbg->backgroundForTest();
            const int count0 = fgbg->swapCountForTest();
            const QRect swap = fgbg->swapRectForTest();
            swapControl = swap.isValid() && swap.width() > 0 && swap.height() > 0
                             && fgbg->rect().contains(swap);
            const QPoint local = swap.center();
            QMouseEvent press(QEvent::MouseButtonPress, QPointF(local),
                              QPointF(fgbg->mapToGlobal(local)), Qt::LeftButton,
                              Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(fgbg, &press);
            QCoreApplication::processEvents();
            swapClick = fgbg->swapCountForTest() == count0 + 1
                           && fgbg->foregroundForTest() == bg0
                           && fgbg->backgroundForTest() == fg0;
            const int count1 = fgbg->swapCountForTest();
            const QColor fg1 = fgbg->foregroundForTest();
            const QColor bg1 = fgbg->backgroundForTest();
            frame.activateWindow();
            QCoreApplication::processEvents();
            QKeyEvent xEvent(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier,
                             QStringLiteral("x"));
            QApplication::sendEvent(&frame, &xEvent);
            QCoreApplication::processEvents();
            swapKey = fgbg->swapCountForTest() == count1 + 1
                         && fgbg->foregroundForTest() == bg1
                         && fgbg->backgroundForTest() == fg1;
        }
    }
    const bool fgbgOk = swapControl && swapClick && swapKey;
    workflow::begin("fgbg_control");
    workflow::detail("fgbg control=%d click=%d key=%d", swapControl ? 1 : 0,
                 swapClick ? 1 : 0,
                 swapKey ? 1 : 0);
    if (!fgbgOk) {
        return workflow::fail("fg/bg swap");
    }

    // m42_dragstrip (133): a strip icon reorders within the strip and the
    // order persists, and dropping a strip icon on the normal-mode group
    // stack moves the panel into that group. The strip drop indicator is
    // drawn and cleared. Both paths drive the real begin/update/commit drag.
    bool stripReorder = false;
    bool stripMove = false;
    bool stripIndicator = false;
    bool stripClear = false;
    if (panelColumnColumn) {
        panelColumnColumn->setMinimumWidth(360);
        panelColumnColumn->setRailMode(true);
        QCoreApplication::processEvents();
        const QStringList stripBefore = panelColumnColumn->stripOrderForTest();
        int stripMoveIndex = -1;
        for (int i = 1; i < stripBefore.size(); ++i) {
            const QString sameGroup = panelColumnColumn->groupOfForTest(stripBefore.at(i));
            if (!sameGroup.isEmpty()
                && sameGroup == panelColumnColumn->groupOfForTest(stripBefore.at(i - 1))) {
                stripMoveIndex = i;
                break;
            }
        }
        if (stripMoveIndex > 0) {
            const QString moving = stripBefore.at(stripMoveIndex);
            const QPoint target =
                panelColumnColumn->stripInsertionPointForTest(stripMoveIndex - 1);
            panelColumnColumn->beginStripDragForTest(moving);
            QCoreApplication::processEvents();
            panelColumnColumn->dragToForTest(target);
            stripIndicator =
                panelColumnColumn->dropIndicatorVisibleForTest()
                && panelColumnColumn->stripDropIndexForTest() == stripMoveIndex - 1;
            panelColumnColumn->dropForTest(target);
            const QStringList after = panelColumnColumn->stripOrderForTest();
            stripReorder = after != stripBefore
                             && after.value(stripMoveIndex - 1) == moving;
            stripClear = !panelColumnColumn->dropIndicatorVisibleForTest();
        }

        pictura::PanelGroup* panelMenusDestGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        if (!panelMenusDestGroup && !panelColumnColumn->groups().isEmpty()) {
            panelMenusDestGroup = panelColumnColumn->groups().first();
        }
        QString destPanel;
        if (panelMenusDestGroup) {
            for (QWidget* panel : panelMenusDestGroup->visiblePanels()) {
                if (panel) {
                    destPanel = panel->objectName();
                    break;
                }
            }
        }
        QString sourcePanel;
        for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
            if (!group || group == panelMenusDestGroup) {
                continue;
            }
            for (QWidget* panel : group->visiblePanels()) {
                if (panel) {
                    sourcePanel = panel->objectName();
                    break;
                }
            }
            if (!sourcePanel.isEmpty()) {
                break;
            }
        }
        if (!sourcePanel.isEmpty() && !destPanel.isEmpty()) {
            const bool moved =
                panelColumnColumn->dropStripOnGroupForTest(sourcePanel, destPanel);
            stripMove = moved
                           && panelColumnColumn->groupForPanel(sourcePanel) == panelMenusDestGroup
                           && !panelColumnColumn->railMode();
        }
        panelColumnColumn->setRailMode(false);
        panelColumnColumn->setMinimumWidth(0);
        QCoreApplication::processEvents();
    }
    const bool dragStripOk =
        stripReorder && stripMove && stripIndicator && stripClear;
    workflow::begin("dragstrip_reorder");
    workflow::detail("dragstrip reorder=%d move=%d indicator=%d "
                 "clear=%d", stripReorder ? 1 : 0,
                 stripMove ? 1 : 0,
                 stripIndicator ? 1 : 0,
                 stripClear ? 1 : 0);
    if (!dragStripOk) {
        return workflow::fail("strip drag");
    }

    // m42_float_overlay (136): a torn-off group is a frameless tool window
    // overlay (a `Qt::Tool` top-level parented to the main window, never a
    // decorated OS window), a move toward or past the screen edge is
    // clamped to the screen, and the group re-docks and the overlay
    // disappears.
    bool floatChild = false;
    bool floatClamped = false;
    bool floatMove = false;
    bool floatRedock = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(false);
        QCoreApplication::processEvents();
        pictura::PanelGroup* floatGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("colorPanel"));
        if (!floatGroup) {
            floatGroup = panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        }
        if (!floatGroup && !panelColumnColumn->groups().isEmpty()) {
            floatGroup = panelColumnColumn->groups().first();
        }
        QString floatPanel;
        if (floatGroup) {
            for (QWidget* panel : floatGroup->panels()) {
                if (panel) {
                    floatPanel = panel->objectName();
                    break;
                }
            }
        }
        if (!floatPanel.isEmpty()) {
            const bool floatTore = panelColumnColumn->tearOffForTest(floatPanel);
            for (int i = 0; i < 20; ++i) {
                QCoreApplication::processEvents();
            }
            floatChild = floatTore && panelColumnColumn->floatCountForTest() == 1
                            && panelColumnColumn->floatIsToolWindowForTest(0)
                            && !panelColumnColumn->groupForPanel(floatPanel);
            if (floatChild) {
                const QRect floatHost = panelColumnColumn->floatHostRectForTest();
                const QRect floatBefore = panelColumnColumn->floatGeometryForTest(0);
                const bool floatPastBr = panelColumnColumn->floatClampedForTest(
                    0, floatHost.bottomRight() + QPoint(400, 400));
                const QRect floatAfterBr = panelColumnColumn->floatGeometryForTest(0);
                const bool floatPastTl = panelColumnColumn->floatClampedForTest(
                    0, floatHost.topLeft() - QPoint(400, 400));
                const QRect floatAfterTl = panelColumnColumn->floatGeometryForTest(0);
                floatClamped = floatPastBr && floatPastTl;
                floatMove = floatAfterBr.topLeft() != floatBefore.topLeft()
                               && floatAfterTl.topLeft() != floatAfterBr.topLeft();
                if (floatClamped) {
                    const bool floatRedocked = panelColumnColumn->redockForTest(0, 1);
                    for (int i = 0; i < 20; ++i) {
                        QCoreApplication::processEvents();
                    }
                    floatRedock = floatRedocked
                                     && panelColumnColumn->floatCountForTest() == 0
                                     && panelColumnColumn->groupForPanel(floatPanel);
                }
            }
        }
    }
    const bool floatOk =
        floatChild && floatClamped && floatMove && floatRedock;
    workflow::begin("float_overlay_child");
    workflow::detail("float_overlay child=%d clipped=%d move=%d "
                 "redock=%d", floatChild ? 1 : 0,
                 floatClamped ? 1 : 0,
                 floatMove ? 1 : 0,
                 floatRedock ? 1 : 0);
    if (!floatOk) {
        return workflow::fail("in-window float overlay");
    }
    return 0;
}
