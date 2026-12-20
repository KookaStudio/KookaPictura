#include "files_panel.h"

#include "files_model.h"
#include "preferences.h"

#include "api/engine_bridge.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QMetaObject>
#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtGui/QFileSystemModel>
#include <QtGui/QKeyEvent>
#include <QtGui/QResizeEvent>
#include <QtGui/QShowEvent>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListView>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

class FileGridView : public QListView {
public:
    explicit FileGridView(QWidget* parent = nullptr)
        : QListView(parent)
    {
        setViewMode(QListView::IconMode);
        setResizeMode(QListView::Adjust);
        setMovement(QListView::Static);
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        setWordWrap(true);
        setTextElideMode(Qt::ElideMiddle);
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setUniformItemSizes(false);
    }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            && currentIndex().isValid()) {
            emit activated(currentIndex());
            event->accept();
            return;
        }
        QListView::keyPressEvent(event);
    }
};

QString humanSize(qint64 bytes)
{
    if (bytes < 1024) {
        return QObject::tr("%1 B").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QObject::tr("%1 KiB").arg(double(bytes) / 1024.0, 0, 'f', 1);
    }
    if (bytes < 1024 * 1024 * 1024) {
        return QObject::tr("%1 MiB").arg(double(bytes) / (1024.0 * 1024.0), 0, 'f', 1);
    }
    return QObject::tr("%1 GiB").arg(double(bytes) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}

} // namespace

FilesPanel::FilesPanel(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("filesPanel"));
    setWindowTitle(tr("Files"));
    pool_.setMaxThreadCount(2);
    buildUi();
    applyPreferences();
}

FilesPanel::~FilesPanel()
{
    pool_.clear();
    pool_.waitForDone();
}

void FilesPanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(4);

    auto* toolbar = new QHBoxLayout();
    toolbar->setSpacing(2);
    auto makeButton = [this, toolbar](const QString& name, const QString& text, const QString& tip) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setText(text);
        button->setToolTip(tip);
        button->setAutoRaise(true);
        toolbar->addWidget(button);
        return button;
    };
    backButton_ = makeButton(QStringLiteral("filesBack"), QStringLiteral("◀"), tr("Back"));
    forwardButton_ =
        makeButton(QStringLiteral("filesForward"), QStringLiteral("▶"), tr("Forward"));
    upButton_ = makeButton(QStringLiteral("filesUp"), QStringLiteral("▲"), tr("Up"));
    pathEdit_ = new QLineEdit(this);
    pathEdit_->setObjectName(QStringLiteral("filesPath"));
    pathEdit_->setPlaceholderText(tr("Folder path"));
    toolbar->addWidget(pathEdit_, 1);
    refreshButton_ =
        makeButton(QStringLiteral("filesRefresh"), QStringLiteral("↻"), tr("Refresh"));
    favoriteButton_ = makeButton(QStringLiteral("filesAddFavorite"), QStringLiteral("★"),
                                 tr("Add Current Folder to Favorites"));
    root->addLayout(toolbar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName(QStringLiteral("filesSplitter"));
    splitter_ = splitter;
    root->addWidget(splitter, 1);

    auto* leftSplitter = new QSplitter(Qt::Vertical, splitter);
    leftSplitter->setObjectName(QStringLiteral("filesNavigation"));
    leftSplitter->setMinimumWidth(50);
    leftSplitter->setMaximumWidth(130);
    favoritesList_ = new QListWidget(leftSplitter);
    favoritesList_->setObjectName(QStringLiteral("filesFavorites"));
    favoritesList_->setToolTip(tr("Favorites and standard folders"));
    favoritesList_->setContextMenuPolicy(Qt::CustomContextMenu);
    favoritesList_->setMinimumWidth(50);
    favoritesList_->setMaximumWidth(140);
    tree_ = new QTreeView(leftSplitter);
    tree_->setObjectName(QStringLiteral("filesFolderTree"));
    tree_->setHeaderHidden(true);
    leftSplitter->addWidget(favoritesList_);
    leftSplitter->addWidget(tree_);
    leftSplitter->setStretchFactor(1, 1);

    auto* center = new QWidget(splitter);
    center->setMinimumWidth(50);
    auto* centerLayout = new QVBoxLayout(center);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(2);
    auto* controls = new QHBoxLayout();
    controls->setSpacing(4);
    filterEdit_ = new QLineEdit(center);
    filterEdit_->setObjectName(QStringLiteral("filesFilter"));
    filterEdit_->setPlaceholderText(tr("Filter"));
    filterEdit_->setClearButtonEnabled(true);
    controls->addWidget(filterEdit_, 1);
    sortCombo_ = new QComboBox(center);
    sortCombo_->setObjectName(QStringLiteral("filesSort"));
    sortCombo_->addItem(tr("Name"), FilesModel::NameRole);
    sortCombo_->addItem(tr("Date Modified"), FilesModel::ModifiedRole);
    sortCombo_->addItem(tr("Size"), FilesModel::SizeRole);
    sortCombo_->addItem(tr("Type"), FilesModel::TypeRole);
    sortCombo_->addItem(tr("Rating"), FilesModel::RatingRole);
    controls->addWidget(sortCombo_);
    orderButton_ = new QToolButton(center);
    orderButton_->setObjectName(QStringLiteral("filesSortOrder"));
    orderButton_->setText(QStringLiteral("↑"));
    orderButton_->setToolTip(tr("Ascending"));
    orderButton_->setAutoRaise(true);
    controls->addWidget(orderButton_);
    sizeSlider_ = new QSlider(Qt::Horizontal, center);
    sizeSlider_->setObjectName(QStringLiteral("filesThumbnailSize"));
    sizeSlider_->setRange(64, 512);
    sizeSlider_->setFixedWidth(90);
    sizeSlider_->setToolTip(tr("Thumbnail size"));
    controls->addWidget(sizeSlider_);
    centerLayout->addLayout(controls);

    auto* grid = new FileGridView(center);
    grid_ = grid;
    grid_->setObjectName(QStringLiteral("filesGrid"));
    grid_->setMinimumWidth(60);
    model_ = new FilesModel(this);
    proxy_ = new FileFilterProxyModel(this);
    proxy_->setSourceModel(model_);
    grid_->setModel(proxy_);
    grid_->setContextMenuPolicy(Qt::CustomContextMenu);
    centerLayout->addWidget(grid_, 1);
    status_ = new QLabel(center);
    status_->setObjectName(QStringLiteral("filesStatus"));
    status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    centerLayout->addWidget(status_);

    previewPane_ = new QWidget(splitter);
    previewPane_->setObjectName(QStringLiteral("filesPreviewPane"));
    previewPane_->setMinimumWidth(70);
    auto* previewLayout = new QVBoxLayout(previewPane_);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    previewLayout->setSpacing(4);
    preview_ = new QLabel(previewPane_);
    preview_->setObjectName(QStringLiteral("filesPreview"));
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumSize(60, 40);
    preview_->setFrameShape(QFrame::StyledPanel);
    preview_->setText(tr("No preview"));
    previewLayout->addWidget(preview_, 1);
    metadata_ = new QTreeWidget(previewPane_);
    metadata_->setObjectName(QStringLiteral("filesMetadata"));
    metadata_->setColumnCount(2);
    metadata_->setHeaderLabels({tr("Field"), tr("Value")});
    metadata_->setRootIsDecorated(false);
    metadata_->setAlternatingRowColors(true);
    metadata_->setMinimumSize(60, 40);
    metadata_->setColumnWidth(0, 90);
    metadata_->header()->setStretchLastSection(true);
    previewLayout->addWidget(metadata_, 1);

    splitter->addWidget(leftSplitter);
    splitter->addWidget(center);
    splitter->addWidget(previewPane_);
    splitter->setStretchFactor(1, 2);
    splitter->setStretchFactor(2, 1);
    splitter->setSizes({100, 150, 180});

    connect(pathEdit_, &QLineEdit::returnPressed, this,
            [this]() { navigateTo(pathEdit_->text()); });
    connect(backButton_, &QToolButton::clicked, this, [this]() {
        if (historyIndex_ > 0) {
            const int target = historyIndex_ - 1;
            if (goTo(history_.at(target), false)) {
                historyIndex_ = target;
                updateHistoryButtons();
            }
        }
    });
    connect(forwardButton_, &QToolButton::clicked, this, [this]() {
        if (historyIndex_ + 1 < history_.size()) {
            const int target = historyIndex_ + 1;
            if (goTo(history_.at(target), false)) {
                historyIndex_ = target;
                updateHistoryButtons();
            }
        }
    });
    connect(upButton_, &QToolButton::clicked, this, [this]() {
        QDir dir(currentFolder_);
        if (dir.cdUp()) {
            navigateTo(dir.absolutePath());
        }
    });
    connect(refreshButton_, &QToolButton::clicked, this, [this]() { refresh(); });
    connect(favoriteButton_, &QToolButton::clicked, this,
            [this]() { addFavorite(currentFolder_); });
    connect(filterEdit_, &QLineEdit::textChanged, this,
            [this](const QString& text) { proxy_->setFilterText(text); });
    connect(sortCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { applySort(); });
    connect(orderButton_, &QToolButton::clicked, this, [this]() {
        const bool ascending = orderButton_->text() == QStringLiteral("↑");
        orderButton_->setText(ascending ? QStringLiteral("↓") : QStringLiteral("↑"));
        orderButton_->setToolTip(ascending ? tr("Descending") : tr("Ascending"));
        applySort();
    });
    thumbnailTimer_ = new QTimer(this);
    thumbnailTimer_->setSingleShot(true);
    thumbnailTimer_->setInterval(150);
    connect(thumbnailTimer_, &QTimer::timeout, this, &FilesPanel::applyThumbnailSize);
    connect(sizeSlider_, &QSlider::valueChanged, this, [this](int) {
        if (thumbnailTimer_) {
            thumbnailTimer_->start();
        }
    });
    connect(sizeSlider_, &QSlider::sliderReleased, this, [this]() {
        if (thumbnailTimer_) {
            thumbnailTimer_->stop();
        }
        applyThumbnailSize();
    });
    connect(tree_, &QTreeView::clicked, this,
            [this](const QModelIndex& index) {
                if (index.isValid() && treeModel_) {
                    navigateTo(treeModel_->filePath(index));
                }
            });
    connect(favoritesList_, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) {
                if (item) {
                    navigateTo(item->data(Qt::UserRole).toString());
                }
            });
    connect(favoritesList_, &QListWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) {
                QListWidgetItem* item = favoritesList_->itemAt(pos);
                if (!item || !item->data(Qt::UserRole + 1).toBool()) {
                    return;
                }
                QMenu menu(this);
                QAction* remove = menu.addAction(tr("Remove from Favorites"));
                if (menu.exec(favoritesList_->viewport()->mapToGlobal(pos)) == remove) {
                    removeFavorite(item->data(Qt::UserRole).toString());
                }
            });
    connect(grid_, &QListView::activated, this, [this](const QModelIndex& index) {
        if (!index.isValid()) {
            return;
        }
        if (index.data(FilesModel::IsDirRole).toBool()) {
            navigateTo(index.data(FilesModel::PathRole).toString());
        } else {
            openSelected();
        }
    });
    connect(grid_, &QListView::customContextMenuRequested, this,
            &FilesPanel::showGridContextMenu);
    connect(grid_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this]() { updatePreview(); });
    connect(grid_->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this]() { updatePreview(); });
    connect(model_, &FilesModel::scanFinished, this, [this]() {
        const QString error = model_->error();
        if (!error.isEmpty()) {
            status_->setText(error);
            emit statusMessage(error);
        } else {
            status_->setText(tr("%1 items").arg(model_->rowCount()));
        }
        updatePreview();
    });
    connect(model_, &FilesModel::folderError, this, [this](const QString& message) {
        status_->setText(message);
        emit statusMessage(message);
    });
}

