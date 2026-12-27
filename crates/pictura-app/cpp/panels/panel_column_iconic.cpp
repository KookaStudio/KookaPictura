#include "panel_column.h"

#include "panel_column_internal.h"

#include "panel_host.h"
#include "icons.h"
#include "panel_group.h"
#include "theme.h"

#include <QtCore/QEvent>
#include <QtCore/QJsonObject>
#include <QtCore/QMetaObject>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QCursor>
#include <QtGui/QFontMetrics>
#include <QtGui/QGuiApplication>
#include <QtGui/QHideEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPalette>
#include <QtGui/QScreen>
#include <QtGui/QShowEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

constexpr int kIconLabelMinWidth = 16;
constexpr int kIconButtonSize = 34;
constexpr int kIconPixmapSize = 24;
// The divider is kept as a layout/drop marker but draws nothing: a zero-height
// frame with a transparent rule. The 1 px between groups is each group's own
// bottom rule. ponytail: chosen, not a sourced CS6 metric.
constexpr int kCompactDividerHeight = 0;

} // namespace

void PanelColumn::setRailMode(bool iconic)
{
    if (Column::footer) {
        return;
    }
    // A tools column has no iconic rail mode; its toggle reflows the content.
    if (toolsContent_) {
        updateColumnToggle();
        return;
    }
    if (Column::iconic == iconic) {
        updateColumnToggle();
        return;
    }
    toggleRail(iconic, persistedWidth());
    if (iconic) {
        // The normal splitter is about to be hidden; remember its group heights
        // so a save from the strip keeps the divider positions.
        captureGroupHeights();
        buildIconStrip();
        iconStrip_->setVisible(true);
        scroll_->setVisible(false);
        updateMinimumWidth();
        setMaximumWidth(QWIDGETSIZE_MAX);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        setPreferredWidth(Theme::scaled(kIconStripMinWidth));
    } else {
        closeIconFlyout();
        iconStrip_->setVisible(false);
        scroll_->setVisible(true);
        setMaximumWidth(QWIDGETSIZE_MAX);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        updateMinimumWidth();
        setRestoredWidth(persistedWidth());
    }
    updateColumnToggle();
    // Re-place the workspace-edge width grip for the new mode/width (a rail
    // column is resizable from its workspace-facing edge like a normal one).
    updateResizeGrip();
    if (!Column::iconic) {
        // The normal splitter has just been re-shown; apply any restored heights
        // once layout has given it a real height again.
        QTimer::singleShot(0, this, [this]() { applyPendingGroupHeights(); });
    }
    // A whole-column overlay snaps to the icon strip's content when the rail
    // mode flips while the column is floating.
    if (columnFloat_) {
        columnFloat_->syncToContent();
    }
    emit stateChanged();
}

void PanelColumn::updateColumnToggle()
{
    if (toolsContent_) {
        // D2: the tools toggle shows the icon for the action it performs — the
        // two-column icon while one tool column is shown, and vice versa.
        const bool two = toolsColumnsState_ && toolsColumnsState_() == 2;
        const QIcon target =
            icon(two ? QStringLiteral("panel.columnsOne") : QStringLiteral("panel.columnsTwo"));
        if (!target.isNull()) {
            columnToggle_->setIcon(target);
            columnToggle_->setIconSize(QSize(Theme::scaled(16), Theme::scaled(16)));
            columnToggle_->setText(QString());
        } else {
            columnToggle_->setIcon(QIcon());
            columnToggle_->setText(two ? QStringLiteral("\u00ab") : QStringLiteral("\u00bb"));
        }
        columnToggle_->setToolTip(tr("Toggle one or two columns of tools"));
        return;
    }
    // M44: the toggle shows the icon for the action it performs — collapse to
    // icons in normal mode (`panel.columnsTwo`, the inward double chevron) and
    // expand in iconic mode (`panel.columnsOne`).
    const QIcon target = icon(Column::iconic ? QStringLiteral("panel.columnsOne")
                                        : QStringLiteral("panel.columnsTwo"));
    if (!target.isNull()) {
        columnToggle_->setIcon(target);
        columnToggle_->setIconSize(QSize(Theme::scaled(16), Theme::scaled(16)));
        columnToggle_->setText(QString());
    } else {
        columnToggle_->setIcon(QIcon());
        columnToggle_->setText(Column::iconic ? QStringLiteral("\u00ab") : QStringLiteral("\u00bb"));
    }
    columnToggle_->setToolTip(Column::iconic ? tr("Expand panels")
                                        : tr("Collapse panels to icons"));
}

