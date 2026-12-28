// `pictura --droplet` (#617; document/droplets): the real binary runs droplet
// files over 8x4 PNGs. The droplet's action rotates them 90°, so a processed
// image is 4x8.

#include <QtTest/QtTest>

#include "frame.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "preferences.h"
#include "session.h"

#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QMap>
#include <QtCore/QProcess>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QTemporaryDir>
#include <QtGui/QImage>
#include <QtGui/QImageReader>

#include <memory>

#include "qt_test_support.h"

namespace {

struct Result {
    int status = -1;
    QString output;
};

QByteArray fileBytes(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

// Every file under `root` with its bytes, except the diagnostic logs and the
// empty locks every process takes.
QMap<QString, QByteArray> tree(const QString& root)
{
    QMap<QString, QByteArray> files;
    QDirIterator it(root, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        if (!path.contains(QStringLiteral("/logs/"))
            && !path.endsWith(QStringLiteral("/.profile-presence.lock"))) {
            files.insert(QDir(root).relativeFilePath(path), fileBytes(path));
        }
    }
    return files;
}

QJsonObject commandStep(const QString& command, const QJsonObject& params = {})
{
    return QJsonObject{
        {QStringLiteral("flags"), QJsonObject{{QStringLiteral("expanded"), true},
                                              {QStringLiteral("enabled"), true},
                                              {QStringLiteral("withDialog"), false}}},
        {QStringLiteral("dialogOptions"), 0},
        {QStringLiteral("displayName"), QString()},
        {QStringLiteral("kind"), QJsonObject{{QStringLiteral("type"), QStringLiteral("command")},
                                             {QStringLiteral("command"), command},
                                             {QStringLiteral("params"), params}}},
    };
}

} // namespace

class DropletRunTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void headlessRunWritesTheDestination();
    void embeddedActionIgnoresTheUserLibrary();
    void unusableInputsAreLogged();
    void failedInputSetsTheStatus();
    void unusableDropletSetsTheStatus();
    void runLeavesTheProfileUntouched();
    void dialogFailsAHeadlessInput();
    void dialogStopsBeforeALaterSave();
    void saveStepSavesTheInput();
    void saveAsStepKeepsTheInputName();
    void unmigratedProfileIsLeftAlone();
    void historyLogRecordsTheRun();
    void progressAndHeadlessOutputsMatch();

private:
    QString path(const QString& name) const { return dir_->filePath(name); }
    QString writePng(const QString& name) const;
    // A droplet playing `steps`, saving to the `out` folder unless `options`
    // says otherwise.
    QString writeDroplet(const QJsonArray& steps, const QJsonObject& options = {}) const;
    static Result run(const QStringList& arguments, const QString& profile = {});

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<QTemporaryDir> dir_;
    QString palette_;
};

void DropletRunTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    // A saved user palette holding a different action under the droplet's names.
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    pictura::ActionsPanel* panel = window->actionsPanel();
    QVERIFY(panel);
    panel->setPersistEnabledForTest(false);
    pictura::ActionsEngineApi* engine = panel->engineForTest();
    const QString set = engine->createSet(QStringLiteral("Set"));
    const QString action = engine->createAction(set, QStringLiteral("Main"), 0, false, false, 0);
    QVERIFY(engine->startRecording(action, -1));
    engine->recordCommand(QStringLiteral("image.rotate180"), {});
    engine->stopRecording();
    QVERIFY(engine->saveLibrary());
    palette_ = QFileInfo(pictura::sessionFilePath()).dir().filePath(
        QStringLiteral("Actions Palette.psp"));
    QVERIFY(QFileInfo::exists(palette_));
    pictura::loadPreferences();
    QVERIFY(pictura::saveSession(pictura::loadSession()));
}

void DropletRunTest::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    QVERIFY(QDir(dir_->path()).mkdir(QStringLiteral("out")));
}

QString DropletRunTest::writePng(const QString& name) const
{
    QImage image(8, 4, QImage::Format_RGBA8888);
    image.fill(QColor(200, 40, 40));
    return image.save(path(name)) ? path(name) : QString();
}

