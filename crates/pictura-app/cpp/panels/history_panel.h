#pragma once

#include "panel_content.h"

#include <QtCore/QObject>
#include <QtCore/QString>

class QEvent;
class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace pictura {

class CommandRegistry;
class PictureView;

class HistoryPanel : public PanelContent {
    Q_OBJECT

public:
    struct Target {
        bool snapshot = false;
        int index = -1;
        bool valid() const { return index >= 0; }
    };

    explicit HistoryPanel(QWidget* parent = nullptr);

    void setView(PictureView* view) override;
    bool historyRevisionChanged() const;
    void setCommandRegistry(CommandRegistry* registry) { registry_ = registry; }

    // Phase D: run a wired History per-widget menu entry by its action id.
    // Returns false for ids this panel does not own.
    bool performPanelMenuAction(const QString& actionId);

    // The selected snapshot/state row, or the current state when none is
    // selected.
    Target selectedTarget() const;

    // Clear History: plain keeps named snapshots; purge drops them too.
    void clearHistory(bool purge);
    void openHistoryOptions();

    bool autoFirstSnapshot() const { return autoFirstSnapshot_; }
    bool autoSnapshotOnSave() const { return autoSnapshotOnSave_; }
    void setOptionsForTest(bool autoFirst, bool autoSave, bool nonLinear, bool showDialog,
                           bool visibilityUndoable);

protected:
    // A press in the left (icon) column chooses the History Brush source
    // instead of jumping to the state.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void refreshContent() override;
    void activate(QListWidgetItem* item);
    void createSnapshot(bool prompt);
    void applyOptionsToView();
    void persistOptions();

    PictureView* view_ = nullptr;
    CommandRegistry* registry_ = nullptr;
    QListWidget* list_ = nullptr;
    quint64 displayedRevision_ = 0;
    QPushButton* snapshotButton_ = nullptr;
    bool autoFirstSnapshot_ = true;
    bool autoSnapshotOnSave_ = false;
    bool allowNonLinear_ = false;
    bool showSnapshotDialog_ = false;
    bool visibilityUndoable_ = false;
};

} // namespace pictura
