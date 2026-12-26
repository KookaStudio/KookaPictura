#include <QtTest/QtTest>

#include <QtCore/QDateTime>
#include <QtCore/QFileInfo>
#include <QtCore/QProcess>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtGui/QAction>
#include <QtWidgets/QAbstractButton>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>

#include "api/document_api.h"
#include "api/engine_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_api.h"
#include "api/transform_bridge.h"
#include "commands.h"
#include "frame.h"
#include "dialogs.h"
#include "multi_file_test_support.h"
#include "panels/layers_panel_test_access.h"
#include "qt_test_support.h"
#include "transform_commit.h"
#include "vector_pdf_fixture.h"

using namespace pictura;

namespace {

QString png(const QTemporaryDir& dir, QSize size = QSize(4, 4))
{
    QImage image(size, QImage::Format_ARGB32);
    image.fill(Qt::blue);
    const QString path = dir.filePath(QStringLiteral("replacement.png"));
    return image.save(path) ? path : QString();
}

std::unique_ptr<PicturaMainWindow> linkedWindow(const QString& path, bool vector = false,
                                                bool filter = false)
{
    auto window = test::makeMainWindow();
    if (!window || !relink_fixture_for_test(path, vector, filter) || !window->openPath(path)) {
        return {};
    }
    window->show();
    QCoreApplication::processEvents();
    return window;
}

LayersPanel* panel(PicturaMainWindow& window)
{
    return window.findChild<LayersPanel*>(QStringLiteral("layersPanel"));
}

const QString sharedPath = QStringLiteral("0");
const QString secondPath = QStringLiteral("1");
const QString independentPath = QStringLiteral("2");

struct RelinkDriver {
    bool picker = false;
    bool warning = false;
    OpenDialogProbe probe;

    bool run(PicturaMainWindow& window, const QString& path, const QString& replacement,
             const std::function<void()>& duringPicker = {})
    {
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, &timer, [&]() {
            if (auto* dialog = visibleFileDialog(); dialog && !picker) {
                picker = true;
                if (duringPicker) {
                    duringPicker();
                }
                if (replacement.isEmpty()) {
                    dialog->reject();
                } else {
                    chooseFiles(dialog, {replacement}, &probe);
                }
            } else if (auto* error = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                warning = true;
                error->accept();
            }
        });
        timer.start(10);
        return layersTest(*panel(window)).performRowActionForTest(QStringLiteral("relinkToFile"), path);
    }
};

QString pathFor(PictureView& view, const QString& path)
{
    return relink_source_location(view, relink_source_id(view, path));
}

void checkIndependentReader(const QString& file)
{
    if (QProcess::execute(QStringLiteral("python3"),
                          {QStringLiteral("-c"), QStringLiteral("import psd_tools")}) != 0) {
        return;
    }
    const QString script = QStringLiteral(
        "from psd_tools import PSDImage\n"
        "import sys\n"
        "image = PSDImage.open(sys.argv[1])\n"
        "links = [layer.smart_object for layer in image]\n"
        "assert all(link.kind == 'external' for link in links)\n"
        "assert sum(link.filename == 'replacement.png' for link in links) == 2\n"
        "assert len({link.unique_id for link in links}) == 2\n");
    QCOMPARE(QProcess::execute(QStringLiteral("python3"),
                               {QStringLiteral("-c"), script, file}), 0);
}

} // namespace

class SmartObjectRelinkTest : public QObject {
    Q_OBJECT

private slots:
    void opensWithStoredPreview();
    void repairsSharedSource();
    void refusesInvalidOrStaleRepair();
    void refusesIncompatibleRepair();
    void repairedLinkSurvivesReopen();
    void repairPreservesLocalTransform();
    void repairPreservesSmartFilters();
    void rowActionTargetsClickedSource();
    void reopenDoesNotInspectWithoutConsent();
    void inspectRequiresSupportedLocalPath();
    void updateAllContinuesAfterSourceFailure();
    void updatesSharedSourceOnReopen();
    void keepsPreviewForFailedSource();
    void consentIsScopedAndNeverFollowsNestedLinks();
    void uncertainRevisionsCanBeUpdated();
    void exportNeverReplacesOrPublishesPartialFiles();
    void rejectsUnsupportedConversion();
    void convertsSharedSource();
    void refusesFailedConversion();
    void conversionTargetsClickedRow();
    void conversionUsesEmbeddedSourceSuffix();
    void revealLinkedSourceFolder();
    void layerMenuLinkedStates();
    void editLinkedSourceTab_data();
    void editLinkedSourceTab();

private:
    test::ScopedStateHome stateHome_;
};

void SmartObjectRelinkTest::opensWithStoredPreview()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("external.psd")));
    QVERIFY(window);
    PictureView& view = *window->activeView();
    QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::red));
    QCOMPARE(pathFor(view, sharedPath), QStringLiteral("file:///missing/missing.png"));
    QVERIFY(layersTest(*panel(*window)).rowMenuEnabledForPathForTest(sharedPath,
                                                        QStringLiteral("Relink to File…")));
}