void PanelColumn::clearIconStrip()
{
    stripLabels_.clear();
    stripEntries_.clear();
    stripGroupOrder_.clear();
    stripGroupBoxes_.clear();
    stripDividers_.clear();
    stripPressPending_ = false;
    stripDragging_ = false;
    stripDragButton_ = nullptr;
    stripGripGroup_ = nullptr;
    while (QLayoutItem* item = iconStripLayout_->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            delete widget;
        }
        delete item;
    }
}

void PanelColumn::buildIconStrip()
{
    clearIconStrip();
    bool first = true;
    for (PanelGroup* group : groups()) {
        // Dormant groups are parked here only to keep their widgets alive.
        if (!group->placement.removedColumn.isEmpty() || group->placement.closedFloat.isValid()) {
            continue;
        }
        // `Auto-Show Hidden Panels` includes the hidden panels' icons in the
        // strip; otherwise only the visible panels of visible groups appear.
        const QList<QWidget*> panels =
            autoShowHidden_ ? group->panels() : group->visiblePanels();
        if (panels.isEmpty()) {
            continue;
        }
        if (!first) {
            auto* divider = new QFrame(iconStrip_);
            divider->setObjectName(QStringLiteral("panelIconDivider"));
            divider->setAttribute(Qt::WA_StyledBackground, true);
            divider->setFrameShape(QFrame::NoFrame);
            divider->setFixedHeight(kCompactDividerHeight);
            iconStripLayout_->addWidget(divider);
            stripDividers_.append(StripDivider{group, divider});
        }
        first = false;
        // M44 C3: one shared container per group (with a drag-handle grip above
        // its icons) so the group reads as a single visual unit and the whole
        // group is draggable.
        auto* groupBox = new QWidget(iconStrip_);
        groupBox->setObjectName(QStringLiteral("panelIconGroup"));
        groupBox->setAttribute(Qt::WA_StyledBackground, true);
        groupBox->setProperty("groupObjectName", group->objectName());
        auto* groupLayout = new QVBoxLayout(groupBox);
        groupLayout->setContentsMargins(1, 1, 1, 1);
        groupLayout->setSpacing(1);
        groupLayout->addWidget(makeGroupGrip(group));
        const QStringList titles = autoShowHidden_ ? group->titles() : group->visibleTitles();
        for (int i = 0; i < panels.size(); ++i) {
            QWidget* panel = panels.at(i);
            const QString title = titles.value(i);
            auto* row = new QWidget(groupBox);
            row->setObjectName(QStringLiteral("panelIconRow"));
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            rowLayout->setSpacing(4);
            QToolButton* iconButton = makeIconButton(
                row, panel->objectName(), title, group->iconForPanel(panel->objectName()));
            rowLayout->addWidget(iconButton);
            stripEntries_.append(StripEntry{group, panel->objectName(), iconButton});
            auto* label = new QLabel(title, row);
            label->setObjectName(QStringLiteral("panelIconLabel"));
            label->setProperty("fullTitle", title);
            label->setProperty("iconButton", QVariant::fromValue<QObject*>(iconButton));
            label->setCursor(pictura::cursor(Qt::PointingHandCursor));
            label->installEventFilter(this);
            label->setVisible(iconLabelsShown_);
            rowLayout->addWidget(label);
            rowLayout->addStretch(1);
            groupLayout->addWidget(row);
            stripLabels_ << label;
        }
        iconStripLayout_->addWidget(groupBox);
        stripGroupOrder_.append(group);
        stripGroupBoxes_.insert(group, groupBox);
    }
    iconStripLayout_->addStretch(1);
    updateIconStripLabels();
    if (flyout_ && flyoutGroup_ && !flyoutFloat_) {
        // Rebuilding the strip replaces the original button. The active tab
        // may also have changed if the panel under that button was hidden.
        if (!flyoutGroup_->isPanelVisible(flyoutName_)) {
            flyoutName_ = flyoutGroup_->currentPanelName();
        }
        setActiveIcon(flyoutName_);
    }
}