void FilesPanel::applyPreferences()
{
    loadingPrefs_ = true;
    const Preferences prefs = loadPreferences();
    thumbnailSize_ = qBound(64, prefs.thumbnailSize, 512);
    favorites_ = prefs.browserFavorites;
    startLocation_ = prefs.browserStartLocation;
    model_->setThumbnailSize(thumbnailSize_);
    model_->setCacheLimitBytes(prefs.thumbnailCacheLimit);
    if (thumbnailTimer_) {
        thumbnailTimer_->stop();
    }
    sizeSlider_->setValue(thumbnailSize_);
    updateGridMetrics();
    populateFavorites();
    loadingPrefs_ = false;
    QString start = startLocation_;
    if (start.isEmpty() || !QFileInfo(start).isDir()) {
        start = QDir::homePath();
    }
    initialFolder_ = start;
    initialNavigationPending_ = true;
    if (isVisible()) {
        startInitialNavigation();
    }
}

void FilesPanel::ensureFolderTree()
{
    if (treeModel_ || !tree_) {
        return;
    }
    treeModel_ = new QFileSystemModel(this);
    treeModel_->setFilter(QDir::Dirs | QDir::NoDotAndDotDot);
    treeModel_->setRootPath(QDir::homePath());
    tree_->setModel(treeModel_);
    tree_->setRootIndex(treeModel_->index(QDir::homePath()));
    for (int column = 1; column < treeModel_->columnCount(); ++column) {
        tree_->hideColumn(column);
    }
}

