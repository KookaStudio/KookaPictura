#include <QtTest/QtTest>

#include "api/engine_bridge.h"
#include "commands.h"
#include "frame.h"
#include "qt_test_support.h"
#include "script_host.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtGui/QImage>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStatusBar>

class ScriptingHostTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void kernelIsolation();
    void helperFailureLeavesHistory();
    void documentScriptUndo();
    void scriptFailureAndStaleTarget();
    void actionManagerEdit();
    void browseAndInstalledScripts();
    void notifierRunsAfterCommit();
    void notifierRejectsUnapprovedSource();
    void notifierRetainsOrigin();
    void notifierActionApprovalTracksContent();

private:
    void openWindow();
    pictura::PictureView* newDocument();
    QString source(const QString& path, const QByteArray& contents);
    void approve(const QString& path, const QByteArray& contents, bool append = false);

    std::unique_ptr<pictura::test::ScopedStateHome> state_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::ScriptHost* host_ = nullptr;
};

void ScriptingHostTest::init()
{
#if !defined(Q_OS_LINUX)
    QSKIP("The script helper requires Linux.");
#endif
    state_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(state_->isValid());
}

void ScriptingHostTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
        window_.reset();
    }
    host_ = nullptr;
    state_.reset();
}

void ScriptingHostTest::openWindow()
{
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    host_ = window_->findChild<pictura::ScriptHost*>();
    QVERIFY(host_);
}

pictura::PictureView* ScriptingHostTest::newDocument()
{
    if (!window_->newDocument({}, 120, 80, QStringLiteral("rgb"), 8,
                              QStringLiteral("transparent"))) {
        return nullptr;
    }
    auto* view = window_->activeView();
    if (view && view->active_layer_path().isEmpty()) {
        view->set_active_layer(QStringLiteral("0"));
    }
    return view;
}

QString ScriptingHostTest::source(const QString& name, const QByteArray& contents)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
        + QStringLiteral("/scripts");
    if (!QDir().mkpath(folder)) {
        return {};
    }
    const QString path = QDir(folder).filePath(name);
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
        && file.write(contents) == contents.size() ? path : QString();
}

void ScriptingHostTest::approve(const QString& path, const QByteArray& contents, bool append)
{
    QSettings settings;
    int index = 0;
    if (append) {
        index = settings.beginReadArray(QStringLiteral("scripting/approvedNotifiers"));
        settings.endArray();
    }
    settings.beginWriteArray(QStringLiteral("scripting/approvedNotifiers"), index + 1);
    settings.setArrayIndex(index);
    settings.setValue(QStringLiteral("event"), QStringLiteral("new"));
    settings.setValue(QStringLiteral("path"), path);
    settings.setValue(QStringLiteral("digest"),
                      QCryptographicHash::hash(contents, QCryptographicHash::Sha256));
    settings.endArray();
}

void ScriptingHostTest::kernelIsolation()
{
    openWindow();
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    QVERIFY(host_->runFile(source(QStringLiteral("restricted.js"), "1 + 1")));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY2(finished.first().first().toString().isEmpty(),
             qPrintable(finished.first().first().toString()));
    // Helper startup checks native open and socket syscalls before it accepts
    // this request, in addition to the VM's separate API allowlist.
}

void ScriptingHostTest::helperFailureLeavesHistory()
{
    openWindow();
    auto* view = newDocument();
    QVERIFY(view);
    const int history = view->history_count();
    const auto initial = pictura::script_document_state(*view);
    QVERIFY(!pictura::script_publish(*view, QStringLiteral("Broken"), initial,
                                     QStringLiteral("{invalid")).isEmpty());
    QVERIFY(!pictura::script_publish(*view, QStringLiteral("Large"), initial,
                                     QString(131073, QLatin1Char(' '))).isEmpty());
    QCOMPARE(view->history_count(), history);
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    QVERIFY(host_->runFile(source(QStringLiteral("crash.js"), "while (true) {}")));
    auto* child = host_->findChild<QProcess*>();
    QVERIFY(child);
    QTRY_COMPARE(child->state(), QProcess::Running);
    child->kill();
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(host_->runFile(source(QStringLiteral("timeout.js"), "while (true) {}")));
    QTRY_COMPARE(child->state(), QProcess::Running);
    auto* timer = host_->findChild<QTimer*>();
    QVERIFY(timer && QMetaObject::invokeMethod(timer, "timeout"));
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(finished.last().first().toString().contains(QStringLiteral("timed out")));
    QVERIFY(!finished.first().first().toString().isEmpty());
    QCOMPARE(view->history_count(), history);
}

