#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QThreadPool>
#include <QtCore/QVector>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>
#include <functional>

class QComboBox;
class QFileSystemModel;
class QMenu;
class QLabel;
class QLineEdit;
class QListView;
class QListWidget;
class QSlider;
class QSplitter;
class QTimer;
class QToolButton;
class QTreeView;
class QTreeWidget;

namespace pictura {

class FileFilterProxyModel;
class FilesModel;

// Window > Panels > Files: the native replacement for Bridge/Mini Bridge
// (AUTO-014). It browses the local filesystem with a favorites sidebar, folder
// tree, thumbnail grid, preview and read-only metadata, and opens/places files
// through the existing document commands.
class FilesPanel : public QWidget {
    Q_OBJECT

public:
    explicit FilesPanel(QWidget* parent = nullptr);
    ~FilesPanel() override;

    void applyPreferences();
    void navigateTo(const QString& folder, bool recordHistory = true);
    QString currentFolder() const { return currentFolder_; }
    QStringList selectedPaths() const;
    QStringList selectedFilePaths() const;
    void refresh();
    void setPreviewPaneVisible(bool visible);

    void openSelected();
    void placeSelected();
    void openSelectedAsSmartObject();
    void revealSelected();

    void addFavorite(const QString& path);
    void removeFavorite(const QString& path);
    QStringList favorites() const { return favorites_; }

    FilesModel* modelForTest() const { return model_; }
    FileFilterProxyModel* proxyForTest() const { return proxy_; }
    QListView* gridForTest() const { return grid_; }
    QTreeView* folderTreeForTest() const { return tree_; }
    QListWidget* favoritesForTest() const { return favoritesList_; }
    QLabel* previewForTest() const { return preview_; }
    QTreeWidget* metadataForTest() const { return metadata_; }
    QLineEdit* pathEditForTest() const { return pathEdit_; }
    QLineEdit* filterForTest() const { return filterEdit_; }
    QComboBox* sortForTest() const { return sortCombo_; }
    QSlider* sizeSliderForTest() const { return sizeSlider_; }
    QLabel* statusForTest() const { return status_; }
    QImage previewImageForTest() const { return previewImage_; }
    QMenu* contextMenuForTest();

signals:
    void openRequested(const QStringList& paths);
    void placeRequested(const QStringList& paths);
    void openAsSmartObjectRequested(const QString& path);
    void revealRequested(const QString& path);
    void statusMessage(const QString& message);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void buildUi();
    void populateFavorites();
    void updateHistoryButtons();
    void updateGridMetrics();
    void updatePreview();
    void updatePreviewPixmap();
    void populateFileInfo(const QString& path, bool isDir);
    void applySort();
    void applyThumbnailSize();
    void ensureFolderTree();
    void startInitialNavigation();
    bool goTo(const QString& folder, bool recordHistory);
    void savePreference(const std::function<void(struct Preferences&)>& mutate);
    QMenu* buildGridMenu(QWidget* parent);
    void showGridContextMenu(const QPoint& pos);

    FilesModel* model_ = nullptr;
    FileFilterProxyModel* proxy_ = nullptr;
    QFileSystemModel* treeModel_ = nullptr;
    QTreeView* tree_ = nullptr;
    QListWidget* favoritesList_ = nullptr;
    QListView* grid_ = nullptr;
    QLabel* preview_ = nullptr;
    QTreeWidget* metadata_ = nullptr;
    QSplitter* splitter_ = nullptr;
    QLineEdit* pathEdit_ = nullptr;
    QLineEdit* filterEdit_ = nullptr;
    QComboBox* sortCombo_ = nullptr;
    QToolButton* orderButton_ = nullptr;
    QToolButton* backButton_ = nullptr;
    QToolButton* forwardButton_ = nullptr;
    QToolButton* upButton_ = nullptr;
    QToolButton* refreshButton_ = nullptr;
    QToolButton* favoriteButton_ = nullptr;
    QSlider* sizeSlider_ = nullptr;
    QTimer* thumbnailTimer_ = nullptr;
    QLabel* status_ = nullptr;
    QWidget* previewPane_ = nullptr;

    QString currentFolder_;
    QStringList history_;
    int historyIndex_ = -1;
    QStringList favorites_;
    QString startLocation_;
    QString initialFolder_;
    int thumbnailSize_ = 128;
    bool loadingPrefs_ = false;
    bool sizedSplitter_ = false;
    bool initialNavigationPending_ = false;
    QThreadPool pool_;
    quint64 previewGeneration_ = 0;
    QImage previewImage_;
};

} // namespace pictura
