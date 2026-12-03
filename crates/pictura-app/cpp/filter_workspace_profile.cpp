#include "filter_workspace_profile.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QPointer>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QDialog>

#include <chrono>
#include <mutex>

namespace pictura {

using ProbeClock = std::chrono::steady_clock;

struct FilterWorkspaceCancellation::State {
    QByteArray stage;
    QPointer<QDialog> dialog;
    int tool = -1;
    qint64 minimumCount = 0;
    ProbeClock::time_point requested;
    qint64 dispatch = -1;
    qint64 work = 0;
    bool closed = false;
};

namespace {

std::mutex probeMutex;
std::weak_ptr<FilterWorkspaceCancellation::State> activeProbe;
std::atomic_bool probeArmed{false};

qint64 elapsed(ProbeClock::time_point from)
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(ProbeClock::now() - from).count();
}

void request(const char* stage, qint64 work, std::atomic_bool* flag)
{
    const std::lock_guard lock(probeMutex);
    auto probe = activeProbe.lock();
    if (!probe || probe->stage != stage || (probe->tool >= 0 && work != probe->tool)
        || work < probe->minimumCount || probe->requested != ProbeClock::time_point{}) {
        return;
    }
    probe->requested = ProbeClock::now();
    probe->work = work;
    if (flag) { flag->store(true); }
    QMetaObject::invokeMethod(QCoreApplication::instance(), [probe] {
        QDialog* dialog = nullptr;
        {
            const std::lock_guard lock(probeMutex);
            if (probe->closed || !probe->dialog) { return; }
            dialog = probe->dialog.data();
            probe->dispatch = elapsed(probe->requested);
        }
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(dialog, &escape);
    }, Qt::QueuedConnection);
}

} // namespace

FilterWorkspaceCancellation::FilterWorkspaceCancellation(const QByteArray& stage, QDialog& dialog,
                                                         int tool, qint64 minimumCount)
    : state_(std::make_shared<State>())
{
    const std::lock_guard lock(probeMutex);
    state_->stage = stage;
    state_->dialog = &dialog;
    state_->tool = tool;
    state_->minimumCount = minimumCount;
    Q_ASSERT(activeProbe.expired());
    activeProbe = state_;
    probeArmed.store(true, std::memory_order_release);
}

FilterWorkspaceCancellation::~FilterWorkspaceCancellation()
{
    const std::lock_guard lock(probeMutex);
    state_->closed = true;
    activeProbe.reset();
    probeArmed.store(false, std::memory_order_release);
}

FilterWorkspaceCancellation::Sample FilterWorkspaceCancellation::sample() const
{
    const std::lock_guard lock(probeMutex);
    if (state_->requested == ProbeClock::time_point{}) { return {}; }
    return {elapsed(state_->requested), state_->dispatch, state_->work};
}

bool FilterWorkspaceCancellation::armed()
{
    return probeArmed.load(std::memory_order_acquire);
}

void FilterWorkspaceCancellation::requestUiStage(const char* stage, qint64 work)
{
    request(stage, work, nullptr);
}

void FilterWorkspaceCancellation::requestMerge(std::atomic_bool& flag, qint64 copiedBytes)
{
    request("vp-preview-merge", copiedBytes, &flag);
}

} // namespace pictura