void ScriptingHostTest::documentScriptUndo()
{
    openWindow();
    auto* view = newDocument();
    QVERIFY(view);
    const auto oldName = view->layer_name(0);
    const int oldOpacity = view->layer_opacity(0);
    const bool oldVisibility = view->layer_visible(0);
    const int history = view->history_count();
    const auto script = source(QStringLiteral("change.jsx"),
        "#target photoshop\n"
        "const d = app.activeDocument; if (d.width !== 120 || d.height !== 80) throw Error('dimensions');"
        "const layer = d.activeLayer; layer.name = 'Edited'; layer.opacity = 50; layer.visible = false;"
        "if (layer.name !== 'Edited' || layer.opacity !== 50 || layer.visible) throw Error('readback');");
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    QVERIFY(host_->runFile(script));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY2(finished.first().first().toString().isEmpty(),
             qPrintable(finished.first().first().toString()));
    QCOMPARE(view->layer_name(0), QStringLiteral("Edited"));
    QCOMPARE(view->layer_opacity(0), 128);
    QVERIFY(!view->layer_visible(0));
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->history_jump(history - 1));
    QCOMPARE(view->layer_name(0), oldName);
    QCOMPARE(view->layer_opacity(0), oldOpacity);
    QCOMPARE(view->layer_visible(0), oldVisibility);
}

void ScriptingHostTest::scriptFailureAndStaleTarget()
{
    openWindow();
    auto* original = newDocument();
    QVERIFY(original);
    const int history = original->history_count();
    const auto oldName = original->layer_name(0);
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    QVERIFY(host_->runFile(source(QStringLiteral("abort.js"),
                                 "app.activeDocument.activeLayer.name = 'No'; throw Error('abort')")));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.first().first().toString().contains(QStringLiteral("abort")));
    QCOMPARE(original->layer_name(0), oldName);
    QCOMPARE(original->history_count(), history);

    QVERIFY(host_->runFile(source(QStringLiteral("stale.js"),
                                 "app.activeDocument.activeLayer.name = 'No'")));
    auto* replacement = newDocument();
    QVERIFY(replacement);
    const auto replacementName = replacement->layer_name(0);
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY(!finished.last().first().toString().isEmpty());
    QCOMPARE(original->layer_name(0), oldName);
    QCOMPARE(replacement->layer_name(0), replacementName);
}

void ScriptingHostTest::actionManagerEdit()
{
    openWindow();
    auto* view = newDocument();
    QVERIFY(view);
    QVERIFY(view->layer_visible(0));
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    QVERIFY(host_->runFile(source(QStringLiteral("hide.js"),
        "app.executeAction(charIDToTypeID('Hd  '), new ActionDescriptor(), DialogModes.NO)")));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY2(finished.first().first().toString().isEmpty(),
             qPrintable(finished.first().first().toString()));
    QVERIFY(!view->layer_visible(0));
}

