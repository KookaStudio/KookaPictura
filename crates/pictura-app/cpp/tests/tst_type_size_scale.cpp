// Type sizes under a transform (#702): the options bar and the Character panel
// show and set the size as it measures on the canvas, and text too tall for its
// box still commits.

#include <QtTest/QtTest>

#include "api/transform_api.h"
#include "api/type_api.h"
#include "panels/character_panel.h"
#include "panels/numeric_field.h"
#include "selftest_paint_fixture.h"

#include <QtCore/QScopeGuard>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

QImage seed()
{
    QImage image(400, 300, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

QString typeLayer(const Fixture& f)
{
    for (int i = 0; i < f.view->layer_count(); ++i) {
        if (pictura::type_api::readLayer(*f.view, QString::number(i)).isType) {
            return QString::number(i);
        }
    }
    return QString();
}

QRect layerRect(const Fixture& f, const QString& path)
{
    const QStringList parts = pictura::transform_api::layerRect(*f.view, path).toString().split(QLatin1Char(' '));
    if (parts.size() != 4) {
        return QRect();
    }
    return QRect(QPoint(parts[0].toInt(), parts[1].toInt()),
                 QPoint(parts[2].toInt() - 1, parts[3].toInt() - 1));
}

pictura::TypeGroup* bar(const Fixture& f)
{
    return f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType);
}

void setBarSize(const Fixture& f, double size)
{
    pictura::TypeOptions o = bar(f)->get();
    o.size = size;
    bar(f)->set(o);
}

pictura::type_api::TypeSpec layerType(const Fixture& f)
{
    return pictura::type_api::readLayer(*f.view, typeLayer(f)).spec;
}

// Compares sizes to the precision the file keeps, naming both on a mismatch.
bool near(double a, double b, double slack = 1e-3)
{
    if (qAbs(a - b) <= slack) {
        return true;
    }
    qWarning("%.9f is not %.9f", a, b);
    return false;
}

bool typing(const Fixture& f)
{
    return f.tools->textSession() && f.tools->textSession()->textActive();
}

void typeInto(QComboBox* combo, const QString& text)
{
    combo->setEditText(text);
    emit combo->lineEdit()->editingFinished();
}

} // namespace

class TypeSizeScaleTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void barFollowsFreeTransform();
    void untouchedFieldsKeepTheSize();
    void panelShowsScaledValues();
    void barShowsSizesPastTheInputLimit();
    void sessionScaleUpdatesTheBar();
    void tallTextCommitsIntoItsBox();
    void tallNewTextCommits();
    void resizingHidesTheCommittedText_data();
    void resizingHidesTheCommittedText();

private:
    // Commit "Size" at 36 px and stretch it to twice the width and `ky` times
    // the height with Free Transform.
    void makeStretched(double ky);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    std::unique_ptr<Fixture> f_;
    pictura::TypeOptions saved_;
};

void TypeSizeScaleTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void TypeSizeScaleTest::init()
{
    f_ = std::make_unique<Fixture>(*window_, seed(), QStringLiteral("pictura_type_size"));
    QVERIFY2(f_->ok(), "type fixture");
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->activateWindow();
    QCoreApplication::processEvents();
    saved_ = bar(*f_)->get();
    window_->setActiveTool(pictura::ToolId::HorizontalType);
}

void TypeSizeScaleTest::cleanup()
{
    if (typing(*f_)) {
        f_->tools->textSession()->cancelText();
    }
    window_->setActiveTool(pictura::ToolId::Move);
    bar(*f_)->set(saved_);
    f_.reset();
}