void FilesPanel::startInitialNavigation()
{
    if (!initialNavigationPending_) {
        return;
    }
    initialNavigationPending_ = false;
    ensureFolderTree();
    history_.clear();
    historyIndex_ = -1;
    const bool previousLoading = loadingPrefs_;
    loadingPrefs_ = true;
    goTo(initialFolder_, true);
    loadingPrefs_ = previousLoading;
}

void FilesPanel::applyThumbnailSize()
{
    if (!model_ || !sizeSlider_) {
        return;
    }
    const int value = sizeSlider_->value();
    if (model_->thumbnailSize() != value) {
        model_->setThumbnailSize(value);
    }
    thumbnailSize_ = value;
    updateGridMetrics();
    if (!loadingPrefs_) {
        savePreference([value](Preferences& prefs) { prefs.thumbnailSize = value; });
    }
}

void FilesPanel::populateFavorites()
{
    favoritesList_->clear();
    const auto add = [this](const QString& label, const QString& path, bool removable) {
        if (path.isEmpty()) {
            return;
        }
        auto* item = new QListWidgetItem(label, favoritesList_);
        item->setData(Qt::UserRole, path);
        item->setData(Qt::UserRole + 1, removable);
        item->setToolTip(path);
    };
    add(tr("Home"), QDir::homePath(), false);
    for (const auto& [label, location] :
         {std::pair<const char*, QStandardPaths::StandardLocation>{
              "Desktop", QStandardPaths::DesktopLocation},
          {"Documents", QStandardPaths::DocumentsLocation},
          {"Pictures", QStandardPaths::PicturesLocation}}) {
        const QString path = QStandardPaths::writableLocation(location);
        if (QFileInfo(path).isDir()) {
            add(QString::fromLatin1(label), path, false);
        }
    }
    for (const QString& path : favorites_) {
        add(QFileInfo(path).fileName().isEmpty() ? path : QFileInfo(path).fileName(), path,
            true);
    }
}

void FilesPanel::updateHistoryButtons()
{
    backButton_->setEnabled(historyIndex_ > 0);
    forwardButton_->setEnabled(historyIndex_ + 1 < history_.size());
    upButton_->setEnabled(!currentFolder_.isEmpty());
}

void FilesPanel::updateGridMetrics()
{
    if (!grid_) {
        return;
    }
    const int size = model_ ? model_->thumbnailSize() : thumbnailSize_;
    grid_->setIconSize(QSize(size, size));
    grid_->setGridSize(QSize(size + 24, size + 42));
}

void FilesPanel::applySort()
{
    const int role = sortCombo_->currentData().toInt();
    const Qt::SortOrder order = orderButton_->text() == QStringLiteral("↓")
                                    ? Qt::DescendingOrder
                                    : Qt::AscendingOrder;
    proxy_->setSortRole(role);
    proxy_->sort(0, order);
}

void FilesPanel::savePreference(const std::function<void(Preferences&)>& mutate)
{
    const Preferences before = loadPreferences();
    Preferences after = before;
    mutate(after);
    savePreferences(before, after);
}

void FilesPanel::navigateTo(const QString& folder, bool recordHistory)
{
    goTo(folder, recordHistory);
}

