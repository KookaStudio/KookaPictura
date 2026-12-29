// Files panel (AUTO-014): the Window > Panels > Files surface, navigation,
// lazy thumbnails, preview/metadata, open/place routing, drag payload and
// persisted preferences.

#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QEvent>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QMimeData>
#include <QtCore/QTemporaryDir>
#include <QtCore/QUrl>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListView>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QTreeWidget>

#include "api/view_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "panels/files_model.h"
#include "panels/files_panel.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "preferences.h"
#include "qt_test_support.h"

using namespace pictura;

namespace {

bool writePng(const QString& path, int width, int height, const QColor& color)
{
    QImage image(width, height, QImage::Format_ARGB32);
    image.fill(color);
    return image.save(path, "PNG");
}

QModelIndex sourceIndexForPath(FilesModel* model, const QString& path)
{
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex index = model->index(row, 0);
        if (index.data(FilesModel::PathRole).toString() == path) {
            return index;
        }
    }
    return {};
}

QModelIndex proxyIndexForPath(FileFilterProxyModel* proxy, const QString& path)
{
    for (int row = 0; row < proxy->rowCount(); ++row) {
        const QModelIndex index = proxy->index(row, 0);
        if (index.data(FilesModel::PathRole).toString() == path) {
            return index;
        }
    }
    return {};
}

QStringList proxyNames(FileFilterProxyModel* proxy)
{
    QStringList names;
    for (int row = 0; row < proxy->rowCount(); ++row) {
        names.append(proxy->index(row, 0).data(Qt::DisplayRole).toString());
    }
    return names;
}

QString metadataValue(QTreeWidget* tree, const QString& label)
{
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = tree->topLevelItem(i);
        if (item->text(0) == label) {
            return item->text(1);
        }
    }
    return {};
}

} // namespace

class FilesPanelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void menuAndSurface();
    void navigationAndStartLocation();
    void unreadableFolderReportsError();
    void thumbnailsPreviewAndMetadata();
    void failedThumbnailIsNotRetried();
    void sortAndFilterKeepThumbnails();
    void rapidFolderSwitchDropsStaleResults();
    void cacheLimitEvictsOldest();
    void largeFolderScan();
    void openAndPlaceActions();
    void keyboardEnterOpensSelected();
    void dragPayloadCarriesFileUrls();
    void favoritesPersistAcrossLaunch();
    void preferencesPersistAcrossLaunch();
    void contextMenuActions();

private:
    void openWindow();
    void selectPath(const QString& path);
    void triggerThumbnail(const QString& path);
    void writeStartLocation(const QString& path);

    std::unique_ptr<pictura::test::ScopedStateHome> state_;
    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<PicturaMainWindow> window_;
    FilesPanel* panel_ = nullptr;
};

void FilesPanelTest::init()
{
    state_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(state_->isValid());
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    writeStartLocation(dir_->path());
}

void FilesPanelTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
        window_.reset();
        QCoreApplication::processEvents();
    }
    panel_ = nullptr;
    dir_.reset();
    state_.reset();
}

void FilesPanelTest::writeStartLocation(const QString& path)
{
    const Preferences before = loadPreferences();
    Preferences after = before;
    after.browserStartLocation = path;
    QVERIFY(savePreferences(before, after));
}

void FilesPanelTest::openWindow()
{
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    window_->resize(1100, 700);
    window_->show();
    QCoreApplication::processEvents();
    panel_ = window_->findChild<FilesPanel*>(QStringLiteral("filesPanel"));
    QVERIFY(panel_);
    PanelColumn* column = window_->columnForPanel(QStringLiteral("filesPanel"));
    QVERIFY(column);
    if (!column->isPanelVisible(QStringLiteral("filesPanel"))) {
        window_->registry()
            ->action(QString::fromLatin1(command_ids::WindowPanelsFiles))
            ->trigger();
    }
    PanelGroup* group = column->groupForPanel(QStringLiteral("filesPanel"));
    QVERIFY(group && group->setCurrentPanel(QStringLiteral("filesPanel")));
    QTRY_VERIFY(panel_->isVisible());
    QCoreApplication::processEvents();
}

