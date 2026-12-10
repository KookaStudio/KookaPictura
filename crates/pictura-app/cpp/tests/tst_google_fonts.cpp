// Type > Browse Google Fonts… (#1442): the catalogue, the dialog's search,
// filters and previews, install and its cache, restart restore, provenance,
// the PSD round trip, and the missing-font route. Offline: the fixture
// catalogue's source is a file:// tree of the bundled fonts renamed to made-up
// families, so no system font stands in and no request leaves the machine.

#include <QtTest/QtTest>

#include "api/document_api.h"
#include "api/type_api.h"
#include "command_ids.h"
#include "commands.h"
#include "google_fonts_catalogue.h"
#include "google_fonts_dialog.h"
#include "google_fonts_store.h"
#include "selftest_paint_fixture.h"
#include "type_fonts.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QTemporaryDir>
#include <QtCore/QtEndian>
#include <QtGui/QFontDatabase>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>

#include <map>
#include <memory>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;
using pictura::GoogleFontsStore;

const QString kCommit = QStringLiteral("0123456789abcdef0123456789abcdef01234567");
const QString kNextCommit = QStringLiteral("fedcba9876543210fedcba9876543210fedcba98");
const QString kBook = QStringLiteral("Pictura Fixture Book");
const QString kBroken = QStringLiteral("Pictura Fixture Broken");
const QString kLate = QStringLiteral("Pictura Fixture Late");
const QString kRestore = QStringLiteral("Pictura Fixture Restore");
const QString kSans = QStringLiteral("Pictura Fixture Sans");
const QString kSerif = QStringLiteral("Pictura Fixture Serif");
const QString kTampered = QStringLiteral("Pictura Fixture Tampered");
const QString kVariable = QStringLiteral("Pictura Fixture Variable");
const QString kVariableFile = QStringLiteral("PicturaFixtureVariable[wght].ttf");
const QByteArray kLicense = "Fixture licence text: SIL Open Font License 1.1.\n";

QString spaceless(QString name)
{
    return name.remove(QLatin1Char(' '));
}

QString dirOf(const QString& family)
{
    return QStringLiteral("ofl/") + spaceless(family).toLower();
}

