#include "script_host.h"
#include "commands.h"

#include "api/engine_bridge.h"
#include "frame.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtCore/QStringDecoder>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>

#if defined(Q_OS_LINUX)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace pictura {
namespace {

constexpr qsizetype maxSource = 256 * 1024;
constexpr qsizetype maxRequest = 2 * 1024 * 1024;
constexpr qsizetype maxReply = 128 * 1024;
constexpr int maxBindings = 32;
constexpr int deadlineMs = 30500;
constexpr auto bindingsKey = "scripting/approvedNotifiers";

QString eventName(const QString& event)
{
    return event == QStringLiteral("open") ? ScriptHost::tr("Open Document")
                                          : ScriptHost::tr("New Document");
}

QByteArray digest(const QByteArray& source)
{
    return QCryptographicHash::hash(source, QCryptographicHash::Sha256);
}

} // namespace

ScriptHost::ScriptHost(PicturaMainWindow& frame, ActionsEngine& actions)
    : QObject(&frame)
    , frame_(frame)
    , actions_(actions)
{
    QSettings settings;
    const int count = qMin(settings.beginReadArray(QLatin1String(bindingsKey)), maxBindings);
    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        const auto event = settings.value(QStringLiteral("event")).toString();
        const auto path = settings.value(QStringLiteral("path")).toString();
        const auto hash = settings.value(QStringLiteral("digest")).toByteArray();
        const auto actionSet = settings.value(QStringLiteral("actionSet")).toString();
        if ((event == QStringLiteral("open") || event == QStringLiteral("new"))
            && (!actionSet.isEmpty() || QFileInfo(path).isAbsolute()) && hash.size() == 32) {
            bindings_.append({event, path, hash, actionSet});
        }
    }
    settings.endArray();
    actionsChanged();
    connect(&actions_, &ActionsEngine::changed, this, &ScriptHost::actionsChanged);

    const auto location = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (!location.isEmpty()) {
        QDirIterator entries(location + QStringLiteral("/scripts"),
                             {QStringLiteral("*.js"), QStringLiteral("*.jsx")},
                             QDir::Files | QDir::NoSymLinks);
        while (installed_.size() < 128 && entries.hasNext()) {
            installed_.append(entries.next());
        }
        installed_.sort(Qt::CaseInsensitive);
    }

    process_.setParent(this);
    deadline_.setParent(this);
    deadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] {
        processError_ = tr("The script helper timed out.");
        process_.kill();
    });
    connect(&process_, &QProcess::started, this, [this] {
        if (process_.write(input_) != input_.size()) {
            processError_ = tr("Cannot send the script to the helper.");
            process_.kill();
        }
        input_.clear();
        process_.closeWriteChannel();
    });
    connect(&process_, &QProcess::readyReadStandardOutput, this, &ScriptHost::readReply);
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            complete(tr("Cannot start the script helper."));
        }
    });
    connect(&process_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this, [this](int code, QProcess::ExitStatus status) {
        readReply();
        if (processError_.isEmpty() && (code != 0 || status != QProcess::NormalExit)) {
            processError_ = tr("The script helper failed.");
        }
        complete(processError_);
    });
}

ScriptHost::~ScriptHost()
{
    disconnect(&process_, nullptr, this, nullptr);
    deadline_.stop();
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
    }
}

void ScriptHost::populateMenu(QMenu& menu)
{
    for (const QString& path : installed_) {
        auto* entry = menu.addAction(escapeMnemonics(QFileInfo(path).completeBaseName()));
        connect(entry, &QAction::triggered, this, [this, path] { runFile(path); });
    }
}

QString ScriptHost::selectScript(QWidget* parent)
{
    return QFileDialog::getOpenFileName(parent, tr("Run Script"), {},
                                       tr("Scripts (*.js *.jsx)"));
}

void ScriptHost::browse()
{
    const QString path = selectScript(&frame_);
    if (!path.isEmpty()) {
        runFile(path);
    }
}

