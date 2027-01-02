#include "acr/acr_panels.h"
#include "acr/acr_settings.h"
#include "qt_test_support.h"

#include <QtCore/QTemporaryFile>
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtTest/QtTest>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTabWidget>

using namespace pictura;

namespace {
AcrSlider* slider(QWidget& panel, const QByteArray& key)
{
    return panel.findChild<AcrSlider*>(QString::fromLatin1(key));
}

QImage solid(QColor color)
{
    QImage image(80, 60, QImage::Format_RGB32);
    image.fill(color);
    return image;
}
} // namespace

class AcrPanelsTest : public QObject {
    Q_OBJECT

    pictura::test::ScopedStateHome home_;
private slots:
    void autoTone()
    {
        AcrSettings s = AcrSettings::decode(QStringLiteral("Temp=12;Shrp=70"));
        AcrBasicPanel panel(&s);
        auto* button = panel.findChild<QPushButton*>(QStringLiteral("acrAutoTone"));
        QVERIFY(button);
        panel.setSourceImage(solid(Qt::darkGray));
        button->click();
        const auto first = s.encode();
        button->click();
        QCOMPARE(s.encode(), first);
        panel.setSourceImage(solid(Qt::white));
        button->click();
        QVERIFY(s.encode() != first);
        QCOMPARE(s.intValue(acr::Temp), 12);
        QCOMPARE(s.intValue(acr::SharpenAmount), 70);
    }

    void panelCompare()
    {
        AcrSettings s = AcrSettings::decode(QStringLiteral("Shrp=37"));
        AcrDetailPanel panel(&s);
        panel.toggleDefaults();
        QVERIFY(s.raw(acr::SharpenAmount).isEmpty());
        s.setInt(acr::Tint, 7);
        panel.toggleDefaults();
        QCOMPARE(s.encode(), QStringLiteral("Shrp=37;Tint=7"));
    }

    void compareReplacement()
    {
        AcrSettings s = AcrSettings::decode(QStringLiteral("Shrp=37"));
        AcrDetailPanel panel(&s);
        panel.toggleDefaults();
        panel.clearToggleState();
        s.setInt(acr::SharpenAmount, 21);
        panel.reloadFromSettings();
        panel.toggleDefaults();
        QVERIFY(s.raw(acr::SharpenAmount).isEmpty());
        auto* amount = slider(panel, acr::SharpenAmount);
        amount->setValue(45);
        emit amount->valueChanged();
        panel.toggleDefaults();
        panel.toggleDefaults();
        QCOMPARE(s.intValue(acr::SharpenAmount), 45);
    }

    void dependentControls()
    {
        AcrSettings s;
        AcrDetailPanel detail(&s);
        AcrEffectsPanel effects(&s);
        QCOMPARE(slider(detail, acr::SharpenAmount)->value(), 0.0);
        QVERIFY(!slider(detail, acr::NoiseColorDetail)->isEnabled());
        QVERIFY(!slider(effects, acr::GrainSize)->isEnabled());
        s.setInt(acr::NoiseColor, 30);
        s.setInt(acr::PcvAmount, -20);
        detail.reloadFromSettings();
        effects.reloadFromSettings();
        QVERIFY(slider(detail, acr::NoiseColorDetail)->isEnabled());
        QVERIFY(slider(effects, acr::PcvHighlights)->isEnabled());
        s.setInt(acr::PcvStyle, 2);
        effects.reloadFromSettings();
        QVERIFY(!slider(effects, acr::PcvHighlights)->isEnabled());
    }

    void parametricPlot()
    {
        AcrSettings s;
        AcrToneCurvePanel panel(&s);
        panel.show();
        QCoreApplication::processEvents();
        auto* graph = panel.findChild<QWidget*>(QStringLiteral("acrCurveGraph"));
        QVERIFY(graph);
        const auto neutral = graph->grab().toImage();
        s.setInt(acr::ParamLights, 90);
        panel.reloadFromSettings();
        const auto lights = graph->grab().toImage();
        QVERIFY(lights != neutral);
        s.setInt(acr::SplitMid, 36);
        panel.reloadFromSettings();
        QVERIFY(lights != graph->grab().toImage());
        panel.restoreDefaults();
        QCOMPARE(graph->grab().toImage(), neutral);
    }

    void activeMix()
    {
        AcrSettings s = AcrSettings::decode(QStringLiteral("HA_R=10;GM_B=20"));
        AcrHslPanel panel(&s);
        auto* tabs = panel.findChild<QTabWidget*>();
        auto* check = panel.findChild<AcrCheck*>();
        QVERIFY(tabs && check);
        check->setChecked(true);
        QVERIFY(tabs->isHidden());
        s.setBool(acr::GrayScale, false);
        panel.reloadFromSettings();
        QVERIFY(!tabs->isHidden());
        QCOMPARE(s.intValue("HA_R"), 10);
        QCOMPARE(s.intValue("GM_B"), 20);
    }

    void inspectToning()
    {
        AcrSettings s;
        AcrSplitToningPanel panel(&s);
        panel.show();
        auto* hue = slider(panel, acr::ToningHighlightHue);
        QTest::mousePress(hue, Qt::LeftButton, Qt::AltModifier, QPoint(55, 27));
        QCOMPARE(AcrSettings::decode(panel.previewText()).intValue(acr::ToningHighlightSat), 100);
        QVERIFY(s.raw(acr::ToningHighlightSat).isEmpty());
        QTest::mouseRelease(hue, Qt::LeftButton, Qt::AltModifier, QPoint(55, 27));
        QCOMPARE(panel.previewText(), s.encode());
        auto* balance = slider(panel, acr::ToningBalance);
        QTest::mousePress(balance, Qt::LeftButton, Qt::AltModifier, QPoint(75, 27));
        QCOMPARE(AcrSettings::decode(panel.previewText()).intValue(acr::ToningShadowSat), 100);
        panel.hide();
        QCOMPARE(panel.previewText(), s.encode());
    }

