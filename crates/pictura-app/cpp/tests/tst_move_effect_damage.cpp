// A nudge or live move of a styled layer refreshes the move's damage, the
// layer's paint bounds before and after, not the document (#1956).

#include <QtTest/QtTest>
#include <QtTest/QSignalSpy>

#include <QtCore/QCoreApplication>
#include <QtCore/QList>
#include <QtCore/QRect>

#include <memory>

#include "frame.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_bridge.h"

#include "qt_test_support.h"

namespace {

constexpr quint32 kWhite = 0xffffffffu;

// The first damaged region outside `bounds`, "none" when nothing was
// damaged, or empty when every region lies inside.
QByteArray damageOutside(const QSignalSpy& damaged, const QRect& bounds)
{
    if (damaged.isEmpty()) {
        return QByteArrayLiteral("none");
    }
    for (const QList<QVariant>& region : damaged) {
        const QRect rect(region[0].toInt(), region[1].toInt(), region[2].toInt(),
                         region[3].toInt());
        if (!bounds.contains(rect)) {
            return QStringLiteral("%1 %2 %3x%4")
                .arg(rect.x())
                .arg(rect.y())
                .arg(rect.width())
                .arg(rect.height())
                .toLatin1();
        }
    }
    return {};
}

// A shadowed pixel is darker than the white background.
bool shadowed(const pictura::PictureView& view, int x, int y)
{
    return qRed(view.composite_argb(x, y)) < 200;
}

} // namespace

class MoveEffectDamageTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void nudgeDamagesOnlyThePaintBounds();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void MoveEffectDamageTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(800, 600);
    window_->show();
    QCoreApplication::processEvents();
}

// A 100×100 red square at (300, 300) whose hard black shadow falls 12 px
// below it, on an 800×600 white document.
void MoveEffectDamageTest::nudgeDamagesOnlyThePaintBounds()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("MoveEffectDamage"), 800, 600,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view);
    const int added = view->add_layer(0);
    QVERIFY(added >= 0);
    const QString path = QString::number(added);
    frame.selectLayerPath(path);
    QVERIFY(view->select_rect(300, 300, 100, 100, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, QColor(200, 0, 0).rgba(), -1, QStringLiteral("normal"),
                               100, false));
    view->deselect();
    for (const auto& [key, value] : {std::pair{"dropShadow.on", 1.0},
                                     {"dropShadow.useGlobalLight", 0.0},
                                     {"dropShadow.color", 0.0},
                                     {"dropShadow.opacity", 100.0},
                                     {"dropShadow.mode", 0.0},
                                     {"dropShadow.angle", 90.0},
                                     {"dropShadow.distance", 12.0},
                                     {"dropShadow.spread", 0.0},
                                     {"dropShadow.size", 0.0}}) {
        const QString field = QString::fromLatin1(key);
        if (!pictura::layer_style_set(*view, path, field, value)) {
            QCOMPARE(pictura::layer_style_value(*view, path, field), value);
        }
    }
    pictura::layer_style_commit(*view, QStringLiteral("Layer Style"));
    QTRY_VERIFY(shadowed(*view, 350, 405));

    // The first move trims the canvas-sized new layer to its square.
    QVERIFY(view->translate_layer(1, 0));
    QTRY_VERIFY(shadowed(*view, 351, 405));

    QSignalSpy nudged(view, &pictura::PictureView::regionDamaged);
    QVERIFY(view->translate_layer(10, 0));
    QTRY_VERIFY(!nudged.isEmpty());
    const QByteArray nudgedOutside = damageOutside(nudged, QRect(260, 260, 200, 200));
    QVERIFY2(nudgedOutside.isEmpty(), nudgedOutside.constData());
    QTRY_VERIFY(shadowed(*view, 405, 405));
    QCOMPARE(view->composite_argb(305, 405), kWhite);

    QSignalSpy live(view, &pictura::PictureView::regionDamaged);
    QVERIFY(view->move_preview(30, 0));
    QTRY_VERIFY(!live.isEmpty());
    const QByteArray liveOutside = damageOutside(live, QRect(260, 260, 230, 200));
    QVERIFY2(liveOutside.isEmpty(), liveOutside.constData());
    QTRY_VERIFY(shadowed(*view, 435, 405));
    QCOMPARE(view->composite_argb(315, 405), kWhite);
    frame.closeDocument(frame.activeDocumentIndex(), false);
}

PICTURA_QT_TEST_MAIN(MoveEffectDamageTest)
#include "tst_move_effect_damage.moc"
