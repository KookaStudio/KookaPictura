// File > Automate > Create Droplet… (#617; ui/create-droplet-dialog): the menu
// command, the droplet controls, validation, replacing files, the written
// droplet and launcher, and persisted options.

#include <QtTest/QtTest>

#include "batch_runner.h"
#include "commands.h"
#include "droplet_dialog.h"
#include "frame.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "session.h"

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLayout>

#include <functional>
#include <memory>

#include "qt_test_support.h"

namespace {

const QString kCommand = QStringLiteral("file.automate.create.droplet");
const QString kSet = QStringLiteral("Droplet Tests");

template <typename T>
T* child(const QWidget& parent, const char* name)
{
    return parent.findChild<T*>(QLatin1String(name));
}

QByteArray fileBytes(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class DropletDialogTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void commandOpensTheDialog();
    void dialogShowsDropletControls();
    void defaultLocationFollowsTheAction();
    void longPathsGrowTheDialog();
    void acceptWritesDropletAndLauncher();
    void invalidOptionsKeepTheDialogOpen();
    void replacingAFileAsksFirst();
    void optionsPersistApartFromBatch();
    void commandDisabledWithoutActions();

private:
    // Dispatch Create Droplet… and run `drive` on the open dialog.
    bool driveDialog(const std::function<void(pictura::CreateDropletDialog&)>& drive);
    pictura::BatchOptions saveOptions() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    std::unique_ptr<QTemporaryDir> dir_;
    pictura::ActionsPanel* panel_ = nullptr;
    QStringList messages_;
};

void DropletDialogTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    panel_ = window_->actionsPanel();
    QVERIFY(panel_);
    panel_->setPersistEnabledForTest(false);
    window_->batch().setMessageHandler(
        [this](const QString&, const QString& text) { messages_ << text; });
    pictura::ActionsEngineApi* engine = panel_->engineForTest();
    const QString set = engine->createSet(kSet);
    for (const char* name : {"Rotate", "Turn/Over"}) {
        const QString action =
            engine->createAction(set, QString::fromLatin1(name), 0, false, false, 0);
        QVERIFY(engine->startRecording(action, -1));
        engine->recordCommand(QStringLiteral("image.rotate90cw"), {});
        engine->stopRecording();
    }
    panel_->refresh();
}

void DropletDialogTest::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    messages_.clear();
}

bool DropletDialogTest::driveDialog(
    const std::function<void(pictura::CreateDropletDialog&)>& drive)
{
    bool seen = false;
    pictura::test::driveNextDialog(pictura::CreateDropletDialog::staticMetaObject,
                                   [&](QDialog* dialog) {
                                       seen = true;
                                       drive(static_cast<pictura::CreateDropletDialog&>(*dialog));
                                       if (dialog->isVisible()) {
                                           dialog->reject();
                                       }
                                   });
    window_->registry()->refresh();
    window_->registry()->dispatch(kCommand);
    return seen;
}

pictura::BatchOptions DropletDialogTest::saveOptions() const
{
    pictura::BatchOptions options;
    options.set = kSet;
    options.action = QStringLiteral("Rotate");
    options.destination = pictura::BatchOptions::Destination::SaveAndClose;
    options.includeSubfolders = true;
    return options;
}

void DropletDialogTest::commandOpensTheDialog()
{
    const QString action = panel_->actionIdFor(kSet, QStringLiteral("Turn/Over"));
    QVERIFY(!action.isEmpty());
    panel_->expandAllForTest();
    panel_->selectNodesForTest({action});
    pictura::BatchOptions shown;
    QVERIFY(driveDialog([&](pictura::CreateDropletDialog& dialog) { shown = dialog.options(); }));
    QCOMPARE(shown.set, kSet);
    QCOMPARE(shown.action, QStringLiteral("Turn/Over"));
    panel_->selectNodesForTest({});
}

