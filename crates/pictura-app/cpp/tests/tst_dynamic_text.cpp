// CC Dynamic Text on shapes and paths (#1519) and Block (#1683): the
// options-bar shape menu, the Properties section, auto-fitted size through
// edits and transforms, None, and a Type click on the selected shape layer's
// path.

#include <QtTest/QtTest>

#include "api/transform_api.h"
#include "api/type_api.h"
#include "options_bar.h"
#include "panels/character_panel.h"
#include "panels/properties_panel.h"
#include "selftest_paint_fixture.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include <memory>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;
using pictura::type_api::DynamicPosition;
using pictura::type_api::DynamicSetting;
using pictura::type_api::DynamicShape;

const QString kFont = QStringLiteral("Liberation Sans");

QImage seed()
{
    QImage image(420, 320, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

// Commit `text` at (40, 160), as point type or on the path `pathPoints` (one
// cubic segment per `;`), and make it the current layer.
QString addType(Fixture& f, const QString& text, const QString& pathPoints = QString())
{
    pictura::TypeSetting setting{};
    setting.x = 40.0;
    setting.y = 160.0;
    setting.xx = 1.0;
    setting.yy = 1.0;
    if (!pathPoints.isEmpty()) {
        setting.path_kind = 1;
        setting.path_points = pathPoints;
    }
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 36.0;
    const QString path = pictura::type_api::commitLayer(
        *f.view, {text, kFont, setting, character, pictura::type_api::defaultParagraphSetting()});
    f.frame.selectLayerPath(path);
    f.frame.refresh();
    return path;
}

pictura::type_api::LayerType layer(const Fixture& f, const QString& path)
{
    return pictura::type_api::readLayer(*f.view, path);
}

double size(const Fixture& f, const QString& path)
{
    return layer(f, path).spec.character.size;
}

QToolButton* dynamicButton(pictura::PicturaMainWindow& frame)
{
    auto* bar = frame.findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    return bar ? bar->pageForTest(pictura::ToolId::HorizontalType)
                     ->findChild<QToolButton*>(QStringLiteral("optionsDynamicText"))
               : nullptr;
}

QAction* shapeAction(pictura::PicturaMainWindow& frame, DynamicShape shape)
{
    QToolButton* button = dynamicButton(frame);
    return button && button->menu() ? button->menu()->actions().value(int(shape)) : nullptr;
}

// Choose `shape` from the options-bar menu, as a click would.
bool chooseShape(Fixture& f, DynamicShape shape)
{
    f.frame.setActiveTool(pictura::ToolId::HorizontalType);
    f.frame.refresh();
    QAction* action = shapeAction(f.frame, shape);
    if (!action || !action->isEnabled() || !dynamicButton(f.frame)->isEnabled()) {
        return false;
    }
    action->trigger();
    f.frame.refresh();
    return true;
}

double pathWidth(const Fixture& f, const QString& path)
{
    double left = 1e9;
    double right = -1e9;
    const QStringList segments
        = layer(f, path).spec.setting.path_points.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString& segment : segments) {
        const QStringList values = segment.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (int i = 0; i + 1 < values.size(); i += 2) {
            left = std::min(left, values[i].toDouble());
            right = std::max(right, values[i].toDouble());
        }
    }
    return right - left;
}

QRectF layerRect(const Fixture& f, const QString& path)
{
    const QStringList r
        = pictura::transform_api::layerRect(*f.view, path).toString().split(QLatin1Char(' '));
    return r.size() == 4 ? QRectF(QPointF(r[0].toDouble(), r[1].toDouble()),
                                  QPointF(r[2].toDouble(), r[3].toDouble()))
                         : QRectF();
}

double boxWidth(const Fixture& f, const QString& path)
{
    const pictura::TypeSetting s = layer(f, path).spec.setting;
    return s.box_right - s.box_left;
}

} // namespace

class DynamicTextTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void optionsMenuAppliesCircle();
    void onPathKeepsPath();
    void typingRefitsSize();
    void characterSizeDisabled();
    void propertiesSectionEdits();
    void transformRefits();
    void noneKeepsPath();
    void shapeLayerClickStartsPathType();
    void optionsMenuAppliesBlock();
    void blockTypingRefits();
    void blockPropertiesGaps();
    void blockTransformRefits();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void DynamicTextTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

void DynamicTextTest::optionsMenuAppliesCircle()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_circle"));
    QVERIFY2(f.ok(), "dynamic fixture");
    const QString path = addType(f, QStringLiteral("Round and round"));
    QCOMPARE(layer(f, path).spec.setting.path_kind, 0);
    const int base = f.view->history_index();
    QVERIFY2(chooseShape(f, DynamicShape::Circle), "Circle is offered for point type");
    QVERIFY2(f.committedOnce(base, "Dynamic Text"), "one Dynamic Text state");
    const pictura::TypeSetting s = layer(f, path).spec.setting;
    QCOMPARE(s.path_kind, 1);
    QVERIFY(s.path_closed);
    QCOMPARE(s.dynamic_shape, int(DynamicShape::Circle));
    QVERIFY2(shapeAction(*window_, DynamicShape::Circle)->isChecked(), "the menu shows Circle");
    QVERIFY(f.view->undo());
    QCOMPARE(layer(f, path).spec.setting.path_kind, 0);
    QCOMPARE(layer(f, path).spec.setting.dynamic_shape, 0);
}

void DynamicTextTest::onPathKeepsPath()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_on_path"));
    QVERIFY2(f.ok(), "dynamic fixture");
    addType(f, QStringLiteral("Point type"));
    window_->setActiveTool(pictura::ToolId::HorizontalType);
    window_->refresh();
    QVERIFY(dynamicButton(*window_) && dynamicButton(*window_)->isEnabled());
    QVERIFY2(!shapeAction(*window_, DynamicShape::OnPath)->isEnabled(),
             "On Path needs on-path type");

    const QString line = QStringLiteral("20 200 120 200 260 200 380 200");
    const QString path = addType(f, QStringLiteral("Along the line"), line);
    const QString before = layer(f, path).spec.setting.path_points;
    const int base = f.view->history_index();
    QVERIFY2(chooseShape(f, DynamicShape::OnPath), "On Path is offered for path type");
    QVERIFY(f.committedOnce(base, "Dynamic Text"));
    const pictura::TypeSetting s = layer(f, path).spec.setting;
    QCOMPARE(s.dynamic_shape, int(DynamicShape::OnPath));
    QCOMPARE(s.path_points, before);
}

void DynamicTextTest::typingRefitsSize()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_typing"));
    QVERIFY2(f.ok(), "dynamic fixture");
    const QString path = addType(f, QStringLiteral("Arch"));
    QVERIFY(chooseShape(f, DynamicShape::Arch));
    const double before = size(f, path);

    window_->setActiveTool(pictura::ToolId::HorizontalType);
    const QRectF rect = layerRect(f, path);
    QVERIFY(rect.isValid());
    f.drag({rect.center()});
    QVERIFY2(f.tools->textSession() && f.tools->textSession()->textActive(),
             "a click on the dynamic type reopens it");
    QTest::keyClick(f.canvas, Qt::Key_End);
    QTest::keyClicks(f.canvas, QStringLiteral(" over the top"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    window_->setActiveTool(pictura::ToolId::Move);
    const pictura::type_api::LayerType after = layer(f, path);
    QCOMPARE(after.spec.text, QStringLiteral("Arch over the top"));
    QCOMPARE(after.spec.setting.dynamic_shape, int(DynamicShape::Arch));
    QVERIFY2(after.spec.character.size < before, "more text fits at a smaller size");
}

void DynamicTextTest::characterSizeDisabled()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_size"));
    QVERIFY2(f.ok(), "dynamic fixture");
    auto* panel = window_->findChild<pictura::CharacterPanel*>();
    QVERIFY(panel);
    const QString plain = addType(f, QStringLiteral("Plain"));
    const QString dynamic = addType(f, QStringLiteral("Dynamic"));
    QVERIFY(chooseShape(f, DynamicShape::Bow));
    window_->setActiveTool(pictura::ToolId::Move);
    window_->selectLayerPath(dynamic);
    panel->refresh();
    QVERIFY2(!panel->sizeFieldForTest()->isEnabled(), "a dynamic layer's size is computed");
    window_->selectLayerPath(plain);
    panel->refresh();
    QVERIFY2(panel->sizeFieldForTest()->isEnabled(), "plain type's size is editable");
}

