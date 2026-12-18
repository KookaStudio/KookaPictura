// Color Libraries: Adobe Color Book import, the Custom Colors dialog, and the
// picker's spot-color metadata.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>

#include <functional>
#include <vector>

#include "color_library_dialog.h"
#include "color_picker_dialog.h"
#include "dialogs.h"

#include "api/engine_bridge.h"

#include "qt_test_support.h"

namespace {

void word(QByteArray& out, quint16 value)
{
    out.append(char(value >> 8));
    out.append(char(value & 0xff));
}

void number(QByteArray& out, quint32 value)
{
    out.append(char(value >> 24));
    out.append(char((value >> 16) & 0xff));
    out.append(char((value >> 8) & 0xff));
    out.append(char(value & 0xff));
}

void wide(QByteArray& out, const QString& text)
{
    QVector<quint16> units;
    for (uint point : text.toUcs4()) {
        if (point <= 0xffff) {
            units.append(quint16(point));
        } else {
            point -= 0x10000;
            units.append(quint16(0xd800 + (point >> 10)));
            units.append(quint16(0xdc00 + (point & 0x3ff)));
        }
    }
    number(out, quint32(units.size()));
    for (quint16 unit : units) {
        word(out, unit);
    }
}

struct FixtureEntry {
    const char* name;
    const char* code;
    int l;
    int a;
    int b;
};

QByteArray fixtureBook(const QString& title, const std::vector<FixtureEntry>& entries)
{
    QByteArray out("8BCB");
    word(out, 1);
    word(out, 0xF100);
    wide(out, title);
    wide(out, QString());
    wide(out, QString());
    wide(out, QStringLiteral("Independently authored test book"));
    word(out, quint16(entries.size()));
    word(out, 4);
    word(out, 0);
    word(out, 7);
    for (const FixtureEntry& entry : entries) {
        wide(out, QString::fromLatin1(entry.name));
        QByteArray code(entry.code);
        code = code.leftJustified(6, ' ', true);
        out.append(code.left(6));
        out.append(char(qRound(entry.l * 2.55)));
        out.append(char(entry.a + 128));
        out.append(char(entry.b + 128));
    }
    out.append("spflspot");
    return out;
}

quint32 entryRgb(const QString& book, const QString& ink)
{
    const auto books = pictura::color_books();
    for (int i = 0; i < int(books.size()); ++i) {
        const QString bookName = books[i].name;
        if (bookName != book) {
            continue;
        }
        const auto entries = pictura::color_book_entries(i);
        for (int j = 0; j < int(entries.size()); ++j) {
            const QString inkNumber = entries[j].ink_number;
            if (inkNumber == ink) {
                return quint32(entries[j].rgb);
            }
        }
    }
    return 0;
}

QColor entryColor(const QString& book, const QString& ink)
{
    const quint32 rgb = entryRgb(book, ink);
    return QColor::fromRgb(QRgb(rgb | 0xff000000u));
}

void chooseInk(pictura::ColorLibraryDialog* dialog, const QString& ink)
{
    auto* field = dialog->findChild<QLineEdit*>(QStringLiteral("colorLibraryInk"));
    QVERIFY2(field, "ink field present");
    field->setText(ink);
    QMetaObject::invokeMethod(field, "textEdited", Q_ARG(QString, ink));
}

pictura::ColorLibraryDialog* findLibraryDialog(pictura::ColorPickerDialog& picker)
{
    return picker.findChild<pictura::ColorLibraryDialog*>();
}

QString bookNameAt(int index)
{
    const auto books = pictura::color_books();
    if (index < 0 || index >= int(books.size())) {
        return {};
    }
    return books[index].name;
}

} // namespace

class ColorLibraryTest : public QObject {
    Q_OBJECT

private slots:
    void bundledBooksDecode();
    void initialSelectionIsNearest();
    void inkNumberSelectsPatch();
    void acceptAppliesColorAndMetadata();
    void cancelLeavesColor();
    void manualEditClearsSpotMetadata();
    void loadBookButtonImportsAcb();
    void invalidAcbIsRejected();
    void duplicateBookTitlesKeepBothBooks();
    void oversizedAcbIsRejected();
    void unmatchedInkClearsSelectionAndDisablesOk();
    void emptyLibraryDisablesButton();
};