void DropletDialogTest::dialogShowsDropletControls()
{
    QVERIFY(driveDialog([](pictura::CreateDropletDialog& dialog) {
        for (const char* name : {"dropletLocation", "dropletChoose", "batchSet", "batchAction",
                                 "batchOverrideOpen", "batchIncludeSubfolders",
                                 "batchSuppressOpen", "batchSuppressProfile", "batchDestination",
                                 "batchNaming", "batchErrors"}) {
            auto* widget = child<QWidget>(dialog, name);
            QVERIFY2(widget && widget->isVisible(), name);
        }
        QVERIFY(!child<QWidget>(dialog, "batchSource")->isVisible());
        QVERIFY(!child<QWidget>(dialog, "batchSourceChoose")->isVisible());
        QVERIFY(child<QCheckBox>(dialog, "batchSuppressOpen")->isChecked());
        QCOMPARE(child<QCheckBox>(dialog, "dropletLauncher")->isVisible(),
                 pictura::CreateDropletDialog::launcherSupported());
    }));
}

void DropletDialogTest::defaultLocationFollowsTheAction()
{
    pictura::CreateDropletDialog dialog(window_.get());
    dialog.optionsWidget()->setLibrary(panel_->actionLibraryNames());
    dialog.optionsWidget()->setOptions(saveOptions());
    dialog.setFolder(dir_->path());
    QCOMPARE(dialog.dropletPath(), dir_->filePath(QStringLiteral("Rotate.opd")));
    auto* actions = child<QComboBox>(dialog, "batchAction");
    actions->setCurrentIndex(actions->findText(QStringLiteral("Turn/Over")));
    QCOMPARE(dialog.dropletPath(), dir_->filePath(QStringLiteral("Turn_Over.opd")));
    QVERIFY(child<QLabel>(dialog, "dropletLocation")->text().contains(
        QStringLiteral("Turn_Over.opd")));

    // A chosen location stays, and gets the suffix.
    dialog.setLocationProvider(
        [this](const QString&, const QString&) { return dir_->filePath(QStringLiteral("Mine")); });
    child<QAbstractButton>(dialog, "dropletChoose")->click();
    actions->setCurrentIndex(actions->findText(QStringLiteral("Rotate")));
    QCOMPARE(dialog.dropletPath(), dir_->filePath(QStringLiteral("Mine.opd")));
}

void DropletDialogTest::longPathsGrowTheDialog()
{
    pictura::CreateDropletDialog dialog(window_.get());
    dialog.optionsWidget()->setLibrary(panel_->actionLibraryNames());
    dialog.optionsWidget()->setOptions(saveOptions());
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    pictura::BatchOptions options = saveOptions();
    options.destination = pictura::BatchOptions::Destination::Folder;
    options.destinationFolder = QStringLiteral("/a-long-folder-name").repeated(8);
    dialog.optionsWidget()->setOptions(options);
    // Each naming field keeps its full height below the one above it.
    const auto field = [&](const char* name) { return child<QWidget>(dialog, name)->geometry(); };
    QTRY_VERIFY(dialog.height() >= dialog.layout()->totalHeightForWidth(dialog.width()));
    QVERIFY(field("namingField0").bottom() < field("namingField2").top());
    QVERIFY(field("namingField2").bottom() < field("namingField4").top());
}

void DropletDialogTest::acceptWritesDropletAndLauncher()
{
    QVERIFY(driveDialog([this](pictura::CreateDropletDialog& dialog) {
        dialog.optionsWidget()->setOptions(saveOptions());
        dialog.setFolder(dir_->path());
        dialog.setLauncherChosen(true);
        dialog.accept();
    }));
    QVERIFY2(messages_.isEmpty(), qPrintable(messages_.join(QLatin1Char('\n'))));
    const QString droplet = dir_->filePath(QStringLiteral("Rotate.opd"));
    const QJsonObject json = QJsonDocument::fromJson(fileBytes(droplet)).object();
    QCOMPARE(json.value(QStringLiteral("name")).toString(), QStringLiteral("Rotate"));
    const QJsonObject options = json.value(QStringLiteral("options")).toObject();
    QCOMPARE(options.value(QStringLiteral("action")).toString(), QStringLiteral("Rotate"));
    QVERIFY(options.value(QStringLiteral("includeSubfolders")).toBool());

    if (pictura::CreateDropletDialog::launcherSupported()) {
        const QString launcher = dir_->filePath(QStringLiteral("Rotate.desktop"));
        QVERIFY(QFileInfo(launcher).isExecutable());
        const QByteArray entry = fileBytes(launcher);
        QVERIFY(entry.contains("--droplet \"" + droplet.toUtf8() + "\" %F"));
    }

    // Loading replaces the library, so restore it for the other cases.
    pictura::ActionsEngineApi* engine = panel_->engineForTest();
    QVERIFY(engine->saveLibrary());
    QString error;
    const QJsonObject loaded = panel_->loadDroplet(QString::fromUtf8(fileBytes(droplet)), &error);
    QVERIFY2(!loaded.isEmpty(), qPrintable(error));
    const auto names = panel_->actionLibraryNames();
    QVERIFY(engine->loadLibrary());
    panel_->refresh();
    QCOMPARE(names.size(), 1);
    QCOMPARE(names.first().first, kSet);
    QCOMPARE(names.first().second, QStringList{QStringLiteral("Rotate")});
}

