#include <QtTest/QtTest>

#include <QtCore/QCryptographicHash>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QProcess>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QStandardPaths>
#include <QtCore/QTemporaryDir>
#include <QtGui/QCursor>
#include <QtGui/QPalette>
#include <QtGui/QPixmap>
#include <QtWidgets/QApplication>

#include <cstdio>

#include "icons.h"
#include "qt_test_support.h"
#include "visual_assets.h"

// Qt 6.11 moc must see the test declaration before the raw fixture strings.
class VisualAssetCacheTest : public QObject
{
    Q_OBJECT

private slots:
    void stagedRootFromOtherDirectory();
    void reloadsLooseArtwork();
    void missingArtworkKeepsOtherBindings();
    void malformedArtworkIsNullAfterRestart();
    void warmLaunchReusesRender();
    void oneSvgChangeInvalidatesOnlyItsVariants();
    void bindingChangeKeepsOtherVariants();
    void renderVariantsHaveDistinctKeys();
    void fixedPaintModeSeparatesEqualTints();
    void recoversFromUnusableCache();
    void cachePublicationIsAtomic();
};

namespace {

using namespace pictura;

const QByteArray iconSvg = R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"
 data-pictura-preserve-paint="true"><rect width="8" height="8" x="2" y="2" fill="#ff0000"/>
 <rect width="8" height="8" x="12" y="12" fill="currentColor"/></svg>)svg";
const QByteArray cursorSvg = R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">
 <rect x="3" y="4" width="7" height="9" fill="#000"/></svg>)svg";
const QByteArray iconMap = R"json({"bindings":{"test.first":{"asset":"icons/a.svg"},
 "test.second":{"asset":"icons/b.svg"},"ui.checkbox-check":{"asset":"ui/check.svg"}}})json";
const QByteArray cursorMap = R"json({"bindings":{"test.cursor":{"glyph":"target.svg"}}})json";

struct Probe
{
    QJsonObject data;
    QByteArray log;

    QByteArray image(const char* variant) const
    {
        return data.value(QLatin1String(variant)).toString().toLatin1();
    }
    QString cacheRoot() const { return data.value(QStringLiteral("cache")).toString(); }
    int renders() const { return log.count("cache render"); }
    int hits() const { return log.count("cache hit"); }
};

class Fixture
{
public:
    bool prepare()
    {
        return dir.isValid() && other.isValid()
            && put(QStringLiteral("icons/app-map.json"), iconMap)
            && put(QStringLiteral("cursors/map.json"), cursorMap)
            && put(QStringLiteral("icons/a.svg"), iconSvg)
            && put(QStringLiteral("icons/b.svg"), QByteArray(iconSvg).replace("#ff0000", "#00ff00"))
            && put(QStringLiteral("ui/check.svg"), iconSvg)
            && put(QStringLiteral("cursors/glyphs/target.svg"), cursorSvg);
    }

    bool put(const QString& name, const QByteArray& bytes) const
    {
        const QString path = dir.filePath(name);
        QFile file(path);
        return QDir().mkpath(QFileInfo(path).absolutePath())
            && file.open(QIODevice::WriteOnly | QIODevice::Truncate)
            && file.write(bytes) == bytes.size();
    }

    QString name() const { return QFileInfo(dir.path()).fileName(); }

    Probe run(const QString& action, const QString& root = QString())
    {
        QProcess child;
        start(child, action, root);
        if (!child.waitForFinished(10000) || child.exitCode() != 0) {
            qWarning().noquote() << child.errorString() << child.readAllStandardError();
            return {};
        }
        Probe result{QJsonDocument::fromJson(child.readAllStandardOutput()).object(),
                     child.readAllStandardError()};
        if (!result.cacheRoot().isEmpty()) {
            cache = result.cacheRoot();
        }
        return result;
    }

    void start(QProcess& child, const QString& action, const QString& root = QString()) const
    {
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("QT_LOGGING_RULES"), QStringLiteral("pictura.artwork.cache.debug=true"));
        environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        if (root.isEmpty()) {
            environment.insert(QStringLiteral("PICTURA_ARTWORK_ROOT"), dir.path());
        } else if (root == QStringLiteral("executable")) {
            environment.remove(QStringLiteral("PICTURA_ARTWORK_ROOT"));
        } else {
            environment.insert(QStringLiteral("PICTURA_ARTWORK_ROOT"), root);
        }
        child.setWorkingDirectory(other.path());
        child.setProcessEnvironment(environment);
        child.start(qEnvironmentVariable("PICTURA_ARTWORK_TEST_EXECUTABLE",
                                         QCoreApplication::applicationFilePath()),
                    {QStringLiteral("--suite"), QStringLiteral("tst_visual_asset_cache"),
                     QStringLiteral("--artwork-probe"), action, name(), dir.path()});
    }

    ~Fixture()
    {
        if (!cache.isEmpty()) {
            QDir(cache).removeRecursively();
        }
    }

    QTemporaryDir dir{QDir::temp().filePath(QStringLiteral("pictura-artwork-XXXXXX"))};
    QTemporaryDir other;
    QString cache;
};