void TypeSizeScaleTest::makeStretched(double ky)
{
    const Fixture& f = *f_;
    setBarSize(f, 36.0);
    f.drag({QPointF(20, 60)});
    QTest::keyClicks(f.canvas, QStringLiteral("Size"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    const QString path = typeLayer(f);
    QVERIFY2(!path.isEmpty(), "a type layer");
    const QRect r = layerRect(f, path);
    const int base = f.view->history_index();
    QVERIFY(f.view->begin_free_transform(path));
    const QPointF corner(r.left() + r.width(), r.top() + r.height());
    QVERIFY(f.view->transform_press(corner.x(), corner.y(), 1.0, false, false) >= 0);
    f.view->transform_move(r.left() + 2.0 * r.width(), r.top() + ky * r.height(), 1.0, false, false);
    f.view->transform_release();
    QVERIFY(f.view->commit_transform());
    QVERIFY2(f.committedOnce(base, "Free Transform"), "one Free Transform state");
    QCoreApplication::processEvents();
}

void TypeSizeScaleTest::barFollowsFreeTransform()
{
    const Fixture& f = *f_;
    makeStretched(3.0);
    const double scale = layerType(f).setting.yy;
    QVERIFY2(scale > 2.5 && layerType(f).setting.xx < 2.5, "stretched unevenly");
    QCOMPARE(layerType(f).character.size, 36.0);
    QVERIFY2(near(bar(f)->get().size, 36.0 * scale), "the bar shows the height scale's size");

    // The size typed is the size on the canvas, in one state.
    int base = f.view->history_index();
    setBarSize(f, 144.0);
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "one Edit Type Layer state");
    QVERIFY(near(layerType(f).character.size * layerType(f).setting.yy, 144.0));
    QVERIFY(near(bar(f)->get().size, 144.0));

    // Undo takes the bar back with the layer.
    QVERIFY(f.view->undo());
    QCoreApplication::processEvents();
    QCOMPARE(layerType(f).character.size, 36.0);
    QVERIFY(near(bar(f)->get().size, 36.0 * scale));
    QVERIFY(f.view->undo());
    QCoreApplication::processEvents();
    QCOMPARE(bar(f)->get().size, 36.0);
}

void TypeSizeScaleTest::untouchedFieldsKeepTheSize()
{
    const Fixture& f = *f_;
    makeStretched(2.777);
    const int base = f.view->history_index();
    auto* panel = window_->findChild<pictura::CharacterPanel*>();
    QVERIFY(panel);
    panel->setView(f.view);
    panel->refresh();
    emit panel->sizeFieldForTest()->lineEdit()->editingFinished();
    for (QComboBox* size : window_->findChildren<QComboBox*>(QStringLiteral("optionsTypeSize"))) {
        emit size->lineEdit()->editingFinished();
    }
    QCOMPARE(f.view->history_index(), base);

    // Baseline shift shows one decimal of a longer value.
    auto* shift = panel->findChild<pictura::NumericField*>(QStringLiteral("characterBaselineShift"));
    QVERIFY(shift);
    emit shift->valueCommitted(33.324);
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "the baseline shift");
    panel->refresh();
    const double stored = layerType(f).character.baseline_shift;
    auto* shiftEdit = shift->findChild<QLineEdit*>();
    QVERIFY(shiftEdit);
    QCOMPARE(shiftEdit->text(), QStringLiteral("33.3"));
    emit shiftEdit->editingFinished();
    shift->commitPendingEdit();
    QCOMPARE(f.view->history_index(), base + 1);
    QCOMPARE(layerType(f).character.baseline_shift, stored);
    QVERIFY(f.view->undo());

    // Another attribute, and a reopened edit, leave the stored size exact.
    typeInto(panel->trackingFieldForTest(), QStringLiteral("50"));
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "the tracking");
    QCOMPARE(layerType(f).character.size, 36.0);
    f.drag({QPointF(layerRect(f, typeLayer(f)).center())});
    QVERIFY(typing(f));
    QTest::keyClicks(f.canvas, QStringLiteral("s"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    QVERIFY2(f.committedOnce(base + 1, "Edit Type Layer"), "the text");
    QCOMPARE(layerType(f).character.size, 36.0);
}

void TypeSizeScaleTest::panelShowsScaledValues()
{
    const Fixture& f = *f_;
    makeStretched(3.0);
    const double scale = layerType(f).setting.yy;
    auto* panel = window_->findChild<pictura::CharacterPanel*>();
    QVERIFY(panel);
    panel->setView(f.view);
    panel->refresh();
    const auto shown = [](QComboBox* combo) {
        return combo->currentText().remove(QStringLiteral(" px")).toDouble();
    };
    QVERIFY(near(shown(panel->sizeFieldForTest()), 36.0 * scale, 0.01));

    typeInto(panel->sizeFieldForTest(), QStringLiteral("90"));
    QVERIFY(near(layerType(f).character.size * scale, 90.0));
    typeInto(panel->leadingFieldForTest(), QStringLiteral("120"));
    QCOMPARE(layerType(f).character.leading_mode, 1);
    QVERIFY(near(layerType(f).character.leading_value * scale, 120.0));
    auto* shift = panel->findChild<pictura::NumericField*>(QStringLiteral("characterBaselineShift"));
    QVERIFY(shift);
    emit shift->valueCommitted(12.0);
    QVERIFY(near(layerType(f).character.baseline_shift * scale, 12.0));
    panel->refresh();
    QCOMPARE(panel->sizeFieldForTest()->currentText(), QStringLiteral("90 px"));
    QCOMPARE(panel->leadingFieldForTest()->currentText(), QStringLiteral("120 px"));
    QVERIFY(near(shift->value(), 12.0, 0.05));
}

void TypeSizeScaleTest::barShowsSizesPastTheInputLimit()
{
    const Fixture& f = *f_;
    makeStretched(3.0);
    const QString path = typeLayer(f);
    window_->setActiveTool(pictura::ToolId::Move);
    pictura::type_api::TypeSpec spec = layerType(f);
    spec.character.size = 1500.0 / spec.setting.yy;
    QVERIFY(pictura::type_api::updateLayer(*f.view, path, spec));
    window_->setActiveTool(pictura::ToolId::HorizontalType);
    QVERIFY(near(bar(f)->get().size, 1500.0, 0.01));

    // Entry keeps its limit, and new type starts within it.
    const int base = f.view->history_index();
    for (QComboBox* size : window_->findChildren<QComboBox*>(QStringLiteral("optionsTypeSize"))) {
        QCOMPARE(size->currentText(), QStringLiteral("1500"));
        typeInto(size, QStringLiteral("2000"));
        QCOMPARE(size->currentText(), QStringLiteral("1500"));
    }
    QCOMPARE(f.view->history_index(), base);
    window_->setActiveTool(pictura::ToolId::HorizontalTypeMask);
    f.drag({QPointF(5, 5)});
    QVERIFY(typing(f));
    QCOMPARE(bar(f)->get().size, pictura::kMaxTypeSize);
}

void TypeSizeScaleTest::sessionScaleUpdatesTheBar()
{
    const Fixture& f = *f_;
    setBarSize(f, 30.0);
    f.drag({QPointF(20, 60)});
    QTest::keyClicks(f.canvas, QStringLiteral("Scale"));
    emit f.canvas->modifierKeyChanged(int(Qt::ControlModifier));
    const QPolygonF box = f.canvas->typeOverlayBoxForTest();
    QVERIFY2(box.size() == 4, "Ctrl shows the box");
    const QPointF corner = box.at(2);
    f.canvas->mousePressed(corner, Qt::LeftButton, int(Qt::ControlModifier));
    f.canvas->mouseMoved(corner + QPointF(40, 20));
    f.canvas->mouseReleased(corner + QPointF(40, 20));
    emit f.canvas->modifierKeyChanged(int(Qt::NoModifier));
    const double shown = bar(f)->get().size;
    QVERIFY2(shown > 36.0, "the bar follows the scale");

    // The panel's leading keeps the size; a bar size is the canvas size.
    auto* panel = window_->findChild<pictura::CharacterPanel*>();
    QVERIFY(panel);
    QTest::keyClick(f.canvas, Qt::Key_A, Qt::ControlModifier);
    panel->refresh();
    typeInto(panel->leadingFieldForTest(), QStringLiteral("60"));
    QVERIFY(typing(f));
    QVERIFY(near(bar(f)->get().size, shown));
    setBarSize(f, 50.0);
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    const double scale = layerType(f).setting.yy;
    QVERIFY(near(scale, shown / 30.0));
    QVERIFY(near(layerType(f).character.size * scale, 50.0));
    QVERIFY(near(layerType(f).character.leading_value * scale, 60.0));
    QVERIFY(near(bar(f)->get().size, 50.0));
}

void TypeSizeScaleTest::tallTextCommitsIntoItsBox()
{
    const Fixture& f = *f_;
    setBarSize(f, 24.0);
    f.drag({QPointF(20, 30), QPointF(80, 50), QPointF(220, 66)});
    QTest::keyClicks(f.canvas, QStringLiteral("aaaa"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    const int base = f.view->history_index();
    QCOMPARE(layerType(f).character.size, 24.0);

    f.drag({QPointF(40, 45)});
    QVERIFY(typing(f));
    QTest::keyClick(f.canvas, Qt::Key_End);
    QTest::keyClicks(f.canvas, QStringLiteral("bb"));
    QTest::keyClick(f.canvas, Qt::Key_A, Qt::ControlModifier);
    setBarSize(f, 144.0);
    QVERIFY(f.tools->textSession()->commitText());
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "one Edit Type Layer state");
    QCOMPARE(layerType(f).character.size, 144.0);
    QCOMPARE(layerType(f).text, QStringLiteral("aaaabb"));

    // The empty-looking layer reopens on a click, and shrinks back into view.
    f.drag({QPointF(40, 45)});
    QVERIFY(typing(f));
    QVERIFY2(f.canvas->typeOverlayImageForTest().isNull(), "nothing fits the box");
    QTest::keyClick(f.canvas, Qt::Key_A, Qt::ControlModifier);
    setBarSize(f, 24.0);
    QVERIFY2(!f.canvas->typeOverlayImageForTest().isNull(), "the text shows again");
}

void TypeSizeScaleTest::tallNewTextCommits()
{
    const Fixture& f = *f_;
    setBarSize(f, 144.0);
    const int base = f.view->history_index();
    f.drag({QPointF(20, 30), QPointF(80, 50), QPointF(220, 66)});
    QTest::keyClicks(f.canvas, QStringLiteral("tall"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    QVERIFY2(f.committedOnce(base, "Horizontal Type"), "one Horizontal Type state");
    QCOMPARE(layerType(f).text, QStringLiteral("tall"));
}

void TypeSizeScaleTest::resizingHidesTheCommittedText_data()
{
    QTest::addColumn<bool>("paragraph");
    QTest::addColumn<bool>("word");
    QTest::newRow("point, caret") << false << false;
    QTest::newRow("point, word") << false << true;
    QTest::newRow("box, caret") << true << false;
    QTest::newRow("box, word") << true << true;
}

void TypeSizeScaleTest::resizingHidesTheCommittedText()
{
    QFETCH(bool, paragraph);
    QFETCH(bool, word);
    const Fixture& f = *f_;
    const auto ink = [&f]() {
        int n = 0;
        for (int y = 0; y < 300; ++y) {
            for (int x = 0; x < 400; ++x) {
                n += qGray(f.view->composite_argb(x, y)) < 128;
            }
        }
        return n;
    };
    setBarSize(f, 24.0);
    if (paragraph) {
        f.drag({QPointF(10, 30), QPointF(80, 50), QPointF(390, 290)});
    } else {
        f.drag({QPointF(10, 60)});
    }
    QTest::keyClicks(f.canvas, QStringLiteral("Lorem Ipsum"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    QVERIFY(ink() > 0);
    const QPointF at(layerRect(f, typeLayer(f)).left() + 20, paragraph ? 45 : 52);
    f.drag({at});
    if (word) {
        f.drag({at});
    }
    QVERIFY(typing(f));
    QVERIFY2(ink() == 0, "opening the edit hides the committed text");
    setBarSize(f, 96.0);
    QVERIFY2(typing(f) && ink() == 0, "resizing leaves no copy at the old size");
    QVERIFY(f.tools->textSession()->cancelText());
    QVERIFY2(ink() > 0, "cancelling shows it again");
}

PICTURA_QT_TEST_MAIN(TypeSizeScaleTest)
#include "tst_type_size_scale.moc"