QString DropletRunTest::writeDroplet(const QJsonArray& steps, const QJsonObject& options) const
{
    QJsonObject all{
        {QStringLiteral("set"), QStringLiteral("Set")},
        {QStringLiteral("action"), QStringLiteral("Main")},
        {QStringLiteral("destination"), QStringLiteral("folder")},
        {QStringLiteral("destinationFolder"), path(QStringLiteral("out"))},
    };
    for (auto it = options.begin(); it != options.end(); ++it) {
        all.insert(it.key(), it.value());
    }
    const QJsonObject action{{QStringLiteral("name"), QStringLiteral("Main")},
                             {QStringLiteral("color"), 0},
                             {QStringLiteral("expanded"), true},
                             {QStringLiteral("steps"), steps}};
    const QJsonObject droplet{
        {QStringLiteral("format"), QStringLiteral("kooka-pictura-droplet")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("name"), QStringLiteral("Test")},
        {QStringLiteral("options"), all},
        {QStringLiteral("actions"), QJsonObject{{QStringLiteral("name"), QStringLiteral("Set")},
                                                {QStringLiteral("expanded"), true},
                                                {QStringLiteral("actions"), QJsonArray{action}}}},
    };
    const QString file = path(QStringLiteral("test droplet.opd"));
    return writeFile(file, QJsonDocument(droplet).toJson()) ? file : QString();
}

Result DropletRunTest::run(const QStringList& arguments, const QString& profile)
{
    QProcess process;
    if (!profile.isEmpty()) {
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("XDG_STATE_HOME"), profile);
        environment.insert(QStringLiteral("XDG_CONFIG_HOME"), profile + QStringLiteral("/config"));
        process.setProcessEnvironment(environment);
    }
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(QStringLiteral(PICTURA_TEST_EXECUTABLE), arguments);
    Result result;
    if (!process.waitForFinished(60000)) {
        process.kill();
        process.waitForFinished();
        result.output = QStringLiteral("timed out: ");
    } else if (process.exitStatus() == QProcess::NormalExit) {
        result.status = process.exitCode();
    }
    result.output += QString::fromUtf8(process.readAll());
    return result;
}

const QJsonArray kRotate{commandStep(QStringLiteral("image.rotate90cw"))};

void DropletRunTest::headlessRunWritesTheDestination()
{
    const QString input = writePng(QStringLiteral("ünï a.png"));
    const QByteArray before = fileBytes(input);
    const Result result = run({QStringLiteral("--headless"), QStringLiteral("--droplet"),
                               writeDroplet(kRotate), input});
    QVERIFY2(result.status == 0, qPrintable(result.output));
    QCOMPARE(QImageReader(path(QStringLiteral("out/ünï a.png"))).size(), QSize(4, 8));
    QCOMPARE(fileBytes(input), before);
}

void DropletRunTest::embeddedActionIgnoresTheUserLibrary()
{
    // The user's Set/Main turns the image by 180°, which would keep it 8x4.
    const QString input = writePng(QStringLiteral("a.png"));
    const Result result = run({QStringLiteral("--headless"), QStringLiteral("--droplet"),
                               writeDroplet(kRotate), input});
    QVERIFY2(result.status == 0, qPrintable(result.output));
    QCOMPARE(QImageReader(path(QStringLiteral("out/a.png"))).size(), QSize(4, 8));
}

void DropletRunTest::unusableInputsAreLogged()
{
    const QString good = writePng(QStringLiteral("good.png"));
    QVERIFY(QDir(dir_->path()).mkdir(QStringLiteral("empty")));
    const QString log = path(QStringLiteral("errors.txt"));
    const QString droplet =
        writeDroplet(kRotate, {{QStringLiteral("errors"), QStringLiteral("log")},
                               {QStringLiteral("errorLog"), log}});
    const Result result =
        run({QStringLiteral("--headless"), QStringLiteral("--droplet"), droplet,
             path(QStringLiteral("missing.png")), path(QStringLiteral("empty")), good});
    QVERIFY2(result.status == 1, qPrintable(result.output));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("out/good.png"))));
    const QStringList lines =
        QString::fromUtf8(fileBytes(log)).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(lines.size(), 2);
    QVERIFY(lines.at(0).startsWith(path(QStringLiteral("missing.png"))));
    QVERIFY(lines.at(1).startsWith(path(QStringLiteral("empty"))));
}

void DropletRunTest::failedInputSetsTheStatus()
{
    const QString broken = path(QStringLiteral("broken.png"));
    QVERIFY(writeFile(broken, "not an image"));
    const QString next = writePng(QStringLiteral("next.png"));
    const Result result = run({QStringLiteral("--headless"), QStringLiteral("--droplet"),
                               writeDroplet(kRotate), broken, next});
    QVERIFY2(result.status == 1, qPrintable(result.output));
    QVERIFY(result.output.contains(QStringLiteral("broken.png")));
    // Stop For Errors: the later input is not processed.
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("out/next.png"))));
}

