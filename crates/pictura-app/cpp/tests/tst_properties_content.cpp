#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"
#include "frame.h"
#include "levels_dialog.h"
#include "panels/adjustment_controls.h"
#include "panels/curve_widget.h"
#include "panels/layers_panel_test_access.h"
#include "panels/properties_panel.h"
#include "panels/ramp_slider.h"
#include "qt_test_support.h"

#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtGui/QPixmap>
#include <QtTest/QtTest>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <algorithm>
#include <array>
#include <utility>
#include <memory>

class PropertiesContentTest : public QObject {
    Q_OBJECT

private:
    pictura::test::ScopedStateHome home_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::PropertiesPanel* panel_ = nullptr;
    pictura::AdjustmentControls* controls_ = nullptr;

    bool open(const char* kind)
    {
        if (window_->activeDocumentIndex() >= 0)
            window_->closeDocument(window_->activeDocumentIndex(), false);
        if (!window_->newDocument(QStringLiteral("Properties"), 16, 16, QStringLiteral("rgb"),
                                  8, QStringLiteral("white"))) return false;
        view_ = window_->activeView();
        auto* layers = window_->findChild<pictura::LayersPanel*>();
        if (!layers || !view_ || !view_->add_adjustment(QString::fromLatin1(kind))) return false;
        layers->setView(view_);
        panel_->setView(view_);
        for (int i = 0; i < pictura::layers_api::rowCount(*view_); ++i) {
            const auto row = pictura::layers_api::rowAt(*view_, i);
            if (!row.hasAdjustment) continue;
            if (!layersTest(*layers).selectRowForTest(row.path)) return false;
            view_->set_presented_view(0, 0, 0, 16, 16);
            panel_->refresh();
            return panel_->currentPath() == row.path && controls_->isVisibleTo(panel_);
        }
        return false;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(home_.isValid());
        window_ = pictura::test::makeMainWindow();
        QVERIFY(window_);
        panel_ = window_->findChild<pictura::PropertiesPanel*>();
        QVERIFY(panel_);
        controls_ = panel_->findChild<pictura::AdjustmentControls*>();
        QVERIFY(controls_);
    }

    void cleanup()
    {
        if (window_->activeDocumentIndex() >= 0)
            window_->closeDocument(window_->activeDocumentIndex(), false);
    }

    void compactAdjustmentPages()
    {
        for (auto* kind : {"brightness-contrast", "levels", "curves", "gradient-map", "exposure",
                           "vibrance", "hue-saturation", "color-balance", "black-white",
                           "photo-filter", "channel-mixer", "color-lookup", "posterize",
                           "invert", "threshold", "selective-color"}) {
            QVERIFY2(open(kind), kind);
            const auto before = adjustment_block(*view_, panel_->currentPath());
            panel_->resize(280, 420);
            panel_->refresh();
            QVERIFY2(controls_->minimumSizeHint().width() <= 250, kind);
            for (auto* spin : controls_->findChildren<QDoubleSpinBox*>()) {
                if (!spin->isVisibleTo(controls_)) continue;
                QCOMPARE(spin->buttonSymbols(), QAbstractSpinBox::NoButtons);
                QVERIFY(!spin->accessibleName().isEmpty());
            }
            const auto after = adjustment_block(*view_, panel_->currentPath());
            QCOMPARE(before.size(), after.size());
            QVERIFY(std::equal(before.begin(), before.end(), after.begin()));
            if (auto* filter = controls_->findChild<QComboBox*>(QStringLiteral("propertiesPhotoFilter"))) {
                QVERIFY(filter->count() >= 4);
                const int history = view_->history_count();
                filter->setCurrentIndex(3);
                emit filter->activated(3);
                QCOMPARE(view_->history_count(), history + 1);
            }
            if (auto* method = qobject_cast<QComboBox*>(controls_->controlForTest(QStringLiteral("method")))) {
                const auto radios = method->parentWidget()->findChildren<QRadioButton*>();
                QCOMPARE(radios.size(), 2);
                radios.last()->click();
                QCOMPARE(method->currentIndex(), 1);
            }
        }
    }

