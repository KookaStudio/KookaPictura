#include <QtTest/QtTest>

#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtGui/QImage>

#include "icons.h"
#include "tool_hint_bar.h"

class ToolHintBarTest : public QObject {
    Q_OBJECT

private slots:
    void directionButtonsUseBundledChevrons();
};

void ToolHintBarTest::directionButtonsUseBundledChevrons()
{
    pictura::ToolHintBar bar;
    bar.setHints(pictura::toolHintEntries(pictura::ToolId::Move), QString());
    QCOMPARE(bar.chevronCountForTest(0), 4);
    QCOMPARE(bar.chevronDirectionsForTest(), QStringLiteral("ULDR"));

    // U L D R: up/left are the right/down assets turned 180 degrees.
    QCOMPARE(bar.chevronAssetForTest(0), QStringLiteral("layers.disclosureDown"));
    QVERIFY2(bar.chevronFlippedForTest(0), "up is a flipped chevron-down");
    QCOMPARE(bar.chevronAssetForTest(1), QStringLiteral("layers.disclosureRight"));
    QVERIFY2(bar.chevronFlippedForTest(1), "left is a flipped chevron-right");
    QCOMPARE(bar.chevronAssetForTest(2), QStringLiteral("layers.disclosureDown"));
    QVERIFY2(!bar.chevronFlippedForTest(2), "down is not flipped");
    QCOMPARE(bar.chevronAssetForTest(3), QStringLiteral("layers.disclosureRight"));
    QVERIFY2(!bar.chevronFlippedForTest(3), "right is not flipped");

    for (int i = 0; i < 4; ++i) {
        const QImage glyph = pictura::icon(bar.chevronAssetForTest(i), QColor(Qt::white))
                                 .pixmap(16, 16).toImage();
        QVERIFY(!glyph.isNull());
        bool hasTintedPixel = false;
        for (int y = 0; y < glyph.height(); ++y) {
            for (int x = 0; x < glyph.width(); ++x) {
                const QColor pixel = glyph.pixelColor(x, y);
                hasTintedPixel |= pixel.alpha() > 0 && pixel.rgb() == QColor(Qt::white).rgb();
            }
        }
        QVERIFY(hasTintedPixel);
    }
}

#include "qt_test_support.h"

PICTURA_QT_TEST_MAIN(ToolHintBarTest)
#include "tst_tool_hint_bar.moc"
