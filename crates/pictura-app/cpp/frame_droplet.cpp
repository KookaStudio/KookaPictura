// File > Automate > Create Droplet and the `--droplet` command line.

#include "frame_includes.h"

#include "frame_droplet.h"

#include "agent_control.h"
#include "api/engine_bridge.h"
#include "batch_runner.h"
#include "command_ids.h"
#include "dialogs.h"
#include "droplet_dialog.h"
#include "panels/actions_panel.h"
#include "protected_output.h"
#include "session.h"

#include <QtCore/QEventLoop>
#include <QtWidgets/QApplication>

#include <cstdio>

namespace pictura {
namespace {

bool writeText(const QString& path, const QString& text)
{
    ProtectedOutput file(path);
    const QByteArray bytes = text.toUtf8();
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

// Empty on success.
QString writeDroplet(const ActionsPanel& panel, const CreateDropletDialog& dialog)
{
    const QString path = QFileInfo(dialog.dropletPath()).absoluteFilePath();
    const QString name = QFileInfo(path).completeBaseName();
    const QString text = panel.dropletText(name, dialog.options().toJson());
    if (text.isEmpty() || !writeText(path, text)) {
        return QObject::tr("Could not save “%1”.").arg(QDir::toNativeSeparators(path));
    }
    if (!dialog.launcherChosen()) {
        return {};
    }
    const QString launcher = dialog.launcherPath();
    const QString entry = droplet_desktop_entry(name, AgentControl::launchCommand(), path);
    // Desktops run only launchers marked executable.
    if (entry.isEmpty() || !writeText(launcher, entry)
        || !QFile::setPermissions(launcher,
                                  QFile::permissions(launcher) | QFileDevice::ExeOwner)) {
        return QObject::tr("The droplet was saved, but its launcher “%1” could not be created.")
            .arg(QDir::toNativeSeparators(launcher));
    }
    return {};
}

} // namespace

void BatchHost::showDropletDialog()
{
    ActionsPanel* panel = frame_.actionsPanel();
    if (!panel || running()) {
        return;
    }
    const QJsonObject stored = pictura::loadSession().dropletOptions;
    BatchOptions initial =
        BatchOptions::fromJson(stored.value(QStringLiteral("options")).toObject());
    if (stored.isEmpty()) {
        initial.suppressOpen = true;
    }
    const QPair<QString, QString> selected = panel->selectedActionNames();
    if (!selected.first.isEmpty()) {
        initial.set = selected.first;
        initial.action = selected.second;
    }
    CreateDropletDialog dialog(&frame_);
    dialog.optionsWidget()->setLibrary(panel->actionLibraryNames());
    dialog.optionsWidget()->setOptions(initial);
    dialog.setFolder(stored.value(QStringLiteral("folder")).toString());
    dialog.setLauncherChosen(stored.value(QStringLiteral("launcher")).toBool());
    dialog.setValidator(
        [panel](const BatchOptions& options) { return panel->validateDroplet(options.toJson()); });
    dialog.setOpenProbe([panel](const BatchOptions& options) {
        return panel->actionReachesCommand(options.set, options.action,
                                           QString::fromLatin1(command_ids::FileOpen));
    });
    if (runDialog(dialog, &frame_) != QDialog::Accepted) {
        return;
    }
    SessionState state = pictura::loadSession();
    state.dropletOptions = QJsonObject{
        {QStringLiteral("options"), dialog.options().toJson()},
        {QStringLiteral("folder"), QFileInfo(dialog.dropletPath()).absolutePath()},
        {QStringLiteral("launcher"), dialog.launcherChosen()},
    };
    pictura::saveSession(state);
    const QString error = writeDroplet(*panel, dialog);
    if (!error.isEmpty()) {
        report(QObject::tr("Create Droplet"), error);
        return;
    }
    frame_.statusBar()->showMessage(
        QObject::tr("Saved droplet “%1”").arg(QDir::toNativeSeparators(dialog.dropletPath())),
        8000);
}

bool BatchHost::startDroplet(const QString& file, const QStringList& paths, bool headless,
                             QString* error)
{
    ActionsPanel* panel = frame_.actionsPanel();
    if (!panel) {
        *error = QObject::tr("The Actions panel is not available.");
        return false;
    }
    if (paths.isEmpty()) {
        *error = QObject::tr("No files were given. Drop files or folders on the droplet.");
        return false;
    }
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) {
        *error = QObject::tr("Could not read “%1”: %2")
                     .arg(QDir::toNativeSeparators(file), source.errorString());
        return false;
    }
    const QJsonObject options = panel->loadDroplet(QString::fromUtf8(source.readAll()), error);
    if (options.isEmpty()) {
        return false;
    }
    runner_ = new BatchRunner(frame_, BatchOptions::fromJson(options), this);
    runner_->setDroplet(paths, headless);
    if (messageHandler_) {
        runner_->setMessageHandler(messageHandler_);
    }
    if (!runner_->start()) {
        *error = runner_->startError();
        return false;
    }
    return true;
}

int runDroplet(PicturaMainWindow& frame, const QString& file, const QStringList& paths,
               bool headless)
{
    const auto print = [](const QString& text) {
        std::fprintf(stderr, "pictura droplet: %s\n", qPrintable(text));
        std::fflush(stderr);
    };
    // Closing the progress window must not end the process before the last save.
    QApplication::setQuitOnLastWindowClosed(false);
    BatchHost& host = frame.batch();
    if (headless) {
        host.setMessageHandler([print](const QString&, const QString& text) { print(text); });
    }
    QString error;
    if (!host.startDroplet(file, paths, headless, &error)) {
        if (headless) {
            print(error);
        } else {
            QMessageBox::warning(nullptr, QObject::tr("Droplet"), error);
        }
        return kDropletRefused;
    }
    const BatchRunner* runner = host.runner();
    QEventLoop loop;
    QObject::connect(runner, &BatchRunner::finished, &loop, &QEventLoop::quit);
    if (runner->isRunning()) {
        loop.exec();
    }
    if (headless) {
        std::fprintf(stderr, "pictura droplet: %d processed, %d failed\n",
                     runner->processedCount(), runner->errorCount());
        std::fflush(stderr);
    }
    return runner->errorCount() > 0 || runner->wasCancelled() ? kDropletInputFailed : kDropletDone;
}

} // namespace pictura