QByteArray resource(const QString& name)
{
    QFile file(QStringLiteral(":/fonts/") + name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void put16(QByteArray& out, quint16 v)
{
    v = qToBigEndian(v);
    out.append(reinterpret_cast<const char*>(&v), 2);
}

void put32(QByteArray& out, quint32 v)
{
    v = qToBigEndian(v);
    out.append(reinterpret_cast<const char*>(&v), 4);
}

// `font` with its `name` table replaced: family, subfamily, full and
// PostScript names, so Qt and the engine know it only by the made-up family.
QByteArray renamed(const QByteArray& font, const QString& family, const QString& style)
{
    const QString postscript = spaceless(family) + QLatin1Char('-') + spaceless(style);
    const QList<std::pair<quint16, QString>> names = {
        {1, family}, {2, style}, {4, family + QLatin1Char(' ') + style}, {6, postscript}};
    QByteArray name;
    QByteArray strings;
    put16(name, 0);
    put16(name, quint16(names.size()));
    put16(name, quint16(6 + 12 * names.size()));
    for (const auto& [id, text] : names) {
        QByteArray utf16;
        for (const QChar c : text) {
            put16(utf16, c.unicode());
        }
        for (const quint16 v : {quint16(3), quint16(1), quint16(0x409), id,
                                quint16(utf16.size()), quint16(strings.size())}) {
            put16(name, v);
        }
        strings.append(utf16);
    }
    name.append(strings);

    std::map<QByteArray, QByteArray> tables;
    const quint16 count = qFromBigEndian<quint16>(font.constData() + 4);
    for (int i = 0; i < count; ++i) {
        const char* record = font.constData() + 12 + 16 * i;
        const QByteArray tag(record, 4);
        const quint32 offset = qFromBigEndian<quint32>(record + 8);
        const quint32 length = qFromBigEndian<quint32>(record + 12);
        if (tag != "name" && tag != "STAT") {
            tables[tag] = font.mid(offset, length);
        }
    }
    tables["name"] = name;
    QByteArray out;
    put32(out, qFromBigEndian<quint32>(font.constData()));
    put16(out, quint16(tables.size()));
    put16(out, 128);
    put16(out, 3);
    put16(out, quint16(tables.size() * 16 - 128));
    quint32 offset = 12 + 16 * quint32(tables.size());
    for (const auto& [tag, data] : tables) {
        out.append(tag);
        put32(out, 0);
        put32(out, offset);
        put32(out, quint32(data.size()));
        offset += quint32((data.size() + 3) & ~qsizetype(3));
    }
    for (const auto& [tag, data] : tables) {
        out.append(data);
        out.append(QByteArray((4 - data.size() % 4) % 4, '\0'));
    }
    return out;
}

struct FixtureFile {
    QString file;
    bool italic;
    int weight;
    QString style;
    QByteArray bytes;
};

struct FixtureFamily {
    QString name;
    QString category;
    QStringList subsets;
    QString designer;
    QList<FixtureFile> files;
    bool variable = false;
};

QList<FixtureFamily> fixtureFamilies()
{
    const auto file = [](const QString& family, const QString& style, bool italic, int weight,
                         const QString& source) {
        return FixtureFile{spaceless(family) + QLatin1Char('-') + spaceless(style)
                               + QStringLiteral(".ttf"),
                           italic, weight, style, renamed(resource(source), family, style)};
    };
    const QStringList latin = {QStringLiteral("latin")};
    const QStringList cyrillic = {QStringLiteral("latin"), QStringLiteral("cyrillic")};
    FixtureFamily variable{kVariable, QStringLiteral("SERIF"), cyrillic, QStringLiteral("Ben Fixture"),
                           {}, true};
    variable.files.append({kVariableFile, false, 400, QStringLiteral("Regular"),
                           renamed(resource(QStringLiteral("NotoSans-Medium.ttf")), kVariable,
                                   QStringLiteral("Regular"))});
    FixtureFamily broken{kBroken, QStringLiteral("DISPLAY"), latin, QStringLiteral("Dee Fixture"), {}};
    broken.files.append({QStringLiteral("PicturaFixtureBroken-Regular.ttf"), false, 400,
                         QStringLiteral("Regular"), QByteArray("not a font file")});
    return {
        // The designer holds another family's name, as "Sen" sits inside
        // "Andreas Rasmussen" in the real catalogue.
        {kBook, QStringLiteral("SERIF"), cyrillic, QStringLiteral("Pictura Fixture Sans Foundry"),
         {file(kBook, QStringLiteral("Regular"), false, 400, QStringLiteral("NotoSans-SemiBold.ttf"))}},
        broken,
        {kLate, QStringLiteral("DISPLAY"), latin, QStringLiteral("Dee Fixture"),
         {file(kLate, QStringLiteral("Regular"), false, 400, QStringLiteral("NotoSans-Bold.ttf"))}},
        {kRestore, QStringLiteral("SANS_SERIF"), latin, QStringLiteral("Cy Fixture"),
         {file(kRestore, QStringLiteral("Regular"), false, 400,
               QStringLiteral("NotoSans-SemiBoldItalic.ttf"))}},
        {kSans, QStringLiteral("SANS_SERIF"), cyrillic, QStringLiteral("Ben Fixture"),
         {file(kSans, QStringLiteral("Regular"), false, 400, QStringLiteral("NotoSans-Regular.ttf")),
          file(kSans, QStringLiteral("Bold Italic"), true, 700,
               QStringLiteral("NotoSans-BoldItalic.ttf"))}},
        {kSerif, QStringLiteral("SERIF"), latin, QStringLiteral("Ada Fixture"),
         {file(kSerif, QStringLiteral("Regular"), false, 400, QStringLiteral("Cinzel-Black.ttf"))}},
        {kTampered, QStringLiteral("SANS_SERIF"), latin, QStringLiteral("Cy Fixture"),
         {file(kTampered, QStringLiteral("Regular"), false, 400,
               QStringLiteral("NotoSans-MediumItalic.ttf"))}},
        variable,
    };
}

QImage seed()
{
    QImage image(360, 240, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

QString addType(Fixture& f, const QString& text, const QString& font, double y)
{
    pictura::TypeSetting setting{};
    setting.x = 20.0;
    setting.y = y;
    setting.xx = 1.0;
    setting.yy = 1.0;
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 40.0;
    character.font_style = QStringLiteral("Regular");
    const QString path = pictura::type_api::commitLayer(
        *f.view, {text, font, setting, character, pictura::type_api::defaultParagraphSetting()});
    f.frame.selectLayerPath(path);
    f.frame.refresh();
    return path;
}

// The composite's red channel over one band of rows, as a fingerprint of the
// ink set there.
QList<int> band(const Fixture& f, int top, int bottom)
{
    QList<int> out;
    for (int y = top; y < bottom; ++y) {
        for (int x = 0; x < 360; ++x) {
            out.append(int((f.view->composite_argb(x, y) >> 16) & 0xff));
        }
    }
    return out;
}

QList<QMessageBox*> alerts(QWidget& window)
{
    return window.findChildren<QMessageBox*>(QStringLiteral("missingFontsAlert"));
}

} // namespace

class GoogleFontsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void bundledCatalogueLoads();
    void variantsFollowFilesAndAxis();
    void menuOpensDialog();
    void dialogListsAndSearches();
    void filtersCombine();
    void visibleRowsPreview();
    void installRegistersFace();
    void cachedFileNotFetchedAgain();
    void installedFaceRenders();
    void corruptDownloadInstallsNothing();
    void headlessRefusesRemote();
    void manifestRecordsProvenance();
    void restoreAddsInstalledFamilies();
    void restoreSkipsChangedFile();
    void psdRoundTripKeepsFont();
    void installClearsMissingFont();
    void installRecordsOnlyItsOwnDownload();
    void unreadableManifestIsKept();
    void findSelectsExactFamily();
    void missingFontOffersGoogleFonts();
    void unknownMissingFontOffersNothing();

private:
    QByteArray catalogueJson(const QString& base, const QString& commit = kCommit) const;
    const pictura::GoogleFontFamily& family(const QString& name) const;
    // Install and wait; the error, empty on success.
    QString install(const QString& family, const QString& variant);
    // Write `family`'s first file and licence into the cache with a manifest
    // entry whose digest is that of `recorded`.
    void writeInstalled(const QString& family, const QByteArray& recorded, const QByteArray& cached);
    QByteArray fixtureBytes(const QString& family) const;

    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir source_;
    pictura::GoogleFontsCatalogue catalogue_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

QByteArray GoogleFontsTest::catalogueJson(const QString& base, const QString& commit) const
{
    QJsonArray families;
    for (const FixtureFamily& fixture : fixtureFamilies()) {
        QJsonArray files;
        for (const FixtureFile& file : fixture.files) {
            files.append(QJsonArray{file.file, file.italic ? 1 : 0, file.weight,
                                    spaceless(fixture.name) + QLatin1Char('-')
                                        + spaceless(file.style)});
        }
        QJsonObject entry{{QStringLiteral("name"), fixture.name},
                          {QStringLiteral("category"), QJsonArray{fixture.category}},
                          {QStringLiteral("dir"), dirOf(fixture.name)},
                          {QStringLiteral("license"), QStringLiteral("OFL")},
                          {QStringLiteral("licenseFile"), QStringLiteral("OFL.txt")},
                          {QStringLiteral("designer"), fixture.designer},
                          {QStringLiteral("subsets"), QJsonArray::fromStringList(fixture.subsets)},
                          {QStringLiteral("files"), files}};
        if (fixture.variable) {
            entry.insert(QStringLiteral("axes"),
                         QJsonArray{QJsonArray{QStringLiteral("wght"), 300.0, 700.0}});
        }
        families.append(entry);
    }
    const QJsonObject root{
        {QStringLiteral("source"),
         QJsonObject{{QStringLiteral("repository"), QStringLiteral("https://github.com/google/fonts")},
                     {QStringLiteral("commit"), commit},
                     {QStringLiteral("base"), base}}},
        {QStringLiteral("families"), families}};
    return QJsonDocument(root).toJson();
}

void GoogleFontsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(source_.isValid());
    qunsetenv("PICTURA_GOOGLE_FONTS_URL");
    qunsetenv("PICTURA_GOOGLE_FONTS_CATALOGUE");
    for (const FixtureFamily& fixture : fixtureFamilies()) {
        const QString dir = source_.filePath(dirOf(fixture.name));
        QVERIFY(QDir().mkpath(dir));
        QFile license(dir + QStringLiteral("/OFL.txt"));
        QVERIFY(license.open(QIODevice::WriteOnly));
        license.write(kLicense);
        for (const FixtureFile& file : fixture.files) {
            QVERIFY2(!file.bytes.isEmpty(), qPrintable(file.file));
            QFile out(dir + QLatin1Char('/') + file.file);
            QVERIFY(out.open(QIODevice::WriteOnly));
            out.write(file.bytes);
        }
    }
    catalogue_ = pictura::GoogleFontsCatalogue::fromJson(
        catalogueJson(QUrl::fromLocalFile(source_.path() + QLatin1Char('/')).toString()));
    QCOMPARE(catalogue_.families().size(), 8);
    GoogleFontsStore::instance().setCatalogueForTest(catalogue_);
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

void GoogleFontsTest::cleanup()
{
    for (auto* dialog : window_->findChildren<pictura::GoogleFontsDialog*>()) {
        delete dialog;
    }
    for (QMessageBox* box : alerts(*window_)) {
        box->close();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    // A preview still downloading would land in the next test's cache.
    QTRY_VERIFY(GoogleFontsStore::instance().isIdle());
    GoogleFontsStore::instance().setCatalogueForTest(catalogue_);
    GoogleFontsStore::instance().setNetworkAllowedForTest(std::nullopt);
}

const pictura::GoogleFontFamily& GoogleFontsTest::family(const QString& name) const
{
    return catalogue_.families().at(catalogue_.indexOf(name));
}

QString GoogleFontsTest::install(const QString& familyName, const QString& variantName)
{
    auto& store = GoogleFontsStore::instance();
    QSignalSpy spy(&store, &GoogleFontsStore::installFinished);
    const int index = store.catalogue().indexOf(familyName);
    if (index < 0) {
        return QStringLiteral("no such family");
    }
    const auto& entry = store.catalogue().families().at(index);
    pictura::GoogleFontVariant chosen;
    for (const auto& v : entry.variants()) {
        if (v.name == variantName) {
            chosen = v;
        }
    }
    store.install(entry, chosen);
    if (spy.isEmpty() && !spy.wait(10000)) {
        return QStringLiteral("timed out");
    }
    return spy.first().at(2).toString();
}

QByteArray GoogleFontsTest::fixtureBytes(const QString& familyName) const
{
    for (const FixtureFamily& fixture : fixtureFamilies()) {
        if (fixture.name == familyName) {
            return fixture.files.first().bytes;
        }
    }
    return {};
}

void GoogleFontsTest::writeInstalled(const QString& familyName, const QByteArray& recorded,
                                     const QByteArray& cached)
{
    auto& store = GoogleFontsStore::instance();
    const auto& entry = family(familyName);
    const QString path = store.cachedPath(entry.dir, entry.files.first().name);
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile font(path);
    QVERIFY(font.open(QIODevice::WriteOnly));
    font.write(cached);
    font.close();
    QFile license(store.cachedPath(entry.dir, entry.licenseFile));
    QVERIFY(license.open(QIODevice::WriteOnly));
    license.write(kLicense);
    const QJsonObject manifest{
        {QStringLiteral("version"), 1},
        {QStringLiteral("installed"),
         QJsonArray{QJsonObject{
             {QStringLiteral("family"), entry.name},
             {QStringLiteral("variant"), QStringLiteral("Regular")},
             {QStringLiteral("dir"), entry.dir},
             {QStringLiteral("file"), entry.files.first().name},
             {QStringLiteral("license"), entry.license},
             {QStringLiteral("licenseFile"), entry.licenseFile},
             {QStringLiteral("commit"), kCommit},
             {QStringLiteral("sha256"),
              QString::fromLatin1(
                  QCryptographicHash::hash(recorded, QCryptographicHash::Sha256).toHex())}}}}};
    QFile out(store.cacheRoot() + QStringLiteral("/installed.json"));
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(QJsonDocument(manifest).toJson());
}

void GoogleFontsTest::bundledCatalogueLoads()
{
    const auto bundled = pictura::GoogleFontsCatalogue::bundled();
    QVERIFY(bundled.isValid());
    QVERIFY(QRegularExpression(QStringLiteral("^[0-9a-f]{40}$")).match(bundled.commit()).hasMatch());
    QCOMPARE(bundled.base().toString(),
             QStringLiteral("https://raw.githubusercontent.com/google/fonts/%1/")
                 .arg(bundled.commit()));
    QVERIFY(bundled.families().size() > 1000);
    const int roboto = bundled.indexOf(QStringLiteral("Roboto"));
    QVERIFY(roboto >= 0);
    const auto variants = bundled.families().at(roboto).variants();
    QCOMPARE(variants.size(), 18);
    QCOMPARE(variants.first().name, QStringLiteral("Thin"));
    QCOMPARE(variants.last().name, QStringLiteral("Black Italic"));
}

void GoogleFontsTest::variantsFollowFilesAndAxis()
{
    QStringList sans;
    for (const auto& v : family(kSans).variants()) {
        sans.append(v.name);
    }
    QCOMPARE(sans, (QStringList{QStringLiteral("Regular"), QStringLiteral("Bold Italic")}));
    QStringList variable;
    for (const auto& v : family(kVariable).variants()) {
        variable.append(v.name);
        QCOMPARE(v.file, kVariableFile);
    }
    QCOMPARE(variable, (QStringList{QStringLiteral("Light"), QStringLiteral("Regular"),
                                    QStringLiteral("Medium"), QStringLiteral("SemiBold"),
                                    QStringLiteral("Bold")}));
}

void GoogleFontsTest::menuOpensDialog()
{
    const QString id = QString::fromLatin1(pictura::command_ids::TypeBrowseGoogleFonts);
    window_->registry()->refresh();
    QAction* action = window_->registry()->action(id);
    QVERIFY(action && action->isEnabled());
    QVERIFY(window_->registry()->dispatch(id));
    auto* dialog = window_->findChild<pictura::GoogleFontsDialog*>();
    QVERIFY(dialog);
    QVERIFY(dialog->isVisible());
}

void GoogleFontsTest::dialogListsAndSearches()
{
    auto* dialog = pictura::showGoogleFontsDialog(window_.get());
    QCOMPARE(dialog->listedFamilies(),
             (QStringList{kBook, kBroken, kLate, kRestore, kSans, kSerif, kTampered, kVariable}));
    auto* search = dialog->findChild<QLineEdit*>(QStringLiteral("googleFontsSearch"));
    QVERIFY(search);
    search->setText(QStringLiteral("serif"));
    QCOMPARE(dialog->listedFamilies(), QStringList{kSerif});
    search->setText(QStringLiteral("ben fixture"));
    QCOMPARE(dialog->listedFamilies(), (QStringList{kSans, kVariable}));
}

void GoogleFontsTest::filtersCombine()
{
    auto* dialog = pictura::showGoogleFontsDialog(window_.get());
    const auto pick = [dialog](const char* name, const QVariant& data) {
        auto* combo = dialog->findChild<QComboBox*>(QString::fromLatin1(name));
        QVERIFY(combo);
        const int index = combo->findData(data);
        QVERIFY(index >= 0);
        combo->setCurrentIndex(index);
    };
    pick("googleFontsCategory", QStringLiteral("SERIF"));
    QCOMPARE(dialog->listedFamilies(), (QStringList{kBook, kSerif, kVariable}));
    pick("googleFontsLanguage", QStringLiteral("cyrillic"));
    QCOMPARE(dialog->listedFamilies(), (QStringList{kBook, kVariable}));
    pick("googleFontsStyle", int(pictura::GoogleFontsFilter::Style::Variable));
    QCOMPARE(dialog->listedFamilies(), QStringList{kVariable});
}

void GoogleFontsTest::visibleRowsPreview()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    const QStringList before = QFontDatabase::families();
    auto* dialog = pictura::showGoogleFontsDialog(window_.get());
    dialog->resize(760, 700);
    QVERIFY(QTest::qWaitForWindowExposed(dialog));
    dialog->requestVisiblePreviewsForTest();
    const QStringList fonts = {kBook, kLate, kRestore, kSans, kSerif, kTampered, kVariable};
    for (const QString& name : fonts) {
        QTRY_VERIFY2(dialog->previewFace(name).isValid(), qPrintable(name));
        QCOMPARE(dialog->previewFace(name).familyName(), name);
        const auto& entry = family(name);
        QVERIFY(GoogleFontsStore::instance().isCached(entry.dir, entry.previewFile()));
    }
    QTRY_VERIFY(GoogleFontsStore::instance().isIdle());
    QVERIFY(!dialog->previewFace(kBroken).isValid());
    QCOMPARE(QFontDatabase::families(), before);
}

void GoogleFontsTest::installRegistersFace()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto& store = GoogleFontsStore::instance();
    QSignalSpy fetched(&store, &GoogleFontsStore::fetched);
    QCOMPARE(install(kSans, QStringLiteral("Bold Italic")), QString());
    const auto& entry = family(kSans);
    QVERIFY(store.isCached(entry.dir, QStringLiteral("PicturaFixtureSans-BoldItalic.ttf")));
    QVERIFY(store.isCached(entry.dir, QStringLiteral("OFL.txt")));
    QVERIFY(!store.isCached(entry.dir, QStringLiteral("PicturaFixtureSans-Regular.ttf")));
    QStringList files;
    for (const QList<QVariant>& args : fetched) {
        files.append(args.at(1).toString());
    }
    QCOMPARE(files, (QStringList{QStringLiteral("PicturaFixtureSans-BoldItalic.ttf"),
                                 QStringLiteral("OFL.txt")}));
    QVERIFY(QFontDatabase::families().contains(kSans));
    QVERIFY(QFontDatabase::styles(kSans).contains(QStringLiteral("Bold Italic")));
}

void GoogleFontsTest::cachedFileNotFetchedAgain()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto& store = GoogleFontsStore::instance();
    const auto& entry = family(kSerif);
    bool previewed = false;
    store.fetch(entry.dir, entry.previewFile(), [&previewed](const QString& error) {
        previewed = error.isEmpty();
    });
    QTRY_VERIFY(previewed);
    QSignalSpy fetched(&store, &GoogleFontsStore::fetched);
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    for (const QList<QVariant>& args : fetched) {
        QVERIFY2(args.at(1).toString() != entry.previewFile(), "the font was fetched again");
    }
    QCOMPARE(store.manifest().size(), 1);
}

void GoogleFontsTest::installedFaceRenders()
{
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    QVERIFY(pictura::fontIsInstalled(kSerif));
    pictura::registerTypeFont(kSerif, QStringLiteral("Regular"));
    Fixture f(*window_, seed(), QStringLiteral("pictura_google_fonts_render"));
    QVERIFY2(f.ok(), "fixture");
    addType(f, QStringLiteral("HOME"), kSerif, 90.0);
    addType(f, QStringLiteral("HOME"), QStringLiteral("Liberation Sans"), 200.0);
    QVERIFY(band(f, 40, 100) != band(f, 150, 210));
}

void GoogleFontsTest::corruptDownloadInstallsNothing()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto& store = GoogleFontsStore::instance();
    auto* dialog = pictura::showGoogleFontsDialog(window_.get(), kBroken);
    QVERIFY(dialog->selectFamily(kBroken));
    QSignalSpy finished(dialog, &pictura::GoogleFontsDialog::installFinished);
    auto* button = dialog->findChild<QPushButton*>(QStringLiteral("googleFontsInstall"));
    QVERIFY(button && button->isEnabled());
    button->click();
    QVERIFY(finished.wait(10000));
    const QString error = finished.first().at(0).toString();
    QVERIFY(!error.isEmpty());
    const auto& entry = family(kBroken);
    QVERIFY(!store.isCached(entry.dir, entry.files.first().name));
    QVERIFY(store.manifest().isEmpty());
    auto* status = dialog->findChild<QLabel*>(QStringLiteral("googleFontsStatus"));
    QVERIFY(status && status->text().contains(error));
}

