#pragma once

#include "batch_options.h"

#include <QtCore/QDate>
#include <QtCore/QFile>
#include <QtCore/QHash>
#include <QtCore/QObject>
#include <QtCore/QPair>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>

#include <functional>
#include <memory>
#include <optional>

class QProgressDialog;

namespace pictura {

class ControlScope;
class PicturaMainWindow;
class PictureView;

// Runs one validated Batch: per input open (or activate), play the action with
// dialogs suppressed, apply the destination, close. Signal-driven: it waits on
// `documentOpenFinished` and `ActionsPanel::playbackFinished` instead of
// nesting event loops, so Cancel lands between steps.
class BatchRunner : public QObject {
    Q_OBJECT

public:
    using MessageHandler = std::function<void(const QString& title, const QString& text)>;

    BatchRunner(PicturaMainWindow& frame, const BatchOptions& options, QObject* parent = nullptr);
    ~BatchRunner() override;

    // Run a droplet: the inputs are the files and folders in `paths`, and no
    // document outlives its input. With `headless` nothing is shown, and an
    // input whose action opens a dialog fails. Call before start().
    void setDroplet(const QStringList& paths, bool headless);

    // Resolve the inputs and begin. False (with the reason in startError())
    // when nothing can run.
    bool start();
    void cancel();
    bool isRunning() const { return running_; }
    QString startError() const { return startError_; }

    int processedCount() const { return processed_; }
    int errorCount() const { return errors_; }
    bool wasCancelled() const { return cancelled_; }
    QString stopError() const { return stopError_; }
    QStringList inputs() const;

    QProgressDialog* progressDialog() const;
    // Whether this run redirects replayed Save As steps (the override).
    bool redirectsSaveAs() const;
    // The batch path for a Save As step in `format`; empty refuses the save.
    QString saveAsRedirect(const QString& format);
    bool isDroplet() const { return droplet_; }
    // The input's own name in the folder and format of a recorded Save As.
    QString besideRecordedPath(const QString& recorded) const;
    void setMessageHandler(MessageHandler handler) { messageHandler_ = std::move(handler); }

signals:
    // Before each input: zero-based index, total, and the input's name.
    void progressChanged(int index, int total, const QString& name);
    void finished();

private:
    struct Input {
        QString path;
        QPointer<PictureView> view;
        QString name;
    };
    enum class Phase { Idle, Opening, Playing };

    void next();
    void advance();
    void onOpenFinished(quint64 token, int outcome, const QString& error, const QString& displayError);
    void handleOpen(int outcome, const QString& error, const QString& displayError);
    void play();
    void onPlaybackFinished(bool ok, const QString& error);
    QString applyDestination(QString* displayError);
    void failInput(const QString& message, const QString& displayMessage = {});
    void discardCurrent();
    void finish();
    // Why the input cannot count as processed when a headless run cancelled a
    // dialog; empty otherwise.
    QString cancelledDialogError() const;
    QString title() const;
    int indexOfView(PictureView* view) const;
    QString inputLabel() const;
    void report(const QString& text);

    PicturaMainWindow& frame_;
    BatchOptions options_;
    bool droplet_ = false;
    bool headless_ = false;
    QStringList dropletPaths_;
    std::unique_ptr<ControlScope> dialogGuard_;
    QList<Input> inputs_;
    int index_ = 0;
    Phase phase_ = Phase::Idle;
    quint64 openToken_ = 0;
    struct OpenResult { int outcome; QString error; QString displayError; };
    QHash<quint64, OpenResult> earlyOpens_;
    QPointer<PictureView> current_;
    bool batchOpened_ = false;
    bool redirectedSave_ = false;
    bool running_ = false;
    bool cancelled_ = false;
    bool logging_ = false;
    int processed_ = 0;
    int errors_ = 0;
    QString stopError_;
    QString stopDisplayError_;
    QString startError_;
    QDate date_;
    QFile log_;
    QPointer<QProgressDialog> progress_;
    MessageHandler messageHandler_;
    QList<QMetaObject::Connection> connections_;
};

// The frame's Batch entry points: the dialog, starting a run, and the run in
// progress, which a replayed Save As step consults for the override.
class BatchHost : public QObject {
public:
    explicit BatchHost(PicturaMainWindow& frame);

    void showDialog();
    // Validate and start a batch; false when one cannot start.
    bool start(const BatchOptions& options);
    void showDropletDialog();
    // Load the droplet file's actions into this process and run them over
    // `paths`; false with `error` set when it cannot start. The caller owns the
    // process: see runDroplet().
    bool startDroplet(const QString& file, const QStringList& paths, bool headless,
                      QString* error);
    BatchRunner* runner() const { return runner_; }
    bool running() const;
    // Where a replayed Save step writes during a droplet run: the active
    // document's own file, not the one open while the step was recorded.
    std::optional<QString> saveRedirect() const;
    // Where a replayed Save As step writes during a run that overrides it, or
    // in a droplet, where every input would replace the `recorded` file.
    std::optional<QString> saveAsRedirect(const QString& format, const QString& recorded);
    void setMessageHandler(BatchRunner::MessageHandler handler)
    {
        messageHandler_ = std::move(handler);
    }

private:
    void report(const QString& title, const QString& text);

    PicturaMainWindow& frame_;
    QPointer<BatchRunner> runner_;
    BatchRunner::MessageHandler messageHandler_;
};

} // namespace pictura