QWidget* PanelColumn::makeGroupGrip(PanelGroup* group)
{
    auto* grip = new QLabel(iconStrip_);
    grip->setObjectName(QStringLiteral("panelIconGroupGrip"));
    grip->setProperty("groupObjectName", group ? group->objectName() : QString());
    grip->setAlignment(Qt::AlignCenter);
    grip->setText(QStringLiteral("\u2022\u2022\u2022"));
    grip->setFixedHeight(Theme::scaled(kCompactGripHeight));
    grip->setCursor(pictura::cursor(Qt::SizeAllCursor));
    grip->setToolTip(tr("Drag to move this panel group"));
    grip->setAttribute(Qt::WA_StyledBackground, true);
    grip->installEventFilter(this);
    return grip;
}

QWidget* PanelColumn::stripGroupBoxFor(PanelGroup* group) const
{
    return stripGroupBoxes_.value(group, nullptr);
}

bool PanelColumn::resolveIconicDrop(const QPoint& globalPos, bool dragIsPanel, DropTarget& target) const
{
    if (!iconStrip_ || !iconStrip_->isVisible() || stripEntries_.isEmpty()) {
        return false;
    }
    if (!iconStrip_->rect().contains(iconStrip_->mapFromGlobal(globalPos))) {
        return false;
    }
    const auto rect = [](QWidget* widget) {
        return widget ? QRect(widget->mapToGlobal(QPoint()), widget->size()) : QRect();
    };
    const auto ordered = groups();
    QList<PanelLayoutModel::Icon> icons;
    QList<PanelLayoutModel::StripRow> rows;
    for (auto* group : ordered) {
        QWidget* box = stripGroupBoxFor(group);
        QWidget* grip = box ? box->findChild<QWidget*>(QStringLiteral("panelIconGroupGrip")) : nullptr;
        rows.append({rect(box), rect(grip), {}, int(group->order.size())});
    }
    for (const auto& divider : stripDividers_) {
        const int row = ordered.indexOf(divider.after);
        if (row >= 0) {
            rows[row].divider = rect(divider.widget);
        }
    }
    for (const auto& entry : stripEntries_) {
        icons.append({rect(entry.button), int(ordered.indexOf(entry.group)),
                      entry.group ? entry.group->indexOfPanel(entry.name) : -1});
    }
    static_cast<PanelLayoutModel::DropTarget&>(target) = PanelLayoutModel::hitStrip(
        icons, rows, globalPos, dragIsPanel);
    target.group = ordered.value(target.row);
    return true;
}

void PanelColumn::updateIconStripLabels()
{
    // M44: show the label as soon as the row has room beyond the icon button and
    // elide its text to that room, instead of hiding it until the full title
    // fits (the M42/M43 `>= 120 px` gate).
    const int available = iconStrip_->width() - Theme::scaled(kIconButtonSize) - 10;
    const bool show = available >= Theme::scaled(kIconLabelMinWidth);
    QFontMetrics metrics(font());
    for (QLabel* label : stripLabels_) {
        if (!label) {
            continue;
        }
        if (show) {
            const QString full = label->property("fullTitle").toString();
            label->setText(metrics.elidedText(full, Qt::ElideRight, available));
        }
        label->setVisible(show);
    }
    iconLabelsShown_ = show;
}