void ColorLibraryTest::bundledBooksDecode()
{
    const auto books = pictura::color_books();
    bool studio = false;
    bool print = false;
    for (int i = 0; i < int(books.size()); ++i) {
        const QString name = books[i].name;
        if (name == QStringLiteral("Pictura Studio")) {
            studio = true;
            QCOMPARE(int(books[i].entry_count), 12);
            QVERIFY(books[i].spot);
        } else if (name == QStringLiteral("Pictura Print")) {
            print = true;
            QCOMPARE(int(books[i].entry_count), 8);
            QVERIFY(!books[i].spot);
        }
    }
    QVERIFY2(studio, "Pictura Studio sample book is present");
    QVERIFY2(print, "Pictura Print sample book is present");
}

void ColorLibraryTest::initialSelectionIsNearest()
{
    const QColor current = entryColor(QStringLiteral("Pictura Studio"), QStringLiteral("PS-01"));
    pictura::ColorLibraryDialog dialog(current);
    QCOMPARE(dialog.selectedBookName(), QStringLiteral("Pictura Studio"));
    QCOMPARE(dialog.selectedInkNumber(), QStringLiteral("PS-01"));
    QCOMPARE(dialog.selectedColor(), current);
}

void ColorLibraryTest::inkNumberSelectsPatch()
{
    pictura::ColorLibraryDialog dialog(QColor(128, 128, 128));
    chooseInk(&dialog, QStringLiteral("PS-05"));
    QCOMPARE(dialog.selectedInkNumber(), QStringLiteral("PS-05"));
    QCOMPARE(dialog.selectedName(), QStringLiteral("Studio Teal"));
    QCOMPARE(dialog.selectedColor(),
             entryColor(QStringLiteral("Pictura Studio"), QStringLiteral("PS-05")));
}

void ColorLibraryTest::acceptAppliesColorAndMetadata()
{
    pictura::ColorPickerDialog picker(QColor(128, 128, 128));
    auto* button = picker.findChild<QPushButton*>(QStringLiteral("colorPickerLibraries"));
    QVERIFY2(button && button->isEnabled(), "Color Libraries button enabled");

    bool interacted = false;
    QTimer::singleShot(0, &picker, [&]() {
        auto* library = findLibraryDialog(picker);
        if (!library) {
            return;
        }
        auto* book = library->findChild<QComboBox*>(QStringLiteral("colorLibraryBook"));
        QVERIFY(book);
        const int index = book->findText(QStringLiteral("Pictura Studio"));
        QVERIFY(index >= 0);
        book->setCurrentIndex(index);
        chooseInk(library, QStringLiteral("PS-06"));
        auto* ok = library->findChild<QPushButton*>(QStringLiteral("colorLibraryOk"));
        QVERIFY(ok);
        interacted = true;
        ok->click();
    });
    QTimer::singleShot(2000, &picker, [&]() {
        if (auto* library = findLibraryDialog(picker)) {
            library->reject();
        }
    });
    button->click();

    QVERIFY2(interacted, "library dialog opened and was driven");
    QCOMPARE(picker.selectedColor(),
             entryColor(QStringLiteral("Pictura Studio"), QStringLiteral("PS-06")));
    QCOMPARE(picker.spotBook(), QStringLiteral("Pictura Studio"));
    QCOMPARE(picker.spotInkNumber(), QStringLiteral("PS-06"));
    QCOMPARE(picker.spotName(), QStringLiteral("Studio Blue"));
}