void DynamicTextTest::propertiesSectionEdits()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_properties"));
    QVERIFY2(f.ok(), "dynamic fixture");
    auto* panel
        = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    QVERIFY(panel);
    const QString path = addType(f, QStringLiteral("Properties"));
    panel->refresh();
    pictura::DynamicTextSection* section = panel->dynamicTextForTest();
    QVERIFY(section);
    QVERIFY2(!section->isHidden(), "shown for a type layer");
    QVERIFY2(!section->positionForTest()->isEnabled(), "Position waits for a shape");

    int base = f.view->history_index();
    section->shapeForTest()->setCurrentIndex(int(DynamicShape::Circle));
    emit section->shapeForTest()->activated(int(DynamicShape::Circle));
    QVERIFY(f.committedOnce(base, "Dynamic Text"));
    QVERIFY(section->positionForTest()->isEnabled());

    base = f.view->history_index();
    section->positionForTest()->setCurrentIndex(int(DynamicPosition::Below));
    emit section->positionForTest()->activated(int(DynamicPosition::Below));
    QVERIFY(f.committedOnce(base, "Dynamic Text"));

    base = f.view->history_index();
    section->reverseForTest()->click();
    QVERIFY(f.committedOnce(base, "Dynamic Text"));

    const DynamicSetting dynamic = pictura::type_api::layerDynamic(*f.view, path);
    QCOMPARE(dynamic.shape, DynamicShape::Circle);
    QCOMPARE(dynamic.position, DynamicPosition::Below);
    QVERIFY(dynamic.reverse);

    window_->selectLayerPath(QStringLiteral("0"));
    panel->refresh();
    QVERIFY2(section->isHidden(), "hidden for a pixel layer");
    base = f.view->history_index();
    section->reverseForTest()->click();
    QCOMPARE(f.view->history_index(), base);
    QVERIFY(pictura::type_api::layerDynamic(*f.view, path).reverse);
}

void DynamicTextTest::transformRefits()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_transform"));
    QVERIFY2(f.ok(), "dynamic fixture");
    const QString path = addType(f, QStringLiteral("Ring"));
    QVERIFY(chooseShape(f, DynamicShape::Circle));
    window_->setActiveTool(pictura::ToolId::Move);
    const double sizeBefore = size(f, path);
    const double widthBefore = pathWidth(f, path);
    const QRectF rect = layerRect(f, path);
    QVERIFY(rect.isValid());
    const double y = rect.center().y();
    QVERIFY(f.view->begin_free_transform(path));
    QVERIFY(f.view->transform_press(rect.right(), y, 1.0, false, false) >= 0);
    f.view->transform_move(rect.right() + rect.width() / 2.0, y, 1.0, false, false);
    f.view->transform_release();
    QVERIFY(f.view->commit_transform());
    const pictura::type_api::LayerType after = layer(f, path);
    QVERIFY(after.isType);
    QCOMPARE(after.spec.setting.dynamic_shape, int(DynamicShape::Circle));
    QVERIFY2(pathWidth(f, path) > widthBefore * 1.2, "the path grows");
    QVERIFY2(after.spec.character.size > sizeBefore, "the size refits the longer path");
}