QString pixelDigest(const QPixmap& pixmap)
{
    if (pixmap.isNull()) {
        return {};
    }
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    return QString::fromLatin1(QCryptographicHash::hash(
        QByteArrayView(reinterpret_cast<const char*>(image.constBits()), image.sizeInBytes()),
        QCryptographicHash::Sha256).toHex());
}

bool waitForWriter(QProcess& writer)
{
    while (!writer.canReadLine()) {
        if (!writer.waitForReadyRead(5000)) {
            return false;
        }
    }
    return writer.readLine().trimmed() == "ready";
}

int probe(const QString& action, const QString& name, const QString& root)
{
    QCoreApplication::setApplicationName(name);
    QStandardPaths::setTestModeEnabled(true);
    visual_assets::load();

    QJsonObject result;
    result.insert(QStringLiteral("cache"), QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
    const auto first = QStringLiteral("test.first");
    const auto second = QStringLiteral("test.second");
    const auto cursorId = QStringLiteral("test.cursor");
    if (action == QStringLiteral("staged")) {
        result.insert(QStringLiteral("first"), pixelDigest(icon(QStringLiteral("tool.move")).pixmap(16, 16)));
        result.insert(QStringLiteral("cursor"), pixelDigest(cursor(QStringLiteral("cursor.workspace")).pixmap()));
        result.insert(QStringLiteral("chrome"), visual_assets::quotedStylesheetPath(
            QStringLiteral("ui.checkbox-check")));
    } else if (action == QStringLiteral("write") || action == QStringLiteral("read")
               || action == QStringLiteral("read-warm")) {
        const auto source = visual_assets::svgSource(QDir(root).filePath(QStringLiteral("icons/a.svg")));
        const QByteArray variant = QByteArrayLiteral("atomic-publication");
        const QString path = visual_assets::rasterCachePath(source, variant);
        QImage expected(16, 16, QImage::Format_ARGB32_Premultiplied);
        expected.fill(Qt::green);
        if (action == QStringLiteral("write")) {
            return visual_assets::publishImage(path, expected, [] {
                std::puts("ready");
                std::fflush(stdout);
                (void)std::getchar();
            }) ? 0 : 1;
        }
        const QImage observed = action == QStringLiteral("read-warm")
            ? visual_assets::cachedImage(source, expected.size(), variant, [] { return QImage(); })
            : QImage(path);
        result.insert(QStringLiteral("complete"),
                      observed.convertToFormat(expected.format()) == expected);
        result.insert(QStringLiteral("exists"), QFileInfo::exists(path));
    } else if (action == QStringLiteral("tints")) {
        QApplication::setPalette(QPalette());
        const QColor tint = QApplication::palette().color(QPalette::Disabled, QPalette::ButtonText);
        result.insert(QStringLiteral("implicit"), pixelDigest(icon(first).pixmap(16, 16, QIcon::Disabled)));
        result.insert(QStringLiteral("explicit"), pixelDigest(icon(first, tint).pixmap(16, 16, QIcon::Disabled)));
    } else if (action == QStringLiteral("variants")) {
        result.insert(QStringLiteral("size"), pixelDigest(icon(first).pixmap(18, 18)));
        result.insert(QStringLiteral("dpr"), pixelDigest(icon(first).pixmap(QSize(16, 16), 2.0)));
        result.insert(QStringLiteral("tint"), pixelDigest(icon(first, Qt::cyan).pixmap(16, 16)));
        result.insert(QStringLiteral("angle"), pixelDigest(cursor(cursorId, 5, 6, 90).pixmap()));
        const QCursor other = cursor(cursorId, 4, 6, 90);
        result.insert(QStringLiteral("hotspot"), other.hotSpot().x());
        result.insert(QStringLiteral("other"), pixelDigest(other.pixmap()));
    } else {
        const QIcon firstIcon = icon(first);
        result.insert(QStringLiteral("firstNull"), firstIcon.isNull());
        result.insert(QStringLiteral("firstExplicitNull"), icon(first, Qt::cyan).isNull());
        result.insert(QStringLiteral("first"), pixelDigest(firstIcon.pixmap(16, 16)));
        result.insert(QStringLiteral("second"), pixelDigest(icon(second).pixmap(16, 16)));
        result.insert(QStringLiteral("cursor"), pixelDigest(cursor(cursorId, 5, 6).pixmap()));
    }
    const QByteArray output = QJsonDocument(result).toJson(QJsonDocument::Compact);
    std::puts(output.constData());
    return 0;
}

} // namespace

