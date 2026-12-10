#include "google_fonts_store.h"

#include "type_fonts.h"
#include "update_checker.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QSaveFile>
#include <QtGui/QFontDatabase>
#include <QtGui/QRawFont>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace pictura {

namespace {

// The largest Google Fonts files (CJK variable fonts) are a few tens of MiB.
constexpr qint64 kMaxFontBytes = qint64(128) << 20;
constexpr qint64 kMaxLicenseBytes = qint64(1) << 20;
constexpr qint64 kMaxManifestBytes = qint64(16) << 20;
constexpr int kParallelFetches = 4;
// A transfer that stalls this long fails, so it frees its slot.
constexpr int kTransferTimeoutMs = 30000;

QString keyOf(const QString& dir, const QString& file)
{
    return dir + QLatin1Char('/') + file;
}

bool isFontFile(const QString& file)
{
    const QString lower = file.toLower();
    return lower.endsWith(QStringLiteral(".ttf")) || lower.endsWith(QStringLiteral(".otf"));
}

QString sha256(const QByteArray& bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

} // namespace

GoogleFontsStore& GoogleFontsStore::instance()
{
    // Parented to the application so its network manager goes before Qt does.
    static QPointer<GoogleFontsStore> store;
    if (!store) {
        store = new GoogleFontsStore(QCoreApplication::instance());
    }
    return *store;
}

GoogleFontsStore::GoogleFontsStore(QObject* parent)
    : QObject(parent), manager_(new QNetworkAccessManager(this))
{
    manager_->setTransferTimeout(kTransferTimeoutMs);
}

const GoogleFontsCatalogue& GoogleFontsStore::catalogue()
{
    if (!catalogue_) {
        catalogue_ = GoogleFontsCatalogue::bundled();
    }
    return *catalogue_;
}

void GoogleFontsStore::setCatalogueForTest(const GoogleFontsCatalogue& catalogue)
{
    catalogue_ = catalogue;
}

QUrl GoogleFontsStore::baseUrl()
{
    const QString override = qEnvironmentVariable("PICTURA_GOOGLE_FONTS_URL");
    return override.isEmpty() ? catalogue().base() : QUrl(override);
}

void GoogleFontsStore::setNetworkAllowedForTest(std::optional<bool> allowed)
{
    networkAllowedForTest_ = allowed;
}

bool GoogleFontsStore::networkAllowed() const
{
    return networkAllowedForTest_.value_or(!processModeDisallowsNetwork());
}

QString GoogleFontsStore::cacheRoot() const
{
    const QString base = qEnvironmentVariable("XDG_STATE_HOME");
    const QString root = base.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/state") : base;
    return root + QStringLiteral("/kooka-pictura/google-fonts");
}

QString GoogleFontsStore::cachedPath(const QString& dir, const QString& file)
{
    return cachedPath(catalogue().commit(), dir, file);
}

QString GoogleFontsStore::cachedPath(const QString& commit, const QString& dir,
                                     const QString& file) const
{
    // A cached file is only ever recorded as coming from the commit it was
    // fetched at.
    const QString source = commit.isEmpty() ? QStringLiteral("unpinned") : commit;
    return cacheRoot() + QStringLiteral("/files/") + source + QLatin1Char('/') + keyOf(dir, file);
}

bool GoogleFontsStore::isCached(const QString& dir, const QString& file)
{
    return QFileInfo(cachedPath(dir, file)).isFile();
}

void GoogleFontsStore::fetch(const QString& dir, const QString& file, Done done, bool urgent)
{
    // A catalogue path never climbs out of the cache.
    if (dir.contains(QStringLiteral("..")) || file.contains(QLatin1Char('/'))
        || catalogue().commit().contains(QLatin1Char('/'))
        || catalogue().commit().contains(QStringLiteral(".."))
        || file.contains(QStringLiteral(".."))) {
        done(tr("%1 is not a catalogue file.").arg(file));
        return;
    }
    if (isCached(dir, file)) {
        done(QString());
        return;
    }
    const QString key = keyOf(dir, file);
    auto existing = pending_.find(key);
    if (existing != pending_.end()) {
        existing->waiters.append(std::move(done));
        if (urgent && existing->previewOnly) {
            existing->previewOnly = false;
            if (queue_.removeOne(key)) {
                queue_.prepend(key);
            }
        }
        return;
    }
    Pending pending{dir, file, isFontFile(file), {std::move(done)}, !urgent};
    pending_.insert(key, pending);
    if (urgent) {
        queue_.prepend(key);
    } else {
        queue_.append(key);
    }
    pump();
}

void GoogleFontsStore::cancelQueuedPreviews()
{
    for (auto it = queue_.begin(); it != queue_.end();) {
        if (pending_.value(*it).previewOnly) {
            pending_.remove(*it);
            it = queue_.erase(it);
        } else {
            ++it;
        }
    }
}

void GoogleFontsStore::pump()
{
    while (active_.size() < kParallelFetches && !queue_.isEmpty()) {
        start(queue_.takeFirst());
    }
}

void GoogleFontsStore::start(const QString& key)
{
    const Pending& pending = pending_[key];
    QUrl relative;
    relative.setPath(keyOf(pending.dir, pending.file), QUrl::DecodedMode);
    const QUrl base = baseUrl();
    const QUrl url = base.resolved(relative);
    QString refusal;
    if (!base.isValid() || base.isEmpty()) {
        refusal = tr("The catalogue names no download source.");
    } else if (!url.isLocalFile() && !networkAllowed()) {
        refusal = tr("Downloads are off in this process mode.");
    }
    active_.insert(key);
    if (!refusal.isEmpty()) {
        // Finish on the next turn, as a request would, so a caller's state is
        // settled before its callback runs.
        QMetaObject::invokeMethod(this, [this, key, refusal]() {
            active_.remove(key);
            finish(key, {}, refusal);
            pump();
        }, Qt::QueuedConnection);
        return;
    }
    ++requestCount_;
    const qint64 cap = pending.font ? kMaxFontBytes : kMaxLicenseBytes;
    QNetworkReply* reply = manager_->get(QNetworkRequest(url));
    auto oversize = std::make_shared<bool>(false);
    connect(reply, &QNetworkReply::downloadProgress, reply,
            [reply, cap, oversize](qint64 received, qint64 total) {
                if (received > cap || total > cap) {
                    *oversize = true;
                    reply->abort();
                }
            });
    connect(reply, &QNetworkReply::finished, this, [this, reply, key, cap, oversize]() {
        reply->deleteLater();
        active_.remove(key);
        QString error;
        QByteArray bytes;
        if (*oversize) {
            error = tr("The file is larger than %1 MiB.").arg(cap >> 20);
        } else if (reply->error() != QNetworkReply::NoError) {
            error = reply->errorString();
        } else {
            bytes = reply->readAll();
        }
        finish(key, bytes, error);
        pump();
    });
}

void GoogleFontsStore::finish(const QString& key, const QByteArray& bytes, QString error)
{
    if (!pending_.contains(key)) {
        return;
    }
    const Pending pending = pending_.take(key);
    if (error.isEmpty() && bytes.isEmpty()) {
        error = tr("%1 downloaded empty.").arg(pending.file);
    }
    if (error.isEmpty() && pending.font && !QRawFont(bytes, 12).isValid()) {
        error = tr("%1 is not a font file.").arg(pending.file);
    }
    if (error.isEmpty() && !pending.font && bytes.size() > kMaxLicenseBytes) {
        error = tr("%1 is too large for a licence file.").arg(pending.file);
    }
    if (error.isEmpty()) {
        const QString path = cachedPath(pending.dir, pending.file);
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) {
            error = tr("Could not write %1 to the font cache.").arg(pending.file);
        }
    }
    emit fetched(pending.dir, pending.file, error);
    for (const Done& done : pending.waiters) {
        done(error);
    }
}