void FilesPanelTest::selectPath(const QString& path)
{
    FileFilterProxyModel* proxy = panel_->proxyForTest();
    const QModelIndex index = proxyIndexForPath(proxy, path);
    QVERIFY2(index.isValid(), qPrintable(path));
    QListView* grid = panel_->gridForTest();
    grid->setCurrentIndex(index);
    grid->selectionModel()->select(index,
                                   QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QCoreApplication::processEvents();
}

void FilesPanelTest::triggerThumbnail(const QString& path)
{
    FilesModel* model = panel_->modelForTest();
    const QModelIndex index = sourceIndexForPath(model, path);
    QVERIFY2(index.isValid(), qPrintable(path));
    model->data(index, Qt::DecorationRole);
}

void FilesPanelTest::menuAndSurface()
{
    openWindow();
    QAction* action = window_->registry()->action(QString::fromLatin1(command_ids::WindowPanelsFiles));
    QVERIFY(action);
    QVERIFY(action->isCheckable());
    QCOMPARE(action->text(), QStringLiteral("Files"));
    PanelColumn* column = window_->columnForPanel(QStringLiteral("filesPanel"));
    QVERIFY(column);
    QVERIFY(column->isPanelVisible(QStringLiteral("filesPanel")));
    action->trigger();
    QVERIFY(!column->isPanelVisible(QStringLiteral("filesPanel")));
    action->trigger();
    QVERIFY(column->isPanelVisible(QStringLiteral("filesPanel")));

    QVERIFY(panel_->favoritesForTest());
    QVERIFY(panel_->folderTreeForTest());
    QVERIFY(panel_->gridForTest());
    QVERIFY(panel_->previewForTest());
    QVERIFY(panel_->metadataForTest());
    QVERIFY(panel_->pathEditForTest());
    QVERIFY(panel_->filterForTest());
    QVERIFY(panel_->sortForTest());
    QVERIFY(panel_->sizeSliderForTest());
    QVERIFY(panel_->statusForTest());

    for (QAction* menuAction : window_->findChildren<QAction*>()) {
        QVERIFY2(!menuAction->text().contains(QStringLiteral("Mini Bridge"),
                                              Qt::CaseInsensitive),
                 qPrintable(menuAction->text()));
    }
}

void FilesPanelTest::navigationAndStartLocation()
{
    const QString first = dir_->filePath(QStringLiteral("first"));
    const QString second = dir_->filePath(QStringLiteral("second"));
    QVERIFY(QDir().mkpath(first));
    QVERIFY(QDir().mkpath(second));
    writeStartLocation(first);
    openWindow();
    QTRY_COMPARE(panel_->currentFolder(), first);
    QTRY_COMPARE(panel_->pathEditForTest()->text(), first);
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 0);

    panel_->navigateTo(second);
    QCOMPARE(panel_->currentFolder(), second);
    QTRY_VERIFY(QFileInfo(panel_->pathEditForTest()->text()).absoluteFilePath() == second);
    panel_->pathEditForTest()->setText(first);
    QTest::keyClick(panel_->pathEditForTest(), Qt::Key_Return);
    QTRY_COMPARE(panel_->currentFolder(), first);

    QToolButton* up = panel_->findChild<QToolButton*>(QStringLiteral("filesUp"));
    QToolButton* back = panel_->findChild<QToolButton*>(QStringLiteral("filesBack"));
    QToolButton* forward = panel_->findChild<QToolButton*>(QStringLiteral("filesForward"));
    QVERIFY(up && back && forward);
    up->click();
    QCOMPARE(panel_->currentFolder(), QDir(dir_->path()).absolutePath());
    back->click();
    QTRY_COMPARE(panel_->currentFolder(), first);
    forward->click();
    QTRY_COMPARE(panel_->currentFolder(), QDir(dir_->path()).absolutePath());
}

void FilesPanelTest::unreadableFolderReportsError()
{
    const QString good = dir_->filePath(QStringLiteral("good"));
    QVERIFY(QDir().mkpath(good));
    openWindow();
    QTRY_COMPARE(panel_->currentFolder(), QDir(dir_->path()).absolutePath());
    const QString missing = dir_->filePath(QStringLiteral("does-not-exist"));
    panel_->navigateTo(missing);
    QCOMPARE(panel_->currentFolder(), QDir(dir_->path()).absolutePath());
    QVERIFY(panel_->statusForTest()->text().contains(QStringLiteral("Cannot read folder")));
    panel_->navigateTo(good);
    QTRY_COMPARE(panel_->currentFolder(), good);
    QTRY_VERIFY(!panel_->statusForTest()->text().contains(QStringLiteral("Cannot read folder")));
}

