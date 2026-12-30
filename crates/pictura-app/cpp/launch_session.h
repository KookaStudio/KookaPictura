#pragma once

#include "api/engine_bridge.h"
#include "api/view_bridge.h"
#include "frame.h"

#include <QtWidgets/QApplication>

namespace pictura {

inline auto connectApplicationSession(QApplication& app, PicturaMainWindow& frame)
{
    // `File > Exit` / Ctrl+Q call `qApp->quit()`, which leaves the event loop
    // without running `closeEvent`; save on the application's quit signal so
    // every quit path persists the session. The `closeEvent` save is unchanged
    // (and idempotent).
    QObject::connect(&app, &QApplication::aboutToQuit, &frame,
                     &pictura::PicturaMainWindow::cancelAllOpens);
    QObject::connect(&app, &QApplication::aboutToQuit, &frame,
                     &pictura::PicturaMainWindow::saveSession);
    pictura::history_log_start();
    const auto closeHistoryLog = [&frame] {
        for (int i = 0; i < frame.documentCount(); ++i) {
            if (const auto* view = frame.viewAt(i); view && view->has_document()) {
                pictura::history_log_close(frame.documentName(i));
            }
        }
        pictura::history_log_quit();
        pictura::history_log_shutdown();
    };
    QObject::connect(&app, &QApplication::aboutToQuit, &frame, closeHistoryLog);
    return closeHistoryLog;
}

} // namespace pictura