void SmartObjectRelinkTest::repairsSharedSource()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("external.psd")));
    QVERIFY(window);
    PictureView& view = *window->activeView();
    const QString replacement = png(dir);
    QVERIFY(!replacement.isEmpty());
    const QString before = pathFor(view, sharedPath);
    const auto original = view.image();
    const int history = view.history_count();
    RelinkDriver driver;
    QVERIFY(driver.run(*window, sharedPath, replacement));
    QVERIFY(driver.picker && !driver.warning);
    QCOMPARE(view.history_count(), history + 1);
    QCOMPARE(view.history_label(history), QStringLiteral("Relink to File"));
    QVERIFY(pathFor(view, sharedPath).endsWith(replacement));
    QCOMPARE(pathFor(view, secondPath), pathFor(view, sharedPath));
    QCOMPARE(pathFor(view, independentPath), before);
    QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(view.sample_argb(5, 1)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(view.sample_argb(9, 1)), QColor(Qt::red));
    const auto repaired = view.image();
    QVERIFY(view.undo());
    QCOMPARE(view.image(), original);
    QCOMPARE(pathFor(view, sharedPath), before);
    QVERIFY(view.redo());
    QCOMPARE(view.image(), repaired);
    QVERIFY(pathFor(view, sharedPath).endsWith(replacement));
}

void SmartObjectRelinkTest::refusesInvalidOrStaleRepair()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("external.psd")));
    QVERIFY(window);
    PictureView& view = *window->activeView();
    const QString before = pathFor(view, sharedPath);
    const int history = view.history_count();
    RelinkDriver cancel;
    QVERIFY(cancel.run(*window, sharedPath, {}));
    QVERIFY(cancel.picker && !cancel.warning);
    QCOMPARE(view.history_count(), history);
    const QString invalid = dir.filePath(QStringLiteral("invalid.png"));
    QVERIFY(test::writeFixture(invalid, QByteArray("unreadable image")));
    RelinkDriver bad;
    QVERIFY(bad.run(*window, sharedPath, invalid));
    QVERIFY(bad.warning);
    QCOMPARE(view.history_count(), history);
    const QString replacement = png(dir);
    QVERIFY(!replacement.isEmpty());
    RelinkDriver stale;
    QVERIFY(stale.run(*window, sharedPath, replacement, [&]() {
        view.set_layer_name_path(sharedPath, QStringLiteral("Intervening edit"));
    }));
    QVERIFY(stale.warning);
    QCOMPARE(view.history_count(), history + 1);
    QCOMPARE(pathFor(view, sharedPath), before);
    QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::red));
}

void SmartObjectRelinkTest::refusesIncompatibleRepair()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("external.psd")));
    QVERIFY(window);
    PictureView& view = *window->activeView();
    const int history = view.history_count();
    const QImage image = view.image();
    const QString wrongSize = png(dir, QSize(5, 4));
    const QString wrongFormat = dir.filePath(QStringLiteral("replacement.jpg"));
    QImage jpeg(4, 4, QImage::Format_RGB32);
    jpeg.fill(Qt::blue);
    QVERIFY(jpeg.save(wrongFormat));
    for (const auto& path : {wrongSize, wrongFormat}) {
        RelinkDriver driver;
        QVERIFY(driver.run(*window, sharedPath, path));
        QVERIFY(driver.warning);
        QCOMPARE(view.history_count(), history);
        QCOMPARE(view.image(), image);
    }
    if (test::haveVectorRasterizer()) {
        auto vector = linkedWindow(dir.filePath(QStringLiteral("vector.psd")), true);
        QVERIFY(vector);
        const int vectorHistory = vector->activeView()->history_count();
        const QString pdf = dir.filePath(QStringLiteral("replacement.pdf"));
        for (const auto& bytes : {test::vectorPdf(Qt::blue, false),
                                  test::vectorPdf(Qt::blue, true, QSizeF(80, 40))}) {
            QVERIFY(test::writeFixture(pdf, bytes));
            RelinkDriver driver;
            QVERIFY(driver.run(*vector, sharedPath, pdf));
            QVERIFY(driver.warning);
            QCOMPARE(vector->activeView()->history_count(), vectorHistory);
        }
        QVERIFY(test::writeFixture(pdf, test::vectorPdf()));
        RelinkDriver compatible;
        QVERIFY(compatible.run(*vector, sharedPath, pdf));
        QVERIFY(!compatible.warning);
        QCOMPARE(vector->activeView()->history_count(), vectorHistory + 1);
        QVERIFY(pathFor(*vector->activeView(), sharedPath).endsWith(pdf));
    }
}

void SmartObjectRelinkTest::repairedLinkSurvivesReopen()
{
    QTemporaryDir dir;
    for (const auto& ext : {QStringLiteral("psd"), QStringLiteral("psb")}) {
        auto window = linkedWindow(dir.filePath(QStringLiteral("external.") + ext));
        QVERIFY(window);
        const QString replacement = png(dir);
        QVERIFY(!replacement.isEmpty());
        RelinkDriver driver;
        QVERIFY(driver.run(*window, sharedPath, replacement));
        QVERIFY(!driver.warning);
        const QString saved = dir.filePath(QStringLiteral("repaired.") + ext);
        QVERIFY(window->saveActiveAs(saved));
        checkIndependentReader(saved);
        QVERIFY(QFile::remove(replacement));
        QVERIFY(window->closeDocument(window->activeDocumentIndex(), false));
        QVERIFY(window->openPath(saved));
        auto& view = *window->activeView();
        QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::blue));
        QVERIFY(pathFor(view, sharedPath).endsWith(replacement));
        QCOMPARE(pathFor(view, secondPath), pathFor(view, sharedPath));
        QVERIFY(layersTest(*panel(*window)).rowMenuEnabledForPathForTest(sharedPath,
                                                            QStringLiteral("Relink to File…")));
    }
}