bool FilesPanel::goTo(const QString& folder, bool recordHistory)
{
    const QString clean = QDir::cleanPath(folder.trimmed());
    if (clean.isEmpty() || !QFileInfo(clean).isDir() || !QFileInfo(clean).isReadable()) {
        const QString message = tr("Cannot read folder: %1").arg(folder);
        status_->setText(message);
        emit statusMessage(message);
        return false;
    }
    if (recordHistory && clean != currentFolder_) {
        while (history_.size() > historyIndex_ + 1) {
            history_.removeLast();
        }
        history_.append(clean);
        historyIndex_ = history_.size() - 1;
    }
    currentFolder_ = clean;
    pathEdit_->setText(clean);
    updateHistoryButtons();
    status_->setText(tr("Loading…"));
    model_->setFolder(clean);
    if (treeModel_) {
        const QModelIndex treeIndex = treeModel_->index(clean);
        if (treeIndex.isValid()) {
            tree_->setCurrentIndex(treeIndex);
            tree_->scrollTo(treeIndex);
        }
    }
    if (!loadingPrefs_ && recordHistory) {
        savePreference([clean](Preferences& prefs) { prefs.browserStartLocation = clean; });
    }
    return true;
}

QStringList FilesPanel::selectedPaths() const
{
    QStringList paths;
    if (!grid_ || !grid_->selectionModel()) {
        return paths;
    }
    for (const QModelIndex& index : grid_->selectionModel()->selectedIndexes()) {
        const QString path = index.data(FilesModel::PathRole).toString();
        if (!path.isEmpty() && !paths.contains(path)) {
            paths.append(path);
        }
    }
    return paths;
}

QStringList FilesPanel::selectedFilePaths() const
{
    QStringList paths;
    if (!grid_ || !grid_->selectionModel()) {
        return paths;
    }
    for (const QModelIndex& index : grid_->selectionModel()->selectedIndexes()) {
        if (index.data(FilesModel::IsDirRole).toBool()) {
            continue;
        }
        const QString path = index.data(FilesModel::PathRole).toString();
        if (!path.isEmpty() && !paths.contains(path)) {
            paths.append(path);
        }
    }
    return paths;
}

void FilesPanel::refresh()
{
    model_->reload();
    updatePreview();
}

void FilesPanel::setPreviewPaneVisible(bool visible)
{
    if (previewPane_) {
        previewPane_->setVisible(visible);
    }
}

void FilesPanel::openSelected()
{
    const QStringList paths = selectedFilePaths();
    if (!paths.isEmpty()) {
        emit openRequested(paths);
    }
}

void FilesPanel::placeSelected()
{
    const QStringList paths = selectedFilePaths();
    if (!paths.isEmpty()) {
        emit placeRequested(paths);
    }
}

void FilesPanel::openSelectedAsSmartObject()
{
    const QStringList paths = selectedFilePaths();
    if (paths.size() == 1) {
        emit openAsSmartObjectRequested(paths.first());
    }
}

void FilesPanel::revealSelected()
{
    const QStringList paths = selectedPaths();
    if (!paths.isEmpty()) {
        emit revealRequested(paths.first());
    }
}

void FilesPanel::addFavorite(const QString& path)
{
    const QString clean = QDir::cleanPath(path);
    if (clean.isEmpty() || !QFileInfo(clean).isDir() || favorites_.contains(clean)) {
        return;
    }
    favorites_.append(clean);
    populateFavorites();
    savePreference([this](Preferences& prefs) { prefs.browserFavorites = favorites_; });
}

void FilesPanel::removeFavorite(const QString& path)
{
    if (!favorites_.removeAll(QDir::cleanPath(path))) {
        return;
    }
    populateFavorites();
    savePreference([this](Preferences& prefs) { prefs.browserFavorites = favorites_; });
}

QMenu* FilesPanel::buildGridMenu(QWidget* parent)
{
    const QStringList files = selectedFilePaths();
    auto* menu = new QMenu(parent);
    menu->setObjectName(QStringLiteral("filesContextMenu"));
    QAction* open = menu->addAction(tr("Open"));
    open->setEnabled(!files.isEmpty());
    connect(open, &QAction::triggered, this, &FilesPanel::openSelected);
    QAction* smart = menu->addAction(tr("Open As Smart Object"));
    smart->setEnabled(files.size() == 1);
    connect(smart, &QAction::triggered, this, &FilesPanel::openSelectedAsSmartObject);
    QAction* place = menu->addAction(tr("Place"));
    place->setEnabled(!files.isEmpty());
    connect(place, &QAction::triggered, this, &FilesPanel::placeSelected);
    menu->addSeparator();
    QAction* reveal = menu->addAction(tr("Reveal in File Manager"));
    reveal->setEnabled(!selectedPaths().isEmpty());
    connect(reveal, &QAction::triggered, this, &FilesPanel::revealSelected);
    QAction* favorite = menu->addAction(tr("Add Current Folder to Favorites"));
    favorite->setEnabled(!currentFolder_.isEmpty());
    connect(favorite, &QAction::triggered, this,
            [this]() { addFavorite(currentFolder_); });
    QAction* refresh = menu->addAction(tr("Refresh"));
    connect(refresh, &QAction::triggered, this, &FilesPanel::refresh);
    return menu;
}

