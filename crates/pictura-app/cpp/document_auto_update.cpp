#include "document_auto_update.h"

#include "api/document_api.h"
#include "api/engine_bridge.h"
#include "document_registry.h"
#include "document_window.h"
#include "localization.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>

#include <utility>

namespace pictura {

namespace {

// How long a file must stay the same before it is read.
constexpr int kSettleMs = 400;

} // namespace

DocumentAutoUpdate::DocumentAutoUpdate(DocumentRegistry& documents, Hooks hooks)
    : documents_(documents)
    , hooks_(std::move(hooks))
{
    settle_.setSingleShot(true);
    settle_.setInterval(kSettleMs);
    connect(&settle_, &QTimer::timeout, this, [this] { check(); });
    // Not restarted while it runs: a folder that keeps changing must not hold
    // the check back.
    const auto changed = [this] {
        if (!settle_.isActive()) {
            settle_.start();
        }
    };
    connect(&watcher_, &QFileSystemWatcher::fileChanged, this, changed);
    // A program that saves through a temporary file replaces the watched one.
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, changed);
}

void DocumentAutoUpdate::setEnabled(bool on)
{
    if (enabled_ == on) {
        return;
    }
    enabled_ = on;
    settle_.stop();
    watched_.clear();
    sync();
}

void DocumentAutoUpdate::sync()
{
    QHash<PictureView*, Watched> next;
    for (const DocEntry* entry : documents_.docs()) {
        if (!entry->view || entry->loading) {
            continue;
        }
        const Reading read = reading_.take(entry->view);
        const QString path = document_api::filePath(*entry->view);
        if (!enabled_ || path.isEmpty()) {
            continue;
        }
        Watched file = watched_.value(entry->view);
        if (file.path != path) {
            const Stamp now = stampOf(path);
            file.path = path;
            file.current = file.seen = read.view && read.path == path ? read.stamp : now;
            // Changed while it was read, before anything watched it.
            if (now != file.current && !settle_.isActive()) {
                settle_.start();
            }
        }
        next.insert(entry->view, file);
    }
    watched_ = std::move(next);
    watchFiles();
}

void DocumentAutoUpdate::noteReading(PictureView* view, const QString& path)
{
    reading_.insert(view, Reading{view, path, stampOf(path)});
}

void DocumentAutoUpdate::noteRead(PictureView* view)
{
    watched_.remove(view);
    sync();
}

void DocumentAutoUpdate::noteCurrent(PictureView* view)
{
    reading_.remove(view);
    watched_.remove(view);
    sync();
}

DocumentAutoUpdate::Stamp DocumentAutoUpdate::stampOf(const QString& path)
{
    const QFileInfo file(path);
    return file.isFile() ? Stamp{file.size(), file.lastModified()} : Stamp{};
}

void DocumentAutoUpdate::watchFiles()
{
    QStringList wanted;
    for (const Watched& file : std::as_const(watched_)) {
        const QFileInfo info(file.path);
        for (const QString& path : {info.absoluteFilePath(), info.absolutePath()}) {
            if (!wanted.contains(path) && QFileInfo::exists(path)) {
                wanted.append(path);
            }
        }
    }
    const QStringList watching = watcher_.files() + watcher_.directories();
    for (const QString& path : watching) {
        if (!wanted.contains(path)) {
            watcher_.removePath(path);
        }
    }
    for (const QString& path : std::as_const(wanted)) {
        if (!watching.contains(path)) {
            watcher_.addPath(path);
        }
    }
}

void DocumentAutoUpdate::check()
{
    // A replaced file is a new one to the watcher.
    watchFiles();
    const auto views = watched_.keys();
    for (PictureView* view : views) {
        const auto file = watched_.find(view);
        if (file == watched_.end() || documents_.indexOfView(view) < 0) {
            continue;
        }
        const Stamp now = stampOf(file->path);
        if (now.size < 0 || now == file->current) {
            continue;
        }
        const QString name = isolateUiData(QFileInfo(file->path).fileName());
        if (now != file->seen && !document_api::isDirty(*view)) {
            // Said one settle time ahead: reading a large file holds the window.
            hooks_.notify(QCoreApplication::translate(
                "PicturaFiles", "%1 changed on disk. Updating it…").arg(name));
        }
        if (now != file->seen || !hooks_.ready(view)) {
            file->seen = now;
            settle_.start();
            continue;
        }
        file->current = now;
        if (document_api::isDirty(*view)) {
            hooks_.notify(QCoreApplication::translate(
                "PicturaFiles", "%1 changed on disk. It has unsaved changes, so it was not updated.")
                              .arg(name));
        } else if (!hooks_.reload(view)) {
            hooks_.notify(QCoreApplication::translate(
                "PicturaFiles", "%1 changed on disk but could not be read.").arg(name));
        } else if (document_api::openNotice(*view).isEmpty()) {
            hooks_.notify(QCoreApplication::translate(
                "PicturaFiles", "%1 was updated from disk.").arg(name));
        }
    }
}

} // namespace pictura
