#pragma once

#include <QtCore/QString>

#include <functional>

class QWidget;

namespace pictura {

// Run `start` and, while `running` is true, pump the event loop without
// accepting user input. Timers and paints keep running; a wait cursor appears
// at once and a busy dialog after 250 ms. `finish` lands the result.
bool runBusyJob(QWidget* parent, const QString& title, const QString& label,
                const std::function<bool()>& start, const std::function<bool()>& running,
                const std::function<bool()>& finish);

// Run `start` and, while `running` is true, show a progress bar fed by
// `progress` (0 to 1000, or negative for a busy bar) with a Cancel button that calls `cancel`, which must
// make `running` turn false. The wait cursor appears at once and the window
// after 250 ms; Esc cancels like the button. `finish` lands the result, or the
// lack of one after a cancel.
bool runCancellableJob(QWidget* parent, const QString& title, const QString& label,
                       const std::function<bool()>& start, const std::function<bool()>& running,
                       const std::function<int()>& progress, const std::function<void()>& cancel,
                       const std::function<bool()>& finish);

// Preferences > General > Beep When Done: schedule one beep for an operation
// that ran for `elapsedMs`, if that was long enough to show its window. A job
// that starts before the beep sounds takes it over.
void scheduleDoneBeep(qint64 elapsedMs);

} // namespace pictura