QToolButton* PanelColumn::makeIconButton(QWidget* parent, const QString& objectName,
                                         const QString& title, const QIcon& icon)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(QStringLiteral("panelIcon_") + objectName);
    if (!icon.isNull()) {
        button->setIcon(icon);
        button->setIconSize(QSize(Theme::scaled(kIconPixmapSize), Theme::scaled(kIconPixmapSize)));
    } else {
        button->setText(title.left(1));
    }
    button->setToolTip(title);
    button->setAutoRaise(true);
    button->setCheckable(true);
    button->setChecked(activeIconName_ == objectName);
    button->setFixedSize(Theme::scaled(kIconButtonSize), Theme::scaled(kIconButtonSize));
    button->installEventFilter(this);
    connect(button, &QToolButton::clicked, this, [this, objectName, button]() {
        openIconFlyout(objectName, button->mapToGlobal(QPoint(button->width(), 0)));
    });
    return button;
}

void PanelColumn::ensureFlyout()
{
    if (flyout_) {
        return;
    }
    // The flyout is parented to the frame so a child-mode overlay can extend
    // across the workspace rather than being clipped to this column.
    QWidget* host = owningHost() ? owningHost()->shellWidget() : nullptr;
    if (!host) {
        host = this;
    }
    flyout_ = new PanelFlyout(host);
    flyout_->setObjectName(QStringLiteral("panelIconFlyout"));
    connect(flyout_, &QObject::destroyed, this, [this](QObject* object) {
        if (flyout_ == object) {
            flyout_ = nullptr;
            flyoutLayout_ = nullptr;
        }
    });
    flyout_->setMinimumWidth(PanelFloat::kFloatMinWidth);
    // M45 C1: the clicked group is reparented in as-is, so its own tab bar (and
    // the per-widget `▾` menu) is the flyout chrome — no bespoke one-tab header,
    // no parity difference from docked.
    flyoutLayout_ = new QVBoxLayout(flyout_);
    flyoutLayout_->setContentsMargins(1, 1, 1, PanelFlyout::kBottomGripHeight);
    flyoutLayout_->setSpacing(0);
    flyout_->onHidden = [this]() { restoreFlyoutGroup(); };
}

void PanelColumn::togglePanelPresentation(const QString& objectName, bool keepDocked)
{
    PanelGroup* group = resolveFlyoutGroup(objectName);
    if (!group) {
        return;
    }
    const bool activeTab = group->isPanelVisible(objectName)
        && group->currentPanelName() == objectName && !group->isMinimized();
    if (flyoutGroup_ == group && flyout_ && flyout_->isVisible()) {
        if (activeTab) {
            closeIconFlyout();
        } else if (showPanel(objectName, true)) {
            revealPanelContent(objectName);
        }
        return;
    }
    if ((Column::iconic && !floatForGroup(group)) || group->isCollapsedToIcons()) {
        if (!group->isPanelVisible(objectName) && !showPanel(objectName, true)) {
            return;
        }
        revealPanelContent(objectName);
    } else if ((!keepDocked || !activeTab) && showPanel(objectName, !activeTab) && !activeTab) {
        group->setMinimized(false);
    }
}

void PanelColumn::revealPanelContent(const QString& objectName)
{
    PanelGroup* group = resolveFlyoutGroup(objectName);
    if (!group) {
        return;
    }
    group->setMinimized(false);
    if (group == flyoutGroup_ && flyout_ && flyout_->isVisible()) {
        flyoutName_ = objectName;
        setActiveIcon(objectName);
        return;
    }
    if (!group->isCollapsedToIcons() && (!Column::iconic || floatForGroup(group))) {
        return;
    }
    const QToolButton* button = flyoutButtonFor(objectName);
    const QPoint anchor = button ? button->mapToGlobal(QPoint(button->width(), 0))
                                 : mapToGlobal(QPoint(width(), 0));
    openIconFlyout(objectName, anchor, false);
}

PanelColumn::DropTarget PanelColumn::resolveFlyoutDrop(const QPoint& globalPos, PanelGroup* source)
{
    PanelGroup* group = flyoutGroup_;
    if (!group || group == source || !group->isVisible()
        || !group->rect().contains(group->mapFromGlobal(globalPos))) {
        return {};
    }
    // Like a floating overlay, the body accepts both payloads as appended tabs.
    DropTarget hit;
    static_cast<PanelLayoutModel::DropTarget&>(hit) = PanelLayoutModel::hitGroup(
        -1, group->tabInsertionIndexAt(globalPos), group->order.size(), false, false, true, false);
    hit.group = group;
    hit.owner = this;
    return hit;
}