void GoogleFontsTest::headlessRefusesRemote()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto& store = GoogleFontsStore::instance();
    store.setCatalogueForTest(
        pictura::GoogleFontsCatalogue::fromJson(catalogueJson(QStringLiteral("https://fonts.invalid/"))));
    store.setNetworkAllowedForTest(false);
    const int requests = store.requestCount();
    QVERIFY(!install(kSans, QStringLiteral("Regular")).isEmpty());
    QCOMPARE(store.requestCount(), requests);
    store.setCatalogueForTest(catalogue_);
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    QVERIFY(store.requestCount() > requests);
}

void GoogleFontsTest::manifestRecordsProvenance()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto& store = GoogleFontsStore::instance();
    QCOMPARE(install(kVariable, QStringLiteral("Bold")), QString());
    const QJsonArray manifest = store.manifest();
    QCOMPARE(manifest.size(), 1);
    const QJsonObject entry = manifest.first().toObject();
    const auto& fixture = family(kVariable);
    QCOMPARE(entry.value(QStringLiteral("family")).toString(), kVariable);
    QCOMPARE(entry.value(QStringLiteral("variant")).toString(), QStringLiteral("Bold"));
    QCOMPARE(entry.value(QStringLiteral("file")).toString(), kVariableFile);
    QCOMPARE(entry.value(QStringLiteral("license")).toString(), QStringLiteral("OFL"));
    QCOMPARE(entry.value(QStringLiteral("licenseFile")).toString(), QStringLiteral("OFL.txt"));
    QCOMPARE(entry.value(QStringLiteral("repository")).toString(),
             QStringLiteral("https://github.com/google/fonts"));
    QCOMPARE(entry.value(QStringLiteral("commit")).toString(), kCommit);
    QCOMPARE(QUrl(entry.value(QStringLiteral("url")).toString()).toLocalFile(),
             source_.filePath(fixture.dir + QLatin1Char('/') + kVariableFile));
    QFile cached(store.cachedPath(fixture.dir, kVariableFile));
    QVERIFY(cached.open(QIODevice::ReadOnly));
    QCOMPARE(entry.value(QStringLiteral("sha256")).toString(),
             QString::fromLatin1(
                 QCryptographicHash::hash(cached.readAll(), QCryptographicHash::Sha256).toHex()));
    QFile license(store.cachedPath(fixture.dir, QStringLiteral("OFL.txt")));
    QVERIFY(license.open(QIODevice::ReadOnly));
    QCOMPARE(license.readAll(), kLicense);
}