QByteArray ScriptHost::readSource(const QString& path)
{
    const auto suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QStringLiteral("js") && suffix != QStringLiteral("jsx")) {
        return {};
    }
    QFile file;
#if defined(Q_OS_LINUX)
    const auto encoded = QFile::encodeName(path);
    const int fd = ::open(encoded.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        return {};
    }
    struct stat status {};
    if (::fstat(fd, &status) != 0 || !S_ISREG(status.st_mode)
        || !file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return {};
    }
#else
    Q_UNUSED(path);
    return {};
#endif
    const auto data = file.read(maxSource + 1);
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    const QString text = decoder(data);
    return data.size() <= maxSource && !decoder.hasError() && !text.contains(QChar(u'\0'))
        ? data : QByteArray();
}

bool ScriptHost::runFile(const QString& path)
{
    return run(path, readSource(path), frame_.activeView());
}

bool ScriptHost::run(const QString& path, const QByteArray& source, PictureView* target)
{
    if (running_ || source.isNull()) {
        const auto error = running_ ? tr("A script is already running.")
                                    : tr("Cannot read the script as bounded UTF-8 source.");
        frame_.statusBar()->showMessage(error, 8000);
        emit finished(error);
        return false;
    }
    initialState_ = target ? script_document_state(*target) : QString();
    const auto state = QJsonDocument::fromJson(initialState_.toUtf8()).object();
    const auto snapshot = target ? state.value(QStringLiteral("document")) : QJsonValue(QJsonValue::Null);
    if (target && (snapshot.isUndefined() || state.value(QStringLiteral("busy")).toBool())) {
        frame_.statusBar()->showMessage(tr("The current document is busy or read-only."), 8000);
        return false;
    }
    QJsonArray allowedActions;
    for (const auto& action : namedActions()) {
        allowedActions.append(QJsonObject{
            {QStringLiteral("set"), action.set},
            {QStringLiteral("name"), action.name},
            {QStringLiteral("count"), action.count},
        });
    }
    input_ = QJsonDocument(QJsonObject{
        {QStringLiteral("version"), 1},
        {QStringLiteral("actions"), allowedActions},
        {QStringLiteral("source"), QString::fromUtf8(source)},
        {QStringLiteral("document"), snapshot},
    }).toJson(QJsonDocument::Compact);
    if (input_.size() > maxRequest) {
        frame_.statusBar()->showMessage(tr("The script request is too large."), 8000);
        return false;
    }
    hadTarget_ = target != nullptr;
    target_ = target;
    label_ = QFileInfo(path).completeBaseName();
    processError_.clear();
    reply_.clear();
    running_ = true;
    runningBatch_ = 0;
    QProcessEnvironment environment;
    // The portable launcher sets this for its bundled shared libraries. The
    // helper needs it at exec time, before the Linux filter can be installed.
    if (qEnvironmentVariableIsSet("LD_LIBRARY_PATH")) {
        environment.insert(QStringLiteral("LD_LIBRARY_PATH"), qEnvironmentVariable("LD_LIBRARY_PATH"));
    }
    process_.setProcessEnvironment(environment);
    process_.setStandardErrorFile(QProcess::nullDevice());
    QString executable = QCoreApplication::applicationFilePath();
    if (QFileInfo(executable).fileName().startsWith(QStringLiteral("tst_driver_"))) {
        executable = qEnvironmentVariable("PICTURA_SCRIPT_TEST_EXECUTABLE");
    }
    process_.setProgram(executable);
    process_.setArguments({QStringLiteral("--script-helper")});
    deadline_.start(deadlineMs);
    process_.start();
    return true;
}

void ScriptHost::readReply()
{
    process_.setReadChannel(QProcess::StandardOutput);
    const qint64 remaining = maxReply - reply_.size();
    if (process_.bytesAvailable() > remaining) {
        processError_ = tr("The script helper exceeded its response limit.");
        process_.kill();
        return;
    }
    reply_.append(process_.read(remaining));
}

