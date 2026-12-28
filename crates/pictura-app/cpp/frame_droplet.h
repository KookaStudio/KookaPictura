#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

class QApplication;

namespace pictura {

class PicturaMainWindow;

// Exit statuses of `--droplet`.
inline constexpr int kDropletDone = 0;
inline constexpr int kDropletInputFailed = 1;
inline constexpr int kDropletRefused = 2;

// Run the droplet at `file` over `paths` behind the hidden `frame` and return
// the exit status. The profile must already be read-only.
int runDroplet(PicturaMainWindow& frame, const QString& file, const QStringList& paths,
               bool headless);

} // namespace pictura
