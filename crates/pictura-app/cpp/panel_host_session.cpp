#include "panel_host.h"

#include "panels/measurement_log_panel.h"
#include "panels/panel_group.h"
#include "panels/swatches_panel.h"
#include "session.h"

#include <QtCore/QRect>
#include <QtCore/QTimer>
#include <QtWidgets/QSplitter>

#include <algorithm>

namespace pictura {
namespace {

bool legacyMeasurementLogVisible(const SessionState& state)
{
    const QJsonValue name(QStringLiteral("measurementLogPanel"));
    const auto visible = [&name](const QJsonArray& groups) {
        for (const auto& group : groups) {
            if (group.toObject().value(QStringLiteral("visible")).toArray().contains(name)) {
                return true;
            }
        }
        return false;
    };
    if (!sessionHasColumnLayout(state)) {
        return visible(state.panelGroups);
    }
    for (const auto& column : state.panelColumns) {
        if (visible(column.toObject().value(QStringLiteral("groups")).toArray())) {
            return true;
        }
    }
    return false;
}

} // namespace

void PanelHost::restoreMeasurementLogFooter(const SessionState& state)
{
    if (!footerColumn_) {
        return;
    }
    measurementLogPanel_->setAutoDisplay(state.measurementLogAutoDisplay);
    if (state.measurementLogHeight > 0) {
        measurementLogHeight_ = qMin(state.measurementLogHeight, QWIDGETSIZE_MAX);
    }
}

void PanelHost::saveState(SessionState& state)
{
    if (panelColumn_) {
        const bool iconic = panelColumn_->railMode();
        state.panelRailMode = iconic ? QStringLiteral("iconic") : QStringLiteral("normal");
        // Keep the last normal-mode width; an iconic column has no width of its
        // own, so the loaded value survives unchanged.
        if (!iconic) {
            const int remembered = panelColumn_->persistedWidth();
            if (remembered > 0) {
                state.railWidth = remembered;
            }
        }
        state.autoCollapseIconic = panelColumn_->autoCollapseIconic();
        state.autoShowHidden = panelColumn_->autoShowHidden();
        // Legacy flat mirror of the primary column kept for older stores.
        state.panelGroups = panelColumn_->savePanelState();
    }
    // v9: the ordered per-column layout, in central-splitter order.
    state.panelColumns = serializeWorkspaceLayout();
    if (footerColumn_) {
        state.measurementLogOpen = isPanelVisible(measurementLogPanel_->objectName());
        state.measurementLogAutoDisplay = measurementLogPanel_->autoDisplay();
        state.measurementLogHeight = footerColumn_->isVisible()
            ? footerColumn_->height() : measurementLogHeight_;
    }
}

void PanelHost::applyPanelSession(const SessionState& state)
{
    if (!panelColumn_) {
        return;
    }
    restoringPanelSession_ = true;
    restoreMeasurementLogFooter(state);
    // A new session apply supersedes any float restore still waiting for show.
    pendingFloatRestores_.clear();

    if (!sessionHasColumnLayout(state)) {
        activeGroup_.clear();
        // No per-column layout: keep the legacy flat-state behaviour and reset
        // the tools column to its default left slot.
        const QList<PanelColumn*> live = allPanelColumns();
        for (PanelColumn* column : live) {
            if (column) {
                column->closeFlyout();
            }
        }
        for (PanelColumn* column : live) {
            if (column) {
                column->redockGroupFloats();
            }
        }
        for (PanelColumn* column : live) {
            if (!column || !column->isColumnFloating()) {
                continue;
            }
            column->cancelColumnFloat();
            if (centerSplitter_->indexOf(column) < 0) {
                insertColumn(centerSplitter_->count(), column);
            }
            column->setVisible(!panelsHidden_);
        }
        clearDynamicColumns();
        panelColumn_->restorePanelState(state.panelGroups);
        panelColumn_->setRailMode(state.panelRailMode == QStringLiteral("iconic"));
        panelColumn_->setRestoredWidth(state.railWidth > 0
                                           ? state.railWidth
                                           : PanelColumn::defaultNormalWidth());
        bool anyVisible = false;
        for (PanelGroup* group : panelColumn_->groups()) {
            if (!group) {
                continue;
            }
            const bool visible = !group->visibleTitles().isEmpty();
            group->setVisible(visible);
            anyVisible = anyVisible || visible;
        }
        if (anyVisible) {
            panelColumn_->setVisible(!panelsHidden_);
        }
        if (toolsColumn_ && centerSplitter_) {
            toolsColumn_->cancelColumnFloat();
            panelLayout_.remove(toolsColumn_);
            toolsColumn_->setParent(nullptr);
            insertColumn(0, toolsColumn_);
            toolsColumn_->setVisible(!panelsHidden_);
            reapplyColumnStretch();
        }
        for (PanelColumn* column : allPanelColumns()) {
            if (column) {
                column->setAutoCollapseIconic(state.autoCollapseIconic);
                column->setAutoShowHidden(state.autoShowHidden);
            }
        }
        if (footerColumn_) {
            footerColumn_->showPanel(measurementLogPanel_->objectName(),
                                     state.measurementLogHeight > 0 ? state.measurementLogOpen
                                                                    : legacyMeasurementLogVisible(state));
        }
        restoringPanelSession_ = false;
        updateFooterVisibility();
        if (footerColumn_ && !footerColumn_->isHidden()) {
            resizeMeasurementLogFooter();
        }
        return;
    }

    // Normalise pre-v7/v8 entries before the one layout builder runs. The first
    // right-hand column is the primary: it inherits the legacy railWidth; every
    // other column gets the default normal width.
    QJsonArray layout = state.panelColumns;
    const bool hasFooter = std::any_of(layout.cbegin(), layout.cend(), [](const QJsonValue& value) {
        return value.toObject().value(QStringLiteral("side")).toString() == QStringLiteral("bottom");
    });
    if (footerColumn_ && !hasFooter) {
        const QString name = measurementLogPanel_->objectName();
        const bool open = state.measurementLogHeight > 0 ? state.measurementLogOpen
                                                         : legacyMeasurementLogVisible(state);
        layout.append(QJsonObject{
            {QStringLiteral("side"), QStringLiteral("bottom")},
            {QStringLiteral("groups"), QJsonArray{QJsonObject{
                {QStringLiteral("order"), QJsonArray{name}},
                {QStringLiteral("visible"), open ? QJsonArray{name} : QJsonArray{}},
            }}},
        });
    }
    const auto entries = PanelLayoutModel::restore(
        layout, state.panelRailMode, state.railWidth, PanelColumn::defaultNormalWidth());
    applyLayout(entries, false, {});

    // regroupAndApply creates fresh columns; re-apply the legacy global flags to
    // every docked and floating column.
    for (PanelColumn* column : allPanelColumns()) {
        if (!column) {
            continue;
        }
        column->setAutoCollapseIconic(state.autoCollapseIconic);
        column->setAutoShowHidden(state.autoShowHidden);
    }

    // The tools entry is skipped by regroupAndApply (workspace apply must leave
    // Tools untouched), so place it here and restore a floating Tools overlay
    // only on the session path.
    const auto tools = std::find_if(entries.cbegin(), entries.cend(),
                                    [](const auto& entry) { return entry.tools; });
    const bool toolsRight = tools != entries.cend() && tools->logicalSide == PanelSide::Right;
    if (toolsColumn_ && centerSplitter_) {
        toolsColumn_->cancelColumnFloat();
        panelLayout_.remove(toolsColumn_);
        toolsColumn_->setParent(nullptr);
        const int at = toolsRight ? centerSplitter_->count() : 0;
        insertColumn(at, toolsColumn_);
        toolsColumn_->setVisible(!panelsHidden_);
        if (toolsColumn_->toolsContentForTest()) {
            toolsColumn_->refreshToolsWidth();
        }
        reapplyColumnStretch();
        if (tools != entries.cend() && tools->detached && tools->floatGeometry.isValid()) {
            queueOrRestoreFloat(toolsColumn_, nullptr, tools->floatGeometry);
        }
    }

    restoringPanelSession_ = false;
    updateFooterVisibility();
    if (footerColumn_ && !footerColumn_->isHidden()) {
        resizeMeasurementLogFooter();
        if (!documentSplitter_->isVisible()) {
            QTimer::singleShot(0, this, [this] {
                if (!footerColumn_->isHidden()) {
                    resizeMeasurementLogFooter();
                }
            });
        }
    }
}

}
