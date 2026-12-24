#pragma once

#include "preset_store.h"

#include <QtWidgets/QDialog>

class QComboBox;
class QListView;
class QMenu;

namespace pictura {

class PresetListModel;

class PresetManager : public QDialog {
    Q_OBJECT

public:
    explicit PresetManager(PresetStore& store, PresetType type = PresetType::Brushes,
                           QWidget* parent = nullptr);
    void runLibraryAction(const QString& action);
    void importFile(QString path, bool replace, bool offerSaveFirst = false);
    void exportFile(QString path, bool selectionOnly = true);

private:
    PresetType type() const;
    void changePage();
    void changeDisplay();
    void pickImport(bool replace, bool offerSaveFirst = false);
    void reclaimFocus();
    void cancelImport();
    void saveSet(const QString& format = {});
    QString pickFormattedSave(const QString& format);
    bool confirmSwatchReplacement(quint64 request);
    void resetType();
    void buildLibraryMenu();

    PresetStore& store_;
    QComboBox* type_ = nullptr;
    QComboBox* display_ = nullptr;
    QListView* list_ = nullptr;
    QMenu* menu_ = nullptr;
    PresetListModel* model_ = nullptr;
    PresetType importType_ = PresetType::Brushes;
    quint64 importRequest_ = 0;
};

void openPresetManager(QWidget* parent, PresetType type = PresetType::Brushes,
                       const QString& action = {});
void pickCustomShapeLibrary(QWidget* parent, bool replace);
void saveCustomShapeLibrary(QWidget* parent, PresetRows rows);

} // namespace pictura
