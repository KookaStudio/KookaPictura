#include "editor.h"

int workflow::Editor::floatingPanels()
{
    // M44 Phase B (154, 155, 156, 159, 161, 164, 165, 166): panel chrome,
    // borders, and the shared widget styling. Every check reads a real style
    // property (icon pixmap, tab index, QSS/palette colour, elided text,
    // splitter handle width) rather than only that a stylesheet exists.
    {
        const QString sheet = qApp->styleSheet();
        const QString themePanelHex = QStringLiteral("#4d4d4d");
        const QString themeBaseHex = QStringLiteral("#363636");
        const QString borderHex = QStringLiteral("#2e2e2e");
        const QString separatorHex = QStringLiteral("#404040");
        const QString borderWidth = QString::number(pictura::Theme::kPanelBorderWidth);

        // 154: the collapse toggle shows the action's target icon, not the
        // inverted one (collapse-to-icons in normal, expand in iconic).
        bool chevronsMode = false;
        bool chevronsTarget = false;
        if (panelColumnColumn) {
            const QImage collapseIcon =
                pictura::icon(QStringLiteral("panel.columnsTwo")).pixmap(16, 16).toImage();
            const QImage expandIcon =
                pictura::icon(QStringLiteral("panel.columnsOne")).pixmap(16, 16).toImage();
            panelColumnColumn->setRailMode(false);
            multicolumnPump(2);
            QToolButton* themeToggle = panelColumnColumn->panelColumnToggleForTest();
            chevronsMode =
                themeToggle && themeToggle->icon().pixmap(16, 16).toImage() == collapseIcon;
            panelColumnColumn->setRailMode(true);
            multicolumnPump(2);
            chevronsTarget =
                themeToggle && themeToggle->icon().pixmap(16, 16).toImage() == expandIcon;
            panelColumnColumn->setRailMode(false);
            multicolumnPump(2);
        }
        workflow::begin("chevrons_mode");
        workflow::detail("chevrons mode=%d target=%d", chevronsMode ? 1 : 0, chevronsTarget ? 1 : 0);
        if (!(chevronsMode && chevronsTarget)) {
            return workflow::fail("collapse chevrons");
        }

        // 155: a restored layout leaves the first visible panel active, not
        // the last (the old path made each shown panel current in turn).
        bool defaultActive = panelColumnColumn != nullptr;
        int activeGroups = 0;
        if (panelColumnColumn) {
            panelColumnColumn->restorePanelState(panelColumnColumn->savePanelState());
            multicolumnPump(2);
            for (pictura::PanelGroup* group : panelColumnColumn->groups()) {
                if (!group) {
                    continue;
                }
                const int first = group->firstVisibleTabIndexForTest();
                if (first < 0) {
                    continue;
                }
                ++activeGroups;
                if (group->currentTabIndexForTest() != first) {
                    defaultActive = false;
                }
            }
            defaultActive = defaultActive && activeGroups > 0;
        }
        workflow::begin("defaultactive_first");
        workflow::detail("defaultactive first=%d", defaultActive ? 1 : 0);
        if (!defaultActive) {
            return workflow::fail("default active panel");
        }

        // 156: the active panel tab matches the panel surface (`surface`),
        // the inactive tab is the darker `surface-header`, and neither uses the
        // other.
        const bool tabSelected =
            sheet.contains(QStringLiteral("QTabBar#panelTabBar::tab:selected { background: ") + themePanelHex)
            && sheet.contains(QStringLiteral("QTabWidget#panelGroupTabs::pane { border: 0; background: ") + themePanelHex);
        const bool tabInactive =
            sheet.contains(QStringLiteral("QTabBar#panelTabBar::tab { background: ")
                              + themeBaseHex);
        const bool tabDiffer =
            tabSelected && tabInactive && themePanelHex != themeBaseHex;
        workflow::begin("tabswap_selected");
        workflow::detail("tabswap selected=%d unselected=%d differ=%d", tabSelected ? 1 : 0,
                     tabInactive ? 1 : 0,
                     tabDiffer ? 1 : 0);
        if (!tabDiffer) {
            return workflow::fail("panel tab colours");
        }

        // 159: the inter-group splitter handle is thicker and darker grey.
        const bool dividerThick =
            panelColumnColumn && panelColumnColumn->groupDividerWidthForTest()
                             >= pictura::Theme::kGroupDividerWidth;
        const bool dividerDark = sheet.contains(
            QStringLiteral("QSplitter#panelColumnSplitter::handle { background: ")
            + borderHex);
        workflow::begin("divider_thick");
        workflow::detail("divider thick=%d dark=%d", dividerThick ? 1 : 0, dividerDark ? 1 : 0);
        if (!(dividerThick && dividerDark)) {
            return workflow::fail("group divider");
        }

        // 161: the compact-strip group divider is an invisible layout/drop
        // marker now; the 1 px separation is the group's own bottom rule.
        bool compactDividerClear = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            multicolumnPump(4);
            compactDividerClear =
                panelColumnColumn->dividerCountForTest() > 0
                && sheet.contains(QStringLiteral(
                       "QFrame#panelIconDivider { background: transparent; border: 0; }"));
            panelColumnColumn->setRailMode(false);
            multicolumnPump(2);
        }
        workflow::begin("compactdivider_clear");
        workflow::detail("compactdivider clear=%d", compactDividerClear ? 1 : 0);
        if (!compactDividerClear) {
            return workflow::fail("compact divider");
        }

        // 164: at a strip width with room only beyond the icon button, the
        // label appears and its text is elided to that width.
        bool elidePartial = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            panelColumnColumn->showPanel(QStringLiteral("layersPanel"), true);
            multicolumnPump(4);
            pictura::PanelGroup* themeLayers =
                panelColumnColumn->groupForPanel(QStringLiteral("layersPanel"));
            const QString fullTitle =
                themeLayers ? themeLayers->titleForPanel(QStringLiteral("layersPanel"))
                          : QString();
            panelColumnColumn->setIconStripWidthForTest(64);
            const QString themeShown =
                panelColumnColumn->stripLabelTextForTest(QStringLiteral("layersPanel"));
            const bool themeVisible =
                panelColumnColumn->stripLabelVisibleForTest(QStringLiteral("layersPanel"));
            elidePartial = themeVisible && !fullTitle.isEmpty() && !themeShown.isEmpty()
                              && themeShown.size() < fullTitle.size()
                              && themeShown.contains(QChar(0x2026));
            panelColumnColumn->setRailMode(false);
            multicolumnPump(2);
        }
        workflow::begin("elide_partial");
        workflow::detail("elide partial=%d", elidePartial ? 1 : 0);
        if (!elidePartial) {
            return workflow::fail("strip label elide");
        }

        // 165: the document tab strip is borderless flat chrome (the options
        // bar above draws the only horizontal rule over the workspace).
        QTabBar* themeDocBar = frame.findChild<QTabBar*>(QStringLiteral("documentTabBar"));
        const bool fileNoPaneBorder =
            sheet.contains(QStringLiteral("QScrollArea#documentTabScroll { border: 0; background:"));
        const bool fileNoBarBorder =
            sheet.contains(QStringLiteral("QTabBar#documentTabBar { border: 0; }"));
        workflow::begin("filebar_borderless");
        workflow::detail("filebar pane=%d bar=%d", fileNoPaneBorder ? 1 : 0, fileNoBarBorder ? 1 : 0);
        if (!(themeDocBar && fileNoPaneBorder && fileNoBarBorder)) {
            return workflow::fail("document tab strip borders");
        }

        // 166: the tools panel and widget panes share the panel surface; the
        // column strips keep side rules only and the header drops its rule.
        const QString borderRule =
            borderWidth + QStringLiteral("px solid ") + borderHex;
        const bool panelTools = sheet.contains(QStringLiteral("QWidget#toolsPanel { background: ")
                                               + themePanelHex
                                               + QStringLiteral("; border: 0; }"));
        const bool panelNormal =
            sheet.contains(QStringLiteral("QTabWidget#panelGroupTabs { border: ")
                              + borderRule + QStringLiteral("; }"));
        const bool panelCompact =
            sheet.contains(QStringLiteral("QWidget#panelColumnIconStrip { border: 0; background: ")
                           + themePanelHex + QStringLiteral("; }"))
            && sheet.contains(QStringLiteral("QWidget#panelColumnContainer { border: 0; border-left: ")
                              + borderWidth + QStringLiteral("px solid ") + separatorHex);
        const bool panelHeaderFlat =
            sheet.contains(QStringLiteral("QWidget#panelColumnHeader { background: ") + themeBaseHex
                           + QStringLiteral("; border: 0; border-bottom: 1px solid ")
                           + pictura::Theme::shade(QColor(themeBaseHex), -1).name()
                           + QStringLiteral("; }"));
        const bool panelParity =
            sheet.contains(QStringLiteral("QWidget#panelFloat { background: ")
                              + themePanelHex)
            && sheet.contains(QStringLiteral("QWidget#panelIconFlyout { background: ")
                                 + themePanelHex);
        workflow::begin("panelborder_tools");
        workflow::detail("panelborder tools=%d panel=%d compact=%d header=%d", panelTools ? 1 : 0,
                     panelNormal ? 1 : 0, panelCompact ? 1 : 0, panelHeaderFlat ? 1 : 0);
        if (!(panelTools && panelNormal && panelCompact && panelHeaderFlat && panelParity)) {
            return workflow::fail("panel borders");
        }
    }
    // M44 Phase C (157, 158, 160, 162, 163): float-drag continuation,
    // any-side column/dock docking, popup/dock style parity, and the compact
    // group-relative drop with its drag handle.
    {
        // 157: a widget-tab float drag stays active after the float is
        // created, tracks the cursor, and only the release commits it. The
        // source group must survive so its tab bar keeps the mouse grab.
        bool fdActive = false;
        bool fdFollows = false;
        bool fdRelease = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            panelColumnColumn->showPanel(QStringLiteral("historyPanel"), true);
            multicolumnPump(8);
            pictura::PanelGroup* fdGroup =
                panelColumnColumn->groupForPanel(QStringLiteral("historyPanel"));
            if (fdGroup && fdGroup->titleCountForTest() == 1) {
                const int before = panelColumnColumn->floatCountForTest();
                const QPoint outsideA =
                    panelColumnColumn->mapToGlobal(QPoint(-60, panelColumnColumn->height() / 3));
                const QPoint outsideB =
                    panelColumnColumn->mapToGlobal(QPoint(-60, (panelColumnColumn->height() * 2) / 3));
                const bool began =
                    panelColumnColumn->beginTabDragForTest(QStringLiteral("historyPanel"));
                panelColumnColumn->dragToForTest(outsideA);
                multicolumnPump(8);
                const bool floated = panelColumnColumn->floatCountForTest() == before + 1;
                const QRect g1 = panelColumnColumn->floatGeometryForTest(before);
                fdActive = began && floated && panelColumnColumn->dragActiveForTest()
                              && panelColumnColumn->dragSourceGroupAliveForTest();
                panelColumnColumn->dragToForTest(outsideB);
                multicolumnPump(8);
                const QRect g2 = panelColumnColumn->floatGeometryForTest(before);
                fdFollows = panelColumnColumn->dragActiveForTest() && g1.isValid()
                               && g2.isValid() && g2.topLeft() != g1.topLeft()
                               && panelColumnColumn->floatCountForTest() == before + 1;
                const bool dropped = panelColumnColumn->dropForTest(outsideB);
                multicolumnPump(8);
                fdRelease = dropped && !panelColumnColumn->dragActiveForTest();
                for (int i = 0; i < 8 && panelColumnColumn->floatCountForTest() > 0; ++i) {
                    if (!panelColumnColumn->redockForTest(0, 0)) {
                        break;
                    }
                    multicolumnPump(4);
                }
            }
        }
        workflow::begin("floatdrag_active");
        workflow::detail("floatdrag active=%d follows=%d release=%d", fdActive ? 1 : 0,
                     fdFollows ? 1 : 0,
                     fdRelease ? 1 : 0);
        if (!(fdActive && fdFollows && fdRelease)) {
            return workflow::fail("float drag continuation");
        }

        // 160: the compact flyout shares the docked widget's scoped
        // style/container (no per-host inline stylesheet).
        bool psParity = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            multicolumnPump(6);
            const bool opened =
                panelColumnColumn->openIconFlyoutForTest(QStringLiteral("layersPanel"));
            multicolumnPump(10);
            psParity = opened && panelColumnColumn->iconFlyoutVisibleForTest()
                          && panelColumnColumn->popupStyleParityForTest(
                                 QStringLiteral("layersPanel"));
            panelColumnColumn->triggerFlyoutCloseForTest();
            multicolumnPump(6);
            panelColumnColumn->setRailMode(false);
            multicolumnPump(4);
        }
        workflow::begin("popupstyle_parity");
        workflow::detail("popupstyle parity=%d", psParity ? 1 : 0);
        if (!psParity) {
            return workflow::fail("popup style parity");
        }

        // 162: compact drop placement. Onto a group inserts there; on the
        // inter-group divider, above the top, and below the bottom create a
        // fresh one-panel group at that boundary.
        bool cdInto = false;
        bool cdBetween = false;
        bool cdAbove = false;
        bool cdBelow = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            multicolumnPump(8);

            const QString intoSource = QStringLiteral("swatchesPanel");
            const QString themeIntoTarget = QStringLiteral("layersPanel");
            pictura::PanelGroup* intoTargetGroup =
                panelColumnColumn->groupForPanel(themeIntoTarget);
            if (intoTargetGroup
                && panelColumnColumn->groupForPanel(intoSource) != intoTargetGroup) {
                const QPoint intoPoint =
                    panelColumnColumn->stripEntryPointForTest(themeIntoTarget, 0);
                const bool began = panelColumnColumn->beginStripDragForTest(intoSource);
                panelColumnColumn->dragToForTest(intoPoint);
                const bool dropped = panelColumnColumn->dropForTest(intoPoint);
                multicolumnPump(8);
                cdInto = began && dropped
                            && panelColumnColumn->groupForPanel(intoSource)
                                   == intoTargetGroup;
            }

            if (panelColumnColumn->compactStripGroupOrderForTest().size() >= 2) {
                const QString themeBetween = QStringLiteral("channelsPanel");
                pictura::PanelGroup* themeBefore =
                    panelColumnColumn->groupForPanel(themeBetween);
                const QPoint betweenPoint =
                    panelColumnColumn->compactStripBoundaryPointForTest(1);
                const bool began = panelColumnColumn->beginStripDragForTest(themeBetween);
                panelColumnColumn->dragToForTest(betweenPoint);
                const bool dropped = panelColumnColumn->dropForTest(betweenPoint);
                multicolumnPump(8);
                pictura::PanelGroup* landed =
                    panelColumnColumn->groupForPanel(themeBetween);
                cdBetween = began && dropped && landed && landed != themeBefore
                               && landed->titleCountForTest() == 1;
            }

            {
                const QString themeAbove = QStringLiteral("pathsPanel");
                const QPoint abovePoint =
                    panelColumnColumn->compactStripBoundaryPointForTest(0);
                const bool began = panelColumnColumn->beginStripDragForTest(themeAbove);
                panelColumnColumn->dragToForTest(abovePoint);
                const bool dropped = panelColumnColumn->dropForTest(abovePoint);
                multicolumnPump(8);
                const QStringList order =
                    panelColumnColumn->compactStripGroupOrderForTest();
                pictura::PanelGroup* landed =
                    panelColumnColumn->groupForPanel(themeAbove);
                cdAbove = began && dropped && landed
                             && landed->titleCountForTest() == 1 && !order.isEmpty()
                             && order.first() == landed->objectName();
            }

            {
                const QString themeBelow = QStringLiteral("histogramPanel");
                const int count =
                    panelColumnColumn->compactStripGroupOrderForTest().size();
                const QPoint belowPoint =
                    panelColumnColumn->compactStripBoundaryPointForTest(count);
                const bool began = panelColumnColumn->beginStripDragForTest(themeBelow);
                panelColumnColumn->dragToForTest(belowPoint);
                const bool dropped = panelColumnColumn->dropForTest(belowPoint);
                multicolumnPump(8);
                const QStringList order =
                    panelColumnColumn->compactStripGroupOrderForTest();
                pictura::PanelGroup* landed =
                    panelColumnColumn->groupForPanel(themeBelow);
                cdBelow = began && dropped && landed
                             && landed->titleCountForTest() == 1 && !order.isEmpty()
                             && order.last() == landed->objectName();
            }

            panelColumnColumn->setRailMode(false);
            multicolumnPump(4);
        }
        workflow::begin("compactdrop_into");
        workflow::detail("compactdrop into=%d between=%d above=%d "
                     "below=%d", cdInto ? 1 : 0,
                     cdBetween ? 1 : 0,
                     cdAbove ? 1 : 0,
                     cdBelow ? 1 : 0);
        if (!(cdInto && cdBetween && cdAbove && cdBelow)) {
            return workflow::fail("compact drop");
        }

        // 163: every compact group carries a dots grip and dragging it moves
        // the whole group to a new boundary.
        bool dhDots = false;
        bool dhGroup = false;
        if (panelColumnColumn) {
            panelColumnColumn->setRailMode(true);
            multicolumnPump(8);
            const QStringList order = panelColumnColumn->compactStripGroupOrderForTest();
            if (order.size() >= 2) {
                const QString first = order.first();
                dhDots = panelColumnColumn->dragHandleForTest(first) != nullptr;
                if (dhDots) {
                    const int count =
                        panelColumnColumn->compactStripGroupOrderForTest().size();
                    const QPoint to =
                        panelColumnColumn->compactStripBoundaryPointForTest(count);
                    const bool began = panelColumnColumn->beginGroupGripDragForTest(first);
                    panelColumnColumn->dragToForTest(to);
                    const bool dropped = panelColumnColumn->dropForTest(to);
                    multicolumnPump(8);
                    const QStringList after =
                        panelColumnColumn->compactStripGroupOrderForTest();
                    dhGroup = began && dropped && after.size() == order.size()
                                 && after != order && after.last() == first;
                }
            }
            panelColumnColumn->setRailMode(false);
            multicolumnPump(4);
        }
        workflow::begin("draghandle_dots");
        workflow::detail("draghandle dots=%d groupdrag=%d", dhDots ? 1 : 0, dhGroup ? 1 : 0);
        if (!(dhDots && dhGroup)) {
            return workflow::fail("compact drag handle");
        }

        // 158: a widget column docks at the toolbar side, beside another
        // column, and at the workspace edge; the Tools dock now allows only
        // the left/right sides (M45 T2) and its floating height is pinned
        // (T1/T2/W5).
        bool dsToolbar = false;
        bool dsColumn = false;
        bool dsWorkspace = false;
        bool dsFloat = false;
        if (toolsPanelToolbox && panelColumnColumn) {
            panelColumnColumn->setRailMode(false);
            multicolumnPump(8);
            const int baseCount = frame.panelColumnCountForTest();

            const bool ws =
                frame.newColumnDropForTest(QStringLiteral("stylesPanel"),
                                           QStringLiteral("right"));
            const bool wsBack =
                ws && frame.dropIntoGroupForTest(QStringLiteral("stylesPanel"),
                                                 QStringLiteral("colorPanel"), -1);
            dsWorkspace =
                ws && wsBack && frame.panelColumnCountForTest() == baseCount;

            const bool tb =
                frame.newColumnDropForTest(QStringLiteral("gradientsPanel"),
                                           QStringLiteral("tools"));
            const bool tbBack =
                tb && frame.dropIntoGroupForTest(QStringLiteral("gradientsPanel"),
                                                 QStringLiteral("colorPanel"), -1);
            dsToolbar =
                tb && tbBack && frame.panelColumnCountForTest() == baseCount;

            const bool madeAnchor =
                frame.newColumnDropForTest(QStringLiteral("patternsPanel"),
                                           QStringLiteral("right"));
            const bool beside =
                madeAnchor
                && frame.newColumnBesideForTest(QStringLiteral("notesPanel"),
                                                QStringLiteral("patternsPanel"));
            const bool besideBack =
                beside
                && frame.dropIntoGroupForTest(QStringLiteral("notesPanel"),
                                              QStringLiteral("colorPanel"), -1)
                && frame.dropIntoGroupForTest(QStringLiteral("patternsPanel"),
                                              QStringLiteral("colorPanel"), -1);
            dsColumn = madeAnchor && beside && besideBack
                          && frame.panelColumnCountForTest() == baseCount;

            auto* csTools = frame.findChild<QSplitter*>(QStringLiteral("centerSplitter"));
            const bool pane = toolsPanelToolbox && csTools && frame.toolsColumn()
                              && csTools->indexOf(frame.toolsColumn()) >= 0;
            dsFloat = pane && !toolsPanelToolbox->isWindow();
        }
        workflow::begin("docksides_toolbar");
        workflow::detail("docksides toolbar=%d column=%d workspace=%d "
                     "pane=%d", dsToolbar ? 1 : 0,
                     dsColumn ? 1 : 0,
                     dsWorkspace ? 1 : 0,
                     dsFloat ? 1 : 0);
        if (!(dsToolbar && dsColumn && dsWorkspace && dsFloat)) {
            return workflow::fail("any-side docking");
        }
    }
    // M45 Phase A (167-169): the Tools toolbar content sizing, left/right-only
    // docking, and placement beside a widget column through the column
    // grammar. Geometry is read after a bounded pump so it is real offscreen.
    {
        // 167: the width is content-derived in one and two columns and stable
        // across a 1->2->1 toggle. Docked/pane the height is free (only a
        // floating panel pins it), so it is not cut.
        bool panelFixOne = false;
        bool panelFixTwo = false;
        bool panelFixStable = false;
        int panelFixW1 = 0;
        int panelFixH1 = 0;
        int panelFixW2 = 0;
        int panelFixH2 = 0;
        if (toolsPanelToolbox) {
            toolsPanelToolbox->setColumns(1);
            multicolumnPump(8);
            panelFixW1 = toolsPanelToolbox->width();
            panelFixH1 = toolsPanelToolbox->height();
            const int cw1 = toolsPanelToolbox->contentWidthForTest();
            panelFixOne = cw1 > 0 && panelFixW1 >= cw1 && panelFixH1 > 0
                     && toolsPanelToolbox->minimumWidth() == cw1;
            toolsPanelToolbox->setColumns(2);
            multicolumnPump(8);
            panelFixW2 = toolsPanelToolbox->width();
            panelFixH2 = toolsPanelToolbox->height();
            const int cw2 = toolsPanelToolbox->contentWidthForTest();
            panelFixTwo = cw2 > cw1 && panelFixW2 >= cw2;
            toolsPanelToolbox->setColumns(1);
            multicolumnPump(8);
            panelFixStable = toolsPanelToolbox->minimumWidth() == cw1;
        }
        workflow::begin("tools_sizing_one");
        workflow::detail("tools_sizing one=%d two=%d stable=%d "
                     "w1=%d h1=%d w2=%d h2=%d", panelFixOne ? 1 : 0, panelFixTwo ? 1 : 0, panelFixStable ? 1 : 0, panelFixW1, panelFixH1,
                     panelFixW2, panelFixH2);
        if (!(panelFixOne && panelFixTwo && panelFixStable)) {
            return workflow::fail("tools sizing");
        }
    }

    {
        // 168: the tools column is atomic (no groups) and never an OS
        // window: it is an in-window central-splitter pane.
        const bool panelFixLeft = frame.toolsColumn()
            && frame.sideOf(frame.toolsColumn()) == pictura::PanelSide::Left;
        const bool panelFixAtomic = frame.toolsColumn()
            && frame.toolsColumn()->isToolsColumn()
            && frame.toolsColumn()->groups().isEmpty();
        const bool noWindow = frame.toolsColumn() && !frame.toolsColumn()->isWindow();
        workflow::begin("tools_sides_left");
        workflow::detail("tools_sides left=%d atomic=%d window=%d", panelFixLeft ? 1 : 0,
                panelFixAtomic ? 1 : 0, noWindow ? 1 : 0);
        if (!(panelFixLeft && panelFixAtomic && noWindow)) {
            return workflow::fail("tools sides");
        }
    }

    {
        // 169: a widget panel dropped at the tools column's outer edge
        // allocates a real sibling column; a widget panel dragged over the
        // tools column resolves no in-column target and never combines.
        pictura::PanelColumn* tools = frame.toolsColumn();
        bool besideLeft = false;
        if (tools && frame.panelColumn()) {
            const int before = frame.panelColumnCountForTest();
            const QPoint inside(tools->mapToGlobal(tools->rect().center()));
            const bool beganInside =
                frame.panelColumn()->beginTabDragForTest(QStringLiteral("swatchesPanel"));
            frame.panelColumn()->dragToForTest(inside);
            const bool noIndicator = !tools->dropIndicatorVisibleForTest();
            frame.panelColumn()->cancelDragForTest();
            const bool made = frame.newColumnDropForTest(QStringLiteral("notesPanel"),
                                                         QStringLiteral("tools"));
            const bool removed =
                frame.dropIntoGroupForTest(QStringLiteral("notesPanel"),
                                           QStringLiteral("colorPanel"), -1)
                && frame.panelColumnCountForTest() == before;
            besideLeft = beganInside && noIndicator && made && removed;
        }
        workflow::begin("tools_beside_column_left");
        workflow::detail("tools_beside_column sibling=%d", besideLeft ? 1 : 0);
        if (!besideLeft) {
            return workflow::fail("tools beside column");
        }
    }
    return 0;
}
