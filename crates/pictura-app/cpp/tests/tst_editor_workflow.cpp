#include "qt_test_support.h"
#include "workflow/editor.h"

#include "dialog_chrome.h"
#include "fonts.h"
#include "launch_session.h"
#include "localization.h"
#include "profile_startup.h"
#include "selftest_fixture.h"
#include "visual_assets.h"

#include <QtCore/QProcess>
#include <QtTest/QtTest>

class EditorWorkflowTest : public QObject {
    Q_OBJECT

    static void smoke(bool withDocument);

private slots:
    void scratchSmoke();
    void documentSmoke();
    void missingDocumentSmoke();
    void checkOutcomes();
    void editorChecks_data();
    void editorChecks();
};

void EditorWorkflowTest::smoke(bool withDocument)
{
    QProcess process;
    QStringList args{QStringLiteral("--headless")};
    if (withDocument) args << QStringLiteral("--self-test") << QStringLiteral(PICTURA_WORKFLOW_PSD);
    process.start(QStringLiteral(PICTURA_SMOKE_APP), args);
    QVERIFY2(process.waitForFinished(60000), qPrintable(process.errorString()));
    const auto output = process.readAllStandardError();
    QCOMPARE(process.exitStatus(), QProcess::NormalExit);
    QVERIFY2(process.exitCode() == 0, output.constData());
    QCOMPARE(output.count("pictura self-test: SUMMARY"), 1);
    QCOMPARE(output.count("PASS core fresh_white "), 1);
    QCOMPARE(output.count("PASS core layered_distinct "), withDocument ? 1 : 0);
    QCOMPARE(output.count("PASS core tl "), withDocument ? 1 : 0);
    QVERIFY2(output.contains(withDocument ? "SUMMARY passed=6 failed=0 skipped=0"
                                         : "SUMMARY passed=4 failed=0 skipped=0"),
             output.constData());
}

void EditorWorkflowTest::scratchSmoke()
{
    smoke(false);
}

void EditorWorkflowTest::documentSmoke()
{
    smoke(true);
}

void EditorWorkflowTest::missingDocumentSmoke()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QProcess process;
    process.start(QStringLiteral(PICTURA_SMOKE_APP),
                  {QStringLiteral("--headless"), QStringLiteral("--self-test"),
                   directory.filePath(QStringLiteral("missing.psd"))});
    QVERIFY2(process.waitForFinished(60000), qPrintable(process.errorString()));
    const auto output = process.readAllStandardError();
    QCOMPARE(process.exitStatus(), QProcess::NormalExit);
    QCOMPARE(process.exitCode(), 6);
    QCOMPARE(output.count("PASS core layered_distinct "), 0);
    QCOMPARE(output.count("FAIL core layered_distinct 6 "), 1);
    QCOMPARE(output.count("pictura self-test: SUMMARY"), 1);
    QVERIFY2(output.contains("SUMMARY passed=4 failed=1 skipped=0"), output.constData());
}

void EditorWorkflowTest::checkOutcomes()
{
    workflow::outcomes.clear();
    workflow::begin("late");
    workflow::detail("pixels=%d", 0);
    QVERIFY(workflow::fail("blank") != 0);
    workflow::begin("optional");
    workflow::skip("no adapter");
    QCOMPARE(workflow::outcomes.size(), 2);
    QCOMPARE(workflow::outcomes.first().failure, QByteArray("blank (pixels=0)"));
    QCOMPARE(workflow::outcomes.last().skipped, QByteArray("no adapter"));
    QVERIFY(workflow::outcomes.last().failure.isEmpty());
}

void EditorWorkflowTest::editorChecks_data()
{
    QTest::addColumn<QByteArray>("failure");
    QTest::addColumn<QByteArray>("skipped");

    pictura::test::ScopedStateHome home;
    QVERIFY(home.isValid());
    pictura::test::ScopedDefaultLocale locale(QLocale::c());
    pictura::worker_threads_init();
    pictura::visual_assets::load();
    QApplication::setWindowIcon(pictura::icon(QStringLiteral("app")));
    pictura::applyBundledUiFont();
    pictura::installDialogChrome();
    QString warning;
    auto profile = pictura::prepareProfile({}, false, &warning);
    QVERIFY2(profile, qPrintable(warning));
    pictura::initializePreferences(&warning);
    // Only the application understands --gpu-probe. The Qt driver requires --suite.
    pictura::prepareGpuBackend(QStringLiteral(PICTURA_SMOKE_APP));
    auto translator = pictura::installStartupUiTranslation(QStringLiteral("en"), true);
    pictura::PicturaMainWindow frame(nullptr, false, QStringLiteral("en"));
    pictura::connectApplicationSession(*qApp, frame);
    QVERIFY(frame.newDocument(QStringLiteral("Untitled"), 512, 512, QStringLiteral("rgb"),
                              8, QStringLiteral("white")));
    frame.activeView()->render_gpu();
    frame.refresh();
    frame.show();
    frame.resize(frame.width(), qMax(frame.height(), 1200));

    // The pixel and drag probes need an unobstructed canvas and exact motion.
    auto* tools = frame.findChild<pictura::ToolController*>();
    QVERIFY(tools);
    auto* move = tools->optionsFor<pictura::MoveGroup>(pictura::ToolId::Move);
    QVERIFY(move);
    auto options = move->get();
    options.showTransformControls = false;
    move->set(options);
    auto snap = tools->snapSettings();
    snap.enabled = false;
    tools->setSnapSettings(snap);
    pictura::setUnsavedPromptInteractive(false);
    pictura::setNonInteractiveUnsavedChoice(pictura::UnsavedChoice::Discard);
    pictura::setTransformPromptInteractive(false);
    pictura::setCropPromptInteractive(false);
    pictura::selftest_fixture::DocumentCleanup cleanup(frame);
    const int scratch = frame.activeDocumentIndex();
    workflow::Editor editor{frame, QStringLiteral(PICTURA_WORKFLOW_PSD)};
    QVERIFY(frame.openPath(editor.psdPath));
    QVERIFY(frame.closeDocument(scratch, false));
    QVERIFY(frame.activeView());

    workflow::outcomes.clear();
    const int result = editor.run();
    QSet<QByteArray> names;
    for (const auto& row : std::as_const(workflow::outcomes)) {
        QVERIFY2(!names.contains(row.name), row.name.constData());
        QVERIFY2(!row.diagnostic.isEmpty() || !row.skipped.isEmpty() || !row.failure.isEmpty(),
                 row.name.constData());
        names.insert(row.name);
        QTest::newRow(row.name.constData()) << row.failure << row.skipped;
    }
    if (result == 0) {
        QCOMPARE(names.size(), 495);
    } else {
        QVERIFY(!workflow::outcomes.isEmpty() && !workflow::outcomes.last().failure.isEmpty());
    }
}

void EditorWorkflowTest::editorChecks()
{
    QFETCH(QByteArray, failure);
    QFETCH(QByteArray, skipped);
    QVERIFY2(failure.isEmpty(), failure.constData());
    if (!skipped.isEmpty()) QSKIP(skipped.constData());
}

PICTURA_QT_TEST_MAIN(EditorWorkflowTest)
#include "tst_editor_workflow.moc"
