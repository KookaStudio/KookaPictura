// Native plug-in manager, Plug-ins preferences page, About dialog, error
// banner and menu/format surfaces (#623).

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>

#include "about_plugin_dialog.h"
#include "command_ids.h"
#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "plugin_error_banner.h"
#include "plugin_host.h"
#include "plugin_manager_dialog.h"
#include "plugin_models.h"
#include "preferences.h"
#include "preferences_dialog.h"
#include "preferences_plugins_page.h"
#include "qt_test_support.h"

using namespace pictura;

namespace {
PluginHost* pluginHostOf(PicturaMainWindow* window)
{
    return window ? window->findChild<PluginHost*>() : nullptr;
}
} // namespace

class PluginSdkTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void managerListsAndToggles();
    void aboutDialogShowsDetails();
    void preferencesPageFolderAndReload();
    void errorBannerReportsFailures();
    void filterImportMenusPopulate();
    void formatFiltersInOpenSave();
    void additionalFolderLoadsOnNextLaunch();
    void disabledStatePersists();
    void panicDisablesAndPersists();

private:
    QString copyFixture(const QString& fixture, const QString& folder, const QString& name);
    void usePluginDir(const QString& path);
    void openWindow();
    void closeWindow();

    std::unique_ptr<pictura::test::ScopedStateHome> state_;
    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<PicturaMainWindow> window_;
    bool hadPluginDir_ = false;
    QByteArray priorPluginDir_;
};

void PluginSdkTest::init()
{
    state_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(state_->isValid());
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    hadPluginDir_ = qEnvironmentVariableIsSet("PICTURA_PLUGIN_DIR");
    priorPluginDir_ = hadPluginDir_ ? qgetenv("PICTURA_PLUGIN_DIR") : QByteArray();
}

void PluginSdkTest::cleanup()
{
    closeWindow();
    if (hadPluginDir_) {
        qputenv("PICTURA_PLUGIN_DIR", priorPluginDir_);
    } else {
        qunsetenv("PICTURA_PLUGIN_DIR");
    }
    dir_.reset();
    state_.reset();
}

void PluginSdkTest::usePluginDir(const QString& path)
{
    qputenv("PICTURA_PLUGIN_DIR", path.toUtf8());
}

QString PluginSdkTest::copyFixture(const QString& fixture, const QString& folder, const QString& name)
{
    const QString source = PluginHost::fixturePath(fixture);
    if (source.isEmpty()) {
        return {};
    }
    QDir().mkpath(folder);
    const QString suffix = QFileInfo(source).completeSuffix();
    const QString target = QDir(folder).filePath(name + QStringLiteral(".") + suffix);
    if (!QFile::copy(source, target)) {
        return {};
    }
    return target;
}

void PluginSdkTest::openWindow()
{
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    window_->resize(1000, 700);
    window_->show();
    QCoreApplication::processEvents();
}

void PluginSdkTest::closeWindow()
{
    if (!window_) {
        return;
    }
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    window_.reset();
    QCoreApplication::processEvents();
}

void PluginSdkTest::managerListsAndToggles()
{
    QVERIFY(!copyFixture(QStringLiteral("filter"), dir_->path(), QStringLiteral("filter")).isEmpty());
    usePluginDir(dir_->path());
    openWindow();
    QVERIFY(pluginHostOf(window_.get()));
    const QJsonObject snapshot = pluginHostOf(window_.get())->snapshot();
    QCOMPARE(snapshot.value(QStringLiteral("plugins")).toArray().size(), 1);
    pluginHostOf(window_.get())->openManagerDialog();
    QCoreApplication::processEvents();
    auto* dialog = window_->findChild<PluginManagerDialog*>();
    QVERIFY(dialog);
    PluginListModel* model = dialog->model();
    QVERIFY(model);
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->data(model->index(0, PluginListModel::IdColumn)).toString(),
             QStringLiteral("org.pictura.test.filter"));
    QCOMPARE(model->data(model->index(0, PluginListModel::KindColumn)).toString(),
             QStringLiteral("filter"));
    QCOMPARE(model->data(model->index(0, PluginListModel::NameColumn)).toString(),
             QStringLiteral("Fixture Filter"));
    QCOMPARE(model->data(model->index(0, PluginListModel::EnabledColumn), Qt::CheckStateRole).toInt(),
             int(Qt::Checked));
    const QModelIndex enabled = model->index(0, PluginListModel::EnabledColumn);
    QVERIFY(model->setData(enabled, Qt::Unchecked, Qt::CheckStateRole));
    QCoreApplication::processEvents();
    const QJsonObject disabled = pluginHostOf(window_.get())->snapshot();
    const QJsonArray disabledPlugins = disabled.value(QStringLiteral("plugins")).toArray();
    QCOMPARE(disabledPlugins.first().toObject().value(QStringLiteral("enabled")).toBool(), false);
    QVERIFY(pluginHostOf(window_.get())->snapshot()
                .value(QStringLiteral("menus")).toObject()
                .value(QStringLiteral("filter")).toArray().isEmpty());
    QVERIFY(model->setData(enabled, Qt::Checked, Qt::CheckStateRole));
    QCoreApplication::processEvents();
    QVERIFY(pluginHostOf(window_.get())->snapshot()
                .value(QStringLiteral("menus")).toObject()
                .value(QStringLiteral("filter")).toArray().size() == 1);
    dialog->close();
}