void PanelColumn::openIconFlyout(const QString& objectName, const QPoint& globalPos,
                                 bool activateGroup)
{
    // The same icon toggles its flyout closed; another icon in the same column
    // replaces it. A column owns at most one flyout.
    if (flyout_ && flyout_->isVisible() && flyoutName_ == objectName) {
        closeIconFlyout();
        return;
    }
    closeIconFlyout();
    PanelGroup* group = resolveFlyoutGroup(objectName);
    if (!group) {
        return;
    }
    // `Auto-Show Hidden Panels`: opening a hidden panel's icon reveals it.
    if (autoShowHidden_ && !group->isPanelVisible(objectName)) {
        // The pressed strip button must survive its own click handler.
        restoreClosedTabs(group);
        group->setPanelVisible(objectName, true);
        emit stateChanged();
    }
    if (activateGroup && host_) {
        host_->activatePanelGroup(group);
    }
    // The clicked panel is the group's active tab.
    group->setCurrentPanel(objectName);
    ensureFlyout();
    flyoutGroup_ = group;
    flyoutName_ = objectName;
    // Phase 7: a compact icon in a float opens the same flyout; remember the
    // overlay to return the group to on close.
    flyoutFloat_ = floatForGroup(group);
    // Capture the anchor before the group is reparented: a floating row's icon
    // button moves into the flyout with the group, so it cannot be used later.
    if (PanelFloat* origin = flyoutFloat_) {
        flyoutAnchorRect_ =
            QRect(origin->mapToGlobal(QPoint(0, 0)), origin->size());
    } else if (QToolButton* button = flyoutButtonFor(objectName)) {
        flyoutAnchorRect_ =
            QRect(button->mapToGlobal(QPoint(0, 0)), button->size());
    } else {
        flyoutAnchorRect_ =
            QRect(globalPos - QPoint(Theme::scaled(kIconButtonSize), 0),
                  QSize(Theme::scaled(kIconButtonSize), Theme::scaled(kIconButtonSize)));
    }
    // A collapsed group's icon row is not the panel content the flyout shows;
    // remember the state and expand it only after it is in the flyout, so the
    // origin float is not expanded into a ghost.
    flyoutWasCollapsed_ = group->isCollapsedToIcons();
    // Detach the whole group from the column splitter, then host it in the
    // flyout: one reparent out, one back on close, never two parents.
    group->setParent(nullptr);
    flyoutLayout_->addWidget(group);
    if (flyoutWasCollapsed_) {
        group->setCollapsedToIcons(false);
    }
    // A floating group keeps its own top bar while collapsed; the flyout is the
    // only header while it hosts the group.
    group->setFloating(false);
    group->setFlyout(true);
    group->setVisible(true);
    if (PanelFloat* origin = flyoutFloat_) {
        origin->hide();
    }
    setActiveIcon(objectName);
    QSize size = group->sizeHint().expandedTo(QSize(PanelFloat::kFloatMinWidth, 180));
    if (size.width() > 480) {
        size.setWidth(480);
    }
    flyout_->setResizeEdge(flyoutSide() == QStringLiteral("left"));
    flyout_->resize(size);
    placeFlyout(flyoutAnchorRect_, flyout_->size());
    flyout_->show();
    flyout_->raise();
    if (PanelFloat::overlayUsesTopLevel()) {
        // The History panel's shortcuts need keyboard focus in the flyout.
        flyout_->activateWindow();
    }
}

PanelGroup* PanelColumn::resolveFlyoutGroup(const QString& objectName) const
{
    if (PanelGroup* group = groupForPanel(objectName)) {
        return group;
    }
    // Phase 7: a compact icon row belongs to a live float, whose group has left
    // `groups()`. The flyout hosts that same group; it is not a second flyout.
    for (PanelFloat* floatWindow : overlays()) {
        PanelGroup* group = floatWindow ? floatWindow->group() : nullptr;
        if (group && group->containsPanel(objectName)) {
            return group;
        }
    }
    return nullptr;
}