void GoogleFontsStore::install(const GoogleFontFamily& family, const GoogleFontVariant& variant)
{
    if (variant.file.isEmpty()) {
        emit installFinished(family.name, variant.name, tr("No file holds this variant."));
        return;
    }
    const std::optional<QJsonArray> entries = readManifest();
    if (!entries) {
        emit installFinished(family.name, variant.name,
                             tr("installed.json in the font cache cannot be read. Fix or remove "
                                "it, then install again."));
        return;
    }
    // A cached file that no longer matches the digest its install recorded is
    // not that download; fetch it again rather than vouch for it.
    for (const QJsonValue& value : *entries) {
        const QJsonObject entry = value.toObject();
        if (entry.value(QStringLiteral("dir")).toString() != family.dir
            || entry.value(QStringLiteral("file")).toString() != variant.file
            || entry.value(QStringLiteral("commit")).toString() != catalogue().commit()) {
            continue;
        }
        const QString path = cachedPath(family.dir, variant.file);
        QFile cached(path);
        if (cached.open(QIODevice::ReadOnly)
            && sha256(cached.readAll()) != entry.value(QStringLiteral("sha256")).toString()) {
            cached.close();
            QFile::remove(path);
        }
    }
    QPointer<GoogleFontsStore> self(this);
    fetch(family.dir, variant.file, [self, family, variant](const QString& error) {
        if (!self) {
            return;
        }
        if (!error.isEmpty()) {
            emit self->installFinished(family.name, variant.name, error);
            return;
        }
        self->fetch(family.dir, family.licenseFile, [self, family, variant](const QString& error) {
            if (!self) {
                return;
            }
            if (!error.isEmpty()) {
                emit self->installFinished(family.name, variant.name, error);
                return;
            }
            self->recordInstall(family, variant);
        }, true);
    }, true);
}