void PluginSdkTest::aboutDialogShowsDetails()
{
    QVERIFY(!copyFixture(QStringLiteral("filter"), dir_->path(), QStringLiteral("filter")).isEmpty());
    usePluginDir(dir_->path());
    openWindow();
    QVERIFY(window_->registry()->dispatch(QStringLiteral("help.about.plug.in")));
    QCoreApplication::processEvents();
    auto* dialog = window_->findChild<AboutPluginDialog*>();
    QVERIFY(dialog);
    const QString text = dialog->textForTest();
    QVERIFY2(text.contains(QStringLiteral("Fixture Filter")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("1.0.0")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("Fixture")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("Filter")), qPrintable(text));
    dialog->close();
}

void PluginSdkTest::preferencesPageFolderAndReload()
{
    const QString base = dir_->path() + QStringLiteral("/base");
    const QString extra = dir_->path() + QStringLiteral("/extra");
    QVERIFY(QDir().mkpath(base));
    QVERIFY(QDir().mkpath(extra));
    usePluginDir(base);
    openWindow();
    window_->showPreferences(PreferencesDialog::kPlugins);
    QCoreApplication::processEvents();
    PreferencesDialog* prefs = window_->preferencesDialog();
    QVERIFY(prefs);
    QCOMPARE(prefs->currentPageForTest(), PreferencesDialog::kPlugins);
    PluginsPreferencesPage* page = prefs->pluginsPage();
    QVERIFY(page);
    QVERIFY(page->noteForTest().contains(QStringLiteral("~")));
    page->folderChanged(extra);
    QCoreApplication::processEvents();
    QCOMPARE(loadPreferences().additionalPluginsFolder, extra);
    QVERIFY(pluginHostOf(window_.get())->snapshot()
                .value(QStringLiteral("plugins")).toArray().isEmpty());
    QVERIFY(!copyFixture(QStringLiteral("filter"), extra, QStringLiteral("filter")).isEmpty());
    auto* reload = page->findChild<QPushButton*>(QStringLiteral("pluginsReload"));
    QVERIFY(reload);
    reload->click();
    QCoreApplication::processEvents();
    QCOMPARE(pluginHostOf(window_.get())->snapshot()
                 .value(QStringLiteral("plugins")).toArray().size(), 1);
}

void PluginSdkTest::errorBannerReportsFailures()
{
    const QString adobe = QDir(dir_->path()).filePath(
        QStringLiteral("stock.8") + QStringLiteral("bf"));
    QFile file(adobe);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write("not a real binary") > 0);
    file.close();
    QVERIFY(!copyFixture(QStringLiteral("oldabi"), dir_->path(), QStringLiteral("oldabi")).isEmpty());
    usePluginDir(dir_->path());
    openWindow();
    PluginErrorBanner* banner = pluginHostOf(window_.get())->banner();
    QVERIFY(banner);
    const QString message = banner->messageForTest();
    QVERIFY2(message.contains(QStringLiteral(
                 "unsupported format (Adobe binary compatibility is a non-goal)")),
             qPrintable(message));
    QVERIFY2(message.contains(QStringLiteral("ABI major mismatch")), qPrintable(message));
}

void PluginSdkTest::filterImportMenusPopulate()
{
    QVERIFY(!copyFixture(QStringLiteral("filter"), dir_->path(), QStringLiteral("filter")).isEmpty());
    QVERIFY(!copyFixture(QStringLiteral("import"), dir_->path(), QStringLiteral("import")).isEmpty());
    usePluginDir(dir_->path());
    openWindow();
    QMenu* filterMenu = window_->registry()->menu({QStringLiteral("Filter")});
    QVERIFY(filterMenu);
    QAction* filterAction = nullptr;
    for (QAction* action : filterMenu->actions()) {
        if (action->menu() && action->text() == QStringLiteral("Fixture")) {
            for (QAction* child : action->menu()->actions()) {
                if (child->text() == QStringLiteral("Fixture Filter")) {
                    filterAction = child;
                }
            }
        }
    }
    QVERIFY(filterAction);
    QMenu* importMenu = window_->registry()->menu(
        {QStringLiteral("File"), QStringLiteral("Import")});
    QVERIFY(importMenu);
    bool hasImport = false;
    for (QAction* action : importMenu->actions()) {
        if (action->text() == QStringLiteral("Fixture Import")) {
            hasImport = true;
        }
    }
    QVERIFY(hasImport);
    QVERIFY(pluginHostOf(window_.get())->dispatch(QStringLiteral("org.pictura.test.filter"),
                                            QStringLiteral("filter")));
    QVERIFY(window_->statusBar()->currentMessage().contains(QStringLiteral("internal buffer")));
    QVERIFY(pluginHostOf(window_.get())->dispatch(QStringLiteral("org.pictura.test.import"),
                                            QStringLiteral("import")));
}