void ScriptingHostTest::browseAndInstalledScripts()
{
    QVERIFY(!source(QStringLiteral("Installed.jsx"), "#target photoshop\n1 + 1").isEmpty());
    openWindow();
    auto* browse = window_->registry()->action(QStringLiteral("file.scripts.browse"));
    QVERIFY(browse && browse->isEnabled());
    auto* menu = window_->registry()->menu({QStringLiteral("File"), QStringLiteral("Scripts")});
    QVERIFY(menu);
    QAction* installed = nullptr;
    for (auto* entry : menu->actions()) {
        if (entry->text() == QStringLiteral("Installed")) {
            installed = entry;
        }
    }
    QVERIFY(installed);
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    const auto chosen = source(QStringLiteral("Selected.js"), "throw Error('Browse ran')");
    QVERIFY(!chosen.isEmpty());
    bool selected = false;
    QTimer::singleShot(0, window_.get(), [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (!dialog) {
            if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                modal->reject();
            }
            return;
        }
        dialog->selectFile(chosen);
        selected = QMetaObject::invokeMethod(dialog, "accept");
    });
    browse->trigger();
    QVERIFY(selected);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.first().first().toString().contains(QStringLiteral("Browse ran")));
    finished.clear();
    installed->trigger();
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY2(finished.first().first().toString().isEmpty(),
             qPrintable(finished.first().first().toString()));
}

void ScriptingHostTest::notifierRunsAfterCommit()
{
    const QByteArray script = "app.activeDocument.activeLayer.name = 'Notifier ran'";
    const QByteArray second =
        "const layer = app.activeDocument.activeLayer;"
        "if (layer.name !== 'Notifier ran') throw Error('Order');"
        "layer.name = 'Second notifier ran';";
    const auto path = source(QStringLiteral("notifier.js"), script);
    QVERIFY(!path.isEmpty());
    approve(path, script);
    const auto secondPath = source(QStringLiteral("second.js"), second);
    QVERIFY(!secondPath.isEmpty());
    approve(secondPath, second, true);
    openWindow();
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    auto* view = newDocument();
    QVERIFY(view);
    QTRY_COMPARE(finished.size(), 2);
    QVERIFY2(finished.first().first().toString().isEmpty(),
             qPrintable(finished.first().first().toString()));
    QVERIFY2(finished.last().first().toString().isEmpty(),
             qPrintable(finished.last().first().toString()));
    QCOMPARE(view->layer_name(0), QStringLiteral("Second notifier ran"));
    QCOMPARE(view->history_count(), 3);
}

void ScriptingHostTest::notifierRejectsUnapprovedSource()
{
    const QByteArray approvedSource = "1 + 1";
    const auto path = source(QStringLiteral("changed.js"), approvedSource);
    QVERIFY(!path.isEmpty());
    approve(path, approvedSource);
    QVERIFY(!source(QStringLiteral("changed.js"),
                    "app.activeDocument.activeLayer.name = 'Changed'").isEmpty());
    openWindow();
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    auto* view = newDocument();
    QVERIFY(view);
    QTRY_VERIFY(window_->statusBar()->currentMessage().contains(QStringLiteral("needs approval")));
    QVERIFY(finished.isEmpty());
    QVERIFY(view->layer_name(0) != QStringLiteral("Changed"));

    QImage file(8, 8, QImage::Format_RGB32);
    file.fill(Qt::white);
    file.setText(QStringLiteral("scripting/approvedNotifiers"),
                 QStringLiteral("{\"event\":\"open\",\"path\":\"%1\"}").arg(path));
    const auto document = QFileInfo(path).dir().filePath(QStringLiteral("fake-notifier.png"));
    QVERIFY(file.save(document));
    QVERIFY(window_->openDocumentAtPath(document, false));
    QVERIFY(finished.isEmpty());
    QVERIFY(window_->activeView()->layer_name(0) != QStringLiteral("Changed"));
}

void ScriptingHostTest::notifierRetainsOrigin()
{
    const QByteArray script = "app.activeDocument.activeLayer.name = 'Notifier ran'";
    const auto path = source(QStringLiteral("origin.js"), script);
    QVERIFY(!path.isEmpty());
    approve(path, script);
    openWindow();
    QSignalSpy finished(host_, &pictura::ScriptHost::finished);
    auto* first = newDocument();
    QVERIFY(first);
    auto* second = newDocument();
    QVERIFY(second);
    QVERIFY(window_->closeDocument(window_->activeDocumentIndex(), false));
    window_->activeView()->set_active_layer(QString());
    second = newDocument();
    QVERIFY(second);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY2(finished.first().first().toString().isEmpty(),
             qPrintable(finished.first().first().toString()));
    QVERIFY(first->layer_name(0) != QStringLiteral("Notifier ran"));
    QCOMPARE(second->layer_name(0), QStringLiteral("Notifier ran"));
}