QString PanelColumn::flyoutSide() const
{
    // M43: the inner side generalises to N columns from the column's own
    // layout side (right column => flyout to its left, left column => to its
    // right), not from the window-edge heuristic.
    return side() == PanelSide::Right ? QStringLiteral("left") : QStringLiteral("right");
}

void PanelColumn::placeFlyout(const QRect& buttonGlobalRect, const QSize& size)
{
    if (!flyout_) {
        return;
    }
    // M43: use the button's actual global rect. For a right-hand column the
    // flyout sits flush to the left of the button (its inner edge); for a
    // left-hand column, to the right. The screen clamp bounds only the inner
    // coordinate, so it can never push the flyout across to the outer side.
    const bool innerLeft = flyoutSide() == QStringLiteral("left");
    int x = innerLeft ? buttonGlobalRect.left() - size.width()
                      : buttonGlobalRect.right() + 1;
    int y = buttonGlobalRect.top();
    QScreen* screen = window() ? window()->screen()
                               : QGuiApplication::screenAt(buttonGlobalRect.center());
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen) {
        const QRect avail = screen->availableGeometry();
        x = qBound(avail.left(), x, avail.right() - size.width() + 1);
        y = qBound(avail.top(), y, avail.bottom() - size.height() + 1);
    }
    if (PanelFloat::overlayUsesTopLevel()) {
        flyout_->move(x, y);
        return;
    }
    // A child overlay moves in parent-relative coordinates and is clipped to
    // the frame rect, so convert and clamp there.
    QWidget* host = flyout_->parentWidget();
    if (!host) {
        return;
    }
    const QPoint local = host->mapFromGlobal(QPoint(x, y));
    const int maxX = qMax(0, host->width() - size.width());
    const int maxY = qMax(0, host->height() - size.height());
    flyout_->move(qBound(0, local.x(), maxX), qBound(0, local.y(), maxY));
}

void PanelColumn::reclampFlyout()
{
    if (!flyout_ || !flyout_->isVisible()) {
        return;
    }
    if (!PanelFloat::overlayUsesTopLevel()) {
        QWidget* host = flyout_->parentWidget();
        if (host) {
            const QSize size = flyout_->size().boundedTo(host->size()).expandedTo(
                flyout_->minimumSize());
            flyout_->resize(size);
        }
    }
    if (Column::iconic && !flyoutFloat_) {
        if (const auto* button = stripButtonFor(flyoutName_)) {
            flyoutAnchorRect_ = QRect(button->mapToGlobal(QPoint()), button->size());
        }
    }
    placeFlyout(flyoutAnchorRect_, flyout_->size());
}

QToolButton* PanelColumn::flyoutButtonFor(const QString& objectName) const
{
    if (QToolButton* button = stripButtonFor(objectName)) {
        return button;
    }
    for (PanelGroup* group : groups()) {
        if (!group) {
            continue;
        }
        if (QToolButton* button =
                group->findChild<QToolButton*>(QStringLiteral("panelGroupIcon_") + objectName)) {
            return button;
        }
    }
    // Phase 7: the compact icon may belong to a live float rather than a docked
    // group; anchor the flyout to that button too.
    for (PanelFloat* floatWindow : overlays()) {
        PanelGroup* group = floatWindow ? floatWindow->group() : nullptr;
        if (!group) {
            continue;
        }
        if (QToolButton* button =
                group->findChild<QToolButton*>(QStringLiteral("panelGroupIcon_") + objectName)) {
            return button;
        }
    }
    return nullptr;
}

void PanelColumn::setActiveIcon(const QString& objectName)
{
    activeIconName_ = objectName;
    if (Column::iconic && flyout_ && flyoutGroup_ && !flyoutFloat_) {
        flyout_->watchRailButton(this, stripButtonFor(objectName));
    }
    if (!iconStrip_) {
        return;
    }
    for (QToolButton* button : iconStrip_->findChildren<QToolButton*>()) {
        if (button && button->objectName().startsWith(QStringLiteral("panelIcon_"))) {
            button->setChecked(
                button->objectName().mid(QStringLiteral("panelIcon_").size()) == objectName);
        }
    }
}