void ScriptHost::complete(const QString& processError)
{
    if (!running_) {
        return;
    }
    deadline_.stop();
    QString error = processError;
    if (error.isEmpty()) {
        QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
        const QString text = decoder(reply_);
        if (decoder.hasError()) {
            error = tr("The script helper returned invalid UTF-8.");
        } else if ((hadTarget_ && !target_) || frame_.activeView() != target_.data()) {
            error = tr("The script's document changed.");
        } else if (target_) {
            error = script_publish(*target_, label_, initialState_, text);
        } else {
            const auto response = QJsonDocument::fromJson(reply_).object();
            const auto status = response.value(QStringLiteral("status")).toString();
            if (status == QStringLiteral("error")) {
                error = response.value(QStringLiteral("message")).toString();
            } else if (status != QStringLiteral("success")
                       || !response.value(QStringLiteral("edits")).isArray()
                       || !response.value(QStringLiteral("edits")).toArray().isEmpty()) {
                error = tr("Invalid script helper response.");
            }
        }
    }
    if (error.isEmpty() && target_ && runningBatch_ != 0) {
        advanceBatch(runningBatch_, *target_, initialState_);
    }
    running_ = false;
    target_.clear();
    input_.clear();
    reply_.clear();
    frame_.statusBar()->showMessage(
        error.isEmpty() ? tr("Script completed.") : error, 8000);
    emit finished(error);
    QTimer::singleShot(0, this, &ScriptHost::dispatch);
}

void ScriptHost::cancel()
{
    if (running_) {
        processError_ = tr("The script was cancelled.");
        process_.kill();
    }
}

void ScriptHost::saveBindings()
{
    QSettings settings;
    settings.beginWriteArray(QLatin1String(bindingsKey), bindings_.size());
    for (int i = 0; i < bindings_.size(); ++i) {
        settings.setArrayIndex(i);
        const auto& binding = bindings_.at(i);
        settings.setValue(QStringLiteral("event"), binding.event);
        settings.setValue(QStringLiteral("path"), binding.path);
        settings.setValue(QStringLiteral("digest"), binding.digest);
        settings.setValue(QStringLiteral("actionSet"), binding.actionSet);
    }
    settings.endArray();
}

QList<ScriptHost::NamedAction> ScriptHost::namedActions() const
{
    constexpr auto hide = "layer.hide.layers";
    const auto rows = actions_.snapshot();
    QString set;
    QString action;
    QString id;
    bool eligible = false;
    QJsonArray steps;
    QList<NamedAction> result;
    QHash<QPair<QString, QString>, int> occurrences;
    const auto collect = [&] {
        if (eligible && !steps.isEmpty() && result.size() < 128) {
            const QJsonArray identity{id, set, action, steps};
            result.append({set, action, int(steps.size()),
                           digest(QJsonDocument(identity).toJson(QJsonDocument::Compact))});
        }
        steps = {};
    };
    for (const auto& row : rows) {
        if (row.kind == QStringLiteral("set")) {
            collect();
            set = row.name;
            eligible = false;
        } else if (row.kind == QStringLiteral("action")) {
            collect();
            action = row.name;
            id = row.id;
            ++occurrences[qMakePair(set, action)];
            eligible = !set.isEmpty() && !action.isEmpty() && set.size() <= 256
                && action.size() <= 256;
        } else if (eligible) {
            const auto payload = QJsonDocument::fromJson(row.params_json.toUtf8());
            if (!row.enabled || row.command_id != QLatin1String(hide)
                || row.step_kind != QStringLiteral("command")
                || (row.modal != QStringLiteral("off") && row.modal != QStringLiteral("none"))
                || !payload.isObject() || !payload.object().isEmpty() || steps.size() >= 256) {
                eligible = false;
            } else {
                steps.append(QJsonArray{row.name, row.command_id, row.params_json,
                                        row.dialog_options, row.enabled});
            }
        }
    }
    collect();
    result.removeIf([&](const NamedAction& candidate) {
        return occurrences.value(qMakePair(candidate.set, candidate.name)) != 1;
    });
    return result;
}