void GoogleFontsTest::restoreAddsInstalledFamilies()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    QVERIFY(!QFontDatabase::families().contains(kRestore));
    const QByteArray bytes = fixtureBytes(kRestore);
    writeInstalled(kRestore, bytes, bytes);
    auto& store = GoogleFontsStore::instance();
    store.forgetRestoreForTest();
    QCOMPARE(store.restore(), 1);
    QVERIFY(QFontDatabase::families().contains(kRestore));
}

void GoogleFontsTest::restoreSkipsChangedFile()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    const QByteArray bytes = fixtureBytes(kTampered);
    writeInstalled(kTampered, bytes, bytes + QByteArray(4, '\0'));
    auto& store = GoogleFontsStore::instance();
    store.forgetRestoreForTest();
    QCOMPARE(store.restore(), 0);
    QVERIFY(!QFontDatabase::families().contains(kTampered));
}

void GoogleFontsTest::psdRoundTripKeepsFont()
{
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    pictura::registerTypeFont(kSerif, QStringLiteral("Regular"));
    Fixture f(*window_, seed(), QStringLiteral("pictura_google_fonts_psd"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Round"), kSerif, 120.0);
    const QString font = pictura::type_api::readLayer(*f.view, path).spec.font;
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("google.psd"));
    QVERIFY(pictura::document_api::save(*f.view, file));
    QVERIFY(window_->openDocumentAtPath(file));
    QCoreApplication::processEvents();
    QVERIFY(alerts(*window_).isEmpty());
    pictura::PictureView* reopened = window_->activeView();
    QVERIFY(reopened && reopened != f.view);
    QCOMPARE(pictura::type_api::readLayer(*reopened, path).spec.font, font);
    QVERIFY(pictura::missingFonts(pictura::type_api::documentFonts(*reopened)).isEmpty());
    window_->closeDocument(window_->activeDocumentIndex(), false);
}

void GoogleFontsTest::missingFontOffersGoogleFonts()
{
    QVERIFY(!pictura::fontIsInstalled(kBook));
    Fixture f(*window_, seed(), QStringLiteral("pictura_google_fonts_missing"));
    QVERIFY2(f.ok(), "fixture");
    addType(f, QStringLiteral("Gone"), QStringLiteral("PicturaFixtureBook-Regular"), 120.0);
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("missing.psd"));
    QVERIFY(pictura::document_api::save(*f.view, file));
    QVERIFY(window_->openDocumentAtPath(file));
    QCoreApplication::processEvents();
    const QList<QMessageBox*> boxes = alerts(*window_);
    QCOMPARE(boxes.size(), 1);
    auto* find = boxes.first()->findChild<QPushButton*>(QStringLiteral("missingFontsGoogleButton"));
    QVERIFY(find);
    find->click();
    auto* dialog = window_->findChild<pictura::GoogleFontsDialog*>();
    QVERIFY(dialog && dialog->isVisible());
    QCOMPARE(dialog->findChild<QLineEdit*>(QStringLiteral("googleFontsSearch"))->text(), kBook);
    QCOMPARE(dialog->listedFamilies(), QStringList{kBook});
    QCOMPARE(dialog->currentFamily(), kBook);
    window_->closeDocument(window_->activeDocumentIndex(), false);
}

