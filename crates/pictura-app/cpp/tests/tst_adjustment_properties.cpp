#include "icons.h"
#include "panels/layers_panel_test_access.h"
#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "frame.h"
#include "color_range_dialog.h"
#include "commands.h"
#include "command_ids.h"
#include <QtGui/QAction>
#include <QtWidgets/QCheckBox>
#include "panels/layers_panel.h"
#include "panels/layer_row_delegate.h"
#include "panels/layers_panel_model.h"
#include <QtWidgets/QLabel>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QScrollArea>
#include "panels/properties_panel.h"
#include "panels/panel_column.h"
#include "qt_test_support.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtTest/QtTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include <memory>

class AdjustmentPropertiesTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        QVERIFY(stateHome_.isValid());
        window_ = pictura::test::makeMainWindow();
        QVERIFY(window_);
        QVERIFY(window_->newDocument(QStringLiteral("Adjustment"), 16, 16, QStringLiteral("rgb"),
                                     8, QStringLiteral("white")));
        view_ = window_->activeView();
        properties_ = window_->findChild<pictura::PropertiesPanel*>();
        layers_ = window_->findChild<pictura::LayersPanel*>();
        QVERIFY(view_ && properties_ && layers_);
        content_ = properties_->pictureTabForTest();
        mask_ = properties_->maskTabForTest();
        vector_ = properties_->findChild<QToolButton*>(QStringLiteral("propertiesVectorMaskTab"));
        QVERIFY(content_ && mask_ && vector_);
    }

    void cleanup()
    {
        if (window_ && window_->activeDocumentIndex() >= 0)
            window_->closeDocument(window_->activeDocumentIndex(), false);
    }

    void keyboardSwitchesCommitLevels()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        QVERIFY(content_->isChecked() && !mask_->isChecked());
        for (auto* button : {content_, mask_}) {
            QVERIFY(button->isVisibleTo(properties_));
            QVERIFY(!button->icon().isNull());
            QVERIFY(!button->accessibleName().isEmpty());
            QVERIFY(!button->toolTip().isEmpty());
            QCOMPARE(button->focusPolicy(), Qt::TabFocus);
        }
        QVERIFY(!vector_->isVisibleTo(properties_));
        auto* black = qobject_cast<QSlider*>(properties_->controlForTest(QStringLiteral("inputBlack")));
        QVERIFY(black);
        const int history = view_->history_count();
        black->setValue(32);
        QTest::keyClick(mask_, Qt::Key_Space);
        QVERIFY(mask_->isChecked() && !content_->isChecked());
        QVERIFY(properties_->maskSectionVisibleForTest());
        QCOMPARE(mask_edit_target_get(*view_), path_);
        QCOMPARE(view_->history_count(), history + 1);
        QTest::keyClick(content_, Qt::Key_Space);
        QVERIFY(content_->isChecked() && !mask_->isChecked());
        QCOMPARE(properties_->currentPath(), path_);
        QVERIFY(mask_edit_target_get(*view_).isEmpty());
        black = qobject_cast<QSlider*>(properties_->controlForTest(QStringLiteral("inputBlack")));
        auto* field = properties_->findChild<QDoubleSpinBox*>(QStringLiteral("adjustmentField.inputBlack"));
        QVERIFY(black && field && field->isVisibleTo(properties_));
        QCOMPARE(field->value(), 32.0);
        QCOMPARE(black->value(), 32);
        QCOMPARE(view_->history_count(), history + 1);
    }

    void separateMaskSwitches()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("curves")));
        QVERIFY(vector_mask_add(*view_, QStringLiteral("reveal-all")));
        properties_->refresh();
        mask_->click();
        QVERIFY(vector_->isVisibleTo(properties_) && !vector_->icon().isNull());
        QVERIFY(!vector_->accessibleName().isEmpty() && !vector_->toolTip().isEmpty());
        QCOMPARE(vector_->focusPolicy(), Qt::TabFocus);
        QTest::keyClick(vector_, Qt::Key_Space);
        QCOMPARE(mask_edit_target_get(*view_), path_);
        QCOMPARE(layersTest(*layers_).rowActiveThumbForTest(path_),
                 pictura::ActiveThumbMask | pictura::ActiveThumbVector);
        QVERIFY(vector_->isChecked() && mask_->isChecked() && !content_->isChecked());
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        QVERIFY(!properties_->maskSectionVisibleForTest());
        content_->click();
        QVERIFY(content_->isChecked() && !vector_->isVisibleTo(properties_));
        QCOMPARE(layersTest(*layers_).rowActiveThumbForTest(path_),
                 pictura::ActiveThumbContent | pictura::ActiveThumbVector);
        mask_->click();
        QCOMPARE(layersTest(*layers_).rowActiveThumbForTest(path_),
                 pictura::ActiveThumbMask | pictura::ActiveThumbVector);
        QVERIFY(properties_->maskSectionVisibleForTest());
        QVERIFY(!properties_->vectorMaskSectionVisibleForTest());
        auto* remove = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskDelete"));
        QVERIFY(remove && remove->isVisibleTo(properties_));
        remove->click();
        QVERIFY(mask_->isChecked() && !properties_->maskSectionVisibleForTest());
        QVERIFY(vector_->isVisibleTo(properties_));
        vector_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        QCOMPARE(properties_->currentPath(), path_);
    }

    void loadVectorCoverage()
    {
        layers_->setView(view_);
        QVERIFY(layersTest(*layers_).selectRowForTest(QStringLiteral("0")));
        properties_->setView(view_);
        QVERIFY(vector_mask_add(*view_, QStringLiteral("hide-all")));
        mask_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        auto* load = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskLoad"));
        QVERIFY(load && load->isEnabled());
        QVERIFY(view_->select_rect(2, 2, 8, 8, QStringLiteral("new"), 0.0));
        load->click();
        QCOMPARE(view_->selection_coverage(5, 5), 0);
        QVERIFY(vector_mask_set_density(*view_, 128, true));
        load->click();
        QCOMPARE(view_->selection_coverage(5, 5), 127);
    }

    void addVectorUsesCurrentPath()
    {
        layers_->setView(view_);
        QVERIFY(layersTest(*layers_).selectRowForTest(QStringLiteral("0")));
        properties_->setView(view_);
        for (const auto& p : {QPointF(4, 4), QPointF(12, 4), QPointF(12, 12), QPointF(4, 12)}) {
            path_append_corner(*view_, p.x(), p.y(), false);
            path_commit_anchor(*view_);
        }
        path_close(*view_);
        QVERIFY(vector_mask_current_path_available(*view_));
        mask_->click();
        vector_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        auto* load = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskLoad"));
        QVERIFY(load && load->isEnabled());
        load->click();
        QCOMPARE(view_->selection_coverage(2, 2), 0);
        QCOMPARE(view_->selection_coverage(8, 8), 255);
    }

    void multiSelectionDisablesRefinement()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        mask_->click();
        auto* slider = properties_->findChild<QSlider*>(QStringLiteral("propertiesMaskDensitySlider"));
        auto* range = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskColorRange"));
        QVERIFY(slider && slider->isEnabled());
        QVERIFY(range && range->isEnabled() && !range->toolTip().isEmpty());
        set_layer_target(*view_, QStringList{QStringLiteral("0"), path_}, path_);
        properties_->refresh();
        QCOMPARE(selected_layer_paths(*view_).size(), 2);
        QVERIFY(!slider->isEnabled());
        QVERIFY(!range->isEnabled());
    }

    void maskColorRange()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        QVERIFY(view_->select_rect(0, 0, 8, 16, QStringLiteral("new"), 0));
        mask_->click();
        auto* range = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskColorRange"));
        QVERIFY(range && range->isEnabled());
        const int before = view_->history_count();
        const auto initial = properties_mask_thumbnail(*view_, false, 16);
        QVERIFY(!initial.isNull());
        const auto open = [this, range]() {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            range->click();
            return window_->findChild<pictura::ColorRangeDialog*>();
        };
        auto* dialog = open();
        QVERIFY(dialog);
        dialog->sampleAt(QPointF(2, 2));
        dialog->reject();
        QCOMPARE(view_->history_count(), before);
        QCOMPARE(properties_mask_thumbnail(*view_, false, 16), initial);

        dialog = open();
        QVERIFY(dialog);
        dialog->sampleAt(QPointF(2, 2));
        content_->click();
        dialog->accept();
        QCOMPARE(view_->history_count(), before);
        QCOMPARE(properties_mask_thumbnail(*view_, false, 16), initial);

        mask_->click();
        dialog = open();
        QVERIFY(dialog);
        dialog->sampleAt(QPointF(2, 2));
        dialog->accept();
        QCOMPARE(view_->history_count(), before + 1);
        QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Color Range"));
        const auto edited = properties_mask_thumbnail(*view_, false, 16);
        QCOMPARE(edited.pixelColor(2, 2).red(), 255);
        QCOMPARE(edited.pixelColor(12, 2).red(), 0);
        QCOMPARE(view_->selection_coverage(2, 2), 255);
        QCOMPARE(view_->selection_coverage(12, 2), 0);
        QVERIFY(view_->undo());
        QCOMPARE(properties_mask_thumbnail(*view_, false, 16), initial);
    }

    void maskColorRangeRejectsVectorTarget()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        QVERIFY(vector_mask_add(*view_, QStringLiteral("reveal-all")));
        QVERIFY(view_->select_rect(0, 0, 8, 16, QStringLiteral("new"), 0));
        properties_->refresh();
        mask_->click();
        auto* range = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskColorRange"));
        QVERIFY(range && range->isEnabled());
        const int before = view_->history_count();
        const auto initial = properties_mask_thumbnail(*view_, false, 16);
        QVERIFY(!initial.isNull());
        range->click();
        auto* dialog = window_->findChild<pictura::ColorRangeDialog*>();
        QVERIFY(dialog);
        dialog->sampleAt(QPointF(2, 2));
        vector_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        QCOMPARE(mask_edit_target_get(*view_), path_);
        dialog->accept();
        QCOMPARE(view_->history_count(), before);
        QCOMPARE(properties_mask_thumbnail(*view_, false, 16), initial);
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
    }

    void colorRangeDestination()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        mask_->click();
        auto* range = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskColorRange"));
        auto* select = window_->registry()->action(
            QString::fromLatin1(pictura::command_ids::SelectColorRange));
        window_->registry()->refresh();
        QVERIFY(range && range->isEnabled() && select && select->isEnabled());
        const auto initial = properties_mask_thumbnail(*view_, false, 16);
        const int before = view_->history_count();
        select->trigger();
        auto* dialog = window_->findChild<pictura::ColorRangeDialog*>();
        QVERIFY(dialog);
        dialog->sampleAt(QPointF(2, 2));
        auto* invert = dialog->findChild<QCheckBox*>(QStringLiteral("colorRangeInvert"));
        QVERIFY(invert);
        invert->setChecked(true);
        range->click();
        QVERIFY(dialog->windowTitle().contains(QStringLiteral("Layer Mask")));
        dialog->accept();
        QCOMPARE(view_->history_count(), before + 1);
        QCOMPARE(properties_mask_thumbnail(*view_, false, 16).pixelColor(2, 2).red(), 0);
        QCOMPARE(view_->selection_count(), 0);

        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(view_->undo());
        properties_->refresh();
        mask_->click();
        range->click();
        dialog = window_->findChild<pictura::ColorRangeDialog*>();
        QVERIFY(dialog);
        dialog->sampleAt(QPointF(2, 2));
        select->trigger();
        QVERIFY(dialog->windowTitle().contains(QStringLiteral("Selection")));
        dialog->accept();
        QCOMPARE(view_->selection_coverage(2, 2), 255);
        QCOMPARE(properties_mask_thumbnail(*view_, false, 16), initial);
    }

    void maskIcons()
    {
        const auto row = pictura::layers_api::rowAt(*view_, 0);
        layers_->setView(view_);
        QVERIFY(layersTest(*layers_).selectRowForTest(row.path));
        properties_->setView(view_);
        mask_->click();
        auto* raster = properties_->findChild<QToolButton*>(QStringLiteral("propertiesLayerMaskTab"));
        auto* apply = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskApply"));
        auto* flatten = properties_->findChild<QToolButton*>(QStringLiteral("propertiesVectorMaskRasterize"));
        QVERIFY(raster && apply && flatten);
        checkIcon(raster, "properties.addMask");
        checkIcon(vector_, "properties.addVectorMask");
        raster->click();
        checkIcon(raster, "layers.mask");
        checkIcon(apply, "properties.applyMask");
        vector_->click();
        checkIcon(vector_, "properties.vectorMask");
        checkIcon(flatten, "properties.rasterizeMask");
    }

    void adjustmentIcons()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("curves")));
        checkIcon(content_, "adjustments.curves");
        checkIcon(properties_->findChild<QToolButton*>(QStringLiteral("curvesPointMode")), "properties.curvePoints");
        checkIcon(properties_->findChild<QToolButton*>(QStringLiteral("propertiesPrevious")), "properties.previous");
    }

    void emptyMaskCreation()
    {
        const auto row = pictura::layers_api::rowAt(*view_, 0);
        layers_->setView(view_);
        QVERIFY(layersTest(*layers_).selectRowForTest(row.path));
        properties_->setView(view_);
        mask_->click();
        auto* add = properties_->findChild<QToolButton*>(QStringLiteral("propertiesLayerMaskTab"));
        auto* slider = properties_->findChild<QSlider*>(QStringLiteral("propertiesMaskDensitySlider"));
        auto* footer = properties_->findChild<QWidget*>(QStringLiteral("propertiesMaskFooter"));
        auto* scroll = properties_->findChild<QScrollArea*>(QStringLiteral("propertiesScroll"));
        QVERIFY(add && slider && footer && scroll);
        QVERIFY(mask_->isChecked() && !slider->isEnabled() && add->isEnabled());
        QVERIFY(!scroll->isAncestorOf(footer) && footer->isVisibleTo(properties_));
        add->click();
        QVERIFY(add->isChecked() && slider->isEnabled());
        QCOMPARE(mask_edit_target_get(*view_), row.path);
        const int before = view_->history_count();
        QTest::keyClick(slider, Qt::Key_Left);
        QCOMPARE(view_->history_count(), before + 1);
        QVERIFY(layer_mask_density(*view_) < 255);
    }

    void shapePathControls()
    {
        pictura::ShapeSpec spec{};
        spec.kind = 0;
        spec.boxed = true;
        spec.x0 = spec.y0 = 2;
        spec.x1 = spec.y1 = 14;
        const QString path = pictura::shape_add_layer(*view_, spec, 0xffff0000u);
        QVERIFY(!path.isEmpty());
        layers_->setView(view_);
        QVERIFY(layersTest(*layers_).selectRowForTest(path));
        properties_->setView(view_);
        auto* title = properties_->findChild<QLabel*>(QStringLiteral("propertiesMaskTitle"));
        auto* thumb = properties_->findChild<QLabel*>(QStringLiteral("propertiesMaskThumbnail"));
        auto* remove = properties_->findChild<QToolButton*>(QStringLiteral("propertiesVectorMaskDelete"));
        auto* add = properties_->findChild<QToolButton*>(QStringLiteral("propertiesLayerMaskTab"));
        QVERIFY(title && thumb && remove && add);
        QCOMPARE(title->text(), QStringLiteral("Shape Path"));
        QVERIFY(!thumb->pixmap().isNull() && vector_->isChecked());
        checkIcon(vector_, "layers.kindShape");
        QVERIFY(!remove->isEnabled() && content_->isHidden());
        if (!layer_mask_present_path(*view_, path)) add->click();
        QVERIFY(layer_mask_present_path(*view_, path));
        add->click();
        QVERIFY(properties_->maskSectionVisibleForTest());
        vector_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        auto* scroll = properties_->findChild<QScrollArea*>(QStringLiteral("propertiesScroll"));
        QVERIFY(scroll);
        const auto hint = scroll->widget()->minimumSizeHint();
        QVERIFY(hint.width() <= 264);
        QVERIFY(hint.height() <= 285);
    }

    void firstShapeAfterAdjustment()
    {
        window_->resize(1250, 850);
        window_->show();
        QVERIFY(addMaskedAdjustment(QStringLiteral("selective-color")));
        auto* column = window_->columnForPanel(properties_->objectName());
        QVERIFY(column);
        window_->setPanelsHidden(false);
        column->setRailMode(false);
        properties_->setFixedSize(280, 390);
        QVERIFY(column->showPanel(properties_->objectName(), true));
        QTRY_VERIFY(properties_->isVisible());
        auto* scroll = properties_->findChild<QScrollArea*>(QStringLiteral("propertiesScroll"));
        QVERIFY(scroll);
        auto* viewport = scroll->viewport();
        QTRY_COMPARE(scroll->width(), 280);
        QTRY_VERIFY(viewport->height() >= 310);

        pictura::ShapeSpec spec{};
        spec.boxed = true;
        spec.x0 = spec.y0 = 2;
        spec.x1 = spec.y1 = 14;
        const auto shape = pictura::shape_add_layer(*view_, spec, 0xff404040u);
        QVERIFY(!shape.isEmpty());
        layers_->refresh();
        QVERIFY(layersTest(*layers_).selectRowForTest(shape));
        if (!layer_mask_present_path(*view_, shape))
            QVERIFY(layer_mask_add(*view_, QStringLiteral("reveal-all")));
        properties_->refresh();
        vector_->click();
        properties_->setFixedSize(280, 350);
        properties_->refresh();
        QTRY_VERIFY(properties_->vectorMaskSectionVisibleForTest());
        QTRY_VERIFY(viewport->height() >= 280 && viewport->height() < 310);
        QTRY_COMPARE(scroll->widget()->size(), viewport->size());
        int bottom = -1;
        for (const char* name : {"propertiesVectorMaskDensity", "propertiesVectorMaskDensitySlider",
                                 "propertiesVectorMaskFeather", "propertiesVectorMaskFeatherSlider",
                                 "propertiesSelectAndMask", "propertiesMaskColorRange",
                                 "propertiesMaskInvert"}) {
            auto* control = properties_->findChild<QWidget*>(QString::fromLatin1(name));
            QVERIFY2(control && control->isVisibleTo(viewport), name);
            const QRect bounds(control->mapTo(viewport, QPoint()), control->size());
            const auto context = QStringLiteral("%1 at %2,%3 %4x%5 in viewport %6x%7")
                .arg(QString::fromLatin1(name)).arg(bounds.x()).arg(bounds.y())
                .arg(bounds.width()).arg(bounds.height()).arg(viewport->width()).arg(viewport->height());
            QVERIFY2(viewport->rect().contains(bounds), qPrintable(context));
            QVERIFY2(bounds.height() >= 14 && bounds.top() > bottom, name);
            QVERIFY2(control->parentWidget()->rect().contains(control->geometry()), name);
            bottom = bounds.bottom();
        }
    }

    void cancelledTransformKeepsTarget()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        QVERIFY(vector_mask_add(*view_, QStringLiteral("reveal-all")));
        properties_->refresh();
        mask_->click();
        QVERIFY(mask_->isChecked());
        const int activePath = paths_active(*view_);
        int prompts = 0;
        layers_->setPendingTransformResolver([&prompts] { ++prompts; return false; });
        content_->click();
        vector_->click();
        layers_->setPendingTransformResolver({});
        QCOMPARE(prompts, 2);
        QCOMPARE(paths_active(*view_), activePath);
        QCOMPARE(mask_edit_target_get(*view_), path_);
        QVERIFY(mask_->isChecked() && properties_->maskSectionVisibleForTest());
    }

    void maskContextMenuSelectsPage()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        window_->show();
        QCoreApplication::processEvents();
        content_->click();
        QVERIFY(mask_edit_target_get(*view_).isEmpty());
        auto* tree = layers_->findChild<QTreeView*>();
        QVERIFY(tree);
        auto* delegate = dynamic_cast<pictura::LayerRowDelegate*>(tree->itemDelegate());
        QVERIFY(delegate);
        const QRect row = layersTest(*layers_).rowViewportRectForTest(path_);
        const auto index = tree->indexAt(row.center());
        QVERIFY(index.isValid());
        const QRect mask = delegate->maskThumbRect(row, index);
        QVERIFY(!mask.isEmpty());
        QTimer::singleShot(0, tree, [] {
            if (auto* popup = QApplication::activePopupWidget()) popup->close();
        });
        emit tree->customContextMenuRequested(mask.center());
        QCOMPARE(mask_edit_target_get(*view_), path_);
        QVERIFY(mask_->isChecked() && properties_->maskSectionVisibleForTest());
    }

    void maskEditsKeepEditor()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        mask_->click();
        const int before = view_->history_index();
        auto* invert = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskInvert"));
        QVERIFY(invert && invert->isEnabled());
        invert->click();
        QCOMPARE(view_->history_index(), before + 1);
        QVERIFY(properties_->maskSectionVisibleForTest());
        QCOMPARE(mask_edit_target_get(*view_), path_);
        vector_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        auto* disable = properties_->findChild<QToolButton*>(QStringLiteral("propertiesVectorMaskDisable"));
        QVERIFY(disable && disable->isVisibleTo(properties_) && disable->isEnabled());
        disable->click();
        QVERIFY(pictura::layers_api::rowForPath(*view_, path_).vectorMaskDisabled);
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        QVERIFY(view_->undo());
        properties_->refresh();
        QVERIFY(!pictura::layers_api::rowForPath(*view_, path_).vectorMaskDisabled);
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
    }

    void movedLayerKeepsMask()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        const auto id = pictura::layers_api::rowForPath(*view_, path_).layerIdentity;
        const int copy = view_->duplicate_layer(path_.toInt());
        QVERIFY(copy > path_.toInt());
        const auto moved = QString::number(copy);
        QVERIFY(pictura::layers_api::rowForPath(*view_, moved).layerIdentity != id);
        layers_->refresh();
        QVERIFY(layersTest(*layers_).selectRowForTest(path_));
        properties_->refresh();
        mask_->click();
        QVERIFY(view_->move_layer(path_.toInt(), 1));
        properties_->refresh();
        QCOMPARE(properties_->currentPath(), moved);
        QCOMPARE(pictura::layers_api::rowForPath(*view_, moved).layerIdentity, id);
        QVERIFY(properties_->maskSectionVisibleForTest());
        QCOMPARE(mask_edit_target_get(*view_), moved);
    }

    void rasterizeSelectsLayerMask_data()
    {
        QTest::addColumn<bool>("existing");
        QTest::newRow("vector only") << false;
        QTest::newRow("combined") << true;
    }

    void rasterizeSelectsLayerMask()
    {
        QFETCH(bool, existing);
        const auto path = QStringLiteral("0");
        layers_->setView(view_);
        QVERIFY(layersTest(*layers_).selectRowForTest(path));
        properties_->setView(view_);
        if (existing) {
            QVERIFY(layer_mask_add(*view_, QStringLiteral("hide-all")));
            QVERIFY(mask_edit_target_set(*view_, QString()));
        }
        QVERIFY(vector_mask_add(*view_, QStringLiteral("reveal-all")));
        properties_->refresh();
        mask_->click();
        if (existing) vector_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        auto* rasterize = properties_->findChild<QToolButton*>(QStringLiteral("propertiesVectorMaskRasterize"));
        QVERIFY(rasterize && rasterize->isEnabled());
        const int before = view_->history_index();
        rasterize->click();
        QCOMPARE(view_->history_index(), before + 1);
        QVERIFY(!vector_mask_present(*view_));
        QVERIFY(properties_->maskSectionVisibleForTest());
        QCOMPARE(mask_edit_target_get(*view_), path);
        QCOMPARE(layersTest(*layers_).rowActiveThumbForTest(path), int(pictura::ActiveThumbMask));
        const auto image = properties_mask_thumbnail(*view_, false, 16);
        QVERIFY(!image.isNull());
        QCOMPARE(image.pixelColor(5, 5).red(), existing ? 0 : 255);
        auto* range = properties_->findChild<QToolButton*>(QStringLiteral("propertiesMaskColorRange"));
        QVERIFY(range && range->isEnabled());
        range->click();
        auto* dialog = window_->findChild<pictura::ColorRangeDialog*>();
        QVERIFY(dialog);
        dialog->reject();
    }

    void replacementAtSamePathOpensAdjustment()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        QVERIFY(view_->add_adjustment(QStringLiteral("levels")));
        layers_->refresh();
        QVERIFY(layersTest(*layers_).selectRowForTest(path_));
        properties_->refresh();
        mask_->click();
        QVERIFY(layer_mask_set_density(*view_, 128, true));
        properties_->refresh();
        QVERIFY(mask_->isChecked() && properties_->maskSectionVisibleForTest());
        QVERIFY(view_->move_layer(path_.toInt() + 1, -1));
        properties_->refresh();
        QCOMPARE(properties_->currentPath(), path_);
        QVERIFY(mask_->isVisibleTo(properties_));
        QVERIFY(content_->isChecked() && !properties_->maskSectionVisibleForTest());
    }

    void followsLayerThumbnails()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        QVERIFY(vector_mask_add(*view_, QStringLiteral("reveal-all")));
        window_->show();
        layers_->refresh();
        QCoreApplication::processEvents();
        QVERIFY(layersTest(*layers_).clickMaskThumbnailForTest(path_));
        QVERIFY(mask_->isChecked() && properties_->maskSectionVisibleForTest());
        QVERIFY(layersTest(*layers_).clickLayerThumbnailForTest(path_));
        QVERIFY(content_->isChecked() && !properties_->maskSectionVisibleForTest());
        QVERIFY(layersTest(*layers_).clickVectorMaskThumbnailForTest(path_));
        QCOMPARE(layersTest(*layers_).rowActiveThumbForTest(path_),
                 pictura::ActiveThumbContent | pictura::ActiveThumbVector);
        QVERIFY(vector_->isChecked() && properties_->vectorMaskSectionVisibleForTest());
        QVERIFY(layersTest(*layers_).clickLayerThumbnailForTest(path_));
        QVERIFY(content_->isChecked());
        QVERIFY(layersTest(*layers_).clickMaskThumbnailForTest(path_));
        const auto other = pictura::layers_api::rowAt(*view_, adjustmentRow_ == 0 ? 1 : 0).path;
        QVERIFY(other != path_ && layersTest(*layers_).selectRowForTest(other));
        QCOMPARE(properties_->currentPath(), other);
        QVERIFY(content_->isChecked() && !mask_->isHidden() && !vector_->isVisibleTo(properties_));
    }