void DropletDialogTest::invalidOptionsKeepTheDialogOpen()
{
    pictura::CreateDropletDialog dialog(window_.get());
    dialog.optionsWidget()->setLibrary(panel_->actionLibraryNames());
    pictura::BatchOptions options = saveOptions();
    options.destination = pictura::BatchOptions::Destination::None;
    dialog.optionsWidget()->setOptions(options);
    dialog.setFolder(dir_->path());
    dialog.setValidator([this](const pictura::BatchOptions& chosen) {
        return panel_->validateDroplet(chosen.toJson());
    });
    QString shown;
    dialog.setMessageHandler([&shown](const QString& text) { shown = text; });
    dialog.show();
    dialog.accept();
    QVERIFY2(shown.contains(QStringLiteral("Save")), qPrintable(shown));
    QVERIFY(dialog.isVisible());
    QVERIFY(!QFileInfo::exists(dialog.dropletPath()));
}

void DropletDialogTest::replacingAFileAsksFirst()
{
    const QString existing = dir_->filePath(QStringLiteral("Rotate.opd"));
    {
        QFile file(existing);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("mine");
    }
    int asked = 0;
    QVERIFY(driveDialog([&](pictura::CreateDropletDialog& dialog) {
        dialog.optionsWidget()->setOptions(saveOptions());
        dialog.setFolder(dir_->path());
        dialog.setLauncherChosen(false);
        dialog.setConfirmHandler([&](const QString& text) {
            ++asked;
            return !text.contains(QStringLiteral("Rotate.opd"));
        });
        dialog.accept();
        QVERIFY(dialog.isVisible());
    }));
    QCOMPARE(asked, 1);
    QCOMPARE(fileBytes(existing), QByteArray("mine"));
}

void DropletDialogTest::optionsPersistApartFromBatch()
{
    const QJsonObject batch = pictura::loadSession().batchOptions;
    QVERIFY(driveDialog([this](pictura::CreateDropletDialog& dialog) {
        pictura::BatchOptions options = saveOptions();
        options.startingSerial = 7;
        options.suppressOpen = false;
        dialog.optionsWidget()->setOptions(options);
        dialog.setFolder(dir_->path());
        dialog.accept();
    }));
    pictura::BatchOptions shown;
    QString location;
    QVERIFY(driveDialog([&](pictura::CreateDropletDialog& dialog) {
        shown = dialog.options();
        location = dialog.dropletPath();
    }));
    QCOMPARE(shown.startingSerial, 7);
    QVERIFY(!shown.suppressOpen);
    QVERIFY(shown.includeSubfolders);
    QCOMPARE(QFileInfo(location).absolutePath(), QFileInfo(dir_->path()).absoluteFilePath());
    QCOMPARE(pictura::loadSession().batchOptions, batch);
}

void DropletDialogTest::commandDisabledWithoutActions()
{
    pictura::ActionsEngineApi* engine = panel_->engineForTest();
    QVERIFY(engine->clearAll());
    panel_->refresh();
    window_->registry()->refresh();
    QVERIFY(!window_->registry()->action(kCommand)->isEnabled());
    QVERIFY(engine->reset(false));
    panel_->refresh();
    window_->registry()->refresh();
    QVERIFY(window_->registry()->action(kCommand)->isEnabled());
}

PICTURA_QT_TEST_MAIN(DropletDialogTest)
#include "tst_droplet_dialog.moc"