void GoogleFontsTest::unknownMissingFontOffersNothing()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_google_fonts_unknown"));
    QVERIFY2(f.ok(), "fixture");
    addType(f, QStringLiteral("Gone"), QStringLiteral("NoSuchFontPicturaGoogle"), 120.0);
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("unknown.psd"));
    QVERIFY(pictura::document_api::save(*f.view, file));
    QVERIFY(window_->openDocumentAtPath(file));
    QCoreApplication::processEvents();
    const QList<QMessageBox*> boxes = alerts(*window_);
    QCOMPARE(boxes.size(), 1);
    QVERIFY(!boxes.first()->findChild<QPushButton*>(QStringLiteral("missingFontsGoogleButton")));
    window_->closeDocument(window_->activeDocumentIndex(), false);
}

void GoogleFontsTest::installClearsMissingFont()
{
    const QString postscript = QStringLiteral("PicturaFixtureLate-Regular");
    QVERIFY(!pictura::fontIsInstalled(postscript));
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("late.psd"));
    {
        Fixture f(*window_, seed(), QStringLiteral("pictura_google_fonts_late"));
        QVERIFY2(f.ok(), "fixture");
        addType(f, QStringLiteral("HOME"), postscript, 120.0);
        QVERIFY(pictura::document_api::save(*f.view, file));
    }
    QVERIFY(window_->openDocumentAtPath(file));
    QCoreApplication::processEvents();
    QCOMPARE(alerts(*window_).size(), 1);
    for (QMessageBox* box : alerts(*window_)) {
        delete box;
    }
    // The panels look the font up as the layer is shown; Qt answers with a
    // stand-in face while the family is missing.
    pictura::registerTypeFont(postscript, QStringLiteral("Regular"));
    window_->closeDocument(window_->activeDocumentIndex(), false);

    QCOMPARE(install(kLate, QStringLiteral("Regular")), QString());
    QVERIFY(window_->openDocumentAtPath(file));
    QCoreApplication::processEvents();
    QVERIFY(alerts(*window_).isEmpty());
    QVERIFY(pictura::missingFonts(pictura::type_api::documentFonts(*window_->activeView())).isEmpty());
    window_->closeDocument(window_->activeDocumentIndex(), false);

    pictura::registerTypeFont(kLate, QStringLiteral("Regular"));
    Fixture g(*window_, seed(), QStringLiteral("pictura_google_fonts_late_render"));
    QVERIFY2(g.ok(), "fixture");
    addType(g, QStringLiteral("HOME"), postscript, 90.0);
    addType(g, QStringLiteral("HOME"), kLate, 200.0);
    QCOMPARE(band(g, 40, 100), band(g, 150, 210));
}