    void coloredTracks()
    {
        for (const auto& [kind, key] : {std::pair{"hue-saturation", "hue"},
                                         std::pair{"color-balance", "shadows.cyanRed"},
                                         std::pair{"black-white", "reds"},
                                         std::pair{"channel-mixer", "0.red"}}) {
            QVERIFY(open(kind));
            auto* slider = qobject_cast<pictura::RampSlider*>(panel_->controlForTest(QString::fromLatin1(key)));
            QVERIFY(slider);
            slider->resize(210, 15);
            const QImage band = slider->grab().toImage();
            const auto left = band.pixelColor(band.width() / 4, band.height() / 10);
            const auto right = band.pixelColor(3 * band.width() / 4, band.height() / 10);
            QVERIFY2(left != right && qMax(left.saturation(), right.saturation()) > 60, kind);
        }
    }

    void tonalEditors()
    {
        QVERIFY(open("levels"));
        auto* strip = controls_->findChild<pictura::LevelsStrip*>(QStringLiteral("propertiesLevelsHistogram"));
        QVERIFY(strip);
        std::array<int, 256> bins{};
        bins.front() = bins.back() = 100;
        strip->setBins(bins);
        const auto plot = strip->grab().toImage();
        const int y = plot.height() / 2;
        const int inset = pictura::LevelsStrip::kInset;
        QCOMPARE(plot.pixelColor(inset, y), strip->palette().text().color());
        QCOMPARE(plot.pixelColor(plot.width() - inset - 1, y), strip->palette().text().color());
        QCOMPARE(plot.pixelColor(plot.width() / 2, y), strip->palette().base().color());
        auto* input = controls_->findChild<pictura::TriangleSlider*>(QStringLiteral("propertiesLevelsInput"));
        auto* black = controls_->findChild<QDoubleSpinBox*>(QStringLiteral("adjustmentField.inputBlack"));
        QVERIFY(input && black && black->isVisibleTo(controls_));
        black->setValue(32);
        QCOMPARE(input->value(0), 32);
        panel_->commitForTest();
        QVERIFY(open("curves"));
        auto* graph = controls_->findChild<pictura::CurveWidget*>();
        auto* output = controls_->findChild<QSpinBox*>(QStringLiteral("adjustmentCurveOutput"));
        QVERIFY(graph && output && graph->selectTone(128));
        output->setValue(150);
        QCOMPARE(qRound(graph->points()[graph->selected()].y() * 255), 150);
        QVERIFY(open("threshold"));
        auto* field = controls_->findChild<QDoubleSpinBox*>(QStringLiteral("adjustmentField.level"));
        auto* histogram = controls_->findChild<QWidget*>(QStringLiteral("thresholdHistogram"));
        QVERIFY(field && histogram && histogram->minimumHeight() >= 96);
        field->setValue(97);
        panel_->commitForTest();
        panel_->refresh();
        QCOMPARE(field->value(), 97.0);
    }

    void gradientMapEditing()
    {
        QVERIFY(open("gradient-map"));
        auto* reverse = controls_->findChild<QCheckBox*>(QStringLiteral("gradientMapReverse"));
        auto* dither = controls_->findChild<QCheckBox*>(QStringLiteral("gradientMapDither"));
        auto* picker = controls_->findChild<QToolButton*>(QStringLiteral("gradientMapPresets"));
        QVERIFY(reverse && dither && picker && picker->menu());
        QVERIFY(!dither->isEnabled() && !dither->toolTip().isEmpty());
        const int before = view_->history_count();
        reverse->click();
        const auto block = adjustment_block(*view_, panel_->currentPath());
        QVERIFY(pictura::gradient_map_reverse({block.data(), block.size()}));
        QCOMPARE(view_->history_count(), before + 1);
        const auto presets = picker->menu()->actions();
        QVERIFY(presets.size() >= 2);
        presets.last()->trigger();
        QCOMPARE(view_->history_count(), before + 2);
        QVERIFY(reverse->isChecked());
    }
};

PICTURA_QT_TEST_MAIN(PropertiesContentTest)
#include "tst_properties_content.moc"
