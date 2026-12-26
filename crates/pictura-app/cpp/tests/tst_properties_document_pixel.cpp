#include "icons.h"
#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "canvas_ruler.h"
#include "commands.h"
#include "frame.h"
#include "panels/layers_panel_test_access.h"
#include "panels/properties_panel.h"
#include "panels/properties_pixel_layer.h"
#include "qt_test_support.h"
#include "tools.h"

#include <QtGui/QAction>
#include <QtTest/QtTest>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

class PropertiesDocumentPixelTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        QVERIFY(stateHome_.isValid());
        window_ = pictura::test::makeMainWindow();
        QVERIFY(window_);
        QVERIFY(window_->newDocument(QStringLiteral("Properties"), 32, 24,
                                     QStringLiteral("rgb"), 8, QStringLiteral("white")));
        view_ = window_->activeView();
        panel_ = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
        QVERIFY(view_ && panel_);
    }

    void cleanup()
    {
        if (window_) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
            window_.reset();
        }
    }

    void selectedBackgroundShowsDocument()
    {
        const auto path = QStringLiteral("0");
        QVERIFY(view_->background_from_layer(path));
        view_->set_active_layer(path);
        panel_->setView(view_);
        QCOMPARE(layer_selection_anchor(*view_), path);
        QCOMPARE(panel_->messageForTest(), QStringLiteral("Document"));
        QVERIFY(panel_->canvasWidthForTest()->isVisibleTo(panel_));
        QVERIFY(!panel_->pixelLayerForTest()->isVisibleTo(panel_));
        QVERIFY(!panel_->maskTabForTest()->isVisibleTo(panel_));
    }

    void sectionFocus()
    {
        view_->set_active_layer(QString());
        panel_->setView(view_);
        for (auto* name : {"propertiesCanvasHeader", "propertiesTransformHeader",
                           "propertiesAlignHeader", "propertiesGuidesHeader"}) {
            auto* header = panel_->findChild<QToolButton*>(QString::fromLatin1(name));
            QVERIFY2(header, name);
            QCOMPARE(header->focusPolicy(), Qt::TabFocus);
        }
        auto* canvas = panel_->findChild<QToolButton*>(QStringLiteral("propertiesCanvasHeader"));
        QTest::keyClick(canvas, Qt::Key_Space);
        QVERIFY(!panel_->canvasWidthForTest()->isVisibleTo(panel_));
        canvas->click();
        QVERIFY(panel_->canvasWidthForTest()->isVisibleTo(panel_));
    }

    void documentIcons()
    {
        view_->set_active_layer(QString());
        panel_->setView(view_);
        using namespace pictura::command_ids;
        const struct { const char* name; const char* id; } cases[] = {
            {"propertiesPictureTab", "properties.document"},
            {"propertiesPortrait", "properties.portrait"},
            {"propertiesLandscape", "properties.landscape"},
            {ViewRulers, "properties.rulers"}, {ViewShowGrid, "properties.grid"},
            {ViewShowPixelGrid, "properties.pixelGrid"}, {ViewShowGuides, "properties.guides"},
            {ViewLockGuides, "properties.lockGuides"}, {ViewShowSmartGuides, "properties.smartGuides"}
        };
        for (auto [name, id] : cases) {
            auto* button = panel_->findChild<QToolButton*>(QString::fromLatin1(name));
            QVERIFY2(button && button->isVisibleTo(panel_) && !button->icon().isNull(), name);
            QCOMPARE(button->icon().pixmap(20).toImage(),
                     pictura::icon(QString::fromLatin1(id)).pixmap(20).toImage());
        }
    }

    void documentSectionsAndActions()
    {
        view_->set_active_layer(QString());
        panel_->setView(view_);
        QVERIFY(layer_selection_anchor(*view_).isEmpty());
        QCOMPARE(panel_->messageForTest(), QStringLiteral("Document"));
        auto* width = panel_->canvasWidthForTest();
        auto* header = panel_->findChild<QToolButton*>(QStringLiteral("propertiesCanvasHeader"));
        auto* portrait = panel_->findChild<QToolButton*>(QStringLiteral("propertiesPortrait"));
        QVERIFY(header && portrait && width && width->isVisibleTo(panel_));
        header->click();
        QVERIFY(!width->isVisibleTo(panel_));
        header->click();
        QVERIFY(width->isVisibleTo(panel_));
        panel_->canvasLinkForTest()->setChecked(true);
        portrait->click();
        QCOMPARE(view_->document_width(), 24);
        QCOMPARE(view_->document_height(), 32);

        auto* units = panel_->findChild<QComboBox*>(QStringLiteral("propertiesRulerUnits"));
        auto* style = panel_->findChild<QComboBox*>(QStringLiteral("propertiesGuideStyle"));
        QVERIFY(units && style);
        emit units->activated(int(pictura::RulerUnit::Points));
        QCOMPARE(units->currentIndex(), int(pictura::RulerUnit::Points));
        const int nextStyle = 1 - style->currentIndex();
        emit style->activated(nextStyle);
        QCOMPARE(style->currentIndex(), nextStyle);
        const auto id = QString::fromLatin1(pictura::command_ids::ViewRulers);
        auto* button = panel_->findChild<QToolButton*>(id);
        auto* action = window_->registry()->action(id);
        QVERIFY(button && action);
        const bool before = action->isChecked();
        button->click();
        QCOMPARE(action->isChecked(), !before);
        QCOMPARE(button->isChecked(), !before);
        action->trigger();
        QCOMPARE(button->isChecked(), before);

        auto* crop = panel_->findChild<QPushButton*>(QStringLiteral("propertiesCrop"));
        QVERIFY(crop);
        crop->click();
        QCOMPARE(window_->activeTool(), pictura::ToolId::Crop);
    }

    void pixelSectionsAndActions()
    {
        auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        QVERIFY(layers);
        QVERIFY(view_->select_rect(2, 4, 8, 8, QStringLiteral("new"), 0.0));
        const auto path = view_->layer_via_copy(QStringLiteral("0"));
        QVERIFY(!path.isEmpty());
        view_->deselect();
        layers->setView(view_);
        QVERIFY(layersTest(*layers).selectRowForTest(path));
        panel_->setView(view_);
        auto* pixel = panel_->pixelLayerForTest();
        QVERIFY(pixel && pixel->isVisibleTo(panel_));
        QCOMPARE(panel_->pictureTabForTest()->icon().pixmap(20).toImage(),
                 pictura::icon(QStringLiteral("layers.kindPixel")).pixmap(20).toImage());
        QVERIFY(!panel_->canvasWidthForTest()->isVisibleTo(panel_));
        auto* more = pixel->findChild<QToolButton*>(QStringLiteral("propertiesMoreAlignment"));
        QVERIFY(more && pixel->transformContentForTest()->isVisibleTo(panel_));
        QVERIFY(pixel->alignButtonForTest(0)->isVisibleTo(panel_));
        QVERIFY(!pixel->distributeButtonForTest(0)->isVisibleTo(panel_));
        QCOMPARE(more->icon().pixmap(16).toImage(),
                 pictura::icon(QStringLiteral("ellipsis")).pixmap(16).toImage());
        for (const auto& axis : {QStringLiteral("H"), QStringLiteral("V")}) {
            auto* mirror = pixel->findChild<QToolButton*>(QStringLiteral("propertiesTransformMirror") + axis);
            QVERIFY(mirror && !mirror->icon().isNull());
            QCOMPARE(mirror->icon().pixmap(16).toImage(),
                     pictura::icon(QStringLiteral("properties.mirror") + axis).pixmap(16).toImage());
        }
        more->click();
        QVERIFY(pixel->distributeButtonForTest(0)->isVisibleTo(panel_));
        QVERIFY(pixel->alignToForTest()->isVisibleTo(panel_));

        auto* expand = pixel->findChild<QPushButton*>(QStringLiteral("propertiesPixelViewMore"));
        auto* select = pixel->findChild<QPushButton*>(QStringLiteral("propertiesQuickSelection"));
        QVERIFY(expand && select && !select->isVisibleTo(panel_));
        expand->click();
        QVERIFY(select->isVisibleTo(panel_));
        select->click();
        QCOMPARE(window_->activeTool(), pictura::ToolId::QuickSelection);
    }

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::PropertiesPanel* panel_ = nullptr;
};

PICTURA_QT_TEST_MAIN(PropertiesDocumentPixelTest)
#include "tst_properties_document_pixel.moc"