void FilesPanelTest::thumbnailsPreviewAndMetadata()
{
    const QString folder = dir_->filePath(QStringLiteral("images"));
    QVERIFY(QDir().mkpath(folder));
    const QString png = QDir(folder).filePath(QStringLiteral("photo.png"));
    const QString txt = QDir(folder).filePath(QStringLiteral("notes.txt"));
    QVERIFY(writePng(png, 64, 32, QColor(20, 120, 200)));
    QVERIFY(QFile(png).exists());
    QFile text(txt);
    QVERIFY(text.open(QIODevice::WriteOnly));
    text.write("hello");
    text.close();

    panel_ = nullptr;
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 2);
    triggerThumbnail(png);
    QTRY_VERIFY(!panel_->modelForTest()->cachedThumbnailForTest(png).isNull());
    const QImage thumb = panel_->modelForTest()->cachedThumbnailForTest(png);
    QVERIFY(thumb.width() <= 128 && thumb.height() <= 128);
    QCOMPARE(thumb.size(), QSize(64, 32));

    selectPath(png);
    QTRY_VERIFY(!panel_->previewImageForTest().isNull());
    QTRY_VERIFY(!metadataValue(panel_->metadataForTest(), QStringLiteral("Dimensions")).isEmpty());
    QCOMPARE(metadataValue(panel_->metadataForTest(), QStringLiteral("Dimensions")),
             QStringLiteral("64 × 32 px"));
    QCOMPARE(metadataValue(panel_->metadataForTest(), QStringLiteral("Format")),
             QStringLiteral("PNG"));

    selectPath(txt);
    QTRY_VERIFY(panel_->previewImageForTest().isNull());
    QTRY_VERIFY(panel_->metadataForTest()->topLevelItemCount() > 0);
}

void FilesPanelTest::failedThumbnailIsNotRetried()
{
    const QString folder = dir_->filePath(QStringLiteral("corrupt"));
    QVERIFY(QDir().mkpath(folder));
    const QString corrupt = QDir(folder).filePath(QStringLiteral("corrupt.png"));
    QFile file(corrupt);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("not a png");
    file.close();
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 1);
    FilesModel* model = panel_->modelForTest();
    triggerThumbnail(corrupt);
    QTRY_VERIFY(model->failedThumbnailForTest(corrupt));
    QVERIFY(model->cachedThumbnailForTest(corrupt).isNull());
    const QModelIndex index = sourceIndexForPath(model, corrupt);
    model->data(index, Qt::DecorationRole);
    QTest::qWait(0);
    QVERIFY(!model->pendingThumbnailsForTest());
    QVERIFY(model->failedThumbnailForTest(corrupt));
}

void FilesPanelTest::sortAndFilterKeepThumbnails()
{
    const QString folder = dir_->filePath(QStringLiteral("sort"));
    QVERIFY(QDir().mkpath(folder));
    const QString a = QDir(folder).filePath(QStringLiteral("a-small.png"));
    const QString b = QDir(folder).filePath(QStringLiteral("b-large.png"));
    const QString c = QDir(folder).filePath(QStringLiteral("c-note.txt"));
    QVERIFY(writePng(a, 8, 8, Qt::red));
    QVERIFY(writePng(b, 64, 64, Qt::blue));
    QFile note(c);
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write(QByteArray(2048, 'x'));
    note.close();

    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 3);
    triggerThumbnail(a);
    QTRY_VERIFY(!panel_->modelForTest()->cachedThumbnailForTest(a).isNull());
    const qint64 cachedBytes = panel_->modelForTest()->cacheBytesForTest();
    QVERIFY(cachedBytes > 0);

    panel_->filterForTest()->setText(QStringLiteral("large"));
    QTRY_COMPARE(panel_->proxyForTest()->rowCount(), 1);
    QCOMPARE(proxyNames(panel_->proxyForTest()), QStringList{QStringLiteral("b-large.png")});
    QCOMPARE(panel_->modelForTest()->cacheBytesForTest(), cachedBytes);
    QVERIFY(!panel_->modelForTest()->cachedThumbnailForTest(a).isNull());

    panel_->filterForTest()->clear();
    QTRY_COMPARE(panel_->proxyForTest()->rowCount(), 3);
    panel_->sortForTest()->setCurrentIndex(panel_->sortForTest()->findText(QStringLiteral("Size")));
    QTRY_VERIFY(proxyNames(panel_->proxyForTest()).first() == QStringLiteral("c-note.txt")
                || proxyNames(panel_->proxyForTest()).first() == QStringLiteral("a-small.png"));
    const QString firstAscending = proxyNames(panel_->proxyForTest()).first();
    QToolButton* order = panel_->findChild<QToolButton*>(QStringLiteral("filesSortOrder"));
    QVERIFY(order);
    order->click();
    QTRY_VERIFY(proxyNames(panel_->proxyForTest()).first() != firstAscending);
    QCOMPARE(proxyNames(panel_->proxyForTest()).last(), firstAscending);
    QCOMPARE(panel_->modelForTest()->cacheBytesForTest(), cachedBytes);
}