void ColorLibraryTest::cancelLeavesColor()
{
    const QColor original(12, 34, 56);
    pictura::ColorPickerDialog picker(original);
    auto* button = picker.findChild<QPushButton*>(QStringLiteral("colorPickerLibraries"));
    QVERIFY(button);

    bool interacted = false;
    QTimer::singleShot(0, &picker, [&]() {
        auto* library = findLibraryDialog(picker);
        if (!library) {
            return;
        }
        chooseInk(library, QStringLiteral("PS-06"));
        auto* cancel = library->findChild<QPushButton*>(QStringLiteral("colorLibraryCancel"));
        QVERIFY(cancel);
        interacted = true;
        cancel->click();
    });
    QTimer::singleShot(2000, &picker, [&]() {
        if (auto* library = findLibraryDialog(picker)) {
            library->reject();
        }
    });
    button->click();

    QVERIFY(interacted);
    QCOMPARE(picker.selectedColor(), original);
    QVERIFY(picker.spotBook().isEmpty());
    QVERIFY(picker.spotInkNumber().isEmpty());
}

void ColorLibraryTest::manualEditClearsSpotMetadata()
{
    pictura::ColorPickerDialog picker(QColor(128, 128, 128));
    auto* button = picker.findChild<QPushButton*>(QStringLiteral("colorPickerLibraries"));
    QVERIFY(button);
    QTimer::singleShot(0, &picker, [&]() {
        auto* library = findLibraryDialog(picker);
        if (!library) {
            return;
        }
        chooseInk(library, QStringLiteral("PS-06"));
        if (auto* ok = library->findChild<QPushButton*>(QStringLiteral("colorLibraryOk"))) {
            ok->click();
        }
    });
    QTimer::singleShot(2000, &picker, [&]() {
        if (auto* library = findLibraryDialog(picker)) {
            library->reject();
        }
    });
    button->click();
    QCOMPARE(picker.spotInkNumber(), QStringLiteral("PS-06"));

    auto* hex = picker.findChild<QLineEdit*>(QStringLiteral("colorPickerHex"));
    QVERIFY(hex);
    hex->setText(QStringLiteral("112233"));
    QMetaObject::invokeMethod(hex, "textEdited", Q_ARG(QString, QStringLiteral("112233")));
    QCOMPARE(picker.selectedColor(), QColor(0x11, 0x22, 0x33));
    QVERIFY(picker.spotBook().isEmpty());
    QVERIFY(picker.spotInkNumber().isEmpty());
    QVERIFY(picker.spotName().isEmpty());
}

void ColorLibraryTest::loadBookButtonImportsAcb()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("fixture-book.acb"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(fixtureBook(QStringLiteral("Fixture Book"),
                           {{"Fixture One", "FX-01", 50, 20, -20},
                            {"Fixture Two", "FX-02", 80, 0, 0}}));
    file.close();

    pictura::ColorLibraryDialog dialog(QColor(128, 128, 128));
    pictura::setOpenFileNameProviderForTest(
        [&](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
            return path;
        });
    const auto resetProvider = qScopeGuard([] { pictura::setOpenFileNameProviderForTest({}); });

    auto* load = dialog.findChild<QPushButton*>(QStringLiteral("colorLibraryLoadBook"));
    QVERIFY(load);
    load->click();

    auto* book = dialog.findChild<QComboBox*>(QStringLiteral("colorLibraryBook"));
    QVERIFY(book);
    QVERIFY2(book->findText(QStringLiteral("Fixture Book")) >= 0, "imported book listed");
    QCOMPARE(book->currentText(), QStringLiteral("Fixture Book"));
    chooseInk(&dialog, QStringLiteral("FX-02"));
    QCOMPARE(dialog.selectedInkNumber(), QStringLiteral("FX-02"));
    QCOMPARE(dialog.selectedName(), QStringLiteral("Fixture Two"));
    QCOMPARE(dialog.selectedColor(),
             entryColor(QStringLiteral("Fixture Book"), QStringLiteral("FX-02")));
}

void ColorLibraryTest::invalidAcbIsRejected()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("broken.acb"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("not an acb file");
    file.close();

    const int before = int(pictura::color_books().size());
    const pictura::ColorBookLoadResult result = pictura::color_book_load(path);
    QVERIFY2(!result.error.isEmpty(), "invalid file reports an error");
    QCOMPARE(int(result.index), -1);
    QCOMPARE(int(pictura::color_books().size()), before);
}