void GoogleFontsTest::installRecordsOnlyItsOwnDownload()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto& store = GoogleFontsStore::instance();
    const auto& entry = family(kSerif);
    const QString fontFile = entry.files.first().name;
    const QByteArray original = fixtureBytes(kSerif);
    const auto digest = [](const QByteArray& bytes) {
        return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    };
    const auto fetchedFont = [&fontFile](const QSignalSpy& spy) {
        for (const QList<QVariant>& args : spy) {
            if (args.at(1).toString() == fontFile) {
                return true;
            }
        }
        return false;
    };
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    const QString path = store.cachedPath(entry.dir, fontFile);
    QVERIFY(path.contains(kCommit));
    {
        QFile cached(path);
        QVERIFY(cached.open(QIODevice::Append));
        cached.write(QByteArray(4, '\0'));
    }
    QSignalSpy changed(&store, &GoogleFontsStore::fetched);
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    QVERIFY2(fetchedFont(changed), "a changed cached file was trusted");
    QCOMPARE(store.manifest().first().toObject().value(QStringLiteral("sha256")).toString(),
             digest(original));

    store.setCatalogueForTest(pictura::GoogleFontsCatalogue::fromJson(catalogueJson(
        QUrl::fromLocalFile(source_.path() + QLatin1Char('/')).toString(), kNextCommit)));
    QSignalSpy moved(&store, &GoogleFontsStore::fetched);
    QCOMPARE(install(kSerif, QStringLiteral("Regular")), QString());
    QVERIFY2(fetchedFont(moved), "a file cached at the old commit was recorded as the new one");
    QVERIFY(store.cachedPath(entry.dir, fontFile).contains(kNextCommit));
    QCOMPARE(store.manifest().size(), 1);
    QCOMPARE(store.manifest().first().toObject().value(QStringLiteral("commit")).toString(),
             kNextCommit);
}

void GoogleFontsTest::unreadableManifestIsKept()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto& store = GoogleFontsStore::instance();
    QVERIFY(QDir().mkpath(store.cacheRoot()));
    const QByteArray broken = "{\"installed\": [ {\"family\": \"Hand edited\" ";
    const QString path = store.cacheRoot() + QStringLiteral("/installed.json");
    {
        QFile out(path);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(broken);
    }
    QVERIFY(!store.readManifest().has_value());
    QVERIFY(!install(kSerif, QStringLiteral("Regular")).isEmpty());
    QFile kept(path);
    QVERIFY(kept.open(QIODevice::ReadOnly));
    QCOMPARE(kept.readAll(), broken);
}

void GoogleFontsTest::findSelectsExactFamily()
{
    auto* dialog = pictura::showGoogleFontsDialog(window_.get(), kSans);
    QCOMPARE(dialog->listedFamilies(), (QStringList{kBook, kSans}));
    QCOMPARE(dialog->currentFamily(), kSans);
}

PICTURA_QT_TEST_MAIN(GoogleFontsTest)
#include "tst_google_fonts.moc"