void DropletRunTest::unusableDropletSetsTheStatus()
{
    const QString input = writePng(QStringLiteral("a.png"));
    const QString malformed = path(QStringLiteral("bad.opd"));
    QVERIFY(writeFile(malformed, "{}"));
    Result result =
        run({QStringLiteral("--headless"), QStringLiteral("--droplet"), malformed, input});
    QVERIFY2(result.status == 2, qPrintable(result.output));
    QVERIFY(result.output.contains(QStringLiteral("not a Kooka Pictura droplet")));

    result = run({QStringLiteral("--headless"), QStringLiteral("--droplet"),
                  writeDroplet(kRotate)});
    QVERIFY2(result.status == 2, qPrintable(result.output));
    QVERIFY(result.output.contains(QStringLiteral("No files were given")));
}

void DropletRunTest::runLeavesTheProfileUntouched()
{
    const QString profile = qEnvironmentVariable("XDG_STATE_HOME");
    const auto before = tree(profile);
    QVERIFY(!fileBytes(palette_).isEmpty());
    QVERIFY(!fileBytes(pictura::sessionFilePath()).isEmpty());
    const QString input = writePng(QStringLiteral("a.png"));
    const QString droplet = writeDroplet(kRotate);
    for (const bool headless : {true, false}) {
        QStringList arguments{QStringLiteral("--droplet"), droplet, input};
        if (headless) {
            arguments.prepend(QStringLiteral("--headless"));
        }
        const Result result = run(arguments);
        QVERIFY2(result.status == 0, qPrintable(result.output));
        const auto after = tree(profile);
        QCOMPARE(after.keys(), before.keys());
        for (auto it = before.begin(); it != before.end(); ++it) {
            QVERIFY2(after.value(it.key()) == it.value(), qPrintable(it.key()));
        }
    }
}

void DropletRunTest::unmigratedProfileIsLeftAlone()
{
    // Preferences still in the session store, as before their own file existed,
    // and no workspace store yet.
    const QString profile = path(QStringLiteral("profile"));
    QVERIFY(QDir().mkpath(profile + QStringLiteral("/kooka-pictura")));
    QVERIFY(writeFile(profile + QStringLiteral("/kooka-pictura/state.json"),
                      R"({"schemaVersion":13,"uiLanguage":"en","recent":[]})"));
    const auto before = tree(profile);
    const Result result = run({QStringLiteral("--headless"), QStringLiteral("--droplet"),
                               writeDroplet(kRotate), writePng(QStringLiteral("a.png"))},
                              profile);
    QVERIFY2(result.status == 0, qPrintable(result.output));
    const auto after = tree(profile);
    QCOMPARE(after.keys(), before.keys());
    QCOMPARE(after, before);
}

void DropletRunTest::historyLogRecordsTheRun()
{
    const QString profile = path(QStringLiteral("profile"));
    const QString log = path(QStringLiteral("history.txt"));
    QVERIFY(QDir().mkpath(profile + QStringLiteral("/kooka-pictura")));
    QVERIFY(writeFile(profile + QStringLiteral("/kooka-pictura/state.json"),
                      QJsonDocument(QJsonObject{
                          {QStringLiteral("schemaVersion"), 13},
                          {QStringLiteral("historyLogEnabled"), true},
                          {QStringLiteral("historyLogDestination"), 1},
                          {QStringLiteral("historyLogPath"), log},
                      }).toJson()));
    const Result result = run({QStringLiteral("--headless"), QStringLiteral("--droplet"),
                               writeDroplet(kRotate), writePng(QStringLiteral("a.png"))},
                              profile);
    QVERIFY2(result.status == 0, qPrintable(result.output));
    QVERIFY2(fileBytes(log).contains("Quit"), fileBytes(log).constData());
}