void ColorLibraryTest::duplicateBookTitlesKeepBothBooks()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString firstPath = dir.filePath(QStringLiteral("first.acb"));
    const QString secondPath = dir.filePath(QStringLiteral("second.acb"));
    const auto writeBook = [](const QString& path, const std::vector<FixtureEntry>& entries) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            return false;
        }
        file.write(fixtureBook(QStringLiteral("Duplicate Title"), entries));
        file.close();
        return true;
    };
    QVERIFY(writeBook(firstPath, {{"First", "DUP-01", 50, 10, 10}}));
    QVERIFY(writeBook(secondPath, {{"Second", "DUP-02", 70, -10, -10}}));

    const int before = int(pictura::color_books().size());
    const pictura::ColorBookLoadResult first = pictura::color_book_load(firstPath);
    QVERIFY2(first.error.isEmpty(), qPrintable(first.error));
    const pictura::ColorBookLoadResult second = pictura::color_book_load(secondPath);
    QVERIFY2(second.error.isEmpty(), qPrintable(second.error));
    QVERIFY(first.index != second.index);
    QCOMPARE(int(pictura::color_books().size()), before + 2);
    QCOMPARE(bookNameAt(first.index), QStringLiteral("Duplicate Title"));
    QCOMPARE(bookNameAt(second.index), QStringLiteral("Duplicate Title (2)"));

    const pictura::ColorBookLoadResult again = pictura::color_book_load(firstPath);
    QVERIFY2(again.error.isEmpty(), qPrintable(again.error));
    QCOMPARE(int(again.index), int(first.index));
    QCOMPARE(int(pictura::color_books().size()), before + 2);
}

void ColorLibraryTest::oversizedAcbIsRejected()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("huge.acb"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.resize(128LL * 1024 * 1024 + 1));
    file.close();

    const int before = int(pictura::color_books().size());
    const pictura::ColorBookLoadResult result = pictura::color_book_load(path);
    QVERIFY2(result.error.contains(QStringLiteral("exceeds")), qPrintable(result.error));
    QCOMPARE(int(result.index), -1);
    QCOMPARE(int(pictura::color_books().size()), before);
}

void ColorLibraryTest::unmatchedInkClearsSelectionAndDisablesOk()
{
    pictura::ColorLibraryDialog dialog(QColor(128, 128, 128));
    auto* ok = dialog.findChild<QPushButton*>(QStringLiteral("colorLibraryOk"));
    QVERIFY(ok);

    chooseInk(&dialog, QStringLiteral("PS-99"));
    QVERIFY2(dialog.selectedInkNumber().isEmpty(), "unmatched ink clears the selection");
    QVERIFY(!dialog.selectedColor().isValid());
    QVERIFY2(!ok->isEnabled(), "unmatched ink cannot be accepted");

    chooseInk(&dialog, QStringLiteral("PS-05"));
    QVERIFY(ok->isEnabled());
    QCOMPARE(dialog.selectedInkNumber(), QStringLiteral("PS-05"));
}

void ColorLibraryTest::emptyLibraryDisablesButton()
{
    const auto restore = qScopeGuard([] { pictura::color_book_restore_for_test(); });
    pictura::color_book_clear_for_test();

    pictura::ColorPickerDialog picker(QColor(128, 128, 128));
    auto* button = picker.findChild<QPushButton*>(QStringLiteral("colorPickerLibraries"));
    QVERIFY(button);
    QVERIFY2(!button->isEnabled(), "disabled with no color books");
    QVERIFY(button->toolTip().contains(QStringLiteral("No color books")));

    pictura::ColorLibraryDialog library(QColor(128, 128, 128));
    auto* ok = library.findChild<QPushButton*>(QStringLiteral("colorLibraryOk"));
    QVERIFY(ok);
    QVERIFY2(!ok->isEnabled(), "no book can be accepted");
    auto* name = library.findChild<QWidget*>(QStringLiteral("colorLibraryName"));
    QVERIFY(name);
    auto* label = qobject_cast<QLabel*>(name);
    QVERIFY(label);
    QVERIFY(label->text().contains(QStringLiteral("No color books")));
}

PICTURA_QT_TEST_MAIN(ColorLibraryTest)
#include "tst_color_library.moc"
