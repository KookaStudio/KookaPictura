#include "filter_commit.h"

#include <QtCore/QEvent>
#include <QtCore/QPointer>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QWidget>

#include "busy_job.h"
#include "api/filters_bridge.h"

namespace pictura {
namespace {

class FilterInputGuard final : public QObject {
public:
    FilterInputGuard(QWidget* parent, PictureView* view)
        : root_(parent ? parent->window() : QApplication::activeWindow()), view_(view)
    {
        qApp->installEventFilter(this);
    }

    ~FilterInputGuard() override { qApp->removeEventFilter(this); }

protected:
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        bool belongs = false;
        for (QObject* object = receiver; object; object = object->parent()) {
            if (auto* progress = qobject_cast<QProgressDialog*>(object);
                progress && progress->objectName() == QLatin1String("jobProgress")) {
                return false;
            }
            if (object == root_.data()) { belongs = true; break; }
        }
        if (!belongs) { return false; }
        switch (event->type()) {
        case QEvent::Close:
            event->ignore();
            return true;
        case QEvent::KeyPress:
            if (static_cast<const QKeyEvent*>(event)->key() == Qt::Key_Escape && view_) {
                filter_commit_cancel(*view_);
            }
            return true;
        case QEvent::KeyRelease:
        case QEvent::Shortcut:
        case QEvent::ShortcutOverride:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::Wheel:
        case QEvent::ContextMenu:
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::TabletPress:
        case QEvent::TabletMove:
        case QEvent::TabletRelease:
        case QEvent::DragEnter:
        case QEvent::DragMove:
        case QEvent::Drop:
            return true;
        default:
            return false;
        }
    }

private:
    QPointer<QWidget> root_;
    QPointer<PictureView> view_;
};

} // namespace

QString filterHistoryLabel(const QString& name)
{
    return QStringLiteral("Filter: %1").arg(name);
}

bool runFilterCommit(QWidget* parent, PictureView* view, const QString& name,
                     const std::function<bool()>& start)
{
    if (!view) {
        return false;
    }
    const QPointer<PictureView> guardedView(view);
    FilterInputGuard inputGuard(parent, view);
    return runCancellableJob(
        nullptr, name,
        QApplication::translate("FilterCommit", "Applying %1…").arg(name),
        start,
        [guardedView] { return guardedView && filter_commit_running(*guardedView); },
        [guardedView] { return guardedView ? filter_commit_progress(*guardedView) : -1; },
        [guardedView] { if (guardedView) { filter_commit_cancel(*guardedView); } },
        [guardedView] { return guardedView && filter_commit_finish(*guardedView); });
}

} // namespace pictura
