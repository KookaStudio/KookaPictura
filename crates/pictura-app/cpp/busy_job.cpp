#include "busy_job.h"
#include "icons.h"
#include "preferences.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QEventLoop>
#include <QtCore/QPointer>
#include <QtCore/QScopeGuard>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QVBoxLayout>

#include <limits>

namespace pictura {

namespace {

// A job faster than this shows only the wait cursor, so a quick save or filter
// does not flash a window.
constexpr qint64 kBusyWindowDelayMs = 250;
// Long enough for the next job of a batch to start.
constexpr int kDoneBeepDelayMs = 300;

QTimer* doneBeep()
{
    static QPointer<QTimer> timer;
    if (!timer) {
        timer = new QTimer(qApp);
        timer->setObjectName(QStringLiteral("jobDoneBeep"));
        timer->setSingleShot(true);
        timer->setInterval(kDoneBeepDelayMs);
        QObject::connect(timer, &QTimer::timeout, qApp, [] { QApplication::beep(); });
    }
    return timer;
}

// Take over a beep that has not sounded yet: the run time it stands for, or 0.
qint64 takeDoneBeep()
{
    const bool owed = doneBeep()->isActive();
    doneBeep()->stop();
    return owed ? kBusyWindowDelayMs : 0;
}

} // namespace

void scheduleDoneBeep(qint64 elapsedMs)
{
    if (elapsedMs >= kBusyWindowDelayMs && loadPreferences().beepWhenDone) {
        doneBeep()->start();
    }
}

bool runBusyJob(QWidget* parent, const QString& title, const QString& label,
                const std::function<bool()>& start, const std::function<bool()>& running,
                const std::function<bool()>& finish)
{
    qint64 ran = takeDoneBeep();
    if (!start()) {
        scheduleDoneBeep(ran);
        return false;
    }
    if (running()) {
        QApplication::setOverrideCursor(pictura::cursor(Qt::WaitCursor));
        QDialog busy(parent, Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint);
        busy.setObjectName(QStringLiteral("jobBusy"));
        busy.setWindowTitle(title);
        auto* layout = new QVBoxLayout(&busy);
        layout->addWidget(new QLabel(label, &busy));
        auto* bar = new QProgressBar(&busy);
        bar->setRange(0, 0);
        bar->setTextVisible(false);
        bar->setMinimumWidth(260);
        layout->addWidget(bar);

        QEventLoop loop;
        QTimer poll;
        poll.setInterval(16);
        QElapsedTimer elapsed;
        elapsed.start();
        QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
            if (!running()) {
                loop.quit();
            } else if (!busy.isVisible() && elapsed.elapsed() >= kBusyWindowDelayMs) {
                busy.show();
            }
        });
        poll.start();
        // Paints, timers and the busy bar keep running; clicks and keys wait
        // until the job has landed.
        loop.exec(QEventLoop::ExcludeUserInputEvents);
        busy.hide();
        QApplication::restoreOverrideCursor();
        ran = qMax(ran, elapsed.elapsed());
    }
    scheduleDoneBeep(ran);
    return finish();
}

bool runCancellableJob(QWidget* parent, const QString& title, const QString& label,
                       const std::function<bool()>& start, const std::function<bool()>& running,
                       const std::function<int()>& progress, const std::function<void()>& cancel,
                       const std::function<bool()>& finish)
{
    const QPointer<QWidget> owner(parent);
    const qint64 owed = takeDoneBeep();
    if (!start() || (parent && !owner)) {
        scheduleDoneBeep(owed);
        return false;
    }
    QPointer<QProgressDialog> dialog = new QProgressDialog(label, QObject::tr("Cancel"), 0, 1000, parent);
    const auto deleteDialog = qScopeGuard([&] { delete dialog.data(); });
    dialog->setObjectName(QStringLiteral("jobProgress"));
    dialog->setWindowTitle(title);
    dialog->setWindowModality(Qt::WindowModal);
    // Shown below on a clock: the dialog's own estimate would show a job
    // whose progress predicts a long run before the 250 ms have passed.
    dialog->setMinimumDuration(std::numeric_limits<int>::max());
    dialog->setAutoClose(false);
    dialog->setAutoReset(false);
    bool stopped = false;
    QObject::connect(dialog.data(), &QProgressDialog::canceled, dialog.data(), [&] {
        stopped = true;
        cancel();
    });
    // Esc rejects the dialog; it cancels the job like the button.
    QObject::connect(dialog.data(), &QDialog::rejected, dialog.data(), [&] {
        stopped = true;
        cancel();
    });

    QEventLoop loop;
    if (owner) {
        QObject::connect(owner.data(), &QObject::destroyed, &loop, &QEventLoop::quit);
    }
    QTimer poll;
    poll.setInterval(16);
    QElapsedTimer elapsed;
    elapsed.start();
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        if (!dialog || (parent && !owner) || !running()) {
            loop.quit();
            return;
        }
        if (!dialog->isVisible() && !stopped && elapsed.elapsed() >= kBusyWindowDelayMs) {
            dialog->show();
        }
        // A negative value is a job that cannot count its work: a busy bar.
        if (!dialog) return;
        const int value = progress();
        if (!dialog) return;
        if (value < 0) {
            dialog->setRange(0, 0);
        } else {
            dialog->setRange(0, 1000);
            dialog->setValue(value);
        }
    });
    poll.start();
    if (running()) {
        QApplication::setOverrideCursor(pictura::cursor(Qt::WaitCursor));
        loop.exec();
        QApplication::restoreOverrideCursor();
    }
    poll.stop();
    if (parent && !owner) return false;
    if (dialog) dialog->hide();
    scheduleDoneBeep(stopped ? owed : qMax(owed, elapsed.elapsed()));
    return finish();
}

} // namespace pictura