void ScriptingHostTest::notifierActionApprovalTracksContent()
{
    openWindow();
    auto* actions = window_->findChild<pictura::ActionsEngine*>();
    QVERIFY(actions);
    const int set = actions->create_set(QStringLiteral("Scripts"));
    const int index = actions->create_action(set, QStringLiteral("Hide"));
    QVERIFY(index >= 0);
    QVERIFY(actions->record_start(2, set, index, -1));
    QVERIFY(actions->record_command(QStringLiteral("layer.hide.layers"), QStringLiteral("{}")));
    actions->record_stop();

    const auto rows = actions->snapshot();
    QString actionId;
    QJsonArray steps;
    for (const auto& row : rows) {
        if (row.kind == QStringLiteral("action") && row.name == QStringLiteral("Hide")) {
            actionId = row.id;
        }
        if (!actionId.isEmpty() && row.kind == QStringLiteral("step")
            && row.parent_id == actionId) {
            steps.append(QJsonArray{row.name, row.command_id, row.params_json,
                                    row.dialog_options, row.enabled});
        }
    }
    QVERIFY(!actionId.isEmpty());
    QCOMPARE(steps.size(), 1);
    const QJsonArray identity{actionId, QStringLiteral("Scripts"), QStringLiteral("Hide"), steps};
    const auto digest = QCryptographicHash::hash(
        QJsonDocument(identity).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256);
    const auto allowOriginal = [&] {
        QSettings settings;
        settings.beginWriteArray(QStringLiteral("scripting/approvedNotifiers"), 1);
        settings.setArrayIndex(0);
        settings.setValue(QStringLiteral("event"), QStringLiteral("new"));
        settings.setValue(QStringLiteral("path"), QStringLiteral("Hide"));
        settings.setValue(QStringLiteral("actionSet"), QStringLiteral("Scripts"));
        settings.setValue(QStringLiteral("digest"), digest);
        settings.endArray();
    };
    allowOriginal();
    pictura::ScriptHost notifier(*window_, *actions);
    auto* original = newDocument();
    QVERIFY(original);
    QSignalSpy ran(&notifier, &pictura::ScriptHost::finished);
    notifier.queueEvent(QStringLiteral("new"), original);
    QTRY_COMPARE(ran.size(), 1);
    QVERIFY2(ran.first().first().toString().isEmpty(), qPrintable(ran.first().first().toString()));
    QVERIFY(!original->layer_visible(0));

    auto* changed = newDocument();
    QVERIFY(changed);
    QVERIFY(actions->set_step_enabled(set, index, 0, false));
    notifier.queueEvent(QStringLiteral("new"), changed);
    QTRY_VERIFY(window_->statusBar()->currentMessage().contains(QStringLiteral("needs approval")));
    QVERIFY(changed->layer_visible(0));
    QCOMPARE(ran.size(), 1);

    QVERIFY(actions->set_step_enabled(set, index, 0, true));
    allowOriginal();
    pictura::ScriptHost replacement(*window_, *actions);
    window_->statusBar()->clearMessage();
    QVERIFY(actions->delete_action(set, index));
    QCOMPARE(actions->create_action(set, QStringLiteral("Hide")), index);
    QVERIFY(actions->record_start(2, set, index, -1));
    QVERIFY(actions->record_command(QStringLiteral("layer.hide.layers"), QStringLiteral("{}")));
    actions->record_stop();
    replacement.queueEvent(QStringLiteral("new"), changed);
    QSettings settings;
    QCOMPARE(settings.beginReadArray(QStringLiteral("scripting/approvedNotifiers")), 0);
    settings.endArray();
    QTRY_VERIFY(window_->statusBar()->currentMessage().contains(QStringLiteral("needs approval")));
    QVERIFY(changed->layer_visible(0));
}

PICTURA_QT_TEST_MAIN(ScriptingHostTest)
#include "tst_scripting_host.moc"
