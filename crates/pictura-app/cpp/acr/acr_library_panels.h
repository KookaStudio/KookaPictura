#pragma once

// The Presets and Snapshots tabs: built-in named looks over the shared
// AcrSettings map, and in-dialog snapshot save/restore of the full settings
// text. Both emit `settingsReplaced()` so the dialog refreshes its controls.

#include "acr_panels.h"

#include <QtCore/QStringList>
#include <QSet>

class QListWidget;
class QPushButton;

namespace pictura {

class AcrPresetsPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrPresetsPanel(AcrSettings* settings, QWidget* parent = nullptr);

    QStringList presetNames() const;
    bool applyPreset(const QString& name);
    bool savePreset(const QString& path, const QSet<int>& groups = { }) const;
    bool loadPreset(const QString& path);
    QListWidget* listForTest() const { return list_; }

private:
    QListWidget* list_ = nullptr;
};

class AcrSnapshotsPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrSnapshotsPanel(AcrSettings* settings, QWidget* parent = nullptr);

    int snapshotCount() const { return names_.size(); }
    QString saveSnapshot(const QString& name = { });
    bool restoreSnapshot(int index);
    void renameSnapshot(int index, const QString& name);
    void updateSnapshot(int index);
    QByteArray serialize() const;
    void deserialize(const QByteArray& data);
    void persist(const QString& path) const;
    void load(const QString& path);
    QListWidget* listForTest() const { return list_; }
    QPushButton* saveButtonForTest() const { return save_; }

private:
    void refreshList();

    QListWidget* list_ = nullptr;
    QPushButton* save_ = nullptr;
    QPushButton* delete_ = nullptr;
    QStringList names_;
    QStringList encodings_;
    int nextNumber_ = 1;
};

} // namespace pictura