void SmartObjectRelinkTest::rowActionTargetsClickedSource()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("external.psd")));
    QVERIFY(window);
    window->selectLayerPath(sharedPath);
    PictureView& view = *window->activeView();
    const auto original = pathFor(view, sharedPath);
    const QString replacement = png(dir);
    QVERIFY(!replacement.isEmpty());
    RelinkDriver driver;
    QVERIFY(driver.run(*window, independentPath, replacement));
    QVERIFY(driver.picker && !driver.warning);
    QCOMPARE(pathFor(view, sharedPath), original);
    QVERIFY(pathFor(view, independentPath).endsWith(replacement));
}

void SmartObjectRelinkTest::repairPreservesLocalTransform()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("external.psb")));
    QVERIFY(window);
    PictureView& view = *window->activeView();
    QVERIFY(window->beginFreeTransform(sharedPath));
    QVERIFY(transform_set_angle(view, 90.0));
    QVERIFY(runTransformCommit(window.get(), view));
    const auto placed = transform_api::layerRect(view, sharedPath);

    const QString saved = dir.filePath(QStringLiteral("transformed.psb"));
    QVERIFY(window->saveActiveAs(saved));
    QVERIFY(window->closeDocument(window->activeDocumentIndex(), false));
    QVERIFY(window->openPath(saved));
    PictureView& reopened = *window->activeView();
    QImage image(4, 4, QImage::Format_ARGB32);
    image.fill(Qt::blue);
    image.setPixelColor(0, 0, Qt::green);
    const QString replacement = dir.filePath(QStringLiteral("replacement.png"));
    QVERIFY(image.save(replacement));
    RelinkDriver driver;
    QVERIFY(driver.run(*window, sharedPath, replacement));
    QVERIFY(!driver.warning);
    QCOMPARE(transform_api::layerRect(reopened, sharedPath).toString(), placed.toString());
    QCOMPARE(QColor::fromRgba(reopened.sample_argb(placed.right - 1, placed.top)), QColor(Qt::green));
    QCOMPARE(QColor::fromRgba(reopened.sample_argb(placed.left, placed.top)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(reopened.sample_argb(4, 0)), QColor(Qt::green));
}

void SmartObjectRelinkTest::repairPreservesSmartFilters()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("filtered.psd")), false, true);
    QVERIFY(window);
    PictureView& view = *window->activeView();
    const auto replacement = png(dir);
    QVERIFY(!replacement.isEmpty());
    QCOMPARE(layer_smart_filter_count(view, sharedPath), 1);
    QVERIFY(layer_smart_filter_visible(view, sharedPath, 0));
    RelinkDriver driver;
    QVERIFY(driver.run(*window, sharedPath, replacement));
    QVERIFY(!driver.warning);
    QCOMPARE(layer_smart_filter_count(view, sharedPath), 1);
    QVERIFY(layer_smart_filter_visible(view, sharedPath, 0));
    QCOMPARE(QColor::fromRgba(view.sample_argb(0, 1)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(view.sample_argb(6, 1)), QColor(Qt::blue));
    const QColor filtered = QColor::fromRgba(view.sample_argb(3, 1));
    QCOMPARE(filtered.red(), filtered.blue());
    QCOMPARE(filtered.green(), filtered.blue());

    const QImage preview = view.image();
    const QString saved = dir.filePath(QStringLiteral("repaired.psd"));
    QVERIFY(window->saveActiveAs(saved));
    QVERIFY(QFile::remove(replacement));
    QVERIFY(window->closeDocument(window->activeDocumentIndex(), false));
    QVERIFY(window->openPath(saved));
    QCOMPARE(window->activeView()->image(), preview);
    QCOMPARE(layer_smart_filter_count(*window->activeView(), sharedPath), 1);
}


namespace {

QString fileUrl(const QString& path)
{
    return QString::fromUtf8(QUrl::fromLocalFile(path).toEncoded());
}

struct Inspection {
    bool inspect = true;
    bool update = false;
    QStringList messages;

    bool run(PicturaMainWindow& window, const std::function<void()>& beforeUpdate = {},
             bool all = false)
    {
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, &timer, [&] {
            auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!dialog || dialog->windowTitle() != QStringLiteral("Linked Source")) {
                return;
            }
            messages.push_back(dialog->text());
            for (auto* button : dialog->buttons()) {
                if (dialog->buttonRole(button) != QMessageBox::AcceptRole) {
                    continue;
                }
                if (button->text() == QStringLiteral("Inspect Source")) {
                    if (inspect) {
                        button->click();
                    } else {
                        dialog->reject();
                    }
                    return;
                }
                if (button->text() == QStringLiteral("Update Source")) {
                    if (beforeUpdate) {
                        beforeUpdate();
                    }
                    if (update) {
                        button->click();
                    } else {
                        dialog->reject();
                    }
                    return;
                }
            }
            dialog->accept();
        });
        timer.start(5);
        if (all) {
            return window.registry()->dispatch(command_ids::LayerSmartObjectUpdateAllModified);
        }
        return layersTest(*panel(window)).performRowActionForTest(QStringLiteral("inspectLinkedSource"), sharedPath);
    }
};