void VisualAssetCacheTest::stagedRootFromOtherDirectory()
{
    Fixture f;
    QVERIFY(f.prepare());
    // The test executable has its own adjacent staged data, using the same
    // resolution rule as an app built outside the source tree.
    const auto result = f.run(QStringLiteral("staged"), QStringLiteral("executable"));
    QVERIFY(!result.image("first").isEmpty());
    QVERIFY(!result.image("cursor").isEmpty());
    QVERIFY(result.image("chrome").contains("checkbox-check.svg"));
}

void VisualAssetCacheTest::reloadsLooseArtwork()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto before = f.run(QStringLiteral("normal"));
    QVERIFY(!before.image("first").isEmpty());
    QVERIFY(f.put(QStringLiteral("icons/a.svg"), QByteArray(iconSvg).replace("#ff0000", "#0000ff")));
    const auto after = f.run(QStringLiteral("normal"));
    QVERIFY(!after.image("first").isEmpty());
    QVERIFY(after.image("first") != before.image("first"));
}

void VisualAssetCacheTest::missingArtworkKeepsOtherBindings()
{
    Fixture f;
    QVERIFY(f.prepare());
    QVERIFY(QFile::remove(f.dir.filePath(QStringLiteral("icons/a.svg"))));
    const auto remaining = f.run(QStringLiteral("normal"));
    QVERIFY(remaining.image("first").isEmpty());
    QVERIFY(!remaining.image("second").isEmpty());
    QVERIFY(!remaining.image("cursor").isEmpty());
}

void VisualAssetCacheTest::malformedArtworkIsNullAfterRestart()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto original = f.run(QStringLiteral("normal"));
    QCOMPARE(original.data.value(QStringLiteral("firstNull")), QJsonValue(false));
    QCOMPARE(original.data.value(QStringLiteral("firstExplicitNull")), QJsonValue(false));
    QVERIFY(!original.image("first").isEmpty());
    QVERIFY(f.put(QStringLiteral("icons/a.svg"), QByteArrayLiteral("<svg")));
    const auto replacement = f.run(QStringLiteral("normal"));
    QCOMPARE(replacement.data.value(QStringLiteral("firstNull")), QJsonValue(true));
    QCOMPARE(replacement.data.value(QStringLiteral("firstExplicitNull")), QJsonValue(true));
    QVERIFY(replacement.image("first").isEmpty());
    QCOMPARE(replacement.image("second"), original.image("second"));
    QCOMPARE(replacement.image("cursor"), original.image("cursor"));
}

void VisualAssetCacheTest::warmLaunchReusesRender()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto cold = f.run(QStringLiteral("normal"));
    const auto warm = f.run(QStringLiteral("normal"));
    QCOMPARE(cold.renders(), 3);
    QCOMPARE(warm.renders(), 0);
    QCOMPARE(warm.hits(), 3);
    QCOMPARE(warm.image("first"), cold.image("first"));
    QCOMPARE(warm.image("cursor"), cold.image("cursor"));
}

void VisualAssetCacheTest::oneSvgChangeInvalidatesOnlyItsVariants()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto before = f.run(QStringLiteral("normal"));
    const QString name = QStringLiteral("icons/a.svg");
    QFile file(f.dir.filePath(name));
    const QDateTime original = QFileInfo(file).lastModified();
    QVERIFY(f.put(name, QByteArray(iconSvg).replace("#ff0000", "#0000ff")));
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.setFileTime(original, QFileDevice::FileModificationTime));
    file.close();
    const auto edited = f.run(QStringLiteral("normal"));
    QCOMPARE(edited.renders(), 1);
    QCOMPARE(edited.hits(), 2);
    QVERIFY(edited.image("first") != before.image("first"));
    QCOMPARE(edited.image("second"), before.image("second"));
    QCOMPARE(edited.image("cursor"), before.image("cursor"));
}

void VisualAssetCacheTest::bindingChangeKeepsOtherVariants()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto before = f.run(QStringLiteral("normal"));
    QVERIFY(f.put(QStringLiteral("icons/app-map.json"), QByteArray(iconMap).replace("icons/a.svg", "icons/b.svg")));
    QVERIFY(f.put(QStringLiteral("cursors/map.json"),
                  QByteArray(cursorMap).replace("target.svg\"","target.svg\",\"offset\":[2,1]")));
    const auto after = f.run(QStringLiteral("normal"));
    QCOMPARE(after.image("first"), before.image("second"));
    QCOMPARE(after.image("second"), before.image("second"));
    QVERIFY(after.image("cursor") != before.image("cursor"));
    QCOMPARE(after.renders(), 1);
    QCOMPARE(after.hits(), 1);
}

