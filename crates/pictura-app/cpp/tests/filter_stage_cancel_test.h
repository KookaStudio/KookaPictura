#pragma once

#include <QtTest/QtTest>
#include <QtCore/QCoreApplication>
#include <QtCore/QPointer>
#include <QtCore/QSysInfo>
#include <QtCore/QTimer>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>

#include <functional>
#include <memory>
#include <utility>

#include "api/filters_bridge.h"
#include "api/selection_bridge.h"
#include "filter_workspace_profile.h"
#include "frame.h"
#include "image_view.h"

namespace pictura::test {

constexpr qint64 kFilterCancellationLimit = 100000000;

class FilterStageWorkerProbe {
public:
    bool arm(const QByteArray& scope, const QByteArray& stage)
    {
        armed_ = filter_cancel_profile_arm_for_test(QString::fromLatin1(scope), QString::fromLatin1(stage));
        return armed_;
    }

    ~FilterStageWorkerProbe()
    {
        if (armed_) { filter_cancel_profile_clear_for_test(); }
    }

    struct Sample {
        qint64 work = 0;
        qint64 elapsed = -1;
        qint64 bodyReturn = -1;
    };

    static Sample sample()
    {
        const auto data = filter_cancel_profile_sample_for_test();
        if (data.size() != 3) { return {}; }
        return {data[0], data[1], data[2]};
    }

private:
    bool armed_ = false;
};

class FilterRecoveryPaint : public QObject {
public:
    explicit FilterRecoveryPaint(QWidget& canvas, std::function<qint64()> clock)
        : canvas_(&canvas), clock_(std::move(clock))
    {
        canvas_->installEventFilter(this);
        canvas_->update();
    }

    qint64 restored() const { return restored_; }

protected:
    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (object == canvas_.data() && event->type() == QEvent::Paint && !paintSeen_) {
            paintSeen_ = true;
            QTimer::singleShot(0, this, [this] {
                if (!canvas_) { return; }
                postedInput_ = new QKeyEvent(QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier);
                QCoreApplication::postEvent(canvas_, postedInput_);
            });
        }
        if (object == canvas_.data() && event == postedInput_) {
            postedInput_ = nullptr;
            restored_ = clock_();
        }
        return false;
    }

private:
    QPointer<QWidget> canvas_;
    std::function<qint64()> clock_;
    qint64 restored_ = -1;
    bool paintSeen_ = false;
    QEvent* postedInput_ = nullptr;
};

inline QByteArray profileSelectionBytes(const PictureView& view)
{
    const auto bytes = selection_coverage_bytes(view);
    if (bytes.empty()) { return {}; }
    return QByteArray(reinterpret_cast<const char*>(bytes.data()), qsizetype(bytes.size()));
}

inline void reportFilterStagePlatform(const QByteArray& stage, const QWidget& canvas)
{
    qInfo().noquote() << "filter stage profile" << stage << "backend=CPU"
                      << QSysInfo::currentCpuArchitecture() << QSysInfo::prettyProductName()
                      << QApplication::platformName() << qVersion() << "DPR" << canvas.devicePixelRatioF();
}

inline void measureWorkspaceRecovery(const QByteArray& stage, QDialog& dialog, QWidget& canvas,
                                     const FilterWorkspaceCancellation* uiProbe,
                                     const std::function<bool()>& reaped)
{
    const bool merge = stage == "vp-preview-merge";
    const bool worker = !uiProbe || merge;
    auto clock = [uiProbe] {
        return uiProbe ? uiProbe->sample().elapsed : FilterStageWorkerProbe::sample().elapsed;
    };
    qint64 exitObserved = -1;
    qint64 dispatched = -1;
    std::unique_ptr<FilterRecoveryPaint> recovery;
    QTimer poll;
    poll.setTimerType(Qt::PreciseTimer);
    poll.setInterval(1);
    QObject::connect(&poll, &QTimer::timeout, &poll, [&] {
        const qint64 elapsed = clock();
        if (elapsed < 0) { return; }
        if (!uiProbe && dialog.isVisible() && dispatched < 0) {
            dispatched = elapsed;
            QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QCoreApplication::sendEvent(&dialog, &escape);
        }
        if (dialog.isVisible()) { return; }
        if (worker && exitObserved < 0 && reaped()) { exitObserved = clock(); }
        if (!recovery) { recovery = std::make_unique<FilterRecoveryPaint>(canvas, clock); }
    });
    poll.start();
    const bool recovered = QTest::qWaitFor([&] {
        return recovery && recovery->restored() >= 0 && (!worker || exitObserved >= 0);
    }, 20000);
    poll.stop();
    if (!recovered) {
        const auto rust = !uiProbe ? FilterStageWorkerProbe::sample() : FilterStageWorkerProbe::Sample{};
        const auto ui = uiProbe ? uiProbe->sample() : FilterWorkspaceCancellation::Sample{};
        qWarning().noquote() << "filter stage recovery timed out:" << stage
                             << "completed work" << (uiProbe ? ui.work : rust.work)
                             << "request elapsed ns" << (uiProbe ? ui.elapsed : rust.elapsed)
                             << "worker body return ns" << rust.bodyReturn
                             << "dialog visible" << dialog.isVisible()
                             << "Escape dispatch ns" << (uiProbe ? ui.dispatch : dispatched)
                             << "worker exit ns" << exitObserved
                             << "document recovery started" << bool(recovery)
                             << "restored paint and input ns" << (recovery ? recovery->restored() : -1);
    }
    QVERIFY(recovered);
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    const auto ui = uiProbe ? uiProbe->sample() : FilterWorkspaceCancellation::Sample{};
    const auto rust = !uiProbe ? FilterStageWorkerProbe::sample() : FilterStageWorkerProbe::Sample{};
    if (uiProbe) { QVERIFY(ui.dispatch >= 0); }
    if (worker) { QVERIFY((merge ? ui.work : rust.work) > 0); }
    if (!uiProbe) { QVERIFY(rust.bodyReturn >= 0 && rust.bodyReturn <= exitObserved); }
    qInfo().noquote() << "filter cancellation" << stage
                      << "completed_work" << (uiProbe ? ui.work : rust.work)
                      << "qt_dispatch_ns" << (uiProbe ? ui.dispatch : dispatched)
                      << "worker_body_return_ns" << rust.bodyReturn
                      << "worker_exit_observed_ns" << exitObserved
                      << "restored_paint_and_input_ns" << recovery->restored();
    QVERIFY(recovery->restored() <= kFilterCancellationLimit);
    if (worker) { QVERIFY(exitObserved <= kFilterCancellationLimit); }
}

} // namespace pictura::test