void PanelColumn::closeIconFlyout()
{
    if (flyout_ && flyout_->isVisible()) {
        flyout_->hide();
    } else {
        restoreFlyoutGroup();
    }
}

void PanelColumn::detachFlyoutForDrag(PanelGroup* group)
{
    if (!flyoutGroup_ || flyoutGroup_ != group) {
        return;
    }
    flyoutGroup_ = nullptr;
    flyoutName_.clear();
    flyoutFloat_ = nullptr;
    flyoutWasCollapsed_ = false;
    group->setFlyout(false);
    if (flyoutLayout_) {
        flyoutLayout_->removeWidget(group);
    }
    if (flyout_) {
        flyout_->hide();
    }
    setActiveIcon(QString());
}

QWidget* PanelColumn::iconFlyoutResizeGripForTest() const
{
    return flyout_ ? flyout_->resizeGripForTest() : nullptr;
}

void PanelColumn::restoreFlyoutGroup()
{
    if (!flyoutGroup_ || restoringFlyout_) {
        return;
    }
    restoringFlyout_ = true;
    PanelGroup* group = flyoutGroup_;
    PanelFloat* originFloat = flyoutFloat_;
    const bool wasCollapsed = flyoutWasCollapsed_;
    flyoutGroup_ = nullptr;
    flyoutName_.clear();
    flyoutFloat_ = nullptr;
    flyoutWasCollapsed_ = false;
    group->setFlyout(false);
    if (group->parentWidget() != flyout_) {
        // A drag rehomed the group (e.g. tore it off) before the flyout hid;
        // leave it where it went rather than stealing it back.
        restoringFlyout_ = false;
        setActiveIcon(QString());
        return;
    }
    if (flyoutLayout_) {
        flyoutLayout_->removeWidget(group);
    }
    if (originFloat) {
        // Phase 7: the compact icon opened this flyout, so the group goes back
        // into its overlay (not the splitter), re-collapsed, exactly once.
        group->setParent(nullptr);
        originFloat->setContent(group);
        group->setVisible(true);
        group->setFloating(true);
        originFloat->show();
        originFloat->raise();
        if (wasCollapsed) {
            group->setCollapsedToIcons(true);
        }
        originFloat->syncToContent();
        wireGroup(group);
        restoringFlyout_ = false;
        setActiveIcon(QString());
        if (!suppressColumnCleanup_) {
            maybeRemoveSelf();
        }
        return;
    }
    // The group stayed in `groups()` while popped; only its widget parent
    // changed. Merging an earlier source can shift the destination's slot.
    const int index = groups().indexOf(group);
    group->setParent(nullptr);
    splitter_->insertWidget(qBound(0, index, splitter_->count()), group);
    splitter_->setStretchFactor(qBound(0, index, splitter_->count()), 1);
    group->setFloating(false);
    group->setVisible(!group->visibleTitles().isEmpty());
    wireGroup(group);
    // A docked compact group was expanded only for the flyout; put the icon row
    // back on close.
    if (wasCollapsed) {
        group->setCollapsedToIcons(true);
    }
    restoringFlyout_ = false;
    setActiveIcon(QString());
    // `Auto-Collapse Iconic Panels`: once an icon flyout closes, return the
    // column to the iconic strip rather than leaving it expanded.
    if (autoCollapseIconic_ && !Column::iconic) {
        setRailMode(true);
    }
    if (!suppressColumnCleanup_) {
        maybeRemoveSelf();
    }
}

QToolButton* PanelColumn::stripButtonFor(const QString& objectName) const
{
    if (!iconStrip_) {
        return nullptr;
    }
    return iconStrip_
        ->findChild<QToolButton*>(QStringLiteral("panelIcon_") + objectName);
}

} // namespace pictura
