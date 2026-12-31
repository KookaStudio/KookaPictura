#pragma once

#include <QtCore/QAbstractListModel>
#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QSet>
#include <QtCore/QSortFilterProxyModel>
#include <QtCore/QString>
#include <QtCore/QThreadPool>
#include <QtGui/QImage>
#include <QtWidgets/QFileIconProvider>
#include <QtCore/QVector>
#include <atomic>

class FilesPanelTest;
class QMimeData;

namespace pictura {

struct FileEntry {
    QString path;
    QString name;
    QString type;
    qint64 size = 0;
    qint64 modifiedMs = 0;
    bool isDir = false;
};

// The folder listing and its lazy, generation-guarded thumbnail cache for the
// Files panel. Scanning and decoding run on the private pool; the model is only
// touched on the GUI thread.
class FilesModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        PathRole = Qt::UserRole + 1,
        NameRole,
        SizeRole,
        ModifiedRole,
        TypeRole,
        RatingRole,
        IsDirRole,
    };

    explicit FilesModel(QObject* parent = nullptr);
    ~FilesModel() override;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    QStringList mimeTypes() const override;
    QMimeData* mimeData(const QModelIndexList& indexes) const override;

    void setFolder(const QString& folder);
    void reload();
    QString folder() const { return folder_; }
    QString error() const { return error_; }
    const QVector<FileEntry>& entries() const { return entries_; }

    void setThumbnailSize(int pixels);
    int thumbnailSize() const { return thumbnailSize_; }
    void setCacheLimitBytes(qint64 bytes);
    qint64 cacheLimitBytes() const { return cacheLimit_; }
    qint64 cacheBytesForTest() const { return cacheBytes_; }
    bool pendingThumbnailsForTest() const { return !pending_.isEmpty(); }
    QImage cachedThumbnailForTest(const QString& path) const;
    bool cacheContainsForTest(const QString& path) const;
    bool failedThumbnailForTest(const QString& path) const;
    void setJobDelayForTest(int ms) { jobDelayMs_ = ms; }
    static bool isImagePath(const QString& path);

signals:
    void scanFinished();
    void folderError(const QString& message);

private:
    friend class ::FilesPanelTest;

    QString cacheKey(const FileEntry& entry) const;
    void storeCache(const QString& key, const QImage& image);
    void requestThumbnail(int row);

    QString folder_;
    QString error_;
    QVector<FileEntry> entries_;
    QHash<QString, int> rowByPath_;
    mutable QHash<QString, QImage> cache_;
    mutable QList<QString> lru_;
    mutable QSet<QString> pending_;
    mutable QSet<QString> failed_;
    mutable qint64 cacheBytes_ = 0;
    qint64 cacheLimit_ = 256 * 1024 * 1024;
    int thumbnailSize_ = 128;
    mutable QThreadPool pool_;
    mutable QFileIconProvider iconProvider_;
    std::atomic<quint64> generation_{0};
    std::atomic<int> jobDelayMs_{0};
};

// Live name filter and role-based sorting over FilesModel, without re-reading
// pixels.
class FileFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT

public:
    explicit FileFilterProxyModel(QObject* parent = nullptr);
    void setFilterText(const QString& text);
    QString filterText() const { return filter_; }
    void setSortRole(int role) { sortRole_ = role; invalidate(); }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

private:
    QString filter_;
    int sortRole_ = FilesModel::NameRole;
};

} // namespace pictura