private:
    void checkIcon(QToolButton* button, const char* id)
    {
        QVERIFY2(button && button->isVisibleTo(properties_) && !button->icon().isNull(), id);
        QCOMPARE(button->icon().pixmap(18).toImage(),
                 pictura::icon(QString::fromLatin1(id)).pixmap(18).toImage());
    }

    bool addMaskedAdjustment(const QString& kind)
    {
        if (!view_->add_adjustment(kind)) return false;
        layers_->setView(view_);
        properties_->setView(view_);
        view_->set_presented_view(0, 0, 0, 16, 16);
        adjustmentRow_ = pictura::layers_api::rowAt(*view_, 0).hasAdjustment ? 0 : 1;
        path_ = pictura::layers_api::rowAt(*view_, adjustmentRow_).path;
        if (!layersTest(*layers_).selectRowForTest(path_)) return false;
        if (!pictura::layers_api::rowForPath(*view_, path_).hasMask
            && !layer_mask_add(*view_, QStringLiteral("reveal-all"))) return false;
        layers_->refresh();
        properties_->refresh();
        return pictura::layers_api::rowForPath(*view_, path_).hasAdjustment;
    }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::PropertiesPanel* properties_ = nullptr;
    pictura::LayersPanel* layers_ = nullptr;
    QToolButton* content_ = nullptr;
    QToolButton* mask_ = nullptr;
    QToolButton* vector_ = nullptr;
    int adjustmentRow_ = 0;
    QString path_;
};

PICTURA_QT_TEST_MAIN(AdjustmentPropertiesTest)
#include "tst_adjustment_properties.moc"
