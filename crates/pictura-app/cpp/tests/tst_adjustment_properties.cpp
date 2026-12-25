#include "panels/layers_panel_test_access.h"
#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "frame.h"
#include "panels/layers_panel.h"
#include "panels/layers_panel_internal.h"
#include "panels/properties_panel.h"
#include "qt_test_support.h"

#include <QtCore/QTimer>
#include <QtTest/QtTest>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>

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
        QVERIFY(vector_->isHidden());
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
        QVERIFY(black && black->isVisibleTo(properties_));
        QCOMPARE(black->value(), 32);
        QCOMPARE(view_->history_count(), history + 1);
    }

    void separateMaskSwitches()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("curves")));
        QVERIFY(vector_mask_add(*view_, QStringLiteral("reveal-all")));
        properties_->refresh();
        QVERIFY(vector_->isVisibleTo(properties_) && !vector_->icon().isNull());
        QVERIFY(!vector_->accessibleName().isEmpty() && !vector_->toolTip().isEmpty());
        QCOMPARE(vector_->focusPolicy(), Qt::TabFocus);
        mask_->click();
        QTest::keyClick(vector_, Qt::Key_Space);
        QCOMPARE(mask_edit_target_get(*view_), path_);
        QCOMPARE(layersTest(*layers_).rowActiveThumbForTest(path_),
                 pictura::ActiveThumbMask | pictura::ActiveThumbVector);
        QVERIFY(vector_->isChecked() && !mask_->isChecked() && !content_->isChecked());
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        QVERIFY(!properties_->maskSectionVisibleForTest());
        content_->click();
        QVERIFY(content_->isChecked() && !vector_->isChecked());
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
        QVERIFY(mask_->isHidden() && content_->isChecked());
        QVERIFY(vector_->isVisibleTo(properties_));
        vector_->click();
        QVERIFY(properties_->vectorMaskSectionVisibleForTest());
        QCOMPARE(properties_->currentPath(), path_);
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
        const QRect row = layers_->rowViewportRectForTest(path_);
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

    void replacementAtSamePathOpensAdjustment()
    {
        QVERIFY(addMaskedAdjustment(QStringLiteral("levels")));
        QVERIFY(view_->add_adjustment(QStringLiteral("levels")));
        layers_->refresh();
        QVERIFY(layers_->selectRowForTest(path_));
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
        QVERIFY(content_->isChecked() && mask_->isHidden() && vector_->isHidden());
    }

private:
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