void DynamicTextTest::noneKeepsPath()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_none"));
    QVERIFY2(f.ok(), "dynamic fixture");
    const QString path = addType(f, QStringLiteral("Bowed"));
    QVERIFY(chooseShape(f, DynamicShape::Bow));
    const pictura::type_api::LayerType bow = layer(f, path);
    const int base = f.view->history_index();
    QVERIFY(chooseShape(f, DynamicShape::None));
    QVERIFY(f.committedOnce(base, "Dynamic Text"));
    const pictura::type_api::LayerType plain = layer(f, path);
    QCOMPARE(plain.spec.setting.dynamic_shape, 0);
    QCOMPARE(plain.spec.setting.path_kind, 1);
    QCOMPARE(plain.spec.setting.path_points, bow.spec.setting.path_points);
    QVERIFY(std::abs(plain.spec.character.size - bow.spec.character.size) < 1e-6);
}

void DynamicTextTest::shapeLayerClickStartsPathType()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_shape_click"));
    QVERIFY2(f.ok(), "dynamic fixture");
    window_->setActiveTool(pictura::ToolId::Ellipse);
    for (auto* mode : window_->findChildren<QComboBox*>(QStringLiteral("optionsShapeMode"))) {
        mode->setCurrentIndex(0);
    }
    const int layersBefore = f.view->layer_count();
    f.drag({QPointF(60, 60), QPointF(130, 110), QPointF(200, 160)});
    QCOMPARE(f.view->layer_count(), layersBefore + 1);
    const QString shape = QString::number(layersBefore);
    window_->selectLayerPath(shape);
    window_->refresh();
    const QImage shapeBefore = f.view->layer_thumbnail(shape.toInt(), 128);

    window_->setActiveTool(pictura::ToolId::HorizontalType);
    f.drag({QPointF(60, 110)});
    QVERIFY2(f.tools->textSession() && f.tools->textSession()->textActive(), "path session");
    QTest::keyClicks(f.canvas, QStringLiteral("Around"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    window_->setActiveTool(pictura::ToolId::Move);

    QCOMPARE(f.view->layer_count(), layersBefore + 2);
    QString added;
    for (int i = 0; i < f.view->layer_count(); ++i) {
        if (layer(f, QString::number(i)).isType) {
            added = QString::number(i);
        }
    }
    QVERIFY(!added.isEmpty());
    const pictura::TypeSetting s = layer(f, added).spec.setting;
    QCOMPARE(s.path_kind, 1);
    QVERIFY(s.path_closed);
    QCOMPARE(f.view->layer_thumbnail(shape.toInt(), 128), shapeBefore);
}

void DynamicTextTest::optionsMenuAppliesBlock()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_block"));
    QVERIFY2(f.ok(), "dynamic fixture");
    const QString path = addType(f, QStringLiteral("Stack these words"));
    const int base = f.view->history_index();
    QVERIFY2(chooseShape(f, DynamicShape::Block), "Block is offered for horizontal type");
    QVERIFY2(f.committedOnce(base, "Dynamic Text"), "one Dynamic Text state");
    const pictura::TypeSetting s = layer(f, path).spec.setting;
    QVERIFY(s.boxed);
    QCOMPARE(s.path_kind, 0);
    QCOMPARE(s.dynamic_shape, int(DynamicShape::Block));
    QCOMPARE(s.block_word_gap, 25.0);
    QVERIFY2(shapeAction(*window_, DynamicShape::Block)->isChecked(), "the menu shows Block");
    auto* panel = window_->findChild<pictura::CharacterPanel*>();
    QVERIFY(panel);
    panel->refresh();
    QVERIFY2(!panel->sizeFieldForTest()->isEnabled(), "a Block layer's size is computed");
    QVERIFY(f.view->undo());
    QVERIFY(!layer(f, path).spec.setting.boxed);
    QCOMPARE(layer(f, path).spec.setting.dynamic_shape, 0);
}

