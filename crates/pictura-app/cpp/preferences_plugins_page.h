#pragma once

#include <QtCore/QString>
#include <QtWidgets/QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

namespace pictura {

// Edit > Preferences > Plug-ins: the Additional Plug-ins Folder chooser, a
// reload action and the `~` suppression note.
class PluginsPreferencesPage final : public QWidget {
    Q_OBJECT

public:
    explicit PluginsPreferencesPage(QWidget* parent = nullptr);

    void setAdditionalFolder(const QString& path);
    QString additionalFolder() const;
    QString noteForTest() const;

signals:
    void folderChanged(const QString& path);
    void reloadRequested();
    void manageRequested();

private:
    QLineEdit* folder_ = nullptr;
    QPushButton* choose_ = nullptr;
    QPushButton* reload_ = nullptr;
    QPushButton* manage_ = nullptr;
    QLabel* note_ = nullptr;
};

} // namespace pictura