    void translateIntervals()
    {
        AcrSettings s;
        AcrLensPanel panel(&s);
        panel.show();
        for (auto* range : panel.findChildren<AcrRangeSlider*>()) {
            const auto span = range->high() - range->low();
            QTest::mousePress(range, Qt::LeftButton, {}, QPoint(range->width() / 2, 27));
            const auto move = [range](int x) {
                const QPoint pos(x, 27);
                QMouseEvent event(QEvent::MouseMove, QPointF(pos), QPointF(range->mapToGlobal(pos)),
                                  Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(range, &event);
            };
            move(range->width() - 2);
            QCOMPARE(range->high(), 100.0);
            move(1);
            QTest::mouseRelease(range, Qt::LeftButton, {}, QPoint(1, 27));
            QCOMPARE(range->low(), 0.0);
            QCOMPARE(s.doubleValue(range->highKey()), span);
        }
    }

    void sourceBalance()
    {
        AcrSettings s;
        AcrBasicPanel raw(&s, nullptr, AcrAsShot{5300, 7});
        auto* wb = raw.findChild<AcrCombo*>(QString::fromLatin1(acr::WBal));
        wb->setValue(QStringLiteral("Daylight"));
        QVERIFY(s.intValue(acr::Temp) > 2000);
        wb->setValue(QStringLiteral("As Shot"));
        QCOMPARE(s.intValue(acr::Temp), 5300);
        s.setInt(acr::Temp, 6050);
        raw.setAsShot({6500, 0}, true);
        auto* relative = slider(raw, acr::Temp);
        QCOMPARE(relative->value(), -10.0);
        QCOMPARE(s.intValue(acr::Temp), 6050);
        QVERIFY(wb->findChild<QComboBox*>()->findText(QStringLiteral("Daylight")) < 0);
        relative->setValue(10);
        emit relative->valueChanged();
        QCOMPARE(s.intValue(acr::Temp), 10850);
        raw.reloadFromSettings();
        QCOMPARE(relative->value(), 10.0);
        raw.setAsShot({5300,7});
        QCOMPARE(relative->value(), 10850.0);
        wb->setValue(QStringLiteral("Daylight"));
        QCOMPARE(s.intValue(acr::Temp), 5500);
        AcrSettings rendered;
        AcrBasicPanel filter(&rendered);
        filter.setSourceImage(solid(QColor(160, 120, 80)));
        auto* processed = filter.findChild<AcrCombo*>(QString::fromLatin1(acr::WBal));
        QVERIFY(processed->findChild<QComboBox*>()->findText(QStringLiteral("Daylight")) < 0);
        processed->setValue(QStringLiteral("Auto"));
        QVERIFY(rendered.intValue(acr::Temp) < 0);
    }

    void profileImport()
    {
        AcrSettings s;
        AcrBasicPanel panel(&s);
        QTemporaryFile file;
        QVERIFY(file.open());
        file.write(R"({"version":1,"name":"Warm","rgb":[120,100,90]})");
        file.close();
        QVERIFY(panel.importProfile(file.fileName()));
        s.setInt("PkPA", 70);
        panel.reloadFromSettings();
        QCOMPARE(slider(panel, "PkPA")->value(), 70.0);
        const auto saved = s.encode();
        QTemporaryFile malformed;
        QVERIFY(malformed.open());
        malformed.write(R"({"version":1,"name":"Invalid","rgb":[250,100,80]})");
        malformed.close();
        QVERIFY(!panel.importProfile(malformed.fileName()));
        QCOMPARE(s.encode(), saved);
        QCOMPARE(s.intValue("PkPR"), 120);
    }

    void lensImport()
    {
        AcrSettings s;
        AcrLensPanel lens(&s, nullptr, true);
        QTemporaryFile file;
        QVERIFY(file.open());
        file.write(
            R"({"version":1,"make":"Example","model":"35mm","distortion":-20,"vignette":15})");
        file.close();
        QVERIFY(lens.importProfile(file.fileName()));
        QCOMPARE(s.intValue("PkLD"), -20);
        lens.sampleFringe(Qt::magenta);
        QVERIFY(s.intValue(acr::DefringePurpleAmount) > 0);
        QCOMPARE(s.intValue(acr::DefringePurpleHueHi) - s.intValue(acr::DefringePurpleHueLo), 10);
    }

    void guideAndProcess()
    {
        AcrSettings s;
        AcrTransformPanel transform(&s);
        auto image = solid(Qt::black);
        QPainter p(&image);
        p.setPen(Qt::white);
        p.drawLine(1, 15, 78, 24);
        p.end();
        transform.setSourceImage(image);
        transform.findChild<QComboBox*>()->setCurrentIndex(2);
        QVERIFY(s.doubleValue(acr::PerspectiveRotate) != 0);
        transform.setGuides({QLineF(0.1, 0, 0.2, 1), QLineF(0.9, 0, 0.8, 1)});
        QVERIFY(s.intValue(acr::PerspectiveVertical) != 0);
        AcrCalibrationPanel calibration(&s);
        auto* process = calibration.findChild<QComboBox*>(QStringLiteral("acrProcess"));
        process->setCurrentIndex(4);
        calibration.reloadFromSettings();
        QCOMPARE(s.intValue(acr::ProcessVersion), 2018);
        QCOMPARE(process->currentIndex(), 4);
    }
};

PICTURA_QT_TEST_MAIN(AcrPanelsTest)
#include "tst_acr_panels.moc"