void DropletRunTest::saveStepSavesTheInput()
{
    // The recorded Save names the file that was open while recording.
    const QString recorded = writePng(QStringLiteral("recorded.png"));
    const QByteArray original = fileBytes(recorded);
    const QString droplet = writeDroplet(
        {commandStep(QStringLiteral("image.rotate90cw")),
         commandStep(QStringLiteral("file.save"), {{QStringLiteral("in"), recorded}})},
        {{QStringLiteral("destination"), QStringLiteral("none")}});
    const QString a = writePng(QStringLiteral("a.png"));
    const QString b = writePng(QStringLiteral("b.png"));
    const Result result =
        run({QStringLiteral("--headless"), QStringLiteral("--droplet"), droplet, a, b});
    QVERIFY2(result.status == 0, qPrintable(result.output));
    QCOMPARE(fileBytes(recorded), original);
    QCOMPARE(QImageReader(a).size(), QSize(4, 8));
    QCOMPARE(QImageReader(b).size(), QSize(4, 8));
}

void DropletRunTest::saveAsStepKeepsTheInputName()
{
    QVERIFY(QDir(dir_->path()).mkdir(QStringLiteral("recorded")));
    const QString recorded = writePng(QStringLiteral("recorded/first.png"));
    const QByteArray original = fileBytes(recorded);
    const QString droplet = writeDroplet(
        {commandStep(QStringLiteral("image.rotate90cw")),
         commandStep(QStringLiteral("file.saveAs"), {{QStringLiteral("as"), QStringLiteral("PNG")},
                                                     {QStringLiteral("in"), recorded}})},
        {{QStringLiteral("destination"), QStringLiteral("none")}});
    const QString a = writePng(QStringLiteral("a.png"));
    const QString b = writePng(QStringLiteral("b.png"));
    const QByteArray input = fileBytes(a);
    const Result result =
        run({QStringLiteral("--headless"), QStringLiteral("--droplet"), droplet, a, b});
    QVERIFY2(result.status == 0, qPrintable(result.output));
    QCOMPARE(fileBytes(recorded), original);
    QCOMPARE(fileBytes(a), input);
    QCOMPARE(QImageReader(path(QStringLiteral("recorded/a.png"))).size(), QSize(4, 8));
    QCOMPARE(QImageReader(path(QStringLiteral("recorded/b.png"))).size(), QSize(4, 8));
}

void DropletRunTest::dialogStopsBeforeALaterSave()
{
    // This command reports success once its dialog closes, even when cancelled.
    const QString input = writePng(QStringLiteral("a.png"));
    const QByteArray original = fileBytes(input);
    const QString droplet = writeDroplet(
        {commandStep(QStringLiteral("image.rotate90cw")),
         commandStep(QStringLiteral("file.automate.merge.to.hdr.pro")),
         commandStep(QStringLiteral("file.save"), {{QStringLiteral("in"), input}})},
        {{QStringLiteral("destination"), QStringLiteral("none")}});
    const Result result =
        run({QStringLiteral("--headless"), QStringLiteral("--droplet"), droplet, input});
    QVERIFY2(result.status == 1, qPrintable(result.output));
    QVERIFY2(result.output.contains(QStringLiteral("opened the dialog")), qPrintable(result.output));
    QCOMPARE(fileBytes(input), original);
}

void DropletRunTest::dialogFailsAHeadlessInput()
{
    const QString input = writePng(QStringLiteral("a.png"));
    // A Save As PDF step without a path, as in the default "Save as Photoshop
    // PDF" action, asks where to save.
    const QString droplet = writeDroplet({commandStep(
        QStringLiteral("file.saveAs"),
        QJsonObject{{QStringLiteral("as"), QStringLiteral("Photoshop PDF")}})});
    const Result result =
        run({QStringLiteral("--headless"), QStringLiteral("--droplet"), droplet, input});
    QVERIFY2(result.status == 1, qPrintable(result.output));
    QVERIFY2(result.output.contains(QStringLiteral("The action opened the dialog “Save")), qPrintable(result.output));
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("out/a.png"))));
}

void DropletRunTest::progressAndHeadlessOutputsMatch()
{
    const QString input = writePng(QStringLiteral("a.png"));
    const QString droplet = writeDroplet(kRotate);
    const QString output = path(QStringLiteral("out/a.png"));
    Result result = run({QStringLiteral("--headless"), QStringLiteral("--droplet"), droplet, input});
    QVERIFY2(result.status == 0, qPrintable(result.output));
    const QByteArray headless = fileBytes(output);
    QVERIFY(!headless.isEmpty());
    QVERIFY(QFile::remove(output));
    result = run({QStringLiteral("--droplet"), droplet, input});
    QVERIFY2(result.status == 0, qPrintable(result.output));
    QCOMPARE(fileBytes(output), headless);
}

PICTURA_QT_TEST_MAIN(DropletRunTest)
#include "tst_droplet_run.moc"