void ScriptHost::actionsChanged()
{
    if (std::none_of(bindings_.cbegin(), bindings_.cend(), [](const Binding& binding) {
            return !binding.actionSet.isEmpty();
        })) {
        availableActions_.clear();
        return;
    }

    QSet<QByteArray> available;
    for (const auto& action : namedActions()) {
        available.insert(action.digest);
    }
    const auto removed = bindings_.removeIf([&](const Binding& binding) {
        return !binding.actionSet.isEmpty() && availableActions_.contains(binding.digest)
            && !available.contains(binding.digest);
    });
    availableActions_ = std::move(available);
    if (removed > 0) {
        saveBindings();
        frame_.statusBar()->showMessage(tr("An automatic action changed and needs approval."),
                                        8000);
    }
}

void ScriptHost::forgetApproval(const Binding& approval)
{
    bindings_.removeIf([&](const Binding& binding) {
        return binding.event == approval.event && binding.path == approval.path
            && binding.digest == approval.digest && binding.actionSet == approval.actionSet;
    });
    saveBindings();
}

void ScriptHost::showEvents()
{
    QDialog dialog(&frame_);
    dialog.setWindowTitle(tr("Script Events Manager"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* list = new QListWidget(&dialog);
    auto* event = new QComboBox(&dialog);
    auto* add = new QPushButton(tr("Add Script…"), &dialog);
    auto* addAction = new QPushButton(tr("Add Action…"), &dialog);
    auto* remove = new QPushButton(tr("Remove"), &dialog);
    auto* close = new QPushButton(tr("Done"), &dialog);
    event->addItem(tr("Open Document"), QStringLiteral("open"));
    event->addItem(tr("New Document"), QStringLiteral("new"));
    layout->addWidget(list);
    layout->addWidget(event);
    layout->addWidget(add);
    layout->addWidget(addAction);
    layout->addWidget(remove);
    layout->addWidget(close);
    const auto refresh = [&] {
        list->clear();
        for (const auto& binding : bindings_) {
            const auto target = binding.actionSet.isEmpty()
                ? binding.path : tr("%1 / %2").arg(binding.actionSet, binding.path);
            list->addItem(tr("%1 — %2").arg(eventName(binding.event), target));
        }
        add->setEnabled(bindings_.size() < maxBindings);
        addAction->setEnabled(bindings_.size() < maxBindings);
        remove->setEnabled(!bindings_.isEmpty());
    };
    refresh();
    connect(add, &QPushButton::clicked, &dialog, [&] {
        const auto path = selectScript(&dialog);
        if (path.isEmpty()) {
            return;
        }
        const auto source = readSource(path);
        if (source.isNull()) {
            QMessageBox::warning(&dialog, tr("Script Events Manager"), tr("Cannot read this script."));
            return;
        }
        if (QMessageBox::question(&dialog, tr("Approve Automatic Script"),
                                  tr("Run this version of %1 automatically after %2?")
                                      .arg(path, event->currentText()))
            == QMessageBox::Yes) {
            const auto selectedEvent = event->currentData().toString();
            bindings_.removeIf([&](const Binding& binding) {
                return binding.event == selectedEvent && binding.path == path
                    && binding.actionSet.isEmpty();
            });
            bindings_.append({selectedEvent, path, digest(source), {}});
            saveBindings();
            refresh();
        }
    });
    connect(addAction, &QPushButton::clicked, &dialog, [&] {
        const auto actions = namedActions();
        QStringList labels;
        for (int i = 0; i < actions.size(); ++i) {
            labels.append(tr("%1. %2 / %3").arg(i + 1).arg(actions.at(i).set, actions.at(i).name));
        }
        if (labels.isEmpty()) {
            QMessageBox::information(&dialog, tr("Script Events Manager"),
                                     tr("No recorded actions use only supported script operations."));
            return;
        }
        const auto label = QInputDialog::getItem(&dialog, tr("Add Action"),
                                                 tr("Approved operation"), labels, 0, false);
        const int index = labels.indexOf(label);
        if (index < 0 || QMessageBox::question(&dialog, tr("Approve Automatic Action"),
                 tr("Run this version of %1 automatically after %2?").arg(label, event->currentText()))
                 != QMessageBox::Yes) {
            return;
        }
        const auto& action = actions.at(index);
        const auto selectedEvent = event->currentData().toString();
        bindings_.removeIf([&](const Binding& binding) {
            return binding.event == selectedEvent && binding.actionSet == action.set
                && binding.path == action.name;
        });
        bindings_.append({selectedEvent, action.name, action.digest, action.set});
        availableActions_.insert(action.digest);
        saveBindings();
        refresh();
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        if (row >= 0) {
            bindings_.removeAt(row);
            saveBindings();
            refresh();
        }
    });
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

void ScriptHost::queueEvent(const QString& event, PictureView* view)
{
    const quint64 batch = ++nextBatch_;
    for (const auto& binding : bindings_) {
        if (binding.event == event && view && events_.size() < maxBindings) {
            events_.enqueue({binding, view, script_document_state(*view), batch});
        }
    }
    if (!events_.isEmpty() && !running_) {
        QTimer::singleShot(0, this, &ScriptHost::dispatch);
    }
}

void ScriptHost::advanceBatch(quint64 batch, PictureView& view, const QString& before)
{
    const QString after = script_document_state(view);
    for (auto& pending : events_) {
        if (pending.batch == batch && pending.view.data() == &view && pending.state == before) {
            pending.state = after;
        }
    }
}

void ScriptHost::dispatch()
{
    if (running_) {
        return;
    }
    while (!events_.isEmpty()) {
        const auto event = events_.dequeue();
        if (!event.view || event.view.data() != frame_.activeView()
            || event.state != script_document_state(*event.view)) {
            continue;
        }
        const auto approved = std::any_of(bindings_.cbegin(), bindings_.cend(), [&](const Binding& b) {
            return b.event == event.binding.event && b.path == event.binding.path
                && b.digest == event.binding.digest && b.actionSet == event.binding.actionSet;
        });
        if (!approved) {
            continue;
        }
        if (!event.binding.actionSet.isEmpty()) {
            const auto actions = namedActions();
            const auto action = std::find_if(actions.cbegin(), actions.cend(), [&](const NamedAction& a) {
                return a.set == event.binding.actionSet && a.name == event.binding.path
                    && a.digest == event.binding.digest;
            });
            if (action == actions.cend()) {
                forgetApproval(event.binding);
                frame_.statusBar()->showMessage(
                    tr("An automatic action changed and needs approval."), 8000);
                continue;
            }
            QJsonArray edits;
            const QJsonObject hide{{QStringLiteral("op"), QStringLiteral("action")},
                                   {QStringLiteral("event"), QStringLiteral("Hd  ")}};
            for (int i = 0; i < action->count; ++i) {
                edits.append(hide);
            }
            const auto reply = QJsonDocument(QJsonObject{
                {QStringLiteral("status"), QStringLiteral("success")},
                {QStringLiteral("edits"), edits},
            }).toJson(QJsonDocument::Compact);
            const auto error = script_publish(*event.view, action->name, event.state,
                                              QString::fromUtf8(reply));
            if (error.isEmpty() && event.view) {
                advanceBatch(event.batch, *event.view, event.state);
            } else if (!error.isEmpty()) {
                frame_.statusBar()->showMessage(error, 8000);
            }
            emit finished(error);
            continue;
        }
        const auto source = readSource(event.binding.path);
        if (source.isNull() || digest(source) != event.binding.digest) {
            forgetApproval(event.binding);
            frame_.statusBar()->showMessage(tr("An automatic script changed and needs approval."),
                                            8000);
            continue;
        }
        if (run(event.binding.path, source, event.view.data())) {
            runningBatch_ = event.batch;
            break;
        }
    }
}

} // namespace pictura

#include "moc_script_host.cpp"