bool openFixture(PicturaMainWindow& window, const QString& host, const QString& source,
                 bool embedded = false, unsigned version = 4)
{
    return linked_source_fixture_for_test(host, fileUrl(source), QString(), embedded, version, false)
        && window.openPath(host);
}

bool saveSolid(const QString& path, QColor color, QSize size = QSize(4, 4))
{
    QImage image(size, QImage::Format_ARGB32);
    image.fill(color);
    return image.save(path);
}

bool convert(PictureView& view, const QString& name)
{
    return convert_linked_source(view, sharedPath, name, fileUrl(name), QFileInfo(name).fileName());
}

} // namespace

void SmartObjectRelinkTest::reopenDoesNotInspectWithoutConsent()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("source.png"));
    const QString host = dir.filePath(QStringLiteral("host.psd"));
    QVERIFY(saveSolid(source, Qt::blue));
    auto window = test::makeMainWindow();
    QVERIFY(window);
    const auto reads = linked_source_access_count_for_test();
    QVERIFY(openFixture(*window, host, source));
    QCOMPARE(linked_source_access_count_for_test(), reads);
    QVERIFY(window->activeView()->open_notice().contains(QStringLiteral("Linked source status unknown")));
    QVERIFY(can_inspect_linked_source(*window->activeView(), sharedPath));
    Inspection dismissed;
    dismissed.inspect = false;
    QVERIFY(dismissed.run(*window));
    QVERIFY(dismissed.messages.value(0).contains(QStringLiteral("unknown")));
    QCOMPARE(linked_source_access_count_for_test(), reads);
    QCOMPARE(QColor::fromRgba(window->activeView()->sample_argb(1, 1)), QColor(Qt::red));
}

void SmartObjectRelinkTest::inspectRequiresSupportedLocalPath()
{
    QTemporaryDir dir;
    auto window = test::makeMainWindow();
    QVERIFY(window);
    const QString host = dir.filePath(QStringLiteral("host.psd"));
    QVERIFY(linked_source_fixture_for_test(host, QStringLiteral("https://example.invalid/source.png"),
                                           QString(), false, 4, false));
    const auto reads = linked_source_access_count_for_test();
    QVERIFY(window->openPath(host));
    QVERIFY(!can_inspect_linked_source(*window->activeView(), sharedPath));
    QVERIFY(!layersTest(*panel(*window)).rowMenuEnabledForPathForTest(sharedPath, QStringLiteral("Inspect Linked Source…")));
    QVERIFY(layersTest(*panel(*window)).rowMenuEnabledForPathForTest(sharedPath, QStringLiteral("Relink to File…")));
    QCOMPARE(linked_source_access_count_for_test(), reads);

    const QString replacement = dir.filePath(QStringLiteral("café #?%20.png"));
    QVERIFY(saveSolid(replacement, Qt::blue));
    RelinkDriver driver;
    QVERIFY(driver.run(*window, sharedPath, replacement));
    QVERIFY(driver.picker);
    QVERIFY(!driver.warning);
    QCOMPARE(linked_source_access_count_for_test(), reads);
    QCOMPARE(pathFor(*window->activeView(), sharedPath), fileUrl(replacement));

    const QString saved = dir.filePath(QStringLiteral("relinked.psd"));
    QVERIFY(window->saveActiveAs(saved));
    QVERIFY(window->closeDocument(window->activeDocumentIndex(), false));
    QVERIFY(window->openPath(saved));
    auto& view = *window->activeView();
    QCOMPARE(pathFor(view, sharedPath), fileUrl(replacement));
    QVERIFY(can_inspect_linked_source(view, sharedPath));
    QVERIFY(saveSolid(replacement, Qt::green));
    Inspection update;
    update.update = true;
    QVERIFY(update.run(*window));
    QCOMPARE(linked_source_access_count_for_test(), reads + 2);
    QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::green));
}

void SmartObjectRelinkTest::updateAllContinuesAfterSourceFailure()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("source.png"));
    const QString missing = dir.filePath(QStringLiteral("missing.png"));
    const QString host = dir.filePath(QStringLiteral("host.psd"));
    QVERIFY(saveSolid(source, Qt::blue));
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(linked_source_fixture_for_test(host, fileUrl(source), fileUrl(missing), false, 4, false));
    QVERIFY(window->openPath(host));
    auto& view = *window->activeView();
    const auto history = view.history_count();
    const auto reads = linked_source_access_count_for_test();

    Inspection cancelled;
    cancelled.inspect = false;
    QVERIFY(cancelled.run(*window, {}, true));
    QCOMPARE(cancelled.messages.size(), qsizetype(1));
    QCOMPARE(linked_source_access_count_for_test(), reads);
    QCOMPARE(view.history_count(), history);

    Inspection update;
    update.update = true;
    QVERIFY(update.run(*window, {}, true));
    QCOMPARE(update.messages.size(), qsizetype(4));
    QVERIFY(update.messages.at(1).contains(QStringLiteral("missing")));
    QCOMPARE(linked_source_access_count_for_test(), reads + 3);
    QCOMPARE(view.history_count(), history + 1);
    QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(view.sample_argb(9, 1)), QColor(Qt::red));
}

