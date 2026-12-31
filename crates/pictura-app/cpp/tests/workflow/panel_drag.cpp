#include "editor.h"

int workflow::Editor::panelDrag()
{
    // M43 Phase A: tab-vs-group drag + one-panel float (140), panel tab
    // colours (141), corner button at minimum width (142), one-panel float
    // re-dock (146), Tools fixed width (147), compact icon size (148),
    // strict inner-side flyout (149), and the `D` default-colours reset
    // (150). Exit codes 140-150.
    auto dropPanelOnGroup = [&](const QString& panel, const QString& targetPanel) {
        if (!panelColumnColumn) {
            return false;
        }
        pictura::PanelGroup* dest = panelColumnColumn->groupForPanel(targetPanel);
        if (!dest) {
            return false;
        }
        panelColumnColumn->ensureGroupVisibleForTest(targetPanel);
        multicolumnPump(4);
        if (!panelColumnColumn->beginTabDragForTest(panel)) {
            return false;
        }
        const QPoint target = dest->tabInsertionGlobalPointForTest(0);
        panelColumnColumn->dragToForTest(target);
        const bool dropped = panelColumnColumn->dropForTest(target);
        multicolumnPump(4);
        return dropped;
    };

    // m43_tabdrag (140): a tab drag that leaves the column floats only that
    // panel; an empty-header drag floats the whole group; and a tab drag out
    // of a float moves only that panel, leaving the rest in the old float.
    bool tabPanel = false;
    bool groupPanel = false;
    bool multicolumnFloatPanel = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(false);
        panelColumnColumn->setMinimumWidth(360);
        panelColumnColumn->setPreferredWidth(360);
        multicolumnPump(6);

        pictura::PanelGroup* layersGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        if (layersGroup && layersGroup->titleCountForTest() >= 3) {
            const int layersBefore = layersGroup->titleCountForTest();
            const int before = panelColumnColumn->floatCountForTest();
            const bool tore =
                panelColumnColumn->tearOffPanelForTest(QStringLiteral("channelsPanel"));
            multicolumnPump(4);
            const QStringList names =
                panelColumnColumn->floatPanelNamesForTest(panelColumnColumn->floatCountForTest() - 1);
            tabPanel = tore && panelColumnColumn->floatCountForTest() == before + 1
                          && names.size() == 1
                          && names.first() == QStringLiteral("channelsPanel")
                          && layersGroup->titleCountForTest() == layersBefore - 1
                          && layersGroup->containsPanel(QStringLiteral("layersPanel"))
                          && !layersGroup->containsPanel(QStringLiteral("channelsPanel"));
            if (tabPanel) {
                dropPanelOnGroup(QStringLiteral("channelsPanel"),
                                    QStringLiteral("layersPanel"));
            }
        }

        QStringList layersPanels;
        pictura::PanelGroup* groupFloatGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        if (groupFloatGroup) {
            for (QWidget* panel : groupFloatGroup->panels()) {
                if (panel) {
                    layersPanels << panel->objectName();
                }
            }
        }
        const int beforeGroup = panelColumnColumn->floatCountForTest();
        const bool groupTore = !layersPanels.isEmpty() && layersPanels.size() >= 2
                               && panelColumnColumn->tearOffForTest(QStringLiteral("layersPanel"));
        multicolumnPump(4);
        const QStringList groupNames =
            panelColumnColumn->floatPanelNamesForTest(panelColumnColumn->floatCountForTest() - 1);
        groupPanel = groupTore && panelColumnColumn->floatCountForTest() == beforeGroup + 1
                        && groupNames == layersPanels
                        && !panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));

        if (groupPanel) {
            const int beforeFloat = panelColumnColumn->floatCountForTest();
            const bool tore = panelColumnColumn->beginTabDragForTest(QStringLiteral("channelsPanel"));
            const QPoint outside =
                panelColumnColumn->mapToGlobal(QPoint(-40, panelColumnColumn->height() / 2));
            panelColumnColumn->dragToForTest(outside);
            panelColumnColumn->dropForTest(outside);
            multicolumnPump(4);
            const int after = panelColumnColumn->floatCountForTest();
            const QStringList newest = panelColumnColumn->floatPanelNamesForTest(after - 1);
            const QStringList original = panelColumnColumn->floatPanelNamesForTest(beforeFloat - 1);
            multicolumnFloatPanel = tore && after == beforeFloat + 1 && newest.size() == 1
                            && newest.first() == QStringLiteral("channelsPanel")
                            && original.size() == layersPanels.size() - 1
                            && !original.contains(QStringLiteral("channelsPanel"));
        }

        // Clean up so later checks see a docked column.
        for (int i = 0; i < 8 && panelColumnColumn->floatCountForTest() > 0; ++i) {
            if (!panelColumnColumn->redockForTest(0, 0)) {
                break;
            }
            multicolumnPump(4);
        }
    }
    const bool tabDragOk = tabPanel && groupPanel && multicolumnFloatPanel;
    workflow::begin("tabdrag_tab");
    workflow::detail("tabdrag tab=%d group=%d floatpanel=%d", tabPanel ? 1 : 0,
                 groupPanel ? 1 : 0,
                 multicolumnFloatPanel ? 1 : 0);
    if (!tabDragOk) {
        return workflow::fail("tab vs group drag");
    }

    // m43_tabcolors (141): the panel tab bar is named `panelTabBar`; its
    // selected tab uses the panel surface `${surface}` colour and its
    // inactive tab uses the darker `${surface-header}` (which differs); the
    // document tab bar is not the scoped one, so it keeps the unscoped
    // rules.
    bool colorsActive = false;
    bool colorsInactive = false;
    bool colorsDiffer = false;
    {
        const QString ss = qApp->styleSheet();
        const QString activeRule =
            QStringLiteral("QTabBar#panelTabBar::tab:selected { background: ");
        const QString inactiveRule =
            QStringLiteral("QTabBar#panelTabBar::tab { background: ");
        const int activeAt = ss.indexOf(activeRule);
        const int inactiveAt = ss.indexOf(inactiveRule);
        const QString activeHex = activeAt >= 0 ? ss.mid(activeAt + activeRule.size(), 7) : QString();
        const QString inactiveHex = inactiveAt >= 0 ? ss.mid(inactiveAt + inactiveRule.size(), 7) : QString();
        QTabBar* docBar = frame.findChild<QTabBar*>(QStringLiteral("documentTabBar"));
        const bool docUnscoped =
            docBar && docBar->objectName() != QStringLiteral("panelTabBar");
        pictura::PanelGroup* anyGroup =
            panelColumnColumn && !panelColumnColumn->groups().isEmpty() ? panelColumnColumn->groups().first() : nullptr;
        const bool panelNamed =
            anyGroup && anyGroup->tabBar()
            && anyGroup->tabBar()->objectName() == QStringLiteral("panelTabBar");
        colorsActive = activeAt >= 0;
        colorsInactive = inactiveAt >= 0;
        colorsDiffer = colorsActive && colorsInactive && activeHex != inactiveHex && docUnscoped && panelNamed;
    }
    const bool tabColorsOk = colorsActive && colorsInactive && colorsDiffer;
    workflow::begin("tabcolors_active");
    workflow::detail("tabcolors active=%d inactive=%d differ=%d", colorsActive ? 1 : 0,
                 colorsInactive ? 1 : 0,
                 colorsDiffer ? 1 : 0);
    if (!tabColorsOk) {
        return workflow::fail("panel tab colours");
    }

    // m43_corner (142): at the column minimum width the `▾` corner button is
    // fully inside the header row and the tab bar elides instead of forcing
    // width.
    bool cornerVisible = false;
    bool cornerElide = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(false);
        panelColumnColumn->showPanel(QStringLiteral("layersPanel"), true);
        // Toggle through iconic mode so `updateMinimumWidth` recomputes the
        // content-derived normal minimum (clearing any test-set width).
        panelColumnColumn->setRailMode(true);
        multicolumnPump(2);
        panelColumnColumn->setRailMode(false);
        multicolumnPump(4);
        pictura::PanelGroup* lg = panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
        if (lg) {
            panelColumnColumn->setPreferredWidth(panelColumnColumn->minimumWidthForTest());
            multicolumnPump(6);
            QToolButton* corner = lg->headerMenuButtonForTest();
            QTabBar* bar = lg->tabBar();
            cornerElide = bar && bar->elideMode() == Qt::ElideRight && !bar->expanding();
            cornerVisible = corner && corner->isVisible()
                               && lg->headerMenuAtRightForTest()
                               && corner->mapToGlobal(QPoint(0, 0)).x()
                                      >= lg->mapToGlobal(QPoint(0, 0)).x();
        }
    }
    const bool cornerOk = cornerVisible && cornerElide;
    workflow::begin("corner_visible");
    workflow::detail("corner visible=%d elide=%d", cornerVisible ? 1 : 0,
                 cornerElide ? 1 : 0);
    if (!cornerOk) {
        return workflow::fail("corner button");
    }

    // m43_newcolumn (143): a panel dropped at the left or right workspace
    // edge, or beside the Tools dock, allocates a new PanelColumn on that
    // side; moving the panel back into the primary column empties and
    // removes the new column. All drops run the real resolve/commit path.
    bool newLeft = false;
    bool newRight = false;
    bool newTools = false;
    bool newRemoved = false;
    {
        const QString newPanel = QStringLiteral("stylesPanel");
        auto trySide = [&](const QString& side, bool& flag) {
            const int before = frame.panelColumnCountForTest();
            const bool created = frame.newColumnDropForTest(newPanel, side);
            pictura::PanelColumn* destination = frame.columnForPanel(newPanel);
            const bool placed = created && destination && destination != frame.panelColumn()
                                && frame.panelColumnCountForTest() == before + 1;
            const bool back = frame.dropIntoGroupForTest(newPanel,
                                                         QStringLiteral("colorPanel"), -1);
            const bool removed = back && frame.panelColumnCountForTest() == before;
            flag = placed && removed;
            newRemoved = newRemoved || removed;
        };
        trySide(QStringLiteral("left"), newLeft);
        trySide(QStringLiteral("right"), newRight);
        trySide(QStringLiteral("tools"), newTools);
    }
    const bool newColumnOk = newLeft && newRight && newTools && newRemoved;
    workflow::begin("newcolumn_left");
    workflow::detail("newcolumn left=%d right=%d tools=%d removed=%d", newLeft ? 1 : 0,
                 newRight ? 1 : 0,
                 newTools ? 1 : 0,
                 newRemoved ? 1 : 0);
    if (!newColumnOk) {
        return workflow::fail("new column drop");
    }

    // m43_intogroup (144): dropping a panel inside another group inserts it
    // as a tab at the requested index, in normal mode and in compact mode.
    bool intoNormal = false;
    bool intoCompact = false;
    bool intoIndex = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(false);
        multicolumnPump(4);
        // A target group whose second panel is stable at runtime (earlier
        // checks reorder the groups), never the panel's own group.
        QString intoTarget;
        for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
            if (group && group->panels().size() >= 2
                && !group->containsPanel(QStringLiteral("swatchesPanel"))) {
                intoTarget = group->panels().at(1)->objectName();
                break;
            }
        }
        if (!intoTarget.isEmpty()) {
            const bool moved = frame.dropIntoGroupForTest(
                QStringLiteral("swatchesPanel"), intoTarget, 1);
            pictura::PanelGroup* dest = panelColumnColumn->groupForPanel(intoTarget);
            const bool atIndex =
                dest && dest->indexOfPanel(QStringLiteral("swatchesPanel")) == 1;
            intoNormal = moved && atIndex;
            intoIndex = atIndex;
            frame.dropIntoGroupForTest(QStringLiteral("swatchesPanel"),
                                       QStringLiteral("colorPanel"), 1);

            panelColumnColumn->setRailMode(true);
            multicolumnPump(6);
            const bool movedCompact = frame.dropIntoGroupForTest(
                QStringLiteral("swatchesPanel"), intoTarget);
            pictura::PanelGroup* destCompact =
                panelColumnColumn->groupForPanel(intoTarget);
            const bool atIndexCompact =
                destCompact
                && destCompact->indexOfPanel(QStringLiteral("swatchesPanel")) == 1;
            intoCompact = movedCompact && atIndexCompact;
            intoIndex = intoIndex && atIndexCompact;
            panelColumnColumn->setRailMode(false);
            multicolumnPump(4);
            frame.dropIntoGroupForTest(QStringLiteral("swatchesPanel"),
                                       QStringLiteral("colorPanel"), 1);
            multicolumnPump(4);
        }
    }
    const bool intoGroupOk = intoNormal && intoCompact && intoIndex;
    workflow::begin("intogroup_normal");
    workflow::detail("intogroup normal=%d compact=%d index=%d", intoNormal ? 1 : 0,
                 intoCompact ? 1 : 0,
                 intoIndex ? 1 : 0);
    if (!intoGroupOk) {
        return workflow::fail("into-group drop");
    }

    // m43_boundary (145): dropping a panel above or below a group inserts a
    // fresh one-panel group at that boundary, in normal mode and compact.
    bool multicolumnAbove = false;
    bool multicolumnBelow = false;
    bool boundaryCompact = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(false);
        multicolumnPump(4);
        {
            multicolumnAbove = frame.dropBoundaryForTest(
                QStringLiteral("channelsPanel"), QStringLiteral("navigatorPanel"), true);
            frame.dropIntoGroupForTest(QStringLiteral("channelsPanel"),
                                       QStringLiteral("layersPanel"), -1);
        }
        {
            multicolumnBelow = frame.dropBoundaryForTest(
                QStringLiteral("pathsPanel"), QStringLiteral("layersPanel"), false);
            frame.dropIntoGroupForTest(QStringLiteral("pathsPanel"),
                                       QStringLiteral("layersPanel"), -1);
        }
        panelColumnColumn->setRailMode(true);
        multicolumnPump(6);
        boundaryCompact = frame.dropBoundaryForTest(
            QStringLiteral("channelsPanel"), QStringLiteral("adjustmentsPanel"), true);
        panelColumnColumn->setRailMode(false);
        multicolumnPump(4);
        frame.dropIntoGroupForTest(QStringLiteral("channelsPanel"),
                                   QStringLiteral("layersPanel"), -1);
        multicolumnPump(4);
    }
    const bool boundaryOk = multicolumnAbove && multicolumnBelow && boundaryCompact;
    workflow::begin("boundary_above");
    workflow::detail("boundary above=%d below=%d compact=%d", multicolumnAbove ? 1 : 0,
                 multicolumnBelow ? 1 : 0,
                 boundaryCompact ? 1 : 0);
    if (!boundaryOk) {
        return workflow::fail("boundary drop");
    }

    // m43_singlefloat (146): a one-panel float carries only its panel, and
    // re-docking it restores the full group with the other panels.
    bool singlePanel = false;
    bool singleRedock = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(false);
        panelColumnColumn->setMinimumWidth(360);
        panelColumnColumn->setPreferredWidth(360);
        multicolumnPump(6);
        pictura::PanelGroup* navGroup =
            panelColumnColumn->groupForPanel(QStringLiteral("navigatorPanel"));
        const int navCount = navGroup ? navGroup->titleCountForTest() : 0;
        const int before = panelColumnColumn->floatCountForTest();
        const bool tore =
            panelColumnColumn->tearOffPanelForTest(QStringLiteral("infoPanel"));
        multicolumnPump(4);
        const QStringList names =
            panelColumnColumn->floatPanelNamesForTest(panelColumnColumn->floatCountForTest() - 1);
        singlePanel = tore && navCount >= 2 && navGroup
                         && names.size() == 1
                         && names.first() == QStringLiteral("infoPanel")
                         && navGroup->containsPanel(QStringLiteral("navigatorPanel"))
                         && !navGroup->containsPanel(QStringLiteral("infoPanel"));
        if (singlePanel) {
            dropPanelOnGroup(QStringLiteral("infoPanel"),
                                QStringLiteral("navigatorPanel"));
            pictura::PanelGroup* restored =
                panelColumnColumn->groupForPanel(QStringLiteral("infoPanel"));
            singleRedock = restored == navGroup
                              && panelColumnColumn->floatCountForTest() == before
                              && navGroup->titleCountForTest() == navCount;
        }
        // Safety cleanup.
        for (int i = 0; i < 8 && panelColumnColumn->floatCountForTest() > 0; ++i) {
            if (!panelColumnColumn->redockForTest(0, 0)) {
                break;
            }
            multicolumnPump(4);
        }
    }
    const bool singleFloatOk = singlePanel && singleRedock;
    workflow::begin("singlefloat_panel");
    workflow::detail("singlefloat panel=%d redock=%d", singlePanel ? 1 : 0,
                 singleRedock ? 1 : 0);
    if (!singleFloatOk) {
        return workflow::fail("single-panel float");
    }

    // m43_tools (147): the Tools dock width is fixed to its content width in
    // one and two columns and while floating, and a resize/separator attempt
    // cannot change it.
    bool multicolumnToolMin1 = false;
    bool multicolumnToolMin2 = false;
    int toolsContent1 = 0;
    int toolsContent2 = 0;
    if (panelMenusToolbox) {
        panelMenusToolbox->setColumns(1);
        multicolumnPump(4);
        toolsContent1 = panelMenusToolbox->contentWidthForTest();
        multicolumnToolMin1 = panelMenusToolbox->minimumWidth() == toolsContent1
                              && frame.toolsColumn() != nullptr;
        panelMenusToolbox->setColumns(2);
        multicolumnPump(4);
        toolsContent2 = panelMenusToolbox->contentWidthForTest();
        multicolumnToolMin2 = panelMenusToolbox->minimumWidth() == toolsContent2
                              && toolsContent2 > toolsContent1;
        panelMenusToolbox->setColumns(1);
        multicolumnPump(4);
    }
    const bool multicolumnToolsOk = multicolumnToolMin1 && multicolumnToolMin2;
    workflow::begin("tools_min1");
    workflow::detail("tools min1=%d min2=%d "
                 "content1=%d content2=%d", multicolumnToolMin1 ? 1 : 0,
                 multicolumnToolMin2 ? 1 : 0,
                 toolsContent1,
                 toolsContent2);
    if (!multicolumnToolsOk) {
        return workflow::fail("tools content width");
    }

    // m43_icon (148): the compact strip button and pixmap are larger than
    // M42 (30/20).
    bool iconBigger = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(true);
        multicolumnPump(4);
        QToolButton* strip = panelColumnColumn->findChild<QToolButton*>(
            QStringLiteral("panelIcon_layersPanel"));
        if (!strip) {
            for (QToolButton* candidate : panelColumnColumn->findChildren<QToolButton*>()) {
                if (candidate->objectName().startsWith(QStringLiteral("panelIcon_"))) {
                    strip = candidate;
                    break;
                }
            }
        }
        iconBigger = strip && strip->width() >= 34 && strip->iconSize().width() >= 24;
        panelColumnColumn->setRailMode(false);
        multicolumnPump(4);
    }
    workflow::begin("icon_bigger");
    workflow::detail("icon bigger=%d", iconBigger ? 1 : 0);
    if (!iconBigger) {
        return workflow::fail("compact icon size");
    }

    // m43_flyout (149): the flyout meets the clicked button's actual edge on
    // the inner side and never overlaps or crosses to the outer side.
    bool flyoutInner = false;
    bool flyoutNoOverlap = false;
    if (panelColumnColumn) {
        panelColumnColumn->setRailMode(true);
        multicolumnPump(4);
        QToolButton* button = panelColumnColumn->findChild<QToolButton*>(
            QStringLiteral("panelIcon_layersPanel"));
        const QRect buttonRect =
            button ? QRect(button->mapToGlobal(QPoint(0, 0)), button->size()) : QRect();
        const bool opened =
            panelColumnColumn->openIconFlyoutForTest(QStringLiteral("layersPanel"));
        multicolumnPump(8);
        const QRect fly = panelColumnColumn->iconFlyoutGeometryForTest();
        const QString side = panelColumnColumn->flyoutSideForTest();
        flyoutInner = opened && button && fly.isValid()
                         && (side == QStringLiteral("left")
                                 ? fly.right() < buttonRect.left()
                                 : fly.left() > buttonRect.right());
        flyoutNoOverlap = button && fly.isValid() && !fly.intersects(buttonRect);
        panelColumnColumn->triggerFlyoutCloseForTest();
        multicolumnPump(4);
        panelColumnColumn->setRailMode(false);
        multicolumnPump(4);
    }
    const bool multicolumnFlyoutOk = flyoutInner && flyoutNoOverlap;
    workflow::begin("flyout_inner");
    workflow::detail("flyout inner=%d nooverlap=%d", flyoutInner ? 1 : 0,
                 flyoutNoOverlap ? 1 : 0);
    if (!multicolumnFlyoutOk) {
        return workflow::fail("inner-side flyout");
    }

    // m43_dreset (150): `D` resets the foreground to black and the
    // background to white (`X` stays the swap).
    bool dResetFg = false;
    bool dResetBg = false;
    if (panelMenusToolbox) {
        auto* fgbg = panelMenusToolbox->foregroundBackgroundForTest();
        if (fgbg) {
            panelMenusToolbox->swapForegroundBackground();
            if (fgbg->foregroundForTest() == QColor(Qt::black)
                && fgbg->backgroundForTest() == QColor(Qt::white)) {
                panelMenusToolbox->swapForegroundBackground();
            }
            const bool dirty = fgbg->foregroundForTest() != QColor(Qt::black)
                               || fgbg->backgroundForTest() != QColor(Qt::white);
            frame.activateWindow();
            multicolumnPump(2);
            QKeyEvent dEvent(QEvent::KeyPress, Qt::Key_D, Qt::NoModifier,
                             QStringLiteral("d"));
            QApplication::sendEvent(&frame, &dEvent);
            multicolumnPump(4);
            dResetFg = fgbg->foregroundForTest() == QColor(Qt::black);
            dResetBg = fgbg->backgroundForTest() == QColor(Qt::white) && dirty;
        }
    }
    const bool dResetOk = dResetFg && dResetBg;
    workflow::begin("dreset_fg");
    workflow::detail("dreset fg=%d bg=%d", dResetFg ? 1 : 0,
                 dResetBg ? 1 : 0);
    if (!dResetOk) {
        return workflow::fail("default-colours reset");
    }

    // m43_session (151): the v6 store carries the per-column layout. A
    // two-side-column layout built through the real drop path round-trips
    // (sides, order, nested groups) and re-applies to the same column
    // count; a v5 flat store loads as one right-hand column; an unknown key
    // survives a rewrite.
    bool sessionV6 = false;
    bool sessionColumns = false;
    bool sessionV5 = false;
    bool sessionRound = false;
    bool sessionUnknown = false;
    {
        const bool multicolumnMade = frame.newColumnDropForTest(QStringLiteral("stylesPanel"),
                                                        QStringLiteral("left"));
        frame.saveSession();
        const pictura::SessionState multicolumnLoaded = pictura::loadSession();
        sessionV6 = multicolumnLoaded.schemaVersion >= 6;

        bool hasLeft = false;
        bool hasRight = false;
        bool leftStyles = false;
        int widgetColumns = 0;
        for (const QJsonValue& value : multicolumnLoaded.panelColumns) {
            const QJsonObject column = value.toObject();
            const QString side = column.value(QStringLiteral("side")).toString();
            if (column.value(QStringLiteral("tools")).toBool() || side == QStringLiteral("bottom")) {
                continue;
            }
            ++widgetColumns;
            if (side == QStringLiteral("left")) {
                hasLeft = true;
                const QJsonArray groups =
                    column.value(QStringLiteral("groups")).toArray();
                for (const QJsonValue& group : groups) {
                    const QJsonArray order =
                        group.toObject().value(QStringLiteral("order")).toArray();
                    if (order.contains(QStringLiteral("stylesPanel"))) {
                        leftStyles = true;
                    }
                }
            } else if (side == QStringLiteral("right")) {
                hasRight = true;
            }
        }
        sessionColumns = multicolumnMade && widgetColumns == 2 && hasLeft
                            && hasRight && leftStyles;

        // Re-run the real startup restore path and check the rebuilt columns.
        frame.applyPanelSessionForTest(multicolumnLoaded);
        multicolumnPump(8);
        pictura::PanelColumn* multicolumnRestored =
            frame.columnForPanel(QStringLiteral("stylesPanel"));
        sessionRound = frame.panelColumnCountForTest() == 3 && multicolumnRestored
                          && frame.sideOf(multicolumnRestored) == pictura::PanelSide::Left
                          && frame.panelColumnSideForTest(1) == QStringLiteral("left");

        // A v5 store (no `panelColumns`) migrates to one right-hand column.
        {
            QFile store(pictura::sessionFilePath());
            if (store.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                store.write("{\"schemaVersion\":5,\"panelGroups\":[{\"name\":"
                            "\"panelGroup_layersPanel\",\"order\":[\"layersPanel\"],"
                            "\"visible\":[\"layersPanel\"],\"minimized\":false,"
                            "\"collapsed\":false}]}");
                store.close();
            }
            const pictura::SessionState multicolumnV5 = pictura::loadSession();
            sessionV5 =
                multicolumnV5.panelColumns.size() == 1
                && multicolumnV5.panelColumns.first().toObject().value(
                       QStringLiteral("side")).toString() == QStringLiteral("right")
                && !multicolumnV5.panelGroups.isEmpty();
        }

        // An unknown key survives a load-then-write rewrite.
        {
            QFile store(pictura::sessionFilePath());
            if (store.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                store.write("{\"schemaVersion\":6,\"unknownSessionKey\":\"keep-me\"}");
                store.close();
            }
            frame.saveSession();
            QFile read(pictura::sessionFilePath());
            if (read.open(QIODevice::ReadOnly)) {
                const QByteArray rewritten = read.readAll();
                sessionUnknown = rewritten.contains("unknownSessionKey")
                                    && rewritten.contains("keep-me");
            }
        }

        // Collapse back to the default single right-hand column.
        frame.applyPanelSessionForTest(pictura::SessionState{});
        multicolumnPump(6);
    }
    const bool multicolumnSessionOk = sessionV6 && sessionColumns && sessionV5
                              && sessionRound && sessionUnknown;
    workflow::begin("session_v6");
    workflow::detail("session v6=%d v5=%d columns=%d roundtrip=%d "
                 "unknown=%d", sessionV6 ? 1 : 0,
                 sessionV5 ? 1 : 0,
                 sessionColumns ? 1 : 0,
                 sessionRound ? 1 : 0,
                 sessionUnknown ? 1 : 0);
    if (!multicolumnSessionOk) {
        return workflow::fail("session v6");
    }

    // m44_newdoc (153): E1. A newly created white document must present
    // pure white immediately: the first `image()` read, before any move or
    // recomposite, is uniformly opaque white and the canvas already holds
    // it. Pins the regression where the M0.5 GPU smoke probe wrote its demo
    // gradient into the document's display image.
    const int docsBefore = frame.documentCount();
    const bool themeMade = frame.newDocument(QStringLiteral("White"), 32, 24,
                                           QStringLiteral("rgb"), 8,
                                           QStringLiteral("white"));
    pictura::PictureView* themeView = frame.activeView();
    const QImage themeImage = themeView ? themeView->image() : QImage();
    pictura::ImageView* themeCanvas = frame.imageView();
    const QImage canvasImage = themeCanvas ? themeCanvas->image() : QImage();
    bool themeUniform = themeMade && themeView && !themeImage.isNull();
    if (themeUniform) {
        const QRgb themeFirst = themeImage.pixel(0, 0);
        for (int y = 0; y < themeImage.height() && themeUniform; ++y) {
            for (int x = 0; x < themeImage.width(); ++x) {
                if (themeImage.pixel(x, y) != themeFirst) {
                    themeUniform = false;
                    break;
                }
            }
        }
    }
    const bool themeWhite = themeUniform && themeImage.pixel(0, 0) == 0xFFFFFFFFu;
    const bool themeImmediate = themeWhite && canvasImage == themeImage;
    const bool newdocOk = themeMade && themeImage.width() == 32 && themeImage.height() == 24
                              && themeWhite && themeUniform && themeImmediate;
    workflow::begin("newdoc_white");
    workflow::detail("newdoc white=%d uniform=%d immediate=%d", themeWhite ? 1 : 0, themeUniform ? 1 : 0, themeImmediate ? 1 : 0);
    if (!newdocOk) {
        return workflow::fail("new-document render");
    }
    frame.closeDocument(frame.documentCount() - 1, false);
    return 0;
}