void GoogleFontsStore::recordInstall(const GoogleFontFamily& family,
                                     const GoogleFontVariant& variant)
{
    const QString path = cachedPath(family.dir, variant.file);
    QFile file(path);
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    if (bytes.isEmpty() || !addToFontDatabase(path, bytes)) {
        emit installFinished(family.name, variant.name,
                             tr("Qt could not add %1 to the font database.").arg(variant.file));
        return;
    }
    const std::optional<QJsonArray> current = readManifest();
    if (!current) {
        emit installFinished(family.name, variant.name,
                             tr("installed.json in the font cache cannot be read. Fix or remove "
                                "it, then install again."));
        return;
    }
    QJsonArray entries;
    for (const QJsonValue& value : *current) {
        const QJsonObject entry = value.toObject();
        if (entry.value(QStringLiteral("dir")).toString() != family.dir
            || entry.value(QStringLiteral("file")).toString() != variant.file) {
            entries.append(entry);
        }
    }
    QUrl relative;
    relative.setPath(keyOf(family.dir, variant.file), QUrl::DecodedMode);
    entries.append(QJsonObject{
        {QStringLiteral("family"), family.name},
        {QStringLiteral("variant"), variant.name},
        {QStringLiteral("dir"), family.dir},
        {QStringLiteral("file"), variant.file},
        {QStringLiteral("license"), family.license},
        {QStringLiteral("licenseFile"), family.licenseFile},
        {QStringLiteral("repository"), catalogue().repository()},
        {QStringLiteral("commit"), catalogue().commit()},
        {QStringLiteral("url"), baseUrl().resolved(relative).toString()},
        {QStringLiteral("sha256"), sha256(bytes)},
        {QStringLiteral("installed"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
    });
    if (!writeManifest(entries)) {
        emit installFinished(family.name, variant.name,
                             tr("Could not record the install in the font cache."));
        return;
    }
    emit installFinished(family.name, variant.name, QString());
}

bool GoogleFontsStore::isInstalled(const QString& dir, const QString& file) const
{
    for (const QJsonValue& value : manifest()) {
        const QJsonObject entry = value.toObject();
        if (entry.value(QStringLiteral("dir")).toString() == dir
            && entry.value(QStringLiteral("file")).toString() == file) {
            return true;
        }
    }
    return false;
}

QJsonArray GoogleFontsStore::manifest() const
{
    return readManifest().value_or(QJsonArray());
}

std::optional<QJsonArray> GoogleFontsStore::readManifest() const
{
    QFile file(cacheRoot() + QStringLiteral("/installed.json"));
    if (!file.exists()) {
        return QJsonArray();
    }
    if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxManifestBytes) {
        return std::nullopt;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    const QJsonValue installed = document.object().value(QStringLiteral("installed"));
    if (error.error != QJsonParseError::NoError || !document.isObject() || !installed.isArray()) {
        return std::nullopt;
    }
    return installed.toArray();
}

bool GoogleFontsStore::writeManifest(const QJsonArray& entries)
{
    QDir().mkpath(cacheRoot());
    QSaveFile out(cacheRoot() + QStringLiteral("/installed.json"));
    const QByteArray data = QJsonDocument(QJsonObject{{QStringLiteral("version"), 1},
                                                      {QStringLiteral("installed"), entries}})
                                .toJson(QJsonDocument::Indented);
    return out.open(QIODevice::WriteOnly) && out.write(data) == data.size() && out.commit();
}

bool GoogleFontsStore::addToFontDatabase(const QString& path, const QByteArray& bytes)
{
    if (fontIds_.contains(path)) {
        return true;
    }
    const int id = QFontDatabase::addApplicationFontFromData(bytes);
    if (id < 0) {
        return false;
    }
    fontIds_.insert(path, id);
    // A document opened before the install may have asked for this family.
    typeFontsAdded(QFontDatabase::applicationFontFamilies(id));
    return true;
}

int GoogleFontsStore::restore()
{
    const QString root = cacheRoot();
    if (restoredRoots_.contains(root)) {
        return 0;
    }
    restoredRoots_.insert(root);
    int added = 0;
    for (const QJsonValue& value : manifest()) {
        const QJsonObject entry = value.toObject();
        const QString path = cachedPath(entry.value(QStringLiteral("commit")).toString(),
                                        entry.value(QStringLiteral("dir")).toString(),
                                        entry.value(QStringLiteral("file")).toString());
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxFontBytes) {
            continue;
        }
        const QByteArray bytes = file.readAll();
        // A file changed since it was installed is not the font its licence
        // and provenance describe.
        if (sha256(bytes) != entry.value(QStringLiteral("sha256")).toString()) {
            continue;
        }
        if (addToFontDatabase(path, bytes)) {
            ++added;
        }
    }
    return added;
}

void GoogleFontsStore::forgetRestoreForTest()
{
    restoredRoots_.clear();
}

} // namespace pictura

#include "moc_google_fonts_store.cpp"