QMenu* FilesPanel::contextMenuForTest()
{
    return buildGridMenu(this);
}

void FilesPanel::showGridContextMenu(const QPoint& pos)
{
    const QModelIndex index = grid_->indexAt(pos);
    if (index.isValid() && !grid_->selectionModel()->isSelected(index)) {
        grid_->selectionModel()->select(index, QItemSelectionModel::ClearAndSelect);
        grid_->setCurrentIndex(index);
    }
    QMenu* menu = buildGridMenu(this);
    menu->exec(grid_->viewport()->mapToGlobal(pos));
    menu->deleteLater();
}

void FilesPanel::populateFileInfo(const QString& path, bool isDir)
{
    metadata_->clear();
    const QFileInfo info(path);
    auto addRow = [this](const QString& label, const QString& value) {
        auto* item = new QTreeWidgetItem(metadata_);
        item->setText(0, label);
        item->setText(1, value);
    };
    addRow(tr("Name"), info.fileName());
    addRow(tr("Type"), isDir ? tr("Folder") : info.suffix().toLower());
    if (!isDir) {
        addRow(tr("Size"), humanSize(info.size()));
    }
    addRow(tr("Modified"), info.lastModified().toString(Qt::ISODate));
}

void FilesPanel::updatePreview()
{
    ++previewGeneration_;
    previewImage_ = QImage();
    const QModelIndexList selected =
        grid_->selectionModel() ? grid_->selectionModel()->selectedIndexes() : QModelIndexList();
    if (selected.isEmpty()) {
        preview_->setPixmap(QPixmap());
        preview_->setText(tr("No preview"));
        metadata_->clear();
        return;
    }
    const QModelIndex index = selected.first();
    const QString path = index.data(FilesModel::PathRole).toString();
    const bool isDir = index.data(FilesModel::IsDirRole).toBool();
    populateFileInfo(path, isDir);
    if (isDir) {
        preview_->setPixmap(QPixmap());
        preview_->setText(tr("Folder"));
        return;
    }
    preview_->setPixmap(QPixmap());
    preview_->setText(tr("Loading preview…"));
    const quint64 generation = previewGeneration_;
    pool_.start([this, generation, path]() {
        const QImage image =
            FilesModel::isImagePath(path) ? browser_thumbnail(path, 512) : QImage();
        const QStringList rows = browser_metadata(path);
        QMetaObject::invokeMethod(
            this,
            [this, generation, image, rows]() {
                if (generation != previewGeneration_) {
                    return;
                }
                if (image.isNull()) {
                    preview_->setPixmap(QPixmap());
                    preview_->setText(tr("No preview"));
                } else {
                    previewImage_ = image;
                    updatePreviewPixmap();
                }
                for (const QString& row : rows) {
                    const int tab = row.indexOf(QLatin1Char('\t'));
                    auto* item = new QTreeWidgetItem(metadata_);
                    if (tab < 0) {
                        item->setText(0, row);
                    } else {
                        item->setText(0, row.left(tab));
                        item->setText(1, row.mid(tab + 1));
                    }
                }
            },
            Qt::QueuedConnection);
    });
}

void FilesPanel::updatePreviewPixmap()
{
    if (previewImage_.isNull() || !preview_) {
        return;
    }
    const QSize target = preview_->size().expandedTo(QSize(120, 90));
    preview_->setPixmap(QPixmap::fromImage(previewImage_)
                            .scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void FilesPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updatePreviewPixmap();
}

void FilesPanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    startInitialNavigation();
    if (!sizedSplitter_ && splitter_ && width() > 0) {
        const int left = qBound(60, width() / 5, 130);
        const int preview = qBound(90, width() * 2 / 5, 230);
        const int center = qMax(60, width() - left - preview - 10);
        splitter_->setSizes({left, center, preview});
        sizedSplitter_ = true;
    }
}

} // namespace pictura

#include "moc_files_panel.cpp"