void VisualAssetCacheTest::renderVariantsHaveDistinctKeys()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto cold = f.run(QStringLiteral("variants"));
    const auto warm = f.run(QStringLiteral("variants"));
    QCOMPARE(cold.renders(), 5);
    QCOMPARE(warm.hits(), 5);
    QCOMPARE(warm.data.value(QStringLiteral("hotspot")), cold.data.value(QStringLiteral("hotspot")));
    for (const char* id : {"size", "dpr", "tint", "angle", "other"}) {
        QVERIFY(!cold.image(id).isEmpty());
        QCOMPARE(warm.image(id), cold.image(id));
    }
}

void VisualAssetCacheTest::fixedPaintModeSeparatesEqualTints()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto cold = f.run(QStringLiteral("tints"));
    const auto warm = f.run(QStringLiteral("tints"));
    QVERIFY(!cold.image("implicit").isEmpty());
    QVERIFY(cold.image("implicit") != cold.image("explicit"));
    QCOMPARE(warm.image("implicit"), cold.image("implicit"));
    QCOMPARE(warm.image("explicit"), cold.image("explicit"));
    QCOMPARE(warm.hits(), 2);
}

void VisualAssetCacheTest::recoversFromUnusableCache()
{
    Fixture f;
    QVERIFY(f.prepare());
    const auto before = f.run(QStringLiteral("normal"));
    QVERIFY(!before.cacheRoot().isEmpty());
    QDir cache(QDir(before.cacheRoot()).filePath(QStringLiteral("visual-artwork-v1")));
    const auto files = cache.entryList({QStringLiteral("*.png")}, QDir::Files);
    QCOMPARE(files.size(), 3);
    QFile invalid(cache.filePath(files.first()));
    QVERIFY(invalid.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(invalid.write("partial") > 0);
    invalid.close();
    const auto after = f.run(QStringLiteral("normal"));
    QCOMPARE(after.renders(), 1);
    QCOMPARE(after.hits(), 2);
    QCOMPARE(after.image("first"), before.image("first"));
    QCOMPARE(after.image("second"), before.image("second"));
    QCOMPARE(after.image("cursor"), before.image("cursor"));

    QDir cacheRoot(before.cacheRoot());
    const QString version = QStringLiteral("visual-artwork-v1");
    QVERIFY(cacheRoot.rename(version, QStringLiteral("visual-artwork-v0")));
    const auto obsolete = f.run(QStringLiteral("normal"));
    QCOMPARE(obsolete.renders(), 3);
    QCOMPARE(obsolete.hits(), 0);
    QCOMPARE(obsolete.data, before.data);

    QVERIFY(cache.removeRecursively());
    QFile unavailable(cacheRoot.filePath(version));
    QVERIFY(unavailable.open(QIODevice::WriteOnly));
    unavailable.close();
    const auto recovered = f.run(QStringLiteral("normal"));
    QCOMPARE(recovered.renders(), 3);
    QCOMPARE(recovered.hits(), 0);
    QCOMPARE(recovered.data, before.data);
}

void VisualAssetCacheTest::cachePublicationIsAtomic()
{
    Fixture f;
    QVERIFY(f.prepare());
    QProcess first;
    QProcess second;
    f.start(first, QStringLiteral("write"));
    f.start(second, QStringLiteral("write"));
    QVERIFY(waitForWriter(first));
    QVERIFY(waitForWriter(second));
    const auto unpublished = f.run(QStringLiteral("read"));
    QVERIFY(!unpublished.cacheRoot().isEmpty());
    QCOMPARE(unpublished.data.value(QStringLiteral("exists")), QJsonValue(false));
    first.kill();
    QVERIFY(first.waitForFinished(5000));
    QCOMPARE(second.write("\n"), 1);
    QVERIFY(second.waitForFinished(5000));
    QCOMPARE(second.exitCode(), 0);
    const auto warm = f.run(QStringLiteral("read-warm"));
    QCOMPARE(warm.data.value(QStringLiteral("complete")), QJsonValue(true));
    QCOMPARE(warm.hits(), 1);
    QCOMPARE(warm.renders(), 0);
}

PICTURA_QT_TEST_NAMESPACE(VisualAssetCacheTest)
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() == 5 && args[1] == QStringLiteral("--artwork-probe")) {
        return probe(args[2], args[3], args[4]);
    }
    VisualAssetCacheTest test;
    return QTest::qExec(&test, argc, argv);
}
PICTURA_QT_TEST_REGISTER(VisualAssetCacheTest)
}

#include "tst_visual_asset_cache.moc"