void SmartObjectRelinkTest::updatesSharedSourceOnReopen()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("source.png"));
    const QString host = dir.filePath(QStringLiteral("host.psd"));
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(saveSolid(source, Qt::green));
    QVERIFY(openFixture(*window, host, source));
    QVERIFY(window->closeDocument(window->activeDocumentIndex(), false));
    QVERIFY(saveSolid(source, Qt::blue));
    QVERIFY(window->openPath(host));
    auto& view = *window->activeView();
    const auto history = view.history_count();
    const auto location = pathFor(view, sharedPath);
    Inspection accepted;
    accepted.update = true;
    QVERIFY(accepted.run(*window));
    QVERIFY(accepted.messages.value(1).contains(QStringLiteral("changed")));
    QCOMPARE(view.history_count(), history + 1);
    QCOMPARE(pathFor(view, sharedPath), location);
    QCOMPARE(pathFor(view, secondPath), location);
    QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(view.sample_argb(5, 1)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(view.sample_argb(9, 1)), QColor(Qt::red));
    QVERIFY(view.undo());
    QCOMPARE(QColor::fromRgba(view.sample_argb(5, 1)), QColor(Qt::red));
    QVERIFY(view.redo());
    QCOMPARE(QColor::fromRgba(view.sample_argb(5, 1)), QColor(Qt::blue));
}

void SmartObjectRelinkTest::keepsPreviewForFailedSource()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("source.png"));
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host.psd")), source));
    auto& view = *window->activeView();
    const auto previous = view.image();
    const auto history = view.history_count();
    Inspection missing;
    QVERIFY(missing.run(*window));
    QVERIFY(missing.messages.value(1).contains(QStringLiteral("missing")));
    QVERIFY(saveSolid(source, Qt::blue, QSize(1, 1)));
    Inspection incompatible;
    incompatible.update = true;
    QVERIFY(incompatible.run(*window));
    QVERIFY(incompatible.messages.value(2).contains(QStringLiteral("could not be updated")));
    QCOMPARE(view.image(), previous);
    QCOMPARE(view.history_count(), history);
    QCOMPARE(pathFor(view, sharedPath), fileUrl(source));
}

void SmartObjectRelinkTest::consentIsScopedAndNeverFollowsNestedLinks()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("nested.psd"));
    const QString host = dir.filePath(QStringLiteral("host.psd"));
    QVERIFY(linked_source_fixture_for_test(source, fileUrl(dir.filePath(QStringLiteral("nested.png"))),
                                           QString(), false, 4, false));
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(openFixture(*window, host, source));
    auto& view = *window->activeView();
    const auto history = view.history_count();
    auto reads = linked_source_access_count_for_test();
    Inspection update;
    update.update = true;
    QVERIFY(update.run(*window));
    QCOMPARE(linked_source_access_count_for_test(), reads + 2);
    // The outer placement expects 4x4. Decoding a 12x4 source must not follow
    // its nested link before the incompatible-size refusal.
    QCOMPARE(view.history_count(), history);
    QVERIFY(window->closeDocument(window->activeDocumentIndex(), false));
    QVERIFY(window->openPath(host));
    reads = linked_source_access_count_for_test();
    Inspection dismissed;
    dismissed.inspect = false;
    QVERIFY(dismissed.run(*window));
    QCOMPARE(linked_source_access_count_for_test(), reads);
    auto& reopened = *window->activeView();
    const auto id = relink_source_id(reopened, sharedPath);
    const auto current = reopened.document_generation();
    QVERIFY(!refresh_linked_source(reopened, id, fileUrl(source), current + 1));
    QVERIFY(!refresh_linked_source(reopened, id, fileUrl(host), current));
    QCOMPARE(linked_source_access_count_for_test(), reads);

}

void SmartObjectRelinkTest::uncertainRevisionsCanBeUpdated()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("source.png"));
    QVERIFY(saveSolid(source, Qt::blue));
    for (unsigned version : {2u, 3u, 4u}) {
        auto window = test::makeMainWindow();
        QVERIFY(window);
        QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host%1.psd").arg(version)),
                            source, false, version));
        auto& view = *window->activeView();
        if (version == 4) {
            Inspection first;
            first.update = true;
            // Equal length and mtime cannot establish content equality. Pad the
            // original PNG before saving the revision, then exchange its bytes.
            const auto blue = test::fixtureBytes(source);
            const QString greenPath = dir.filePath(QStringLiteral("green.png"));
            QVERIFY(saveSolid(greenPath, Qt::green));
            auto green = test::fixtureBytes(greenPath);
            const auto commonSize = qMax(blue.size(), green.size());
            auto paddedBlue = blue;
            paddedBlue.append(QByteArray(commonSize - blue.size(), '\0'));
            green.append(QByteArray(commonSize - green.size(), '\0'));
            QFile file(source);
            QVERIFY(file.open(QIODevice::ReadWrite | QIODevice::Truncate));
            QCOMPARE(file.write(paddedBlue), qint64(commonSize));
            file.close();
            QVERIFY(first.run(*window));
            QVERIFY(file.open(QIODevice::ReadWrite));
            const auto modified = file.fileTime(QFileDevice::FileModificationTime);
            QVERIFY(modified.isValid());
            QCOMPARE(file.write(green), qint64(commonSize));
            QVERIFY(file.flush());
            QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
            file.close();
        }
        Inspection accepted;
        accepted.update = true;
        QVERIFY(accepted.run(*window));
        QVERIFY(accepted.messages.value(1).contains(QStringLiteral("unknown")));
        QCOMPARE(QColor::fromRgba(view.sample_argb(5, 1)), QColor(version == 4 ? Qt::green : Qt::blue));
    }
}

