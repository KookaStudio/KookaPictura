#include "files_model.h"

#include "api/engine_bridge.h"
#include "icons.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QMetaObject>
#include <QtCore/QMetaObject>
#include <QtCore/QMimeData>
#include <QtCore/QMimeDatabase>
#include <QtCore/QThread>
#include <QtCore/QUrl>
#include <QtGui/QIcon>
#include <QtGui/QPixmap>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyle>

#include <algorithm>

namespace pictura {

FilesModel::FilesModel(QObject* parent)
    : QAbstractListModel(parent)
{
    pool_.setMaxThreadCount(4);
}

FilesModel::~FilesModel()
{
    pool_.clear();
    pool_.waitForDone();
}

int FilesModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(entries_.size());
}

QHash<int, QByteArray> FilesModel::roleNames() const
{
    return {{PathRole, "path"},       {NameRole, "name"},   {SizeRole, "size"},
            {ModifiedRole, "modified"}, {TypeRole, "type"},  {RatingRole, "rating"},
            {IsDirRole, "isDir"}};
}

QStringList FilesModel::mimeTypes() const
{
    return {QStringLiteral("text/uri-list")};
}

QMimeData* FilesModel::mimeData(const QModelIndexList& indexes) const
{
    auto* mime = new QMimeData;
    QList<QUrl> urls;
    for (const QModelIndex& index : indexes) {
        const QString path = index.data(PathRole).toString();
        if (!path.isEmpty() && !urls.contains(QUrl::fromLocalFile(path))) {
            urls.append(QUrl::fromLocalFile(path));
        }
    }
    mime->setUrls(urls);
    return mime;
}

bool FilesModel::isImagePath(const QString& path)
{
    static const QSet<QString> suffixes = {
        QStringLiteral("psd"), QStringLiteral("psb"), QStringLiteral("png"),
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("jpe"),
        QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("tif"),
        QStringLiteral("tiff"), QStringLiteral("webp"), QStringLiteral("jp2"),
        QStringLiteral("jpf"), QStringLiteral("jpx"), QStringLiteral("jpm"),
        QStringLiteral("j2k"), QStringLiteral("j2c"), QStringLiteral("jpc"),
        QStringLiteral("pct"), QStringLiteral("pic"), QStringLiteral("pict"),
        QStringLiteral("pcx"), QStringLiteral("avif"), QStringLiteral("iff"),
        QStringLiteral("lbm"), QStringLiteral("ilbm"), QStringLiteral("exr"),
    };
    return suffixes.contains(QFileInfo(path).suffix().toLower());
}

QString FilesModel::cacheKey(const FileEntry& entry) const
{
    return QStringLiteral("%1|%2|%3|%4")
        .arg(entry.path)
        .arg(entry.modifiedMs)
        .arg(entry.size)
        .arg(thumbnailSize_);
}

QImage FilesModel::cachedThumbnailForTest(const QString& path) const
{
    for (const FileEntry& entry : entries_) {
        if (entry.path == path) {
            return cache_.value(cacheKey(entry));
        }
    }
    return {};
}

bool FilesModel::cacheContainsForTest(const QString& path) const
{
    const QString prefix = path + QLatin1Char('|');
    for (auto it = cache_.cbegin(); it != cache_.cend(); ++it) {
        if (it.key().startsWith(prefix)) {
            return true;
        }
    }
    return false;
}

bool FilesModel::failedThumbnailForTest(const QString& path) const
{
    const QString prefix = path + QLatin1Char('|');
    for (const QString& key : failed_) {
        if (key.startsWith(prefix)) {
            return true;
        }
    }
    return false;
}

void FilesModel::storeCache(const QString& key, const QImage& image)
{
    if (image.isNull()) {
        return;
    }
    if (cache_.contains(key)) {
        cacheBytes_ -= qint64(cache_.value(key).sizeInBytes());
        lru_.removeAll(key);
    }
    cache_.insert(key, image);
    lru_.prepend(key);
    cacheBytes_ += qint64(image.sizeInBytes());
    if (cacheLimit_ <= 0) {
        return;
    }
    while (cacheBytes_ > cacheLimit_ && !lru_.isEmpty()) {
        const QString oldest = lru_.takeLast();
        const QImage old = cache_.take(oldest);
        cacheBytes_ -= qint64(old.sizeInBytes());
    }
}

void FilesModel::setThumbnailSize(int pixels)
{
    pixels = qBound(64, pixels, 512);
    if (pixels == thumbnailSize_) {
        return;
    }
    thumbnailSize_ = pixels;
    if (!entries_.isEmpty()) {
        emit dataChanged(index(0, 0), index(int(entries_.size()) - 1, 0), {Qt::DecorationRole});
    }
}

void FilesModel::setCacheLimitBytes(qint64 bytes)
{
    cacheLimit_ = bytes < 0 ? 0 : bytes;
    if (cacheLimit_ <= 0) {
        return;
    }
    while (cacheBytes_ > cacheLimit_ && !lru_.isEmpty()) {
        const QString oldest = lru_.takeLast();
        const QImage old = cache_.take(oldest);
        cacheBytes_ -= qint64(old.sizeInBytes());
    }
}

