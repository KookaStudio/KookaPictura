#include "visual_assets.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QJsonDocument>
#include <QtCore/QLoggingCategory>
#include <QtCore/QSaveFile>
#include <QtCore/QStandardPaths>
#include <QtGui/QImageReader>

namespace pictura::visual_assets {
Q_LOGGING_CATEGORY(artworkCacheLog, "pictura.artwork.cache", QtWarningMsg)

namespace {

QString findRoot()
{
    const QString overridePath = qEnvironmentVariable("PICTURA_ARTWORK_ROOT");
    if (!overridePath.isEmpty()) {
        return QFileInfo(overridePath).canonicalFilePath();
    }

    const QDir executable(QCoreApplication::applicationDirPath());
    const auto candidates = {
#ifdef Q_OS_MACOS
        executable.filePath(QStringLiteral("../Resources/artwork")),
#endif
        executable.filePath(QStringLiteral("artwork")),
        executable.filePath(QStringLiteral(PICTURA_ARTWORK_INSTALL_RELATIVE)),
    };
    QString incompleteRoot;
    for (const QString& candidate : candidates) {
        const QDir directory(candidate);
        const bool hasIcons = directory.exists(QStringLiteral("icons/app-map.json"));
        const bool hasCursors = directory.exists(QStringLiteral("cursors/map.json"));
        if (hasIcons && hasCursors) {
            return QFileInfo(candidate).canonicalFilePath();
        }
        if (incompleteRoot.isEmpty() && (hasIcons || hasCursors)) {
            incompleteRoot = QFileInfo(candidate).canonicalFilePath();
        }
    }
    return incompleteRoot;
}

const QString& rootPath()
{
    static const QString root = findRoot();
    return root;
}

QJsonObject readBindings(const QString& relativePath)
{
    QFile file(assetPath(relativePath));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).object()
        .value(QStringLiteral("bindings")).toObject();
}

} // namespace

QString rasterCachePath(const SvgSource& source, const QByteArray& variant)
{
    static const QString cacheBase =
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (cacheBase.isEmpty()) {
        return {};
    }
    const QDir root(cacheBase);
    const QString subdirectory = QStringLiteral("visual-artwork-v1");
    if (!root.mkpath(subdirectory)) {
        return {};
    }

    QCryptographicHash key(QCryptographicHash::Sha256);
    key.addData(source.digest);
    key.addData(QByteArray(qVersion()));
    key.addData(variant);
    return root.filePath(subdirectory + QLatin1Char('/')
                         + QString::fromLatin1(key.result().toHex()) + QStringLiteral(".png"));
}

QString assetPath(const QString& relativePath)
{
    const QString& root = rootPath();
    if (root.isEmpty() || relativePath.isEmpty() || QDir::isAbsolutePath(relativePath)
        || relativePath.contains(QLatin1Char('\\')) || relativePath.contains(QLatin1Char(':'))
        || QDir::cleanPath(relativePath) != relativePath) {
        return {};
    }
    const QFileInfo file(QDir(root).filePath(relativePath));
    const QString path = file.canonicalFilePath();
    return file.isFile() && path.startsWith(root + QLatin1Char('/')) ? path : QString();
}

const QJsonObject& iconBindings()
{
    static const QJsonObject bindings = readBindings(QStringLiteral("icons/app-map.json"));
    return bindings;
}

const QJsonObject& cursorBindings()
{
    static const QJsonObject bindings = readBindings(QStringLiteral("cursors/map.json"));
    return bindings;
}

void load()
{
    (void)iconBindings();
    (void)cursorBindings();
}

QString iconPath(const QString& id, bool light)
{
    const QString path = iconBindings().value(id).toObject()
        .value(QStringLiteral("asset")).toString();
    if (!path.endsWith(QStringLiteral(".svg")))
        return {};
    return assetPath(light ? QStringLiteral("light/") + path : path);
}

QString quotedStylesheetPath(const QString& id, bool light)
{
    QString path = iconPath(id, light);
    if (light && path.isEmpty())
        path = iconPath(id);
    path.replace(QLatin1Char('"'), QString(QLatin1Char('\\')) + QLatin1Char('"'));
    return QLatin1Char('"') + path + QLatin1Char('"');
}

SvgSource svgSource(const QString& path)
{
    static QHash<QString, SvgSource> sources;
    if (const auto found = sources.constFind(path); found != sources.constEnd()) {
        return found.value();
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto bytes = file.readAll();
    if (bytes.isEmpty()) {
        return {};
    }
    const SvgSource source{bytes, QCryptographicHash::hash(bytes, QCryptographicHash::Sha256)};
    sources.insert(path, source);
    return source;
}

bool publishImage(const QString& path, const QImage& image,
                  const std::function<void()>& beforeCommit)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG")) {
        return false;
    }
    if (beforeCommit) {
        beforeCommit();
    }
    return file.commit();
}

QImage cachedImage(const SvgSource& source, const QSize& pixelSize, const QByteArray& variant,
                   const std::function<QImage()>& render)
{
    const QString path = rasterCachePath(source, variant);
    if (!path.isEmpty()) {
        QImageReader reader(path, "png");
        if (reader.size() == pixelSize) {
            const QImage image = reader.read();
            if (!image.isNull()) {
                qCDebug(artworkCacheLog) << "cache hit";
                return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            }
        }
    }
    qCDebug(artworkCacheLog) << "cache render";
    QImage image = render();
    if (!image.isNull() && !path.isEmpty()) {
        publishImage(path, image);
    }
    return image;
}

} // namespace pictura::visual_assets