void SmartObjectRelinkTest::exportNeverReplacesOrPublishesPartialFiles()
{
    QTemporaryDir dir;
    auto window = test::makeMainWindow();
    QVERIFY(window);
    const QString host = dir.filePath(QStringLiteral("host.psd"));
    QVERIFY(openFixture(*window, host, QString(), true, 2));
    auto& view = *window->activeView();
    const auto history = view.history_count();
    const auto bytes = test::fixtureBytes(host);
    QVERIFY(!convert(view, host));
    QCOMPARE(test::fixtureBytes(host), bytes);
    const QString alias = dir.filePath(QStringLiteral("alias.psd"));
    QVERIFY(QFile::link(host, alias));
    QVERIFY(!convert(view, alias));
    QCOMPARE(test::fixtureBytes(host), bytes);
    const QString missingParent = dir.filePath(QStringLiteral("missing/out.psd"));
    QVERIFY(!convert(view, missingParent));
    QVERIFY(!QFile::exists(missingParent));
    QCOMPARE(view.history_count(), history);
}

void SmartObjectRelinkTest::rejectsUnsupportedConversion()
{
    QTemporaryDir dir;
    auto window = linkedWindow(dir.filePath(QStringLiteral("external.psd")));
    QVERIFY(window);
    auto& view = *window->activeView();
    const auto history = view.history_count();
    const QString destination = dir.filePath(QStringLiteral("out.psd"));
    QVERIFY(!can_convert_linked_source(view, sharedPath));
    QVERIFY(!convert(view, destination));
    QVERIFY(!QFile::exists(destination));
    QCOMPARE(view.history_count(), history);
    const QString host = dir.filePath(QStringLiteral("missingPreview.psd"));
    QVERIFY(linked_source_fixture_for_test(host, QString(), QString(), true, 2, true));
    QVERIFY(window->openPath(host));
    auto& incomplete = *window->activeView();
    QVERIFY(incomplete.layer_can_export_smart_object_contents(sharedPath));
    QVERIFY(!can_convert_linked_source(incomplete, sharedPath));
    const auto incompleteHistory = incomplete.history_count();
    QVERIFY(!convert(incomplete, destination));
    QVERIFY(!QFile::exists(destination));
    QCOMPARE(incomplete.history_count(), incompleteHistory);

}

void SmartObjectRelinkTest::convertsSharedSource()
{
    QTemporaryDir dir;
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host.psd")), QString(), true, 2));
    auto& view = *window->activeView();
    const QString original = dir.filePath(QStringLiteral("original.psd"));
    QVERIFY(view.export_smart_object_contents(sharedPath, original));
    const QString destination = dir.filePath(QStringLiteral("café #.psd"));
    const auto image = view.image();
    // The embedded fixture is blue while its stored proxy is red.
    QCOMPARE(QColor::fromRgba(view.sample_argb(1, 1)), QColor(Qt::red));
    const auto history = view.history_count();
    QVERIFY(convert(view, destination));
    QCOMPARE(test::fixtureBytes(destination), test::fixtureBytes(original));
    QCOMPARE(view.history_count(), history + 1);
    QCOMPARE(pathFor(view, sharedPath), fileUrl(destination));
    QCOMPARE(pathFor(view, secondPath), pathFor(view, sharedPath));
    QCOMPARE(view.image(), image);
    QVERIFY(view.undo());
    QVERIFY(view.layer_can_export_smart_object_contents(sharedPath));
    QVERIFY(QFile::exists(destination));
    QCOMPARE(view.image(), image);
}

void SmartObjectRelinkTest::refusesFailedConversion()
{
    QTemporaryDir dir;
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host.psd")), QString(), true, 2));
    auto& view = *window->activeView();
    const auto history = view.history_count();
    setSaveFileNameProviderForTest([](QWidget*, const QString&, const QString&,
                                    const QStringList&, QString*) { return QString(); });
    const auto presented = layersTest(*panel(*window)).performRowActionForTest(QStringLiteral("convertToLinked"),
                                                                  sharedPath);
    setSaveFileNameProviderForTest({});
    QVERIFY(presented);
    QCOMPARE(view.history_count(), history);
    QVERIFY(view.layer_can_export_smart_object_contents(sharedPath));
}