void FilesModel::setFolder(const QString& folder)
{
    folder_ = QDir::cleanPath(folder);
    error_.clear();
    const quint64 gen = ++generation_;
    pending_.clear();
    failed_.clear();
    rowByPath_.clear();
    beginResetModel();
    entries_.clear();
    endResetModel();
    if (folder_.isEmpty() || !QFileInfo(folder_).isDir()) {
        error_ = tr("Cannot read folder: %1").arg(folder_);
        emit folderError(error_);
        emit scanFinished();
        return;
    }
    pool_.start([this, gen, folder = folder_]() {
        const int delay = jobDelayMs_.load();
        if (delay > 0) {
            QThread::msleep(static_cast<unsigned long>(delay));
        }
        if (generation_.load() != gen) {
            return;
        }
        QDir dir(folder);
        const QFileInfoList infos =
            dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable,
                              QDir::NoSort);
        QString error;
        if (!dir.exists() || !dir.isReadable()) {
            error = tr("Cannot read folder: %1").arg(folder);
        }
        QVector<FileEntry> entries;
        entries.reserve(infos.size());
        for (const QFileInfo& info : infos) {
            FileEntry entry;
            entry.path = info.absoluteFilePath();
            entry.name = info.fileName();
            entry.isDir = info.isDir();
            entry.type = entry.isDir ? tr("Folder") : info.suffix().toLower();
            entry.size = entry.isDir ? 0 : info.size();
            entry.modifiedMs = info.lastModified().toMSecsSinceEpoch();
            entries.append(entry);
        }
        QMetaObject::invokeMethod(
            this,
            [this, gen, entries = std::move(entries), error]() {
                if (generation_.load() != gen) {
                    return;
                }
                beginResetModel();
                entries_ = entries;
                rowByPath_.clear();
                for (int i = 0; i < entries_.size(); ++i) {
                    rowByPath_.insert(entries_.at(i).path, i);
                }
                error_ = error;
                endResetModel();
                if (!error_.isEmpty()) {
                    emit folderError(error_);
                }
                emit scanFinished();
            },
            Qt::QueuedConnection);
    });
}

void FilesModel::reload()
{
    if (!folder_.isEmpty()) {
        setFolder(folder_);
    }
}

void FilesModel::requestThumbnail(int row)
{
    if (row < 0 || row >= entries_.size()) {
        return;
    }
    const FileEntry entry = entries_.at(row);
    if (entry.isDir || !isImagePath(entry.path)) {
        return;
    }
    const QString key = cacheKey(entry);
    if (cache_.contains(key) || pending_.contains(key) || failed_.contains(key)) {
        return;
    }
    pending_.insert(key);
    const quint64 gen = generation_.load();
    pool_.start([this, gen, key, entry, pixels = thumbnailSize_]() {
        const int delay = jobDelayMs_.load();
        if (delay > 0) {
            QThread::msleep(static_cast<unsigned long>(delay));
        }
        const QImage image = browser_thumbnail(entry.path, pixels);
        QMetaObject::invokeMethod(
            this,
            [this, gen, key, path = entry.path, image, pixels = thumbnailSize_]() {
                if (gen != generation_.load()) {
                    return;
                }
                pending_.remove(key);
                if (pixels != thumbnailSize_) {
                    return;
                }
                if (image.isNull()) {
                    failed_.insert(key);
                    return;
                }
                storeCache(key, image);
                const int row = rowByPath_.value(path, -1);
                if (row >= 0) {
                    const QModelIndex idx = index(row, 0);
                    emit dataChanged(idx, idx, {Qt::DecorationRole});
                }
            },
            Qt::QueuedConnection);
    });
}

QVariant FilesModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= entries_.size()) {
        return {};
    }
    const FileEntry& entry = entries_.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case NameRole:
        return entry.name;
    case PathRole:
        return entry.path;
    case SizeRole:
        return entry.size;
    case ModifiedRole:
        return entry.modifiedMs;
    case TypeRole:
        return entry.type;
    case RatingRole:
        return 0;
    case IsDirRole:
        return entry.isDir;
    case Qt::ToolTipRole:
        return entry.path;
    case Qt::DecorationRole: {
        if (entry.isDir) {
            return iconProvider_.icon(QFileInfo(entry.path));
        }
        if (isImagePath(entry.path)) {
            const QString key = cacheKey(entry);
            if (cache_.contains(key)) {
                return QIcon(QPixmap::fromImage(cache_.value(key)));
            }
            if (!failed_.contains(key)) {
                const_cast<FilesModel*>(this)->requestThumbnail(index.row());
            }
            return QIcon(QApplication::style()->standardIcon(QStyle::SP_FileIcon));
        }
        return iconProvider_.icon(QFileInfo(entry.path));
    }
    default:
        return {};
    }
}

FileFilterProxyModel::FileFilterProxyModel(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    setSortRole(FilesModel::NameRole);
    sort(0, Qt::AscendingOrder);
}

void FileFilterProxyModel::setFilterText(const QString& text)
{
    filter_ = text.trimmed();
    invalidateFilter();
}

bool FileFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const
{
    if (filter_.isEmpty()) {
        return true;
    }
    const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
    return idx.data(FilesModel::NameRole).toString().contains(filter_, Qt::CaseInsensitive);
}

bool FileFilterProxyModel::lessThan(const QModelIndex& left, const QModelIndex& right) const
{
    const QVariant l = left.data(sortRole_);
    const QVariant r = right.data(sortRole_);
    if (sortRole_ == FilesModel::NameRole || sortRole_ == FilesModel::TypeRole) {
        const int cmp = QString::compare(l.toString(), r.toString(), Qt::CaseInsensitive);
        return cmp < 0;
    }
    return l.toLongLong() < r.toLongLong();
}

} // namespace pictura

#include "moc_files_model.cpp"
