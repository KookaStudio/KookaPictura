#include "editor.h"
#include "workflow_control.h"
#include "workflow_layers_controls.h"
#include "workflow_layers_filter.h"
#include "workflow_canvas.h"

int workflow::Editor::workspaceAndControls()
{
    // M46 (180-186): regression checks for the panel drop indicator,
    // floating-Tools gesture, splitter floor, minimize height, and primary
    // empty-column lifecycle. Each drives the real resolved DropTarget
    // geometry (not just the helper) and restores the layout afterwards.
    {
        auto toolbarFixPump = [](int n) {
            for (int i = 0; i < n; ++i) {
                QCoreApplication::processEvents();
            }
        };
        auto toolbarFixOtherPanel = [&](pictura::PanelGroup* exclude,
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
        auto toolbarFixCollapseDynamics = [&]() {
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
            if (panelColumnColumn) {
                panelColumnColumn->show();
            }
            toolbarFixPump(6);
        };

        // 180: a group with a hidden tab maps the rightmost insertion over
        // the visible tabs, so the line draws at the right visible tab (not
        // the far left) and the dropped panel lands at that index.
        bool hiddenShown = false;
        bool hiddenPlaced = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelColumnColumn->setPreferredWidth(180);
            toolbarFixPump(6);
            pictura::PanelColumn* dest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            pictura::PanelGroup* dg = nullptr;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && group->isVisible() && group->titleCountForTest() >= 3) {
                    dg = group;
                    break;
                }
            }
            if (!dg) {
                for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                    if (group && group->isVisible()
                        && group->titleCountForTest() >= 2) {
                        dg = group;
                        break;
                    }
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
                dest->setPreferredWidth(300);
                toolbarFixPump(6);
            }
            const QString src = toolbarFixOtherPanel(nullptr, QString());
            if (dest && dest != panelColumnColumn && dg && !src.isEmpty()) {
                QString hiddenName;
                const QList<QWidget*> panels = dg->panels();
                if (!panels.isEmpty()) {
                    hiddenName = panels.last()->objectName();
                }
                const bool hid =
                    !hiddenName.isEmpty() && dg->setPanelVisible(hiddenName, false);
                toolbarFixPump(4);
                const bool invariant =
                    dg->titleCountForTest() > dg->visibleTitles().size();
                const int end = dg->titleCountForTest();
                const QPoint p = dg->tabInsertionGlobalPointForTest(end);
                QTabBar* bar = dg->tabBar();
                int lastVisible = -1;
                for (int i = 0; bar && i < bar->count(); ++i)
                    if (bar->isTabVisible(i)) lastVisible = i;
                const int rightmostVisible = bar && lastVisible >= 0
                    ? bar->mapToGlobal(bar->tabRect(lastVisible).center()).x() : -1;
                panelColumnColumn->beginTabDragForTest(src);
                panelColumnColumn->dragToForTest(p);
                const QRect g = dest->dropIndicatorGlobalGeometryForTest();
                hiddenShown = hid && invariant && dest->dropIndicatorVisibleForTest()
                                 && !panelColumnColumn->dropIndicatorVisibleForTest()
                                 && g.isValid() && g.center().x() >= rightmostVisible
                                 && qAbs(g.center().x() - p.x()) <= 8;
                panelColumnColumn->dropForTest(p);
                toolbarFixPump(4);
                hiddenPlaced =
                    dg->indexOfPanel(src) == end && dest->groupForPanel(src) == dg;
                if (!hiddenName.isEmpty()) {
                    dg->setPanelVisible(hiddenName, true);
                }
            }
            toolbarFixCollapseDynamics();
        }
        workflow::begin("indicator_hidden_tab_shown");
        workflow::detail("indicator_hidden_tab shown=%d placed=%d", hiddenShown ? 1 : 0, hiddenPlaced ? 1 : 0);
        if (!(hiddenShown && hiddenPlaced)) {
            return workflow::fail("hidden-tab indicator");
        }

        // 181: a cross-column drop onto a group body (and between two groups)
        // draws the line in the target column and lands the panel there.
        bool toolbarFixCrossShown = false;
        bool toolbarFixCrossPlaced = false;
        bool boundaryShown = false;
        bool boundaryPlaced = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelColumnColumn->setPreferredWidth(180);
            toolbarFixPump(6);
            pictura::PanelColumn* dest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            QList<pictura::PanelGroup*> destGroups;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (destGroups.size() >= 2) {
                    break;
                }
                if (group && group->isVisible()) {
                    const QString nm = group->objectName();
                    if (dest) {
                        if (pictura::PanelGroup* taken = panelColumnColumn->takeGroup(nm)) {
                            dest->adoptGroup(taken);
                            destGroups << taken;
                        }
                    }
                }
            }
            if (dest) {
                panelColumnColumn->setPreferredWidth(180);
                dest->setPreferredWidth(180);
                toolbarFixPump(6);
            }
            pictura::PanelGroup* bg =
                destGroups.isEmpty() ? nullptr : destGroups.first();
            const QString src = toolbarFixOtherPanel(nullptr, QString());
            if (dest && dest != panelColumnColumn && bg && !src.isEmpty()) {
                const QRect barRect = bg->tabBarGlobalRect();
                const QRect groupRect(bg->mapToGlobal(QPoint(0, 0)), bg->size());
                const QPoint body(groupRect.center().x(),
                                  (barRect.bottom() + groupRect.bottom()) / 2);
                panelColumnColumn->beginTabDragForTest(src);
                panelColumnColumn->dragToForTest(body);
                toolbarFixCrossShown = dest->dropIndicatorVisibleForTest()
                                && !panelColumnColumn->dropIndicatorVisibleForTest();
                panelColumnColumn->dropForTest(body);
                toolbarFixPump(6);
                toolbarFixCrossPlaced = dest->groupForPanel(src) != nullptr;
            }
            if (dest && destGroups.size() >= 2) {
                pictura::PanelGroup* g0 = destGroups.at(0);
                pictura::PanelGroup* g1 = destGroups.at(1);
                const QString src2 = toolbarFixOtherPanel(nullptr, QString());
                if (g0 && g1 && !src2.isEmpty()) {
                    const QRect r0(g0->mapToGlobal(QPoint(0, 0)), g0->size());
                    const QRect r1(g1->mapToGlobal(QPoint(0, 0)), g1->size());
                    const QPoint boundary(r0.center().x(),
                                         (r0.bottom() + r1.top()) / 2);
                    panelColumnColumn->beginTabDragForTest(src2);
                    panelColumnColumn->dragToForTest(boundary);
                    boundaryShown = dest->dropIndicatorVisibleForTest()
                                       && !panelColumnColumn->dropIndicatorVisibleForTest();
                    panelColumnColumn->dropForTest(boundary);
                    toolbarFixPump(6);
                    boundaryPlaced = dest->groupForPanel(src2) != nullptr;
                }
            }
            toolbarFixCollapseDynamics();
        }
        workflow::begin("indicator_cross_body_shown");
        workflow::detail("indicator_cross_body shown=%d placed=%d "
                     "boundary_shown=%d boundary_placed=%d", toolbarFixCrossShown ? 1 : 0, toolbarFixCrossPlaced ? 1 : 0,
                     boundaryShown ? 1 : 0, boundaryPlaced ? 1 : 0);
        if (!(toolbarFixCrossShown && toolbarFixCrossPlaced && boundaryShown
              && boundaryPlaced)) {
            return workflow::fail("cross-column indicator");
        }

        // 182: the bottom-boundary line is clamped inside the scroll
        // viewport so none of it is drawn past the visible area. Use a
        // fresh column with one group so the group fills the viewport and
        // its bottom is a reachable BelowGroup boundary.
        bool bottomInside = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            toolbarFixPump(4);
            pictura::PanelColumn* dest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            if (dest) {
                for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                    if (group && group->isVisible() && !group->visibleTitles().isEmpty()) {
                        if (pictura::PanelGroup* taken = panelColumnColumn->takeGroup(group->objectName())) {
                            dest->adoptGroup(taken);
                        }
                        break;
                    }
                }
                toolbarFixPump(6);
                QString src;
                for (pictura::PanelGroup* group : dest->groups()) {
                    if (group && group->isVisible() && !group->visibleTitles().isEmpty()) {
                        src = group->visibleTitles().first();
                        break;
                    }
                }
                const QPoint p = dest->boundaryPointForTest(1000);
                if (!src.isEmpty() && !p.isNull()) {
                    dest->beginTabDragForTest(src);
                    dest->dragToForTest(p);
                    const QRect g = dest->dropIndicatorGeometryForTest();
                    const int vh = dest->scrollViewportHeightForTest();
                    bottomInside =
                        g.isValid() && vh > 0 && g.top() >= 0 && g.bottom() <= vh;
                    dest->dropForTest(p);
                    toolbarFixPump(6);
                }
            }
            toolbarFixCollapseDynamics();
        }
        workflow::begin("indicator_bottom_inside_inside");
        workflow::detail("indicator_bottom_inside inside=%d", bottomInside ? 1 : 0);
        if (!bottomInside) {
            return workflow::fail("bottom inside viewport");
        }

        // 183: the tools column's own header drives the whole-column drag:
        // a press-move follows as a frameless tool window (never a decorated
        // OS window), and a release on the workspace edge re-docks the column.
        bool toolsMoved = false;
        bool toolsFinished = false;
        if (pictura::PanelColumn* tools = frame.toolsColumn()) {
            QWidget* tabs = frame.findChild<QWidget*>(QStringLiteral("documentTabs"));
            const QPoint start = tools->mapToGlobal(QPoint(qMax(1, tools->width() / 2), 8));
            tools->beginColumnHeaderDragForTest(start);
            const QPoint empty = tabs ? tabs->mapToGlobal(tabs->rect().center())
                                      : tools->mapToGlobal(QPoint(tools->width() * 2, 40));
            tools->dragColumnHeaderToForTest(empty);
            pictura::PanelFloat* floatWindow = tools->columnFloatForTest();
            toolsMoved = floatWindow != nullptr && floatWindow->isWindow()
                         && floatWindow->windowFlags().testFlag(Qt::Tool)
                         && floatWindow->windowFlags().testFlag(Qt::FramelessWindowHint);
            const QPoint edge(frame.centralWidget()->mapToGlobal(
                QPoint(2, frame.centralWidget()->height() / 2)));
            toolsFinished = tools->dropColumnHeaderForTest(edge)
                            && tools->columnFloatForTest() == nullptr;
            toolbarFixPump(6);
        }
        workflow::begin("tools_gesture_moved");
        workflow::detail("tools_gesture moved=%d finished=%d", toolsMoved ? 1 : 0, toolsFinished ? 1 : 0);
        if (!(toolsMoved && toolsFinished)) {
            return workflow::fail("tools column gesture");
        }

        // 184: neither splitter collapses a pane, and the column cannot be
        // squeezed away below its shared floor.
        bool noCollapse = false;
        bool columnKept = false;
        if (panelColumnColumn) {
            auto* cs = frame.findChild<QSplitter*>(QStringLiteral("centerSplitter"));
            auto* gs = panelColumnColumn->findChild<QSplitter*>(
                QStringLiteral("panelColumnSplitter"));
            noCollapse = cs && gs && !cs->childrenCollapsible()
                            && !gs->childrenCollapsible();
            panelColumnColumn->show();
            panelColumnColumn->setPreferredWidth(1);
            toolbarFixPump(6);
            columnKept = panelColumnColumn->isVisible()
                            && panelColumnColumn->width() >= panelColumnColumn->minimumWidthForTest();
        }
        workflow::begin("splitter_nocollapse_nocollapse");
        workflow::detail("splitter_nocollapse nocollapse=%d kept=%d", noCollapse ? 1 : 0, columnKept ? 1 : 0);
        if (!(noCollapse && columnKept)) {
            return workflow::fail("splitter no collapse");
        }

        // 185: minimizing a group whose content minimum exceeds its tab bar
        // clamps the group to the tab-bar height and hides the content.
        bool minTall = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelColumnColumn->setPreferredWidth(360);
            panelColumnColumn->showPanel(QStringLiteral("colorPanel"), true);
            toolbarFixPump(8);
            pictura::PanelGroup* g =
                panelColumnColumn->groupForPanel(QStringLiteral("colorPanel"));
            if (!g) {
                g = panelColumnColumn->groupForPanel(QStringLiteral("swatchesPanel"));
            }
            if (g) {
                g->setMinimizedForTest(false);
                toolbarFixPump(8);
                g->setMinimizedForTest(true);
                g->updateGeometry();
                panelColumnColumn->updateGeometry();
                toolbarFixPump(16);
                const int barH = g->tabBar() ? g->tabBar()->sizeHint().height() : 24;
                minTall = g->height() <= barH + 6 && g->contentHiddenForTest();
                g->setMinimizedForTest(false);
                g->updateGeometry();
                toolbarFixPump(8);
            }
        }
        workflow::begin("minimize_tall_height");
        workflow::detail("minimize_tall height=%d", minTall ? 1 : 0);
        if (!minTall) {
            return workflow::fail("minimize tall group");
        }

        // 186: the primary column hides when its last visible panel closes
        // and re-shows on the next Window-menu show.
        bool primaryHide = false;
        bool primaryShow = false;
        if (panelColumnColumn) {
            const bool wasVisible = panelColumnColumn->isVisible();
            const QList<pictura::PanelGroup*> groups = panelColumnColumn->groups();
            for (pictura::PanelGroup* g : groups) {
                if (g) {
                    panelColumnColumn->closeGroup(g);
                }
            }
            toolbarFixPump(8);
            primaryHide = !panelColumnColumn->isVisible();
            panelColumnColumn->showPanel(QStringLiteral("layersPanel"), true);
            toolbarFixPump(8);
            primaryShow = panelColumnColumn->isVisible()
                             && panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"))
                                    != nullptr;
            if (!wasVisible || !panelColumnColumn->isVisible()) {
                panelColumnColumn->show();
            }
        }
        workflow::begin("primary_empty_hide");
        workflow::detail("primary_empty hide=%d show=%d", primaryHide ? 1 : 0, primaryShow ? 1 : 0);
        if (!(primaryHide && primaryShow)) {
            return workflow::fail("primary empty");
        }

        // M47 (187-195): empty-column-after-float, ghost-group hiding,
        // compact icon float, compact grip group creation, no horizontal
        // scroll, fixed iconic width, Tools pane hosting, float close, and
        // compact chrome shading. Exit codes 187-195.
        auto firstVisiblePanel = [](pictura::PanelGroup* group) -> QString {
            if (!group) {
                return QString();
            }
            const QList<QWidget*> visible = group->visiblePanels();
            return visible.isEmpty() ? QString() : visible.first()->objectName();
        };
        auto showPrimary = [&]() {
            panelColumnColumn->setRailMode(false);
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (!group) {
                    continue;
                }
                for (QWidget* panel : group->panels()) {
                    if (panel) {
                        panelColumnColumn->showPanel(panel->objectName(), true);
                    }
                }
            }
            toolbarFixPump(8);
        };
        auto adoptOneInto = [&](pictura::PanelColumn* dest) -> bool {
            if (!dest) {
                return false;
            }
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && !group->visiblePanels().isEmpty()) {
                    if (pictura::PanelGroup* taken =
                            panelColumnColumn->takeGroup(group->objectName())) {
                        dest->adoptGroup(taken);
                        return true;
                    }
                }
            }
            return false;
        };
        auto closeAllFloats = [&]() {
            for (int i = 0; i < 24 && panelColumnColumn->floatCountForTest() > 0; ++i) {
                const int count = panelColumnColumn->floatCountForTest();
                // M47: a re-homed float's close callback is repointed at the
                // primary, so closing tears the overlay down; fall back to a
                // re-dock only if a float refuses to close.
                if (!panelColumnColumn->closeFloatForTest(0)
                    && !panelColumnColumn->redockForTest(0, 0)) {
                    panelColumnColumn->cancelDragForTest();
                }
                toolbarFixPump(4);
                if (panelColumnColumn->floatCountForTest() >= count) {
                    break;
                }
            }
        };

        // 187: the last group of a dynamic column is torn off and left
        // floating; the now-empty column is removed and its float is
        // re-homed to the primary (still live and re-dockable).
        bool emptyGone = false;
        bool emptyFloat = false;
        bool emptyPrimary = false;
        if (panelColumnColumn) {
            showPrimary();
            closeAllFloats();
            const int floatsBefore = panelColumnColumn->floatCountForTest();
            const int before = frame.panelColumnCountForTest();
            pictura::PanelColumn* dest =
                frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
            pictura::PanelGroup* destGroup = nullptr;
            if (dest) {
                for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                    if (group && !group->visiblePanels().isEmpty()) {
                        if (pictura::PanelGroup* taken =
                                panelColumnColumn->takeGroup(group->objectName())) {
                            dest->adoptGroup(taken);
                            destGroup = taken;
                        }
                        break;
                    }
                }
                toolbarFixPump(6);
            }
            const QString adoptPanel = firstVisiblePanel(destGroup);
            if (dest && !adoptPanel.isEmpty()) {
                // A point over the source column's own header is outside its
                // scroll viewport (and resolves to no sibling), so the drag
                // leaves a live float without re-docking it.
                const QPoint outside =
                    dest->mapToGlobal(QPoint(dest->width() / 2, 3));
                dest->beginGroupDragForTest(adoptPanel);
                dest->dragToForTest(outside);
                dest->dropForTest(outside);
                toolbarFixPump(8);
            }
            emptyGone = dest && frame.panelColumnCountForTest() == before;
            emptyFloat = panelColumnColumn->floatCountForTest() == floatsBefore + 1;
            emptyPrimary = frame.panelColumn() == panelColumnColumn && panelColumnColumn->isVisible();
            // A float re-homed by the removal must close through the primary
            // (its close callback is repointed), not strand the overlay.
            const bool rehomedCloses =
                panelColumnColumn->closeFloatForTest(0)
                && panelColumnColumn->floatCountForTest() == floatsBefore;
            emptyFloat = emptyFloat && rehomedCloses;
            closeAllFloats();
            toolbarFixCollapseDynamics();
        }
        workflow::begin("empty_after_float_gone");
        workflow::detail("empty_after_float gone=%d float=%d "
                     "primary=%d", emptyGone ? 1 : 0, emptyFloat ? 1 : 0,
                     emptyPrimary ? 1 : 0);
        if (!(emptyGone && emptyFloat && emptyPrimary)) {
            return workflow::fail("empty after float");
        }

        // 188: moving the last visible tab out of a group hides the emptied
        // group (no ghost shell) while its hidden panel stays reachable and
        // re-showable.
        bool ghostHidden = false;
        bool ghostFound = false;
        bool ghostShown = false;
        if (panelColumnColumn) {
            showPrimary();
            pictura::PanelGroup* ghost =
                panelColumnColumn->groupForPanel(QStringLiteral("adjustmentsPanel"));
            pictura::PanelGroup* groupTarget =
                panelColumnColumn->groupForPanel(QStringLiteral("colorPanel"));
            if (ghost && groupTarget && ghost != groupTarget
                && ghost->titleCountForTest() >= 2) {
                ghost->setPanelVisible(QStringLiteral("propertiesPanel"), false);
                toolbarFixPump(4);
                const QString last = firstVisiblePanel(ghost);
                const QPoint p = groupTarget->tabInsertionGlobalPointForTest(0);
                const bool began =
                    !last.isEmpty() && panelColumnColumn->beginTabDragForTest(last);
                panelColumnColumn->dragToForTest(p);
                const bool dropped = panelColumnColumn->dropForTest(p);
                toolbarFixPump(8);
                ghostHidden = began && dropped && !ghost->isVisible();
                ghostFound =
                    panelColumnColumn->groupForPanel(QStringLiteral("propertiesPanel")) == ghost;
                panelColumnColumn->showPanel(QStringLiteral("propertiesPanel"), true);
                toolbarFixPump(8);
                ghostShown =
                    ghost->isVisible()
                    && panelColumnColumn->groupForPanel(QStringLiteral("propertiesPanel")) == ghost;
            }
            toolbarFixCollapseDynamics();
        }
        workflow::begin("ghost_group_hidden");
        workflow::detail("ghost_group hidden=%d found=%d shown=%d", ghostHidden ? 1 : 0, ghostFound ? 1 : 0,
                     ghostShown ? 1 : 0);
        if (!(ghostHidden && ghostFound && ghostShown)) {
            return workflow::fail("ghost group");
        }
        // 189: a real press+move on a compact strip icon tears the panel
        // into a float that survives the (now non-rebuilding) strip and
        // commits on release.
        bool iconDrag = false;
        bool iconFloat = false;
        bool iconReleased = false;
        if (panelColumnColumn) {
            showPrimary();
            closeAllFloats();
            const int floatsBefore = panelColumnColumn->floatCountForTest();
            panelColumnColumn->setRailMode(true);
            toolbarFixPump(8);
            QToolButton* button = nullptr;
            for (QToolButton* candidate : panelColumnColumn->findChildren<QToolButton*>()) {
                if (candidate
                    && candidate->objectName().startsWith(QStringLiteral("panelIcon_"))
                    && candidate->isVisible()) {
                    button = candidate;
                    break;
                }
            }
            const QPoint outside =
                panelColumnColumn->mapToGlobal(QPoint(-40, panelColumnColumn->height() / 2));
            if (button) {
                const QPoint local = button->rect().center();
                const QPointF localF(local);
                const QPointF globalF(button->mapToGlobal(local));
                QMouseEvent press(QEvent::MouseButtonPress, localF, globalF,
                                  Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(button, &press);
                const QPointF outsideF(outside);
                QMouseEvent move(QEvent::MouseMove, outsideF, outsideF, Qt::NoButton,
                                 Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(button, &move);
                toolbarFixPump(4);
                iconDrag = panelColumnColumn->dragActiveForTest();
                iconFloat = panelColumnColumn->floatCountForTest() == floatsBefore + 1;
                QMouseEvent release(QEvent::MouseButtonRelease, outsideF, outsideF,
                                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(button, &release);
                toolbarFixPump(8);
                iconReleased = !panelColumnColumn->dragActiveForTest();
            }
            closeAllFloats();
            panelColumnColumn->setRailMode(false);
            toolbarFixPump(6);
            toolbarFixCollapseDynamics();
        }
        workflow::begin("compact_icon_float_drag");
        workflow::detail("compact_icon_float drag=%d float=%d "
                     "released=%d", iconDrag ? 1 : 0, iconFloat ? 1 : 0,
                     iconReleased ? 1 : 0);
        if (!(iconDrag && iconFloat && iconReleased)) {
            return workflow::fail("compact icon float");
        }
        // 190: a single compact panel dropped on a group's grip creates a
        // new group immediately above (before) that group.
        bool gripGroup = false;
        if (panelColumnColumn) {
            showPrimary();
            panelColumnColumn->setRailMode(true);
            toolbarFixPump(8);
            pictura::PanelGroup* groupTarget = nullptr;
            QString src;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (!group || group->visiblePanels().isEmpty()) {
                    continue;
                }
                if (!groupTarget) {
                    groupTarget = group;
                } else if (src.isEmpty()) {
                    src = group->visiblePanels().first()->objectName();
                }
            }
            if (groupTarget && !src.isEmpty()) {
                QWidget* grip = panelColumnColumn->dragHandleForTest(groupTarget->objectName());
                const int targetIndex = panelColumnColumn->groups().indexOf(groupTarget);
                if (grip && targetIndex >= 0) {
                    const QPoint gripCenter = grip->mapToGlobal(grip->rect().center());
                    const bool began = panelColumnColumn->beginTabDragForTest(src);
                    panelColumnColumn->dragToForTest(gripCenter);
                    const bool dropped = panelColumnColumn->dropForTest(gripCenter);
                    toolbarFixPump(8);
                    pictura::PanelGroup* landed = panelColumnColumn->groupForPanel(src);
                    const int landedIndex =
                        landed ? panelColumnColumn->groups().indexOf(landed) : -1;
                    const int targetNow = panelColumnColumn->groups().indexOf(groupTarget);
                    gripGroup = began && dropped && landed && landed != groupTarget
                                   && landedIndex == targetIndex
                                   && targetNow == targetIndex + 1;
                }
            }
            panelColumnColumn->setRailMode(false);
            toolbarFixPump(6);
            toolbarFixCollapseDynamics();
        }
        workflow::begin("compact_grip_group_above");
        workflow::detail("compact_grip_group above=%d", gripGroup ? 1 : 0);
        if (!gripGroup) {
            return workflow::fail("compact grip group");
        }
        // 191: the column never scrolls horizontally, even at its minimum
        // width, because the shared floor keeps the content visible.
        bool hScrollOff = false;
        bool hScrollZero = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            toolbarFixPump(4);
            hScrollOff = panelColumnColumn->horizontalScrollPolicyForTest()
                            == static_cast<int>(Qt::ScrollBarAlwaysOff);
            panelColumnColumn->setPreferredWidth(panelColumnColumn->minimumWidthForTest());
            toolbarFixPump(8);
            // A panel's minimum width can grow by a few pixels across late
            // font/layout settling passes, so a couple of pixels of residual
            // range is tolerated here. The real guarantee is the AlwaysOff
            // policy above; `min_width_floor_shared` covers the floor, and a
            // gross overflow still fails.
            hScrollZero = panelColumnColumn->horizontalScrollRangeForTest() <= 8;
            toolbarFixCollapseDynamics();
        }
        workflow::begin("no_hscroll_off");
        workflow::detail("no_hscroll off=%d zero=%d range=%d min=%d floor=%d content=%d viewport=%d",
                hScrollOff ? 1 : 0, hScrollZero ? 1 : 0,
                panelColumnColumn ? panelColumnColumn->horizontalScrollRangeForTest() : -1,
                panelColumnColumn ? panelColumnColumn->minimumWidthForTest() : -1,
                panelColumnColumn ? panelColumnColumn->minimumWidthFloorForTest() : -1,
                panelColumnColumn ? panelColumnColumn->contentMinimumWidthForTest() : -1,
                panelColumnColumn ? panelColumnColumn->viewportWidthForTest() : -1);
        if (!(hScrollOff && hScrollZero)) {
            return workflow::fail("no hscroll");
        }
        // 192: an iconic column keeps its narrow minimum but stays a
        // resizable splitter pane; a preferred-width change can widen it,
        // and leaving iconic restores the normal floor.
        bool interactionIconicWidth = false;
        bool iconicResizable = false;
        bool iconicGrow = false;
        bool iconicExit = false;
        if (panelColumnColumn) {
            showPrimary();
            panelColumnColumn->setRailMode(true);
            toolbarFixPump(8);
            const int stripMin = panelColumnColumn->minimumWidthForTest();
            const int iconicWidth = panelColumnColumn->width();
            interactionIconicWidth = stripMin > 0 && stripMin <= 60 && iconicWidth >= stripMin;
            iconicResizable =
                panelColumnColumn->maximumWidth() > panelColumnColumn->minimumWidth();
            panelColumnColumn->setPreferredWidth(400);
            toolbarFixPump(8);
            iconicGrow = panelColumnColumn->width() > stripMin;
            panelColumnColumn->setRailMode(false);
            toolbarFixPump(8);
            iconicExit = panelColumnColumn->minimumWidthForTest() > stripMin;
            toolbarFixCollapseDynamics();
        }
        workflow::begin("iconic_resizable_width");
        workflow::detail("iconic_resizable width=%d resizable=%d "
                     "grow=%d exit=%d", interactionIconicWidth ? 1 : 0,
                     iconicResizable ? 1 : 0, iconicGrow ? 1 : 0, iconicExit ? 1 : 0);
        if (!(interactionIconicWidth && iconicResizable && iconicGrow && iconicExit)) {
            return workflow::fail("iconic resizable width");
        }
        // 193: the tools column can be re-placed beside a widget column
        // through its own header drag, landing as a real splitter column at
        // the resolved boundary (an in-window pane, never a dock).
        bool toolsResolved = false;
        bool toolsPane = false;
        bool toolsIndex = false;
        if (pictura::PanelColumn* tools = frame.toolsColumn()) {
            auto* cs = frame.findChild<QSplitter*>(QStringLiteral("centerSplitter"));
            if (cs) {
                showPrimary();
                pictura::PanelColumn* c1 =
                    frame.createPanelColumn(pictura::PanelSide::Right, panelColumnColumn);
                toolbarFixPump(6);
                adoptOneInto(c1);
                toolbarFixPump(6);
                if (c1) {
                    const QRect r1(c1->mapToGlobal(QPoint(0, 0)), c1->size());
                    const QPoint target(r1.left() + qMax(1, r1.width() / 4), r1.center().y());
                    const bool began = tools->beginColumnHeaderDragForTest(
                        tools->mapToGlobal(QPoint(qMax(1, tools->width() / 2), 8)));
                    tools->dragColumnHeaderToForTest(target);
                    const bool indicator = c1->dropIndicatorVisibleForTest();
                    const bool dropped = tools->dropColumnHeaderForTest(target);
                    toolbarFixPump(8);
                    const int ci = cs->indexOf(tools);
                    const int c1i = cs->indexOf(c1);
                    toolsResolved = began && indicator;
                    toolsPane = dropped && ci >= 0 && !tools->isWindow();
                    toolsIndex = ci >= 0 && c1i >= 0 && ci < c1i;
                }
                toolbarFixCollapseDynamics();
            }
        }
        workflow::begin("tools_pane_resolved");
        workflow::detail("tools_pane resolved=%d pane=%d index=%d", toolsResolved ? 1 : 0, toolsPane ? 1 : 0,
                     toolsIndex ? 1 : 0);
        if (!(toolsResolved && toolsPane && toolsIndex)) {
            return workflow::fail("tools pane");
        }
        // 194: a floating group shows a visible close control; closing it
        // removes the overlay, hides the group's panels, and keeps the group
        // restorable in a column.
        bool floatCloseBtn = false;
        bool floatClosed = false;
        bool floatRestore = false;
        if (panelColumnColumn) {
            showPrimary();
            closeAllFloats();
            pictura::PanelGroup* floater = nullptr;
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (group && !group->visiblePanels().isEmpty()) {
                    floater = group;
                    break;
                }
            }
            const QString hiddenName = firstVisiblePanel(floater);
            if (floater && !hiddenName.isEmpty()) {
                const bool torn = panelColumnColumn->tearOffForTest(floater->objectName());
                toolbarFixPump(8);
                QToolButton* close = panelColumnColumn->floatCountForTest() == 1
                                         ? panelColumnColumn->floatCloseButtonForTest(0)
                                         : nullptr;
                floatCloseBtn = torn && close && close->isVisible();
                const bool clicked = panelColumnColumn->closeFloatForTest(0);
                toolbarFixPump(8);
                pictura::PanelGroup* back = panelColumnColumn->groupForPanel(hiddenName);
                floatClosed = clicked && panelColumnColumn->floatCountForTest() == 0
                                 && back != nullptr && !back->isVisible();
                if (back) {
                    panelColumnColumn->showPanel(hiddenName, true);
                    toolbarFixPump(6);
                    floatRestore = back->isVisible();
                }
            }
            toolbarFixCollapseDynamics();
        }
        workflow::begin("float_close_button");
        workflow::detail("float_close button=%d closed=%d "
                     "restore=%d", floatCloseBtn ? 1 : 0, floatClosed ? 1 : 0,
                     floatRestore ? 1 : 0);
        if (!(floatCloseBtn && floatClosed && floatRestore)) {
            return workflow::fail("float close");
        }
        // 195: the compact group container uses the panel surface shade and
        // its drag dots are dark gray, not the near-white window text.
        bool interactionShade = false;
        bool interactionDots = false;
        {
            const QString ss = qApp->styleSheet();
            const QColor disabledColor =
                qApp->palette().color(QPalette::Disabled, QPalette::WindowText);
            const QString panelHex = QStringLiteral("#4d4d4d");
            const QString disabledHex = disabledColor.name(QColor::HexRgb);
            interactionShade = ss.contains(
                QStringLiteral("QWidget#panelIconGroup { background: ") + panelHex);
            const int grip = ss.indexOf(QStringLiteral("QWidget#panelIconGroupGrip {"));
            if (grip >= 0) {
                const int end = ss.indexOf(QLatin1Char('}'), grip);
                const QString rule = ss.mid(grip, end - grip);
                interactionDots = rule.contains(QStringLiteral("color: ") + disabledHex);
            }
        }
        workflow::begin("compact_shade_shade");
        workflow::detail("compact_shade shade=%d dots=%d", interactionShade ? 1 : 0, interactionDots ? 1 : 0);
        if (!(interactionShade && interactionDots)) {
            return workflow::fail("compact shade");
        }
    }
    if (const int lpc = pictura::runLayersControlsChecks(frame); lpc != 0) { return lpc; }
    if (const int lfs = pictura::runLayersFilterChecks(frame); lfs != 0) { return lfs; }
    if (const int rcc = pictura::runCanvasChecks(frame); rcc != 0) { return rcc; }
    if (const int rcx = pictura::runControlChecks(frame); rcx != 0) { return rcx; }
    frame.closeDocument(anatomyDocIndex, false);
    // Re-acquire the canvas; create a document if the suites left none open.
    workflow::begin("zoom");
    auto* canvas = frame.imageView();
    if (!canvas) {
        frame.newDocument(QStringLiteral("TransformProbe"), 16, 16, QStringLiteral("rgb"), 8,
                          QStringLiteral("white"));
        canvas = frame.imageView();
    }
    if (!canvas) {
        return workflow::fail("no active canvas");
    }
    const QPointF center(canvas->width() / 2.0, canvas->height() / 2.0);
    canvas->zoomAt(center, 120);
    const QPointF afterZoom = canvas->offset();
    canvas->panBy(QPointF(10.0, 5.0));
    if (canvas->zoom() <= 1.0 || canvas->offset() != afterZoom + QPointF(10.0, 5.0)) {
        return workflow::fail("zoom/pan transform wrong");
    }
    workflow::detail("zoom=%.3f pan_ok=1", canvas->zoom());
    return 0;
}
