#include "layers_panel.h"

#include "layers_filter_bar.h"
#include "layers_filter_proxy.h"
#include "layers_panel_model.h"
#include "layers_tree_view.h"

#include <functional>

namespace pictura {

void LayersPanel::expandMatchingGroups()
{
    std::function<void(const QModelIndex&)> walk = [this, &walk](const QModelIndex& parent) {
        const int rows = model_->rowCount(parent);
        for (int row = 0; row < rows; ++row) {
            const QModelIndex child = model_->index(row, 0, parent);
            if (model_->rowCount(child) == 0) {
                continue;
            }
            if (proxy_->hasMatchingDescendant(child)) {
                const QModelIndex proxyIndex = proxyIndexForPath(child.data(PathRole).toString());
                if (proxyIndex.isValid()) {
                    tree_->expand(proxyIndex);
                }
            }
            walk(child);
        }
    };
    walk(QModelIndex());
}

void LayersPanel::applyFilter(const LayerFilter& filter)
{
    if (!proxy_) {
        return;
    }
    const bool wasApplying = applyingTarget_;
    applyingTarget_ = true;
    LayerFilter effective = filter;
    const bool wasIsolated = proxy_->filter().enabled && proxy_->filter().selected;
    const bool nowIsolated = effective.enabled && effective.selected;
    if (nowIsolated && !wasIsolated) {
        // A new isolation session: capture the current selection as the fixed
        // set. Re-entering after a release or a toggle-off re-captures rather
        // than resuming a stale or empty set.
        const QStringList paths = targetPaths();
        isolatedPaths_ = QSet<QString>(paths.begin(), paths.end());
    }
    effective.selectedPaths = isolatedPaths_;
    proxy_->setFilter(effective);
    if (effective.enabled && proxy_->hasActiveCriteria()) {
        expandMatchingGroups();
    } else {
        for (const QString& path : expandedPaths()) {
            const QModelIndex index = proxyIndexForPath(path);
            if (index.isValid()) {
                tree_->expand(index);
            }
        }
    }
    applyTargetSelection();
    applyingTarget_ = wasApplying;
    syncControls();
}

void LayersPanel::enterIsolation()
{
    const QStringList paths = targetPaths();
    // Isolating nothing would blank the panel; leave the filter as it is.
    if (paths.isEmpty()) {
        return;
    }
    isolatedPaths_ = QSet<QString>(paths.begin(), paths.end());
    if (filterBar_) {
        filterBar_->activateSelected();
    }
}

void LayersPanel::releaseIsolation()
{
    isolatedPaths_.clear();
    if (filterBar_) {
        filterBar_->setFilterEnabled(false);
    }
}

bool LayersPanel::isolationActive() const
{
    return proxy_ && proxy_->filter().enabled && proxy_->filter().selected;
}

void LayersPanel::releaseIsolationFor(const QString& path)
{
    isolatedPaths_.remove(path);
    // Keep the panel selection within the reduced set (in its existing order,
    // so the new current row is deterministic), then re-filter.
    QStringList remaining;
    for (const QString& selected : targetPaths()) {
        if (isolatedPaths_.contains(selected)) {
            remaining.push_back(selected);
        }
    }
    if (remaining.isEmpty()) {
        releaseIsolation();
        return;
    }
    selectPaths(remaining, remaining.first());
    if (proxy_) {
        applyFilter(proxy_->filter());
    }
}

} // namespace pictura