void SmartObjectRelinkTest::conversionTargetsClickedRow()
{
    QTemporaryDir dir;
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host.psd")), QString(), true, 2));
    auto* layers = panel(*window);
    auto& view = *window->activeView();
    QVERIFY(layersTest(*layers).rowMenuEnabledForPathForTest(sharedPath, QStringLiteral("Convert to Linked…")));
    QVERIFY(!layersTest(*layers).rowMenuEnabledForPathForTest(sharedPath, QStringLiteral("Relink to File…")));
    QVERIFY(!layersTest(*layers).rowMenuEnabledForPathForTest(independentPath, QStringLiteral("Convert to Linked…")));
    const QString dest = dir.filePath(QStringLiteral("clicked.psd"));
    setSaveFileNameProviderForTest([&](QWidget*, const QString&, const QString&,
                                     const QStringList&, QString*) { return dest; });
    const auto dispatched = layersTest(*layers).performRowActionForTest(QStringLiteral("convertToLinked"), secondPath);
    setSaveFileNameProviderForTest({});
    QVERIFY(dispatched);
    QCOMPARE(pathFor(view, sharedPath), fileUrl(dest));
    QCOMPARE(pathFor(view, secondPath), fileUrl(dest));
    QVERIFY(pathFor(view, independentPath) != fileUrl(dest));
}

void SmartObjectRelinkTest::conversionUsesEmbeddedSourceSuffix()
{
    QTemporaryDir dir;
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host.psb")), QString(), true, 2));
    const QString dest = dir.filePath(QStringLiteral("converted"));
    QStringList filters;
    setSaveFileNameProviderForTest([&](QWidget*, const QString&, const QString&,
                                     const QStringList& offered, QString*) {
        filters = offered;
        return dest;
    });
    QTimer closeWarning;
    QObject::connect(&closeWarning, &QTimer::timeout, &closeWarning, [] {
        auto* warning = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (warning && warning->windowTitle() == QStringLiteral("Convert to Linked")) {
            warning->accept();
        }
    });
    closeWarning.start(10);
    const bool dispatched = layersTest(*panel(*window)).performRowActionForTest(QStringLiteral("convertToLinked"),
                                                                    sharedPath);
    closeWarning.stop();
    setSaveFileNameProviderForTest({});

    QVERIFY(dispatched);
    QCOMPARE(filters.size(), qsizetype(1));
    QVERIFY(filters.first().contains(QStringLiteral("*.psb")));
    const QString exported = dest + QStringLiteral(".psb");
    QCOMPARE(pathFor(*window->activeView(), sharedPath), fileUrl(exported));
    QVERIFY(test::fixtureBytes(exported).startsWith(QByteArray("8BPS\0\x02", 6)));
}

void SmartObjectRelinkTest::revealLinkedSourceFolder()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("source.png"));
    QVERIFY(saveSolid(source, Qt::blue));
    auto window = test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host.psd")), source));
    window->selectLayerPath(sharedPath);
    pictura::CommandRegistry* registry = window->registry();
    registry->refresh();
    QUrl opened;
    window->setUrlOpenerForTest([&opened](const QUrl& url) { opened = url; });
    QVERIFY(registry->dispatch(QString::fromLatin1(
        pictura::command_ids::LayerSmartObjectRevealInFileManager)));
    window->setUrlOpenerForTest({});
    QCOMPARE(opened, QUrl::fromLocalFile(QFileInfo(source).absolutePath()));
}

void SmartObjectRelinkTest::editLinkedSourceTab_data()
{
    QTest::addColumn<bool>("closeEditor");
    QTest::addColumn<bool>("saveEdits");
    QTest::addColumn<bool>("native");
    QTest::newRow("save") << false << true << false;
    QTest::newRow("close-save") << true << true << false;
    QTest::newRow("close-discard") << true << false << false;
    QTest::newRow("native-save") << false << true << true;
}

