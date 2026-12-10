#pragma once

#include "google_fonts_catalogue.h"

#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QObject>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QUrl>

#include <functional>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;

namespace pictura {

// The Google Fonts download cache and the record of installed families, under
// $XDG_STATE_HOME/kooka-pictura/google-fonts/: `files/<commit>/<dir>/<file>`
// holds every fetched font and licence file, by the catalogue commit it came
// from, and `installed.json` the installed ones with their provenance. One store per process: the font database it
// adds to is process-wide.
class GoogleFontsStore : public QObject {
    Q_OBJECT

public:
    static GoogleFontsStore& instance();

    // The catalogue, loaded on first use (GoogleFontsCatalogue::bundled()).
    const GoogleFontsCatalogue& catalogue();
    void setCatalogueForTest(const GoogleFontsCatalogue& catalogue);

    // PICTURA_GOOGLE_FONTS_URL when set, else the catalogue's base.
    QUrl baseUrl();
    // Remote downloads are refused in headless and self-test processes; a
    // file:// source is always read.
    void setNetworkAllowedForTest(std::optional<bool> allowed);

    QString cacheRoot() const;
    // Under the current catalogue's commit, or under `commit`.
    QString cachedPath(const QString& dir, const QString& file);
    QString cachedPath(const QString& commit, const QString& dir, const QString& file) const;
    bool isCached(const QString& dir, const QString& file);

    // Fetch one file into the cache; `done` runs with an empty error on
    // success, at once when the file is already cached. A font file is kept
    // only when Qt reads it as a font.
    using Done = std::function<void(const QString& error)>;
    void fetch(const QString& dir, const QString& file, Done done, bool urgent = false);
    // Drop queued fetches nobody waits on but a preview.
    void cancelQueuedPreviews();
    // Requests started, for the tests that check a cached file is not fetched.
    int requestCount() const { return requestCount_; }
    // No fetch queued or running.
    bool isIdle() const { return pending_.isEmpty(); }

    // Fetch the variant's file and the family's licence, record them, and add
    // the font to the application font database. installFinished follows.
    void install(const GoogleFontFamily& family, const GoogleFontVariant& variant);
    bool isInstalled(const QString& dir, const QString& file) const;
    // The installed entries; empty when there are none or the file cannot be
    // read.
    QJsonArray manifest() const;
    // The installed entries, or nullopt when installed.json exists but cannot
    // be read (unreadable, too large, or not a manifest), which an install
    // must not overwrite.
    std::optional<QJsonArray> readManifest() const;

    // Add every recorded file whose bytes match its digest to the font
    // database; returns how many were added. Runs once per cache root.
    int restore();
    // The next restore() reads the manifest again.
    void forgetRestoreForTest();

signals:
    void fetched(const QString& dir, const QString& file, const QString& error);
    void installFinished(const QString& family, const QString& variant, const QString& error);

private:
    explicit GoogleFontsStore(QObject* parent = nullptr);

    struct Pending {
        QString dir;
        QString file;
        bool font = true;
        QList<Done> waiters;
        bool previewOnly = true;
    };

    bool networkAllowed() const;
    void pump();
    void start(const QString& key);
    void finish(const QString& key, const QByteArray& bytes, QString error);
    bool addToFontDatabase(const QString& path, const QByteArray& bytes);
    bool writeManifest(const QJsonArray& entries);
    void recordInstall(const GoogleFontFamily& family, const GoogleFontVariant& variant);

    QNetworkAccessManager* manager_ = nullptr;
    std::optional<GoogleFontsCatalogue> catalogue_;
    std::optional<bool> networkAllowedForTest_;
    QHash<QString, Pending> pending_;
    QList<QString> queue_;
    QSet<QString> active_;
    QHash<QString, int> fontIds_;
    QSet<QString> restoredRoots_;
    int requestCount_ = 0;
};

} // namespace pictura