void PluginSdkTest::formatFiltersInOpenSave()
{
    QVERIFY(!copyFixture(QStringLiteral("format"), dir_->path(), QStringLiteral("format")).isEmpty());
    usePluginDir(dir_->path());
    openWindow();
    const QString expected = QStringLiteral("Fixture Format (*.fixfmt)");
    QVERIFY2(saveFileFilters().contains(expected),
             qPrintable(saveFileFilters().join(QStringLiteral("\n"))));
    QVERIFY2(openFileFilters().contains(expected),
             qPrintable(openFileFilters().join(QStringLiteral("\n"))));
}

void PluginSdkTest::additionalFolderLoadsOnNextLaunch()
{
    const QString base = dir_->path() + QStringLiteral("/base");
    const QString extra = dir_->path() + QStringLiteral("/extra");
    QVERIFY(QDir().mkpath(base));
    QVERIFY(QDir().mkpath(extra));
    QVERIFY(!copyFixture(QStringLiteral("filter"), extra, QStringLiteral("filter")).isEmpty());
    usePluginDir(base);
    QVERIFY(initializePreferences());
    auto before = loadPreferences();
    auto after = before;
    after.additionalPluginsFolder = extra;
    QVERIFY(savePreferences(before, after));
    openWindow();
    QCOMPARE(pluginHostOf(window_.get())->snapshot()
                 .value(QStringLiteral("plugins")).toArray().size(), 1);
    closeWindow();
    openWindow();
    QCOMPARE(pluginHostOf(window_.get())->snapshot()
                 .value(QStringLiteral("plugins")).toArray().size(), 1);
}

void PluginSdkTest::disabledStatePersists()
{
    QVERIFY(!copyFixture(QStringLiteral("filter"), dir_->path(), QStringLiteral("filter")).isEmpty());
    usePluginDir(dir_->path());
    openWindow();
    pluginHostOf(window_.get())->setEnabled(QStringLiteral("org.pictura.test.filter"), false);
    QCoreApplication::processEvents();
    QCOMPARE(loadPreferences().disabledPluginIds,
             QStringList{QStringLiteral("org.pictura.test.filter")});
    QVERIFY(pluginHostOf(window_.get())->snapshot()
                .value(QStringLiteral("menus")).toObject()
                .value(QStringLiteral("filter")).toArray().isEmpty());
    closeWindow();
    openWindow();
    const QJsonArray plugins = pluginHostOf(window_.get())->snapshot()
                                   .value(QStringLiteral("plugins")).toArray();
    QCOMPARE(plugins.size(), 1);
    QCOMPARE(plugins.first().toObject().value(QStringLiteral("enabled")).toBool(), false);
    QVERIFY(pluginHostOf(window_.get())->snapshot()
                .value(QStringLiteral("menus")).toObject()
                .value(QStringLiteral("filter")).toArray().isEmpty());
}

void PluginSdkTest::panicDisablesAndPersists()
{
    QVERIFY(!copyFixture(QStringLiteral("panic"), dir_->path(), QStringLiteral("panic")).isEmpty());
    usePluginDir(dir_->path());
    openWindow();
    QVERIFY(!pluginHostOf(window_.get())->dispatch(QStringLiteral("org.pictura.test.panic"),
                                                   QStringLiteral("filter")));
    QCoreApplication::processEvents();
    QVERIFY(loadPreferences().disabledPluginIds.contains(
        QStringLiteral("org.pictura.test.panic")));
    const QJsonArray plugins = pluginHostOf(window_.get())->snapshot()
                                   .value(QStringLiteral("plugins")).toArray();
    QCOMPARE(plugins.size(), 1);
    QCOMPARE(plugins.first().toObject().value(QStringLiteral("enabled")).toBool(), false);
    closeWindow();
    openWindow();
    const QJsonArray relaunched = pluginHostOf(window_.get())->snapshot()
                                      .value(QStringLiteral("plugins")).toArray();
    QCOMPARE(relaunched.size(), 1);
    QCOMPARE(relaunched.first().toObject().value(QStringLiteral("enabled")).toBool(), false);
}

PICTURA_QT_TEST_MAIN(PluginSdkTest)
#include "tst_plugin_sdk.moc"
