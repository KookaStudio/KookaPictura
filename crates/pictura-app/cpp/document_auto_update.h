#pragma once

#include <QtCore/QDateTime>
#include <QtCore/QFileSystemWatcher>
#include <QtCore/QHash>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QTimer>

#include <functional>

namespace pictura {

class DocumentRegistry;
class PictureView;

// General > Auto-Update Open Documents: watches the files of the open documents
// and reloads one another program changed, once the file has stopped changing.
class DocumentAutoUpdate : public QObject {
public:
    struct Hooks {
        // Whether the document can be replaced now; otherwise it waits.
        std::function<bool(PictureView*)> ready;
        std::function<bool(PictureView*)> reload;
        std::function<void(const QString& message)> notify;
    };

    DocumentAutoUpdate(DocumentRegistry& documents, Hooks hooks);

    void setEnabled(bool on);
    // Watch the files of the documents that are open now.
    void sync();
    // Pictura itself read or wrote `view`'s file: take it as unchanged.
    void noteCurrent(PictureView* view);

private:
    struct Stamp {
        qint64 size = -1;
        QDateTime modified;
        bool operator==(const Stamp& o) const { return size == o.size && modified == o.modified; }
        bool operator!=(const Stamp& o) const { return !(*this == o); }
    };
    struct Watched {
        QString path;
        // The file as the document last saw it, and as the last check did.
        Stamp current;
        Stamp seen;
    };

    static Stamp stampOf(const QString& path);
    void watchFiles();
    void check();

    DocumentRegistry& documents_;
    Hooks hooks_;
    bool enabled_ = false;
    QHash<PictureView*, Watched> watched_;
    QFileSystemWatcher watcher_;
    QTimer settle_;
};

} // namespace pictura