void FilesPanelTest::rapidFolderSwitchDropsStaleResults()
{
    const QString first = dir_->filePath(QStringLiteral("rapid-a"));
    const QString second = dir_->filePath(QStringLiteral("rapid-b"));
    QVERIFY(QDir().mkpath(first));
    QVERIFY(QDir().mkpath(second));
    const QString a = QDir(first).filePath(QStringLiteral("a.png"));
    const QString b = QDir(second).filePath(QStringLiteral("b.png"));
    QVERIFY(writePng(a, 32, 32, Qt::red));
    QVERIFY(writePng(b, 32, 32, Qt::blue));
    openWindow();
    FilesModel* model = panel_->modelForTest();
    QTRY_COMPARE(model->rowCount(), 2);
    panel_->navigateTo(first);
    // Deliver the scan alone so even a fast thumbnail cannot land before navigation.
    QVERIFY(model->pool_.waitForDone(5000));
    QCoreApplication::sendPostedEvents(model, QEvent::MetaCall);
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->index(0, 0).data(FilesModel::NameRole).toString(),
             QStringLiteral("a.png"));
    triggerThumbnail(a);
    QVERIFY(model->pendingThumbnailsForTest());
    panel_->navigateTo(second);
    QTRY_COMPARE(model->rowCount(), 1);
    QTRY_COMPARE(model->index(0, 0).data(FilesModel::NameRole).toString(),
                 QStringLiteral("b.png"));
    triggerThumbnail(b);
    // Both workers must have posted their results before checking the cache.
    QVERIFY(model->pool_.waitForDone(5000));
    QCoreApplication::sendPostedEvents(model, QEvent::MetaCall);
    QVERIFY(!model->cachedThumbnailForTest(b).isNull());
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->index(0, 0).data(FilesModel::NameRole).toString(),
             QStringLiteral("b.png"));
    QVERIFY(!model->cacheContainsForTest(a));
    QVERIFY(!model->pendingThumbnailsForTest());
}

void FilesPanelTest::cacheLimitEvictsOldest()
{
    const QString folder = dir_->filePath(QStringLiteral("cache"));
    QVERIFY(QDir().mkpath(folder));
    QStringList paths;
    for (int i = 0; i < 3; ++i) {
        const QString path = QDir(folder).filePath(QStringLiteral("img%1.png").arg(i));
        QVERIFY(writePng(path, 32, 32, QColor(i * 60, 80, 120)));
        paths.append(path);
    }
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 3);
    FilesModel* model = panel_->modelForTest();
    for (const QString& path : paths) {
        triggerThumbnail(path);
    }
    for (const QString& path : paths) {
        QTRY_VERIFY(!model->cachedThumbnailForTest(path).isNull());
    }
    const qint64 oneImage = qint64(model->cachedThumbnailForTest(paths.first()).sizeInBytes());
    QVERIFY(oneImage > 0);
    model->setCacheLimitBytes(oneImage + oneImage / 2);
    QVERIFY(model->cacheBytesForTest() <= oneImage + oneImage / 2);
    int cached = 0;
    for (const QString& path : paths) {
        cached += model->cachedThumbnailForTest(path).isNull() ? 0 : 1;
    }
    QVERIFY(cached <= 1);
    model->setCacheLimitBytes(0);
    for (const QString& path : paths) {
        triggerThumbnail(path);
    }
    for (const QString& path : paths) {
        QTRY_VERIFY(!model->cachedThumbnailForTest(path).isNull());
    }
    QVERIFY(model->cacheBytesForTest() > 0);
}

