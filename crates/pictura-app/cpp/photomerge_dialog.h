#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

#include <functional>

namespace pictura {

class PicturaMainWindow;

struct PhotomergeOptions {
    QStringList files;
    QString folder;
    int layout = 0;
    bool blend = true;
    bool vignette = false;
    bool geometric = false;
};

void showPhotomergeDialog(PicturaMainWindow& frame, const QStringList& selected = {});

/// Runs one job and installs the result. The test callback can cancel at start
/// or when a completed result has yet to reach the workspace.
bool runPhotomerge(PicturaMainWindow& frame, const PhotomergeOptions& options, QString* message,
                   const std::function<bool(bool completed)>& allowStage = {});

} // namespace pictura