void SmartObjectRelinkTest::editLinkedSourceTab()
{
    QFETCH(bool, closeEditor);
    QFETCH(bool, saveEdits);
    QFETCH(bool, native);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString source = dir.filePath(native ? QStringLiteral("source.psd") : QStringLiteral("source.png"));
    const QString host = dir.filePath(QStringLiteral("host.psd"));
    if (!native) {
        QVERIFY(saveSolid(source, Qt::blue));
    }
    auto window = test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    QVERIFY(openFixture(*window, host, native ? QString() : source, native));
    auto* origin = window->activeView();
    auto* layers = panel(*window);
    if (native) {
        QVERIFY(origin);
        QVERIFY(convert(*origin, source));
        PictureView seed;
        QVERIFY(seed.new_document(4, 4, QStringLiteral("rgb"), 8, QStringLiteral("white")));
        QVERIFY(edit_fill(seed, QColor(Qt::blue).rgba(), -1, QStringLiteral("normal"), 100, false));
        QVERIFY(document_api::save(seed, source));
    }
    QVERIFY(origin && layers);
    window->selectLayerPath(sharedPath);
    const int history = origin->history_count();
    const auto reads = linked_source_access_count_for_test();
    QVERIFY(layersTest(*layers).rowMenuEnabledForPathForTest(sharedPath, QStringLiteral("Edit Contents")));
    QCOMPARE(linked_source_access_count_for_test(), reads);

    QString displayedPath;
    const auto openThumbnail = [&](bool authorize) {
        QTimer::singleShot(0, window.get(), [&displayedPath, authorize] {
            auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!dialog) return;
            if (dialog->objectName() != QStringLiteral("linkedEditContentsConsent")) {
                dialog->reject();
                return;
            }
            displayedPath = dialog->informativeText();
            for (auto* button : dialog->buttons()) {
                const auto role = dialog->buttonRole(button);
                if (role == (authorize ? QMessageBox::AcceptRole : QMessageBox::RejectRole)) {
                    button->click();
                    return;
                }
            }
            dialog->reject();
        });
        return layersTest(*layers).doubleClickThumbnailForTest(sharedPath);
    };

    QVERIFY(openThumbnail(false));
    QCOMPARE(displayedPath, source);
    QCOMPARE(window->documentCount(), 1);
    QCOMPARE(linked_source_access_count_for_test(), reads);

    QVERIFY(openThumbnail(true));
    QCOMPARE(displayedPath, source);
    QCOMPARE(window->documentCount(), 2);
    QCOMPARE(window->activeFilePath(), source);
    auto* editor = window->activeView();
    QVERIFY(editor && editor != origin);
    QCOMPARE(QColor::fromRgba(editor->sample_argb(1, 1)), QColor(Qt::blue));
    QCOMPARE(QColor::fromRgba(origin->sample_argb(1, 1)), QColor(Qt::red));
    QCOMPARE(origin->history_count(), history);

    window->setActiveDocumentIndex(0);
    QVERIFY(layersTest(*layers).doubleClickThumbnailForTest(sharedPath));
    QCOMPARE(window->documentCount(), 2);
    QCOMPARE(window->activeView(), editor);

    QVERIFY(edit_fill(*editor, QColor(Qt::green).rgba(), -1, QStringLiteral("normal"), 100, false));
    if (closeEditor) {
        const auto choice = saveEdits ? UnsavedChoice::Save : UnsavedChoice::Discard;
        setRequestUnsavedChoice(&choice);
        const bool closed = window->closeDocument(window->activeDocumentIndex(), true);
        setRequestUnsavedChoice(nullptr);
        QVERIFY(closed);
        QCOMPARE(window->documentCount(), 1);
    } else {
        QVERIFY(window->saveActive(false));
        QCOMPARE(window->documentCount(), 2);
    }

    const QColor fileColor(saveEdits ? Qt::green : Qt::blue);
    if (native) {
        PictureView reopened;
        QVERIFY(document_api::open(reopened, source));
        QCOMPARE(QColor::fromRgba(reopened.sample_argb(1, 1)), fileColor);
    } else {
        const QImage saved(source);
        QVERIFY(!saved.isNull());
        QCOMPARE(saved.pixelColor(1, 1), fileColor);
    }
    const QColor parentColor(saveEdits ? Qt::green : Qt::red);
    QCOMPARE(QColor::fromRgba(origin->sample_argb(1, 1)), parentColor);
    QCOMPARE(QColor::fromRgba(origin->sample_argb(5, 1)), parentColor);
    QCOMPARE(QColor::fromRgba(origin->sample_argb(9, 1)), QColor(Qt::red));
    QCOMPARE(pathFor(*origin, sharedPath), fileUrl(source));
    QCOMPARE(pathFor(*origin, secondPath), fileUrl(source));
    QCOMPARE(origin->history_count(), history + (saveEdits ? 1 : 0));
    if (saveEdits) {
        QCOMPARE(origin->history_label(history), QStringLiteral("Update Linked Source"));
        QVERIFY(origin->undo());
        QCOMPARE(QColor::fromRgba(origin->sample_argb(1, 1)), QColor(Qt::red));
        if (!native) {
            QCOMPARE(QImage(source).pixelColor(1, 1), QColor(Qt::green));
        }
    }
}

void SmartObjectRelinkTest::layerMenuLinkedStates()
{
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("source.png"));
    QVERIFY(saveSolid(source, Qt::blue));
    {
        auto window = test::makeMainWindow();
        QVERIFY(window);
        QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("host.psd")), source));
        window->selectLayerPath(sharedPath);
        pictura::CommandRegistry* registry = window->registry();
        registry->refresh();
        const auto enabled = [&](const char* command) {
            QAction* action = registry->action(QString::fromLatin1(command));
            return action && action->isEnabled();
        };
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectRevealInFileManager));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectUpdateModified));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectUpdateAllModified));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectInspectLink));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectRelinkToFile));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectEditContents));
        QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectConvertToLinked),
                 "an external link is already linked");
        QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectConvertToLayers),
                 "an external link has no embedded source to expand");
    }
    {
        auto window = test::makeMainWindow();
        QVERIFY(window);
        QVERIFY(openFixture(*window, dir.filePath(QStringLiteral("embedded.psd")), QString(),
                            true, 2));
        window->selectLayerPath(sharedPath);
        pictura::CommandRegistry* registry = window->registry();
        registry->refresh();
        const auto enabled = [&](const char* command) {
            QAction* action = registry->action(QString::fromLatin1(command));
            return action && action->isEnabled();
        };
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectEditContents));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectResetTransform));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectReplaceContents));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectExportContents));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectConvertToLinked));
        QVERIFY(enabled(pictura::command_ids::LayerSmartObjectConvertToLayers));
        QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectRevealInFileManager),
                 "an embedded object has no recorded source folder");
        QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectUpdateModified),
                 "an embedded object has no linked source to update");
        QVERIFY2(!enabled(pictura::command_ids::LayerSmartObjectRelinkToFile),
                 "an embedded object has no external link to relink");
    }
}

PICTURA_QT_TEST_MAIN(SmartObjectRelinkTest)
#include "tst_smart_object_relink.moc"