void FilesPanelTest::largeFolderScan()
{
    const QString folder = dir_->filePath(QStringLiteral("large"));
    QVERIFY(QDir().mkpath(folder));
    for (int i = 0; i < 400; ++i) {
        QFile file(QDir(folder).filePath(QStringLiteral("file%1.txt").arg(i, 4, 10, QLatin1Char('0'))));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
    }
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    FilesModel* model = panel_->modelForTest();
    model->setJobDelayForTest(60);
    panel_->navigateTo(folder);
    QCOMPARE(model->rowCount(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(model->rowCount(), 400, 5000);
    QCOMPARE(panel_->proxyForTest()->rowCount(), 400);
}

void FilesPanelTest::openAndPlaceActions()
{
    const QString folder = dir_->filePath(QStringLiteral("actions"));
    QVERIFY(QDir().mkpath(folder));
    const QString png = QDir(folder).filePath(QStringLiteral("open-me.png"));
    QVERIFY(writePng(png, 8, 8, Qt::green));
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 1);
    selectPath(png);
    QCOMPARE(panel_->selectedFilePaths(), QStringList{png});
    panel_->openSelected();
    QTRY_COMPARE(window_->documentCount(), 1);
    QTRY_VERIFY(!window_->activeView()->file_path().isEmpty());

    QObject::disconnect(panel_, nullptr, nullptr, nullptr);
    QSignalSpy openSpy(panel_, &FilesPanel::openRequested);
    QSignalSpy placeSpy(panel_, &FilesPanel::placeRequested);
    QSignalSpy smartSpy(panel_, &FilesPanel::openAsSmartObjectRequested);
    QSignalSpy revealSpy(panel_, &FilesPanel::revealRequested);
    panel_->openSelected();
    panel_->placeSelected();
    panel_->openSelectedAsSmartObject();
    panel_->revealSelected();
    QCOMPARE(openSpy.count(), 1);
    QCOMPARE(openSpy.first().first().toStringList(), QStringList{png});
    QCOMPARE(placeSpy.count(), 1);
    QCOMPARE(placeSpy.first().first().toStringList(), QStringList{png});
    QCOMPARE(smartSpy.count(), 1);
    QCOMPARE(smartSpy.first().first().toString(), png);
    QCOMPARE(revealSpy.count(), 1);
    QCOMPARE(revealSpy.first().first().toString(), png);
}

void FilesPanelTest::keyboardEnterOpensSelected()
{
    const QString folder = dir_->filePath(QStringLiteral("enter"));
    QVERIFY(QDir().mkpath(folder));
    const QString png = QDir(folder).filePath(QStringLiteral("enter-me.png"));
    QVERIFY(writePng(png, 8, 8, Qt::magenta));
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 1);
    selectPath(png);
    QListView* grid = panel_->gridForTest();
    grid->setFocus();
    QTest::keyClick(grid, Qt::Key_Return);
    QTRY_COMPARE(window_->documentCount(), 1);
}

void FilesPanelTest::dragPayloadCarriesFileUrls()
{
    const QString folder = dir_->filePath(QStringLiteral("drag"));
    QVERIFY(QDir().mkpath(folder));
    const QString a = QDir(folder).filePath(QStringLiteral("a.png"));
    const QString b = QDir(folder).filePath(QStringLiteral("b.png"));
    QVERIFY(writePng(a, 8, 8, Qt::red));
    QVERIFY(writePng(b, 8, 8, Qt::blue));
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 2);
    QVERIFY(panel_->gridForTest()->dragEnabled());
    FilesModel* model = panel_->modelForTest();
    const QModelIndexList indexes = {sourceIndexForPath(model, a), sourceIndexForPath(model, b)};
    std::unique_ptr<QMimeData> mime(model->mimeData(indexes));
    QVERIFY(mime);
    QVERIFY(mime->hasUrls());
    QStringList paths;
    for (const QUrl& url : mime->urls()) {
        paths.append(url.toLocalFile());
    }
    paths.sort();
    QStringList expected = {a, b};
    expected.sort();
    QCOMPARE(paths, expected);
}