void DynamicTextTest::blockTypingRefits()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_block_typing"));
    QVERIFY2(f.ok(), "dynamic fixture");
    const QString path = addType(f, QStringLiteral("Big"));
    QVERIFY(chooseShape(f, DynamicShape::Block));
    const double before = size(f, path);

    window_->setActiveTool(pictura::ToolId::HorizontalType);
    const QRectF rect = layerRect(f, path);
    QVERIFY(rect.isValid());
    f.drag({rect.center()});
    QVERIFY2(f.tools->textSession() && f.tools->textSession()->textActive(),
             "a click on the Block type reopens it");
    QTest::keyClick(f.canvas, Qt::Key_End);
    QTest::keyClicks(f.canvas, QStringLiteral(" words keep coming"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    window_->setActiveTool(pictura::ToolId::Move);
    const pictura::type_api::LayerType after = layer(f, path);
    QCOMPARE(after.spec.text, QStringLiteral("Big words keep coming"));
    QCOMPARE(after.spec.setting.dynamic_shape, int(DynamicShape::Block));
    QVERIFY2(after.spec.character.size < before, "more words fit at a smaller size");
}

void DynamicTextTest::blockPropertiesGaps()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_block_properties"));
    QVERIFY2(f.ok(), "dynamic fixture");
    auto* panel
        = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    QVERIFY(panel);
    const QString path = addType(f, QStringLiteral("Gaps between words"));
    panel->refresh();
    pictura::DynamicTextSection* section = panel->dynamicTextForTest();
    QVERIFY(section);
    QVERIFY2(!section->wordGapForTest()->isEnabled(), "Word Gap waits for Block");

    int base = f.view->history_index();
    section->shapeForTest()->setCurrentIndex(int(DynamicShape::Block));
    emit section->shapeForTest()->activated(int(DynamicShape::Block));
    QVERIFY(f.committedOnce(base, "Dynamic Text"));
    QVERIFY(section->wordGapForTest()->isEnabled());
    QVERIFY(section->lineGapForTest()->isEnabled());
    QVERIFY2(!section->positionForTest()->isEnabled(), "Position is for path shapes");
    QVERIFY2(!section->reverseForTest()->isEnabled(), "Reverse is for path shapes");

    base = f.view->history_index();
    section->wordGapForTest()->setValue(60);
    emit section->wordGapForTest()->editingFinished();
    QVERIFY(f.committedOnce(base, "Dynamic Text"));

    base = f.view->history_index();
    section->lineGapForTest()->setValue(10);
    emit section->lineGapForTest()->editingFinished();
    QVERIFY(f.committedOnce(base, "Dynamic Text"));

    const DynamicSetting dynamic = pictura::type_api::layerDynamic(*f.view, path);
    QCOMPARE(dynamic.shape, DynamicShape::Block);
    QCOMPARE(dynamic.wordGap, 60.0);
    QCOMPARE(dynamic.lineGap, 10.0);
}

void DynamicTextTest::blockTransformRefits()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_dynamic_block_transform"));
    QVERIFY2(f.ok(), "dynamic fixture");
    const QString path = addType(f, QStringLiteral("Grow"));
    QVERIFY(chooseShape(f, DynamicShape::Block));
    window_->setActiveTool(pictura::ToolId::Move);
    const double sizeBefore = size(f, path);
    const double widthBefore = boxWidth(f, path);
    const QRectF rect = layerRect(f, path);
    QVERIFY(rect.isValid());
    QVERIFY(f.view->begin_free_transform(path));
    QVERIFY(f.view->transform_press(rect.right(), rect.bottom(), 1.0, false, false) >= 0);
    f.view->transform_move(rect.right() + rect.width() / 2.0,
                           rect.bottom() + rect.height() / 2.0, 1.0, false, false);
    f.view->transform_release();
    QVERIFY(f.view->commit_transform());
    const pictura::type_api::LayerType after = layer(f, path);
    QVERIFY(after.isType);
    QCOMPARE(after.spec.setting.dynamic_shape, int(DynamicShape::Block));
    QVERIFY2(boxWidth(f, path) > widthBefore * 1.2, "the box grows");
    QVERIFY2(after.spec.character.size > sizeBefore, "the lines refit the larger box");
}

PICTURA_QT_TEST_MAIN(DynamicTextTest)
#include "tst_dynamic_text.moc"
