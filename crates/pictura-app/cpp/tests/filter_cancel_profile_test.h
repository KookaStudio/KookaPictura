#pragma once

#include <QtTest/QtTest>
#include <QtCore/QElapsedTimer>
#include <QtCore/QSysInfo>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QPushButton>

#include <algorithm>
#include <array>
#include <chrono>

#include "api/filters_bridge.h"
#include "filter_commit.h"
#include "filter_preview_watchdog.h"
#include "frame.h"
#include "qt_test_support.h"

namespace pictura::test {

inline void profileFilterCommitCancellation()
{
    if (!qEnvironmentVariableIsSet("PICTURA_PROFILE_FILTER_CANCEL")) {
        QSKIP("Set PICTURA_PROFILE_FILTER_CANCEL on a representative system to measure latency");
    }
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    qInfo().noquote() << "Filter UI cancellation" << QSysInfo::currentCpuArchitecture()
                      << QSysInfo::prettyProductName() << QApplication::platformName()
                      << "6000x4000 CPU warmup=1 samples=3";
    struct ProfileCase {
        const char* name;
        bool gallery;
        bool live;
        QString filter;
        QList<double> values;
    };
    const auto gaussian = QStringLiteral("gaussian-blur");
    const auto radial = QStringLiteral("radial-blur");
    const QList<ProfileCase> cases = {
        {"Gaussian, post-filter handoff", false, false, gaussian, {6.0}},
        {"Gaussian/Box Gallery, post-filter handoff", true, false, gaussian, {6.0, 8.0}},
        {"Gaussian, active filtering", false, true, gaussian, {90.0}},
        {"Radial (Best), active filtering", false, true, radial, {0.0, 100.0, 2.0, 0.5, 0.5}},
        {"Gaussian/Box Gallery, active filtering", true, true, gaussian, {90.0, 35.0}},
    };
    for (const auto& test : cases) {
        QVERIFY(window->newDocument(QStringLiteral("Filter latency"), 6000, 4000,
                                    QStringLiteral("rgb"), 8, QStringLiteral("white")));
        auto* view = window->activeView();
        QVERIFY(view);
        QVERIFY(view->select_rect(500, 300, 4500, 3100, QStringLiteral("new"), 0));
        const QImage original = view->image();
        const int history = view->history_count();
        std::array<qint64, 3> exitTimes{};
        std::array<qint64, 3> restoredTimes{};
        for (int run = 0; run < 4; ++run) {
            if (!test.live) { pictura::filter_commit_hold_for_test(*view, true); }
            const auto holdId = test.live ? 0 : pictura::filter_commit_hold_id_for_test(*view);
            pictura::test::WorkerWatchdog watchdog([holdId] {
                pictura::filter_commit_release_from_any_thread_for_test(holdId);
            }, std::chrono::seconds(120));
            QElapsedTimer latency;
            qint64 workerExit = -1;
            int progressAtCancel = -1;
            QTimer poll;
            poll.setInterval(4);
            QObject::connect(&poll, &QTimer::timeout, &poll, [&] {
                if (latency.isValid()) {
                    if (workerExit < 0 && !pictura::filter_commit_running(*view)) {
                        workerExit = latency.nsecsElapsed();
                    }
                    return;
                }
                const int progressNow = pictura::filter_commit_progress(*view);
                if (test.live ? (progressNow <= 0 || progressNow >= 995)
                              : !pictura::filter_commit_checkpoint_reached_by_id_for_test(holdId)) {
                    return;
                }
                for (auto* widget : QApplication::topLevelWidgets()) {
                    auto* progress = qobject_cast<QProgressDialog*>(widget);
                    if (!progress || !progress->isVisible()
                        || progress->objectName() != QStringLiteral("jobProgress")) { continue; }
                    auto* cancel = progress->findChild<QPushButton*>();
                    if (!cancel) { continue; }
                    progressAtCancel = progressNow;
                    latency.start();
                    cancel->click();
                    return;
                }
            });
            poll.start();
            const auto label = QStringLiteral("Cancellation profile");
            const bool applied = pictura::runFilterCommit(window.get(), view, label, [&] {
                if (test.gallery) {
                    return pictura::filter_stack_commit_start(
                        *view, {test.filter, QStringLiteral("box-blur")}, test.values, label);
                }
                return pictura::filter_commit_start(*view, test.filter, test.values, label);
            });
            const auto restored = latency.isValid() ? latency.nsecsElapsed() : -1;
            if (workerExit < 0) { workerExit = restored; }
            poll.stop();
            watchdog.stop();
            if (!test.live) { pictura::filter_commit_hold_for_test(*view, false); }
            QVERIFY(!watchdog.fired());
            QVERIFY2(latency.isValid(), test.name);
            if (test.live) {
                QVERIFY(progressAtCancel > 0 && progressAtCancel < 995);
                qInfo() << test.name << "Cancel delivered at permille" << progressAtCancel;
            }
            QVERIFY(!applied);
            QVERIFY(!pictura::filter_commit_running(*view));
            QCOMPARE(view->history_count(), history);
            QCOMPARE(view->image(), original);
            if (run > 0) {
                exitTimes[run - 1] = workerExit;
                restoredTimes[run - 1] = restored;
            }
        }
        std::sort(exitTimes.begin(), exitTimes.end());
        std::sort(restoredTimes.begin(), restoredTimes.end());
        qInfo().noquote() << test.name << "with feather-free selection"
                          << "worker exit observed upper bound min/median/max ms" << exitTimes[0] / 1e6 << exitTimes[1] / 1e6
                          << exitTimes[2] / 1e6 << "restored min/median/max ms"
                          << restoredTimes[0] / 1e6 << restoredTimes[1] / 1e6 << restoredTimes[2] / 1e6;
        QVERIFY(exitTimes.back() <= 100000000);
        QVERIFY(restoredTimes.back() <= 100000000);
        window->closeDocument(window->activeDocumentIndex(), false);
    }
}

} // namespace pictura::test