void FilesPanelTest::favoritesPersistAcrossLaunch()
{
    const QString folder = dir_->filePath(QStringLiteral("fav"));
    QVERIFY(QDir().mkpath(folder));
    openWindow();
    panel_->addFavorite(folder);
    QVERIFY(panel_->favorites().contains(folder));
    QVERIFY(loadPreferences().browserFavorites.contains(folder));
    QListWidget* list = panel_->favoritesForTest();
    bool found = false;
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i)->data(Qt::UserRole).toString() == folder) {
            found = true;
            break;
        }
    }
    QVERIFY(found);
    window_.reset();
    openWindow();
    QVERIFY(panel_->favorites().contains(folder));
    panel_->removeFavorite(folder);
    QVERIFY(!panel_->favorites().contains(folder));
    QVERIFY(!loadPreferences().browserFavorites.contains(folder));
}

void FilesPanelTest::preferencesPersistAcrossLaunch()
{
    const QString folder = dir_->filePath(QStringLiteral("prefs"));
    QVERIFY(QDir().mkpath(folder));
    Preferences before = loadPreferences();
    Preferences after = before;
    after.browserStartLocation = folder;
    after.browserFavorites = QStringList{folder};
    after.thumbnailSize = 96;
    after.thumbnailCacheLimit = 4096;
    QVERIFY(savePreferences(before, after));
    openWindow();
    QTRY_COMPARE(panel_->currentFolder(), folder);
    QCOMPARE(panel_->sizeSliderForTest()->value(), 96);
    QCOMPARE(panel_->modelForTest()->thumbnailSize(), 96);
    QCOMPARE(panel_->modelForTest()->cacheLimitBytes(), qint64(4096));
    QVERIFY(panel_->favorites().contains(folder));
    panel_->sizeSliderForTest()->setValue(200);
    QTRY_COMPARE(panel_->modelForTest()->thumbnailSize(), 200);
    QCOMPARE(loadPreferences().thumbnailSize, 200);
    window_.reset();
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->thumbnailSize(), 200);
    QCOMPARE(panel_->sizeSliderForTest()->value(), 200);
}

void FilesPanelTest::contextMenuActions()
{
    const QString folder = dir_->filePath(QStringLiteral("menu"));
    QVERIFY(QDir().mkpath(folder));
    const QString png = QDir(folder).filePath(QStringLiteral("menu.png"));
    QVERIFY(writePng(png, 8, 8, Qt::yellow));
    window_.reset();
    writeStartLocation(folder);
    openWindow();
    QTRY_COMPARE(panel_->modelForTest()->rowCount(), 1);
    selectPath(png);
    QObject::disconnect(panel_, nullptr, nullptr, nullptr);
    QSignalSpy openSpy(panel_, &FilesPanel::openRequested);
    QSignalSpy smartSpy(panel_, &FilesPanel::openAsSmartObjectRequested);
    QSignalSpy placeSpy(panel_, &FilesPanel::placeRequested);
    QSignalSpy revealSpy(panel_, &FilesPanel::revealRequested);
    std::unique_ptr<QMenu> menu(panel_->contextMenuForTest());
    QVERIFY(menu);
    const QStringList labels = {
        QStringLiteral("Open"),
        QStringLiteral("Open As Smart Object"),
        QStringLiteral("Place"),
        QStringLiteral("Reveal in File Manager"),
        QStringLiteral("Add Current Folder to Favorites"),
        QStringLiteral("Refresh"),
    };
    for (const QString& label : labels) {
        bool found = false;
        for (QAction* action : menu->actions()) {
            if (action->text() == label) {
                found = true;
                break;
            }
        }
        QVERIFY2(found, qPrintable(label));
    }
    for (QAction* action : menu->actions()) {
        if (action->text() == QStringLiteral("Open")) {
            action->trigger();
        } else if (action->text() == QStringLiteral("Open As Smart Object")) {
            action->trigger();
        } else if (action->text() == QStringLiteral("Place")) {
            action->trigger();
        } else if (action->text() == QStringLiteral("Reveal in File Manager")) {
            action->trigger();
        }
    }
    QCOMPARE(openSpy.count(), 1);
    QCOMPARE(smartSpy.count(), 1);
    QCOMPARE(placeSpy.count(), 1);
    QCOMPARE(revealSpy.count(), 1);
}

PICTURA_QT_TEST_MAIN(FilesPanelTest)
#include "tst_files_panel.moc"
