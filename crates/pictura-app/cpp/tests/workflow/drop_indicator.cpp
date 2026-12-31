#include "editor.h"

int workflow::Editor::dropIndicator()
{
    // M45 Phase B (170-177): the widget-panel drop indicator is rendered
    // from the resolved DropTarget in the owning column (W1-W3, W6); a
    // dynamic column emptied by any path is removed (W4); minimize collapses
    // the group to its tab bar with a state-derived menu label (W5); a
    // column never clips and shares one minimum-width floor (W7/W8). Every
    // check pumps the event loop bounded and forces layout so geometry is
    // real offscreen.
    {
        auto panelFixPump = [](int n) {
            for (int i = 0; i < n; ++i) {
                QCoreApplication::processEvents();
            }
        };
        // A visible panel in the primary column that is not in `exclude`.
        auto otherPanel = [&](pictura::PanelGroup* exclude,
                                 const QString& alsoExclude) -> QString {
            if (!panelColumnColumn) {
                return QString();
            }
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (!group || group == exclude || !group->isVisible()
                    || group->titleCountForTest() == 0) {
                    continue;
                }
                for (QWidget* panel : group->panels()) {
                    if (panel && panel->objectName() != alsoExclude) {
                        return panel->objectName();
                    }
                }
            }
            return QString();
        };
        auto collapseDynamics = [&]() {
            // Geometry-independent teardown: move every dynamic column's
            // groups (and their panels) back into the primary column, then
            // drop the empty columns. Keeps the tested resolve/commit path
            // untouched without depending on a drop's pixel geometry.
            for (pictura::PanelColumn* column : frame.panelColumns()) {
                if (!column || column == panelColumnColumn) {
                    continue;
                }
                const QList<pictura::PanelGroup*> groups = column->groups();
                for (pictura::PanelGroup* group : groups) {
                    if (!group) {
                        continue;
                    }
                    if (pictura::PanelGroup* taken =
                            column->takeGroup(group->objectName())) {
                        panelColumnColumn->adoptGroup(taken);
                    }
                }
                frame.removeColumnIfEmpty(column);
            }
            panelFixPump(6);
        };

        // 170: the line follows the resolved target's side in the owning
        // (destination) column, never the drag's source column.
        bool sideLeft = false;
        bool sideRight = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
            pictura::PanelColumn* dest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            pictura::PanelGroup* dg = nullptr;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && group->isVisible() && group->titleCountForTest() == 1) {
                    dg = group;
                    break;
                }
            }
            if (dest && dg) {
                const QString seedName = dg->objectName();
                if (pictura::PanelGroup* taken = panelColumnColumn->takeGroup(seedName)) {
                    dest->adoptGroup(taken);
                }
            }
            if (dest) {
                panelColumnColumn->setPreferredWidth(180);
                dest->setPreferredWidth(420);
                panelFixPump(6);
            }
            const QString srcA = otherPanel(dg, QString());
            const QString srcB = otherPanel(dg, srcA);
            if (dest && dest != panelColumnColumn && dg && !srcA.isEmpty() && !srcB.isEmpty()) {
                // Append one panel (right side), then insert the other
                // between the first two tabs (left side); both points are
                // interior to the target bar, so they exercise the
                // cross-column target rather than a column-edge anchor.
                const int endR = dg->titleCountForTest();
                const QPoint rightPoint = dg->tabInsertionGlobalPointForTest(endR);
                panelColumnColumn->beginTabDragForTest(srcA);
                panelColumnColumn->dragToForTest(rightPoint);
                const QRect rg = dest->dropIndicatorGlobalGeometryForTest();
                sideRight = dest->dropIndicatorVisibleForTest()
                               && !panelColumnColumn->dropIndicatorVisibleForTest() && rg.isValid()
                               && qAbs(rg.center().x() - rightPoint.x()) <= 8;
                panelColumnColumn->dropForTest(rightPoint);
                panelFixPump(4);
                sideRight = sideRight && dest->groupForPanel(srcA) == dg
                               && dg->indexOfPanel(srcA) == endR;

                const QPoint leftPoint = dg->tabInsertionGlobalPointForTest(1);
                panelColumnColumn->beginTabDragForTest(srcB);
                panelColumnColumn->dragToForTest(leftPoint);
                const QRect lg = dest->dropIndicatorGlobalGeometryForTest();
                sideLeft = dest->dropIndicatorVisibleForTest()
                              && !panelColumnColumn->dropIndicatorVisibleForTest() && lg.isValid()
                              && qAbs(lg.center().x() - leftPoint.x()) <= 8;
                panelColumnColumn->dropForTest(leftPoint);
                panelFixPump(4);
                sideLeft = sideLeft && dest->groupForPanel(srcB) == dg
                              && dg->indexOfPanel(srcB) == 1;
            }
            collapseDynamics();
        }
        workflow::begin("indicator_side_left");
        workflow::detail("indicator_side left=%d right=%d", sideLeft ? 1 : 0, sideRight ? 1 : 0);
        if (!(sideLeft && sideRight)) {
            return workflow::fail("indicator side");
        }

        // 171: a cross-column IntoGroup drop shows the line in the target
        // column (shown) and lands the panel there (placed).
        bool crossShown = false;
        bool crossPlaced = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
            pictura::PanelColumn* dest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            pictura::PanelGroup* dg = nullptr;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && group->isVisible() && group->titleCountForTest() == 1) {
                    dg = group;
                    break;
                }
            }
            if (dest && dg) {
                const QString seedName = dg->objectName();
                if (pictura::PanelGroup* taken = panelColumnColumn->takeGroup(seedName)) {
                    dest->adoptGroup(taken);
                }
            }
            if (dest) {
                panelColumnColumn->setPreferredWidth(180);
                dest->setPreferredWidth(420);
                panelFixPump(6);
            }
            const QString src = otherPanel(dg, QString());
            if (dest && dest != panelColumnColumn && dg && !src.isEmpty()) {
                const QPoint p = dg->tabInsertionGlobalPointForTest(
                    dg->titleCountForTest());
                panelColumnColumn->beginTabDragForTest(src);
                panelColumnColumn->dragToForTest(p);
                crossShown = dest->dropIndicatorVisibleForTest()
                                && !panelColumnColumn->dropIndicatorVisibleForTest();
                panelColumnColumn->dropForTest(p);
                panelFixPump(4);
                crossPlaced = dest->groupForPanel(src) == dg;
            }
            collapseDynamics();
        }
        workflow::begin("indicator_cross_column_shown");
        workflow::detail("indicator_cross_column shown=%d placed=%d", crossShown ? 1 : 0, crossPlaced ? 1 : 0);
        if (!(crossShown && crossPlaced)) {
            return workflow::fail("cross-column indicator");
        }

        // 172: the rightmost tab insertion draws at that tab's index, not
        // the leftmost edge, and the panel lands last.
        bool panelFixRightmost = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelColumnColumn->setPreferredWidth(420);
            panelFixPump(6);
            pictura::PanelGroup* target =
                panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
            const QString src = otherPanel(target, QString());
            if (target && target->titleCountForTest() >= 1 && !src.isEmpty()) {
                panelColumnColumn->ensureGroupVisibleForTest(QStringLiteral("layersPanel"));
                panelFixPump(4);
                const int end = target->titleCountForTest();
                const QPoint p = target->tabInsertionGlobalPointForTest(end);
                QTabBar* bar = target->tabBar();
                const int firstLeft =
                    bar ? bar->mapToGlobal(QPoint(target->tabInsertionX(0), 0)).x() : 0;
                const int lastLeft = bar ? bar->mapToGlobal(
                                               QPoint(target->tabInsertionX(end - 1), 0))
                                               .x()
                                         : 0;
                panelColumnColumn->beginTabDragForTest(src);
                panelColumnColumn->dragToForTest(p);
                const QRect g = panelColumnColumn->dropIndicatorGlobalGeometryForTest();
                panelFixRightmost = panelColumnColumn->dropIndicatorVisibleForTest() && g.isValid()
                               && qAbs(g.center().x() - p.x()) <= 8
                               && g.center().x() >= lastLeft
                               && g.center().x() > firstLeft;
                panelColumnColumn->dropForTest(p);
                panelFixPump(4);
                panelFixRightmost = panelFixRightmost && target->indexOfPanel(src) == end
                               && panelColumnColumn->groupForPanel(src) == target;
            }
        }
        workflow::begin("indicator_rightmost_tab_rightmost");
        workflow::detail("indicator_rightmost_tab rightmost=%d", panelFixRightmost ? 1 : 0);
        if (!panelFixRightmost) {
            return workflow::fail("rightmost-tab indicator");
        }

        // 173: a dynamic column emptied by a close path and by a move path
        // is removed; a closed panel is rehomed so it can be shown again.
        bool panelFixClosed = false;
        bool panelFixMoved = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
            // closed: a dynamic column whose group is closed is removed;
            // the hidden group is rehomed so the panel can be shown again.
            const int beforeClose = frame.panelColumnCountForTest();
            pictura::PanelColumn* closeDest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            pictura::PanelGroup* closeGroup = nullptr;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && group->isVisible() && group->titleCountForTest() == 1
                    && group->objectName() != QStringLiteral("panelGroup_layersPanel")) {
                    closeGroup = group;
                    break;
                }
            }
            if (closeDest && closeGroup) {
                const QString closeName = closeGroup->objectName();
                if (pictura::PanelGroup* taken = panelColumnColumn->takeGroup(closeName)) {
                    closeDest->adoptGroup(taken);
                }
                const QString closePanel = closeGroup->panels().isEmpty()
                                               ? QString()
                                               : closeGroup->panels().first()->objectName();
                panelFixPump(6);
                closeDest->closeGroup(closeGroup);
                panelFixPump(6);
                panelFixClosed = frame.panelColumnCountForTest() == beforeClose
                            && !closePanel.isEmpty()
                            && panelColumnColumn->groupForPanel(closePanel) != nullptr;
            }
            // moved: a dynamic column whose panel is moved out through the
            // real drag path empties and is removed.
            const int beforeMove = frame.panelColumnCountForTest();
            pictura::PanelColumn* moveDest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            pictura::PanelGroup* moveGroup = nullptr;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && group->isVisible() && group->titleCountForTest() == 1
                    && group->objectName() != QStringLiteral("panelGroup_layersPanel")) {
                    moveGroup = group;
                    break;
                }
            }
            if (moveDest && moveGroup) {
                const QString moveName = moveGroup->objectName();
                if (pictura::PanelGroup* taken = panelColumnColumn->takeGroup(moveName)) {
                    moveDest->adoptGroup(taken);
                }
                const QString movePanel = moveGroup->panels().isEmpty()
                                              ? QString()
                                              : moveGroup->panels().first()->objectName();
                panelColumnColumn->setPreferredWidth(420);
                panelFixPump(6);
                const bool back =
                    frame.dropIntoGroupForTest(movePanel, QStringLiteral("colorPanel"), -1);
                panelFixPump(6);
                panelFixMoved = back && frame.panelColumnCountForTest() == beforeMove;
            }
            collapseDynamics();
        }
        workflow::begin("empty_column_removed_closed");
        workflow::detail("empty_column_removed closed=%d moved=%d", panelFixClosed ? 1 : 0, panelFixMoved ? 1 : 0);
        if (!(panelFixClosed && panelFixMoved)) {
            return workflow::fail("empty column removed");
        }

        // 174: minimize collapses the group to its tab-bar height with the
        // content hidden and the tab menu reading `Expand Panel`.
        bool minHeight = false;
        bool minContent = false;
        bool minLabel = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelColumnColumn->showPanel(QStringLiteral("layersPanel"), true);
            panelColumnColumn->setPreferredWidth(360);
            panelFixPump(8);
            pictura::PanelGroup* g =
                panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
            if (g) {
                g->setMinimizedForTest(false);
                panelFixPump(8);
                const int expanded = g->height();
                const int barH = g->tabBar() ? g->tabBar()->sizeHint().height() : 24;
                g->setMinimizedForTest(true);
                g->updateGeometry();
                panelColumnColumn->updateGeometry();
                panelFixPump(16);
                const int collapsed = g->height();
                minHeight = expanded > barH + 4 && collapsed > 0
                               && collapsed <= barH + 6 && collapsed < expanded
                               && g->maximumHeight() <= barH + 4;
                minContent = g->contentHiddenForTest();
                const QStringList texts = panelColumnColumn->tabMenuActionsForTest(g->objectName());
                minLabel = texts.size() == 7
                              && texts.value(2) == QStringLiteral("Expand Panel");
                g->setMinimizedForTest(false);
                g->updateGeometry();
                panelFixPump(8);
            }
        }
        workflow::begin("minimize_collapse_height");
        workflow::detail("minimize_collapse height=%d content=%d "
                     "label=%d", minHeight ? 1 : 0, minContent ? 1 : 0, minLabel ? 1 : 0);
        if (!(minHeight && minContent && minLabel)) {
            return workflow::fail("minimize collapse");
        }

        // 175: a bottom-boundary insert draws the horizontal line at the
        // last group's bottom edge and lands a new last group.
        bool panelFixBottom = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
            const QString src = otherPanel(nullptr, QString());
            const QPoint p = panelColumnColumn->boundaryPointForTest(1000);
            if (!src.isEmpty() && !p.isNull()) {
                panelColumnColumn->beginTabDragForTest(src);
                panelColumnColumn->dragToForTest(p);
                const QRect g = panelColumnColumn->dropIndicatorGeometryForTest();
                const bool horiz =
                    g.isValid() && g.width() > g.height() && g.height() == 3;
                panelColumnColumn->dropForTest(p);
                panelFixPump(6);
                pictura::PanelGroup* landed = panelColumnColumn->groupForPanel(src);
                panelFixBottom = horiz && g.center().y() > panelColumnColumn->height() / 2 && landed
                            && landed->titleCountForTest() == 1;
            }
        }
        workflow::begin("indicator_bottom_bottom");
        workflow::detail("indicator_bottom bottom=%d", panelFixBottom ? 1 : 0);
        if (!panelFixBottom) {
            return workflow::fail("bottom indicator");
        }

        // 176: the column never clips — the tab text elides, the corner
        // button keeps its width, and the column is wide enough that no
        // horizontal scrollbar is ever needed (policy off).
        bool noClipElide = false;
        bool noClipScroll = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
            bool any = false;
            bool elide = true;
            bool corner = true;
            for (pictura::PanelGroup* g : panelColumnColumn->groups()) {
                if (!g || !g->isVisible()) {
                    continue;
                }
                any = true;
                QTabBar* bar = g->tabBar();
                elide = elide && bar && bar->elideMode() == Qt::ElideRight
                        && !bar->expanding();
                corner = corner && g->headerCornerWidthForTest() > 0;
            }
            noClipElide = any && elide && corner;
            noClipScroll = panelColumnColumn->horizontalScrollPolicyForTest()
                              == static_cast<int>(Qt::ScrollBarAlwaysOff);
        }
        workflow::begin("no_clip_elide");
        workflow::detail("no_clip elide=%d scroll=%d", noClipElide ? 1 : 0, noClipScroll ? 1 : 0);
        if (!(noClipElide && noClipScroll)) {
            return workflow::fail("no clip");
        }

        // 177: every normal-mode widget column shares one minimum-width
        // floor and cannot vanish when resized to it.
        bool floorShared = false;
        bool floorNotGone = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            panelFixPump(2);
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
            pictura::PanelColumn* dest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            pictura::PanelGroup* seed = nullptr;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && group->isVisible() && group->titleCountForTest() == 1) {
                    seed = group;
                    break;
                }
            }
            if (dest && seed) {
                const QString seedName = seed->objectName();
                if (pictura::PanelGroup* taken = panelColumnColumn->takeGroup(seedName)) {
                    dest->adoptGroup(taken);
                }
            }
            if (dest && dest != panelColumnColumn) {
                const int floor = panelColumnColumn->minimumWidthFloorForTest();
                const int minA = panelColumnColumn->minimumWidthForTest();
                const int minB = dest->minimumWidthForTest();
                floorShared = floor > 0 && minA == floor && minB == floor;
                dest->setPreferredWidth(floor);
                panelColumnColumn->setPreferredWidth(floor);
                panelFixPump(8);
                floorNotGone = minA > 0 && !panelColumnColumn->isHidden()
                                  && !dest->isHidden() && panelColumnColumn->width() >= floor;
                collapseDynamics();
            }
        }
        workflow::begin("min_width_floor_shared");
        workflow::detail("min_width_floor shared=%d notgone=%d", floorShared ? 1 : 0, floorNotGone ? 1 : 0);
        if (!(floorShared && floorNotGone)) {
            return workflow::fail("min width floor");
        }
    }
    // M45 Phase C (178-179): the compact popup hosts the whole PanelGroup
    // (all tabs, clicked panel active) and restores it exactly once on close
    // (C1); a whole-group compact drag draws above the drag-handle dots (C2).
    {
        auto panelFixPump = [](int n) {
            for (int i = 0; i < n; ++i) {
                QCoreApplication::processEvents();
            }
        };

        // 178: the popup contains the full group's tabs, the clicked panel
        // is current, it is the very same widget as the docked group (shared
        // style/container), and closing restores it exactly once.
        bool popupTabs = false;
        bool popupActive = false;
        bool popupParity = false;
        bool popupRestore = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            panelFixPump(6);
            // The Layers group carries three tabs (Layers/Channels/Paths),
            // so clicking Channels proves the whole group is hosted.
            const QString clicked = QStringLiteral("channelsPanel");
            pictura::PanelGroup* group = panelColumnColumn->groupForPanel(clicked);
            if (group) {
                group->setCurrentPanel(QStringLiteral("layersPanel"));
                panelFixPump(2);
                const QStringList expectedTitles = group->titles();
                const int expectedCount = group->titleCountForTest();
                const bool opened = panelColumnColumn->openIconFlyoutForTest(clicked);
                panelFixPump(10);
                pictura::PanelGroup* hosted = panelColumnColumn->iconFlyoutGroupForTest();
                popupTabs = opened && hosted == group && group->isVisible()
                               && hosted->titleCountForTest() == expectedCount
                               && hosted->titles() == expectedTitles;
                popupActive = hosted && hosted->currentPanelName() == clicked;
                popupParity = panelColumnColumn->iconFlyoutVisibleForTest()
                                 && panelColumnColumn->popupStyleParityForTest(clicked);
                const bool closed = panelColumnColumn->triggerFlyoutCloseForTest();
                panelFixPump(10);
                int occurrences = 0;
                for (pictura::PanelGroup* cand : panelColumnColumn->groups()) {
                    if (cand == group) {
                        ++occurrences;
                    }
                }
                QWidget* parent = group->parentWidget();
                popupRestore =
                    closed && !panelColumnColumn->iconFlyoutVisibleForTest()
                    && panelColumnColumn->iconFlyoutGroupForTest() == nullptr
                    && occurrences == 1 && parent
                    && parent->objectName() == QStringLiteral("panelColumnSplitter")
                    && group->titleCountForTest() == expectedCount
                    && group->currentPanelName() == clicked
                    && panelColumnColumn->groupForPanel(clicked) == group;
            }
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
        }
        workflow::begin("popup_group_tabs");
        workflow::detail("popup_group tabs=%d active=%d parity=%d "
                     "restore=%d", popupTabs ? 1 : 0, popupActive ? 1 : 0, popupParity ? 1 : 0,
                     popupRestore ? 1 : 0);
        if (!(popupTabs && popupActive && popupParity && popupRestore)) {
            return workflow::fail("popup group");
        }

        // 179: dragging a whole group in compact mode shows the placement
        // line above the group's drag-handle grip (at its insertion
        // boundary), never inside the group below the dots.
        bool compactAbove = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            panelFixPump(8);
            const QStringList order = panelColumnColumn->compactStripGroupOrderForTest();
            const QString first = order.isEmpty() ? QString() : order.first();
            QWidget* grip = first.isEmpty() ? nullptr : panelColumnColumn->dragHandleForTest(first);
            const QPoint boundary = panelColumnColumn->compactStripBoundaryPointForTest(0);
            const bool began =
                !first.isEmpty() && panelColumnColumn->beginGroupGripDragForTest(first);
            panelColumnColumn->dragToForTest(boundary);
            const QRect indicator = panelColumnColumn->dropIndicatorGeometryForTest();
            const QRect indicatorGlobal = panelColumnColumn->dropIndicatorGlobalGeometryForTest();
            const QRect gripGlobal =
                grip ? QRect(grip->mapToGlobal(QPoint(0, 0)), grip->size()) : QRect();
            compactAbove =
                began && grip && boundary != QPoint() && indicator.isValid()
                && indicator.width() > indicator.height()
                && indicatorGlobal.isValid() && gripGlobal.isValid()
                && indicatorGlobal.center().y() <= gripGlobal.top()
                && qAbs(indicatorGlobal.center().y() - boundary.y()) <= 3;
            panelColumnColumn->cancelDragForTest();
            panelFixPump(6);
            panelColumnColumn->setRailMode(false);
            panelFixPump(4);
        }
        workflow::begin("compact_group_line_above");
        workflow::detail("compact_group_line above=%d", compactAbove ? 1 : 0);
        if (!compactAbove) {
            return workflow::fail("compact group line");
        }
    }
    return 0;
}
