#include <QtTest/QtTest>

#include <QtCore/QAbstractItemModel>
#include <QtCore/QCoreApplication>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QMouseEvent>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTreeView>

#include <functional>

#include "frame.h"
#include "commands.h"
#include "pictura_raw_dialog.h"
#include "smart_filter_blending_dialog.h"
#include "panels/layers_panel_test_access.h"
#include "panels/layer_row_delegate.h"
#include "panels/layers_panel_model.h"
#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include "qt_test_support.h"

namespace {
QModelIndex indexForPath(QAbstractItemModel* model, const QString& path,
                         const QModelIndex& parent = QModelIndex())
{
    if (!model) {
        return {};
    }
    for (int row = 0; row < model->rowCount(parent); ++row) {
        const QModelIndex index = model->index(row, 0, parent);
        if (index.data(pictura::PathRole).toString() == path) {
            return index;
        }
        const QModelIndex child = indexForPath(model, path, index);
        if (child.isValid()) {
            return child;
        }
    }
    return {};
}

pictura::SmartFilterBlendingDialog* activeBlendingDialog()
{
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* dialog = qobject_cast<pictura::SmartFilterBlendingDialog*>(widget)) {
            return dialog;
        }
    }
    return nullptr;
}
} // namespace

class LayersSmartFiltersTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void treeShowsGroupAndToggles();
    void clearMenuCommandRemovesFilters();
    void smartFiltersGroupMenu();
    void smartFilterRowMenu();
    void deleteFilterMaskFollowsTheMask();
    void addFilterMaskRestoresWhiteAndUndoes();
    void addFilterMaskUsesSelection();
    void editSmartFilterIsGatedOnKind();
    void editSmartFilterRequestsTheDialog();
    void blendingOptionsDialogOpensPrefilled();
    void blendingOptionsGateModes();
    void blendingOptionsPreviewAndCancel();
    void blendingOptionsCommitAndUndo();
    void menuTogglesAndClearsFilters();
    void filterRowDisablesAndDeletes();
    void smartFiltersListToggleSitsOnTheLayerRow();
    void closingTheListHidesTheGroup();
    void nestedRowsFormOneCell();
    void syntheticRowsHaveNoThumbnail();
    void smartFilterMaskThumbMatchesLayerThumb();
    void clickingSmartFilterMaskThumbActivatesMask();
    void onlyTargetedMaskThumbnailIsActive();
    void shiftClickBypassesOnlyTheFilterMask();
    void altClickSmartFilterMaskTogglesSolo();
    void paintSmartFilterMaskCoverageUndoAndPersist();
    void fillAndEraseSmartFilterMask();
    void nestedEyeAlignsWithImageThumb();
    void hiddenFilterShowsFadedEye();
    void oneToggleControlsBothLists();
    void filterRowStillDrags();
    void noRuleBetweenGroups();
    void clickingFilterRowSelectsLayer();

private:
    // A smart object with one camera-raw smart filter; returns its layer path.
    QString filteredSmartObject();
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void LayersSmartFiltersTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void LayersSmartFiltersTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

void LayersSmartFiltersTest::treeShowsGroupAndToggles()
{
    QVERIFY(window_->newDocument(QStringLiteral("SmartFilters"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);

    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(view->rasterize_fill_content(path));
    QVERIFY(view->convert_to_smart_object(path));
    QVERIFY(view->apply_pictura_raw_filter(path, QStringLiteral("Temp=20;Ex12=1.5")));

    const QString group = path + QStringLiteral("/@sf");
    const QString child = group + QStringLiteral("/0");

    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    layersTest(*panel).expandForTest(path);
    layersTest(*panel).expandForTest(group);
    QCoreApplication::processEvents();

    auto* tree = panel->findChild<QTreeView*>();
    QVERIFY(tree);
    QAbstractItemModel* model = tree->model();
    QVERIFY(model);

    std::function<QModelIndex(const QModelIndex&)> findText =
        [&](const QModelIndex& parent) -> QModelIndex {
        for (int r = 0; r < model->rowCount(parent); ++r) {
            const QModelIndex index = model->index(r, 0, parent);
            if (index.data(Qt::DisplayRole).toString() == QStringLiteral("Smart Filters")) {
                return index;
            }
            const QModelIndex found = findText(index);
            if (found.isValid()) {
                return found;
            }
        }
        return {};
    };
    const QModelIndex groupIndex = findText(QModelIndex());
    QVERIFY(groupIndex.isValid());
    QCOMPARE(model->rowCount(groupIndex), 1);
    QCOMPARE(model->index(0, 0, groupIndex).data(Qt::DisplayRole).toString(),
             QStringLiteral("Camera Raw Filter"));

    QVERIFY(pictura::layer_smart_filter_visible(*view, path, 0));
    QVERIFY(layersTest(*panel).clickSmartFilterEyeForTest(child));
    QCoreApplication::processEvents();
    QVERIFY(!pictura::layer_smart_filter_visible(*view, path, 0));

    QVERIFY(pictura::layer_smart_filters_enabled(*view, path));
    QVERIFY(layersTest(*panel).clickSmartFilterEyeForTest(group));
    QCoreApplication::processEvents();
    QVERIFY(!pictura::layer_smart_filters_enabled(*view, path));
}

void LayersSmartFiltersTest::clearMenuCommandRemovesFilters()
{
    QVERIFY(window_->newDocument(QStringLiteral("ClearFilters"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);

    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(view->rasterize_fill_content(path));
    QVERIFY(view->convert_to_smart_object(path));
    QVERIFY(view->apply_pictura_raw_filter(path, QStringLiteral("Temp=20;Ex12=1.5")));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);

    panel->setView(view);
    panel->refresh();
    QVERIFY(layersTest(*panel).selectRowForTest(path));
    QCoreApplication::processEvents();

    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    QAction* clear = registry->action(QString::fromLatin1(pictura::command_ids::LayerSmartFiltersClear));
    QVERIFY(clear != nullptr);
    registry->refresh();
    QVERIFY2(clear->isEnabled(), "Clear Smart Filters is enabled when the layer has filters");

    QVERIFY(registry->dispatch(
        QString::fromLatin1(pictura::command_ids::LayerSmartFiltersClear)));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
    registry->refresh();
    QVERIFY2(!clear->isEnabled(), "Clear Smart Filters disables once the stack is empty");
}

QString LayersSmartFiltersTest::filteredSmartObject()
{
    if (!window_->newDocument(QStringLiteral("SmartMenus"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return QString();
    }
    pictura::PictureView* view = window_->activeView();
    const QString path = view->add_solid_fill(0xff808080u);
    view->rasterize_fill_content(path);
    view->convert_to_smart_object(path);
    view->apply_pictura_raw_filter(path, QStringLiteral("Temp=20;Ex12=1.5"));
    return path;
}

void LayersSmartFiltersTest::smartFiltersGroupMenu()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    view->set_active_layer(path);
    QVERIFY(pictura::apply_filter_params(*view, QStringLiteral("gaussian-blur"), {2.0}));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 2);
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();

    QCOMPARE(layersTest(*panel).smartFiltersGroupMenuTextsForTest(path + QStringLiteral("/@sf")),
             QStringList({QStringLiteral("Disable Smart Filters"),
                          QStringLiteral("Delete Filter Mask"),
                          QStringLiteral("Clear Smart Filters")}));
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::smartFilterRowMenu()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();

    QCOMPARE(layersTest(*panel).smartFilterRowMenuTextsForTest(path + QStringLiteral("/@sf/0")),
             QStringList({QStringLiteral("Edit Smart Filter Blending Options…"),
                          QStringLiteral("Edit Smart Filter…"),
                          QStringLiteral("Disable Smart Filter"),
                          QStringLiteral("Delete Smart Filter")}));
    QVERIFY(layersTest(*panel).smartFilterMenuEnabledForTest(path + QStringLiteral("/@sf/0"),
                                                 QStringLiteral("Edit Smart Filter Blending Options…")));
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::deleteFilterMaskFollowsTheMask()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();

    const QString group = path + QStringLiteral("/@sf");
    QVERIFY(pictura::layer_has_smart_filter_mask(*view, path));
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(group, QStringLiteral("Delete Filter Mask")));
    QVERIFY(!pictura::layer_has_smart_filter_mask(*view, path));
    QCOMPARE(layersTest(*panel).smartFiltersGroupMenuTextsForTest(group),
             QStringList({QStringLiteral("Disable Smart Filters"),
                          QStringLiteral("Add Filter Mask"),
                          QStringLiteral("Clear Smart Filters")}));
    QVERIFY(layersTest(*panel).smartFilterMenuEnabledForTest(group, QStringLiteral("Add Filter Mask")));
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::addFilterMaskRestoresWhiteAndUndoes()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();
    const QString group = path + QStringLiteral("/@sf");
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(group, QStringLiteral("Delete Filter Mask")));
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(group, QStringLiteral("Add Filter Mask")));
    const QImage thumbnail = pictura::layer_smart_filter_mask_thumbnail(*view, group, 24);
    QVERIFY(!thumbnail.isNull());
    QCOMPARE(thumbnail.pixelColor(12, 12), QColor(Qt::white));
    QVERIFY(view->undo());
    QVERIFY(!pictura::layer_has_smart_filter_mask(*view, path));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
}

void LayersSmartFiltersTest::addFilterMaskUsesSelection()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();
    const QString group = path + QStringLiteral("/@sf");
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(group, QStringLiteral("Delete Filter Mask")));
    view->select_rect(0, 0, 32, 64, QStringLiteral("new"), 0.0);
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(group, QStringLiteral("Add Filter Mask")));
    const QImage thumbnail = pictura::layer_smart_filter_mask_thumbnail(*view, group, 24);
    QVERIFY(!thumbnail.isNull());
    QCOMPARE(thumbnail.pixelColor(6, 12), QColor(Qt::white));
    QCOMPARE(thumbnail.pixelColor(18, 12), QColor(Qt::black));
}

void LayersSmartFiltersTest::editSmartFilterIsGatedOnKind()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();

    // Camera Raw is editable; an out-of-range index (no dialog) is not.
    QCOMPARE(pictura::layer_smart_filter_edit_kind(*view, path, 0), 1);
    QVERIFY(layersTest(*panel).smartFilterMenuEnabledForTest(path + QStringLiteral("/@sf/0"),
                                                 QStringLiteral("Edit Smart Filter…")));
    QCOMPARE(pictura::layer_smart_filter_edit_kind(*view, path, 9), 0);
    QVERIFY(!layersTest(*panel).smartFilterMenuEnabledForTest(path + QStringLiteral("/@sf/9"),
                                                  QStringLiteral("Edit Smart Filter…")));
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::editSmartFilterRequestsTheDialog()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();

    QString gotPath;
    int gotIndex = -1;
    connect(panel, &pictura::LayersPanel::smartFilterEditRequested, panel,
            [&](const QString& p, int i) {
                gotPath = p;
                gotIndex = i;
            });
    // The window re-dispatches the filter's own command, which opens the modal
    // dialog; close it from the event loop and record that it appeared.
    bool opened = false;
    QTimer::singleShot(0, [&opened] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<pictura::PicturaRawDialog*>(widget);
                dialog && dialog->isVisible()) {
                opened = true;
                dialog->reject();
            }
        }
    });
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(path + QStringLiteral("/@sf/0"),
                                                       QStringLiteral("Edit Smart Filter…")));
    QCOMPARE(gotPath, path);
    QCOMPARE(gotIndex, 0);
    QVERIFY2(opened, "Edit Smart Filter… reopened the filter dialog");
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::blendingOptionsDialogOpensPrefilled()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    QVERIFY(pictura::smart_filter_blend_apply(*view, path, 0, 40, QStringLiteral("mul ")));

    bool seen = false;
    bool checked = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeBlendingDialog();
        if (!dialog) {
            return;
        }
        seen = true;
        auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("smartFilterBlendMode"));
        auto* opacity = dialog->findChild<QSpinBox*>(QStringLiteral("smartFilterBlendOpacity"));
        auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("smartFilterBlendPreview"));
        checked = mode && mode->currentData().toString() == QStringLiteral("mul ")
                  && opacity && opacity->value() == 40 && preview && preview->isChecked();
        dialog->reject();
    });
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(
        path + QStringLiteral("/@sf/0"),
        QStringLiteral("Edit Smart Filter Blending Options…")));
    QVERIFY2(seen, "the blending options dialog opened");
    QVERIFY2(checked, "the dialog shows the stored mode, opacity, and Preview");
    QCOMPARE(pictura::layer_smart_filter_blend_mode(*view, path, 0), QStringLiteral("mul "));
    QCOMPARE(pictura::layer_smart_filter_opacity(*view, path, 0), 40);
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::blendingOptionsGateModes()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    QVERIFY(pictura::convert_image_mode(*view, QStringLiteral("lab")));
    QVERIFY(!pictura::smart_filter_blend_mode_allowed(*view, QStringLiteral("idiv")));
    QVERIFY(pictura::smart_filter_blend_mode_allowed(*view, QStringLiteral("mul ")));
    panel->setView(view);
    panel->refresh();

    bool seen = false;
    bool checked = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeBlendingDialog();
        if (!dialog) {
            return;
        }
        seen = true;
        auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("smartFilterBlendMode"));
        auto* model = mode ? qobject_cast<QStandardItemModel*>(mode->model()) : nullptr;
        if (!mode || !model) {
            dialog->reject();
            return;
        }
        checked = true;
        for (const QString& key :
             {QStringLiteral("idiv"), QStringLiteral("div "), QStringLiteral("lite"),
              QStringLiteral("dark"), QStringLiteral("diff"), QStringLiteral("smud"),
              QStringLiteral("fsub"), QStringLiteral("fdiv")}) {
            const int index = mode->findData(key);
            if (index < 0 || !model->item(index) || model->item(index)->isEnabled()) {
                checked = false;
                break;
            }
        }
        dialog->reject();
    });
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(
        path + QStringLiteral("/@sf/0"),
        QStringLiteral("Edit Smart Filter Blending Options…")));
    QVERIFY2(seen, "the blending options dialog opened on a Lab document");
    QVERIFY2(checked, "modes disallowed in Lab are disabled in the combo");
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::blendingOptionsPreviewAndCancel()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QImage before = view->image();
    const int states = view->history_count();

    bool seen = false;
    bool previewChanged = false;
    bool historyStable = false;
    bool offRestored = false;
    bool onChanged = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeBlendingDialog();
        if (!dialog) {
            return;
        }
        seen = true;
        auto* opacity = dialog->findChild<QSpinBox*>(QStringLiteral("smartFilterBlendOpacity"));
        auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("smartFilterBlendPreview"));
        if (!opacity || !preview) {
            dialog->reject();
            return;
        }
        opacity->setValue(25);
        previewChanged = view->image() != before;
        historyStable = view->history_count() == states;
        preview->setChecked(false);
        offRestored = view->image() == before;
        preview->setChecked(true);
        onChanged = view->image() != before;
        dialog->reject();
    });
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(
        path + QStringLiteral("/@sf/0"),
        QStringLiteral("Edit Smart Filter Blending Options…")));
    QVERIFY2(seen, "the blending options dialog opened");
    QVERIFY2(previewChanged, "changing opacity previews on the canvas");
    QVERIFY2(historyStable, "preview records no history");
    QVERIFY2(offRestored, "unchecking Preview restores the committed image");
    QVERIFY2(onChanged, "rechecking Preview previews again");
    QVERIFY(view->image() == before);
    QCOMPARE(view->history_count(), states);
    QCOMPARE(pictura::layer_smart_filter_blend_mode(*view, path, 0), QStringLiteral("norm"));
    QCOMPARE(pictura::layer_smart_filter_opacity(*view, path, 0), 100);
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::blendingOptionsCommitAndUndo()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QImage before = view->image();
    const int states = view->history_count();

    bool seen = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeBlendingDialog();
        if (!dialog) {
            return;
        }
        seen = true;
        auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("smartFilterBlendMode"));
        auto* opacity = dialog->findChild<QSpinBox*>(QStringLiteral("smartFilterBlendOpacity"));
        if (mode) {
            mode->setCurrentIndex(mode->findData(QStringLiteral("mul ")));
        }
        if (opacity) {
            opacity->setValue(40);
        }
        dialog->accept();
    });
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(
        path + QStringLiteral("/@sf/0"),
        QStringLiteral("Edit Smart Filter Blending Options…")));
    QVERIFY2(seen, "the blending options dialog opened");
    QCOMPARE(view->history_count(), states + 1);
    QCOMPARE(view->history_label(view->history_index()),
             QStringLiteral("Smart Filter Blending Options"));
    QCOMPARE(pictura::layer_smart_filter_blend_mode(*view, path, 0), QStringLiteral("mul "));
    QCOMPARE(pictura::layer_smart_filter_opacity(*view, path, 0), 40);
    QVERIFY(view->image() != before);

    QVERIFY(view->undo());
    QCOMPARE(pictura::layer_smart_filter_blend_mode(*view, path, 0), QStringLiteral("norm"));
    QCOMPARE(pictura::layer_smart_filter_opacity(*view, path, 0), 100);
    QVERIFY(view->image() == before);

    const int afterUndo = view->history_count();
    bool seenAgain = false;
    QTimer::singleShot(0, [&] {
        if (auto* dialog = activeBlendingDialog()) {
            seenAgain = true;
            dialog->accept();
        }
    });
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(
        path + QStringLiteral("/@sf/0"),
        QStringLiteral("Edit Smart Filter Blending Options…")));
    QVERIFY2(seenAgain, "the blending options dialog reopened");
    QCOMPARE(view->history_count(), afterUndo);
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::menuTogglesAndClearsFilters()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();

    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(path + QStringLiteral("/@sf"),
                                                       QStringLiteral("Disable Smart Filters")));
    QVERIFY(!pictura::layer_smart_filters_enabled(*view, path));
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(path + QStringLiteral("/@sf"),
                                                       QStringLiteral("Enable Smart Filters")));
    QVERIFY(pictura::layer_smart_filters_enabled(*view, path));
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(path + QStringLiteral("/@sf"),
                                                       QStringLiteral("Clear Smart Filters")));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::filterRowDisablesAndDeletes()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();

    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(path + QStringLiteral("/@sf/0"),
                                                       QStringLiteral("Disable Smart Filter")));
    QVERIFY(!pictura::layer_smart_filter_visible(*view, path, 0));
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(path + QStringLiteral("/@sf/0"),
                                                       QStringLiteral("Delete Smart Filter")));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
    QVERIFY(window_->closeActiveDocument(false));
}

// The Smart Filters group row's card is a square (1:1) with no black outline on
// a non-square document (#982).
void LayersSmartFiltersTest::smartFiltersListToggleSitsOnTheLayerRow()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QString group = path + QStringLiteral("/@sf");
    auto* tree = panel->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel).itemDelegateForTest());
    QVERIFY(tree && delegate);
    const QModelIndex layer = indexForPath(tree->model(), path);
    const QModelIndex header = indexForPath(tree->model(), group);
    QVERIFY(layer.isValid() && header.isValid());
    QVERIFY2(layer.data(pictura::FiltersListOpenRole).toBool(), "a filtered layer opens the list");
    QVERIFY2(!header.data(pictura::ExpandableRole).toBool(), "the header has no chevron");
    const QRect toggle = delegate->listToggleRect(tree->visualRect(layer), layer);
    QVERIFY2(!toggle.isEmpty(), "the layer row draws the list toggle");
    QVERIFY2(toggle.left() > tree->visualRect(layer).center().x(), "the toggle is right-aligned");

    const QImage open = layersTest(*panel).rowImageForTest(path);
    QVERIFY(layersTest(*panel).clickListToggleForTest(path));
    QCoreApplication::processEvents();
    const QImage closed = layersTest(*panel).rowImageForTest(path);
    QVERIFY(!open.isNull() && !closed.isNull());
    bool flipped = false;
    for (int y = toggle.top(); y <= toggle.bottom() && !flipped; ++y) {
        for (int x = toggle.left(); x <= toggle.right(); ++x) {
            if (open.pixelColor(x, y) != closed.pixelColor(x, y)) {
                flipped = true;
                break;
            }
        }
    }
    QVERIFY2(flipped, "the list toggle points down when closed and up when open");
}

void LayersSmartFiltersTest::closingTheListHidesTheGroup()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QString group = path + QStringLiteral("/@sf");
    QVERIFY(layersTest(*panel).rowExistsForTest(group));
    QVERIFY(layersTest(*panel).clickListToggleForTest(path));
    QCoreApplication::processEvents();
    QVERIFY2(!layersTest(*panel).rowExistsForTest(group), "closing hides the header");
    QVERIFY2(!layersTest(*panel).rowExistsForTest(group + QStringLiteral("/0")), "closing hides the rows");
}

void LayersSmartFiltersTest::nestedRowsFormOneCell()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QString group = path + QStringLiteral("/@sf");
    const QImage header = layersTest(*panel).rowImageForTest(group);
    const QImage last = layersTest(*panel).rowImageForTest(group + QStringLiteral("/0"));
    QVERIFY(!header.isNull() && !last.isNull());
    QVERIFY2(header.height() >= 24, "a synthetic row keeps its minimum vertical padding");
    const QColor headerBottom =
        header.pixelColor(header.width() / 2, header.height() - 1);
    const QColor lastBottom = last.pixelColor(last.width() / 2, last.height() - 1);
    QVERIFY2(headerBottom != lastBottom, "the open list has no rule between its rows");
    QVERIFY2(headerBottom == header.pixelColor(header.width() / 2, header.height() - 2),
             "the group header does not draw a bottom rule");
    QVERIFY2(lastBottom.lightness() < headerBottom.lightness(),
             "the block closes after the last row");
    const int border = pictura::LayerRowDelegate::kEyeColumn - 1;
    QCOMPARE(header.pixelColor(border, header.height() / 2),
             last.pixelColor(border, last.height() / 2));
}

void LayersSmartFiltersTest::syntheticRowsHaveNoThumbnail()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QString group = path + QStringLiteral("/@sf");
    const QString filter = group + QStringLiteral("/0");
    QVERIFY(!layersTest(*panel).rowThumbRectForTest(group).isEmpty());
    QVERIFY2(layersTest(*panel).rowThumbRectForTest(filter).isEmpty(),
             "a filter row draws no thumbnail");
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(group, QStringLiteral("Delete Filter Mask")));
    QVERIFY2(layersTest(*panel).rowThumbRectForTest(group).isEmpty(),
             "a Smart Filters header without a mask draws no thumbnail");
    auto* tree = panel->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel).itemDelegateForTest());
    QVERIFY(tree && delegate);
    const QModelIndex layer = indexForPath(tree->model(), path);
    const QModelIndex header = indexForPath(tree->model(), group);
    QVERIFY(layer.isValid() && header.isValid());
    const QRect hr = tree->visualRect(header);
    const QRect slot = delegate->imageThumbBox(QRect(0, 0, hr.width(), hr.height()), layer);
    QVERIFY(!slot.isEmpty());
    const QImage headerImage = layersTest(*panel).rowImageForTest(group);
    const QImage childImage = layersTest(*panel).rowImageForTest(filter);
    QVERIFY(!headerImage.isNull() && !childImage.isNull());
    const QColor surface = headerImage.pixelColor(headerImage.width() - 4, 1);
    QCOMPARE(headerImage.pixelColor(slot.center()), surface);
    QCOMPARE(childImage.pixelColor(slot.center()), surface);
}

void LayersSmartFiltersTest::smartFilterMaskThumbMatchesLayerThumb()
{
    const QList<QSize> sizes{QSize(400, 100), QSize(80, 160)};
    for (const QSize& size : sizes) {
        QVERIFY(window_->newDocument(QStringLiteral("MaskThumbAspect"), size.width(), size.height(),
                                     QStringLiteral("rgb"), 8, QStringLiteral("white")));
        auto* view = window_->activeView();
        auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
        QVERIFY(view && panel);
        const QString path = view->add_solid_fill(0xff808080u);
        QVERIFY(!path.isEmpty());
        QVERIFY(view->rasterize_fill_content(path));
        QVERIFY(view->convert_to_smart_object(path));
        QVERIFY(view->apply_pictura_raw_filter(path, QStringLiteral("Temp=20;Ex12=1.5")));
        panel->setView(view);
        panel->refresh();
        QCoreApplication::processEvents();
        layersTest(*panel).expandForTest(path);
        layersTest(*panel).expandForTest(path + QStringLiteral("/@sf"));
        QCoreApplication::processEvents();

        auto* tree = panel->findChild<QTreeView*>();
        auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel).itemDelegateForTest());
        QVERIFY(tree && delegate);
        const QModelIndex layer = indexForPath(tree->model(), path);
        const QModelIndex group = indexForPath(tree->model(), path + QStringLiteral("/@sf"));
        QVERIFY(layer.isValid() && group.isValid());
        const QRect layerCard =
            delegate->thumbRect(tree->visualRect(layer), layer);
        const QRect maskCard = delegate->thumbRect(tree->visualRect(group), group);
        QVERIFY2(!layerCard.isEmpty() && !maskCard.isEmpty(), "both thumbnails draw");
        QCOMPARE(tree->visualRect(group).height(), tree->visualRect(layer).height());
        QCOMPARE(maskCard.size(), layerCard.size());
        if (size.width() > size.height()) {
            QCOMPARE(maskCard.width(), 3 * maskCard.height());
        } else {
            QCOMPARE(maskCard.height(), 2 * maskCard.width());
        }
        const QImage mask = pictura::layer_smart_filter_mask_thumbnail(*view, path, 24);
        QVERIFY(!mask.isNull());
        QCOMPARE(mask.width() * maskCard.height(), mask.height() * maskCard.width());
        QVERIFY(window_->closeActiveDocument(false));
    }
}

void LayersSmartFiltersTest::clickingSmartFilterMaskThumbActivatesMask()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    const QString group = path + QStringLiteral("/@sf");
    QVERIFY(!layersTest(*panel).rowThumbRectForTest(group).isEmpty());
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(path), pictura::ActiveThumbContent);
    const QImage before = layersTest(*panel).rowImageForTest(group);
    QVERIFY(layersTest(*panel).clickMaskThumbnailForTest(group));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_edit_target_get(*view), group);
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(path), 0);
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(group), pictura::ActiveThumbMask);
    QVERIFY(layersTest(*panel).rowMaskTargetForTest(group));
    const QImage after = layersTest(*panel).rowImageForTest(group);
    QVERIFY(!after.isNull() && after != before);

    QVERIFY(layersTest(*panel).clickLayerThumbnailForTest(path));
    QCoreApplication::processEvents();
    QVERIFY(pictura::mask_edit_target_get(*view).isEmpty());
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(path), pictura::ActiveThumbContent);
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(group), 0);
    QVERIFY(!layersTest(*panel).rowMaskTargetForTest(group));
}

void LayersSmartFiltersTest::onlyTargetedMaskThumbnailIsActive()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    // The solid-fill layer keeps its default reveal-all mask through
    // rasterizing and conversion; add one only when it is missing.
    QVERIFY(pictura::layer_mask_present_path(*view, path)
            || pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-all")));
    const QString group = path + QStringLiteral("/@sf");
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();

    QVERIFY(layersTest(*panel).clickMaskThumbnailForTest(group));
    QCOMPARE(pictura::mask_edit_target_get(*view), group);
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(path), 0);
    QVERIFY(!layersTest(*panel).rowMaskTargetForTest(path));
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(group), pictura::ActiveThumbMask);

    QVERIFY(layersTest(*panel).clickMaskThumbnailForTest(path));
    QCOMPARE(pictura::mask_edit_target_get(*view), path);
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(path), pictura::ActiveThumbMask);
    QVERIFY(layersTest(*panel).rowMaskTargetForTest(path));
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(group), 0);
}

void LayersSmartFiltersTest::shiftClickBypassesOnlyTheFilterMask()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    const QString group = path + QStringLiteral("/@sf");
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    QVERIFY(layersTest(*panel).clickMaskThumbnailForTest(group));
    const quint32 filtered = view->sample_argb(32, 32);
    QVERIFY(view->begin_paint(0xff000000u, 0xffffffffu, 24, 100, 100, 0, 100, 100, 25,
                              QStringLiteral("normal"), false, false));
    QVERIFY(view->paint_dab(32.0, 32.0, 1.0));
    QVERIFY(view->end_paint());
    const quint32 masked = view->sample_argb(32, 32);
    QVERIFY(masked != filtered);
    const int history = view->history_count();
    panel->refresh();
    const QImage coverage = layersTest(*panel).rowThumbnailForTest(group);
    QVERIFY(!coverage.isNull());

    QVERIFY(layersTest(*panel).shiftClickMaskThumbnailForTest(group));
    QVERIFY(layersTest(*panel).rowMaskDisabledForTest(group));
    QVERIFY(pictura::layer_smart_filters_enabled(*view, path));
    QCOMPARE(view->sample_argb(32, 32), filtered);
    // The disabled mask is crossed out, its coverage kept underneath.
    QVERIFY(layersTest(*panel).rowThumbnailForTest(group) != coverage);
    QCOMPARE(view->history_count(), history + 1);

    QVERIFY(layersTest(*panel).shiftClickMaskThumbnailForTest(group));
    QVERIFY(!layersTest(*panel).rowMaskDisabledForTest(group));
    QCOMPARE(view->sample_argb(32, 32), masked);
    QCOMPARE(layersTest(*panel).rowThumbnailForTest(group), coverage);
    QCOMPARE(view->history_count(), history + 2);

    QVERIFY(view->undo());
    QCOMPARE(view->sample_argb(32, 32), filtered);
}

void LayersSmartFiltersTest::altClickSmartFilterMaskTogglesSolo()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    const QString group = path + QStringLiteral("/@sf");
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    QVERIFY(!layersTest(*panel).rowThumbRectForTest(group).isEmpty());
    const int history = view->history_count();
    const int index = view->history_index();

    QVERIFY2(layersTest(*panel).altClickMaskThumbnailForTest(group), "filter mask thumbnail exists");
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_edit_target_get(*view), group);
    QCOMPARE(pictura::mask_solo_get(*view), group);
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(path), 0);
    QCOMPARE(layersTest(*panel).rowActiveThumbForTest(group), pictura::ActiveThumbMask);
    QVERIFY(layersTest(*panel).rowMaskTargetForTest(group));
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->history_index(), index);

    QVERIFY(layersTest(*panel).altClickMaskThumbnailForTest(group));
    QCoreApplication::processEvents();
    QVERIFY(pictura::mask_solo_get(*view).isEmpty());
    QCOMPARE(pictura::mask_edit_target_get(*view), group);

    QVERIFY(layersTest(*panel).altShiftClickMaskThumbnailForTest(group));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_overlay_path(*view), group);
    QVERIFY(layersTest(*panel).altShiftClickMaskThumbnailForTest(group));
    QCoreApplication::processEvents();
    QVERIFY(pictura::mask_overlay_path(*view).isEmpty());

    QVERIFY(layersTest(*panel).altClickMaskThumbnailForTest(group));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_solo_get(*view), group);
    const QString other = path == QStringLiteral("0") ? QStringLiteral("1") : QStringLiteral("0");
    panel->selectPaths({other}, other);
    QCoreApplication::processEvents();
    QVERIFY2(pictura::mask_solo_get(*view).isEmpty(), "another layer ends the filter mask solo");
    QVERIFY(pictura::mask_edit_target_get(*view).isEmpty());
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::paintSmartFilterMaskCoverageUndoAndPersist()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    const QString group = path + QStringLiteral("/@sf");
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    QVERIFY(layersTest(*panel).clickMaskThumbnailForTest(group));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_edit_target_get(*view), group);

    const quint32 before = view->sample_argb(32, 32);
    const QImage thumbBefore = layersTest(*panel).rowThumbnailForTest(group);
    QVERIFY(!thumbBefore.isNull());
    const int base = view->history_count();
    QVERIFY(view->begin_paint(0xff000000u, 0xffffffffu, 24, 100, 100, 0, 100, 100, 25,
                              QStringLiteral("normal"), false, false));
    QVERIFY(view->paint_dab(32.0, 32.0, 1.0));
    QVERIFY(view->sample_argb(32, 32) != before);
    view->cancel_paint();
    QCOMPARE(view->sample_argb(32, 32), before);
    QCOMPARE(view->history_count(), base);

    QVERIFY(view->begin_paint(0xff000000u, 0xffffffffu, 24, 100, 100, 0, 100, 100, 25,
                              QStringLiteral("normal"), false, false));
    QVERIFY(view->paint_dab(32.0, 32.0, 1.0));
    QVERIFY(view->end_paint());
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Brush"));
    QVERIFY2(view->sample_argb(32, 32) != before, "the filter mask hid the filter");
    panel->refresh();
    QCoreApplication::processEvents();
    const QImage thumbAfter = layersTest(*panel).rowThumbnailForTest(group);
    QVERIFY(!thumbAfter.isNull() && thumbAfter != thumbBefore);
    const QImage maskThumb = pictura::layer_smart_filter_mask_thumbnail(*view, group, 24);
    QVERIFY(!maskThumb.isNull() && maskThumb.pixelColor(12, 12).red() < 64);

    QVERIFY(view->undo());
    QCOMPARE(view->sample_argb(32, 32), before);
    QVERIFY(view->redo());
    QVERIFY2(view->sample_argb(32, 32) != before, "redo restores the painted mask");
    QVERIFY(view->mask_selection(group, QStringLiteral("new")));
    QCOMPARE(view->selection_coverage(32, 32), 0);
    QVERIFY(view->selection_coverage(4, 4) > 0);
    view->deselect();

    const quint32 painted = view->sample_argb(32, 32);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("filter-mask.psd"));
    QVERIFY(view->save(file));
    QVERIFY(window_->openDocumentAtPath(file));
    view = window_->activeView();
    QVERIFY(view);
    QCOMPARE(view->sample_argb(32, 32), painted);
    QVERIFY(pictura::layer_has_smart_filter_mask(*view, path));
    QVERIFY(view->mask_selection(group, QStringLiteral("new")));
    QCOMPARE(view->selection_coverage(32, 32), 0);
    QVERIFY(view->selection_coverage(4, 4) > 0);
    view->deselect();
    const QImage reopenedThumb = pictura::layer_smart_filter_mask_thumbnail(*view, group, 24);
    QVERIFY(!reopenedThumb.isNull() && reopenedThumb.pixelColor(12, 12).red() < 64);
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::fillAndEraseSmartFilterMask()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    const QString group = path + QStringLiteral("/@sf");
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    QVERIFY(layersTest(*panel).clickMaskThumbnailForTest(group));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::mask_edit_target_get(*view), group);

    const quint32 filtered = view->sample_argb(16, 16);
    QVERIFY(view->select_rect(0, 0, 32, 64, QStringLiteral("new"), 0.0));
    const int fillBase = view->history_count();
    QVERIFY(pictura::edit_fill(*view, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
    QCOMPARE(view->history_count(), fillBase + 1);
    QCOMPARE(view->history_label(fillBase), QStringLiteral("Fill"));
    QVERIFY2(view->sample_argb(16, 16) != filtered, "the filled filter mask hid the filter");
    QCOMPARE(view->sample_argb(48, 16), filtered);
    view->deselect();

    const pictura::PaintTip tip{20, 100, 100, 0, 25, 0, 1, 0, 0, 0};
    QVERIFY(pictura::begin_eraser(*view, 0xffffffffu, tip, 0, 100, 100, false, 1.0));
    QVERIFY(view->paint_dab(16.0, 16.0, 1.0));
    QVERIFY(view->end_paint());
    QCOMPARE(view->sample_argb(16, 16), filtered);
    QVERIFY(window_->closeActiveDocument(false));
}

void LayersSmartFiltersTest::nestedEyeAlignsWithImageThumb()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QString group = path + QStringLiteral("/@sf");
    auto* tree = panel->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel).itemDelegateForTest());
    QVERIFY(tree && delegate);
    const QModelIndex layer = indexForPath(tree->model(), path);
    const QModelIndex header = indexForPath(tree->model(), group);
    const QModelIndex child = indexForPath(tree->model(), group + QStringLiteral("/0"));
    QVERIFY(layer.isValid() && header.isValid() && child.isValid());
    const QRect hr = tree->visualRect(header);
    const QRect cr = tree->visualRect(child);
    const QRect he = delegate->eyeRect(hr, header);
    const QRect ce = delegate->eyeRect(cr, child);
    QCOMPARE(ce.left(), he.left() + pictura::LayerRowDelegate::kIndent);
    const QRect eyeColumn = delegate->eyeColumnRect(hr, header);
    QCOMPARE(eyeColumn.left(), delegate->imageSlotRight(hr, layer));
    const QRect mask = delegate->thumbRect(hr, header);
    QVERIFY(!mask.isEmpty());
    QCOMPARE(mask.left() - eyeColumn.right() - 1, pictura::LayerRowDelegate::kNameGap / 2);
    const QRect name = delegate->nameRect(hr, header);
    QCOMPARE(name.left() - mask.right() - 1, pictura::LayerRowDelegate::kNameGap / 2);
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(group, QStringLiteral("Delete Filter Mask")));
    const QRect masklessName = layersTest(*panel).rowNameRectForTest(group);
    const QRect masklessEye = layersTest(*panel).rowEyeRectForTest(group);
    QVERIFY(!masklessName.isEmpty() && !masklessEye.isEmpty());
    QVERIFY2(masklessName.left() - masklessEye.right() <= 7, "the eye-to-name spacing is halved");
}

void LayersSmartFiltersTest::oneToggleControlsBothLists()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    QVERIFY(pictura::layer_style_set(*window_->activeView(), path,
                                     QStringLiteral("dropShadow.on"), 1.0));
    pictura::layer_style_commit(*window_->activeView(), QStringLiteral("Layer Style"));
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    auto* tree = panel->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel).itemDelegateForTest());
    QVERIFY(tree && delegate);
    const QModelIndex layer = indexForPath(tree->model(), path);
    QVERIFY(layer.isValid());
    QVERIFY2(delegate->hasListToggle(layer), "one toggle covers both lists");
    QCOMPARE(delegate->listToggleAdvance(layer),
             pictura::LayerRowDelegate::kChevronWidth + 3);
    QVERIFY2(layer.data(pictura::EffectsListOpenRole).toBool(), "effects are open");
    QVERIFY2(layer.data(pictura::FiltersListOpenRole).toBool(), "filters are open");
    QVERIFY(layersTest(*panel).rowExistsForTest(path + QStringLiteral("/@fx")));
    QVERIFY(layersTest(*panel).rowExistsForTest(path + QStringLiteral("/@sf")));
    QVERIFY(layersTest(*panel).clickListToggleForTest(path));
    QCoreApplication::processEvents();
    QVERIFY2(!layersTest(*panel).rowExistsForTest(path + QStringLiteral("/@fx")), "closing hides effects");
    QVERIFY2(!layersTest(*panel).rowExistsForTest(path + QStringLiteral("/@sf")), "closing hides filters");
    QVERIFY(layersTest(*panel).clickListToggleForTest(path));
    QCoreApplication::processEvents();
    QVERIFY2(layersTest(*panel).rowExistsForTest(path + QStringLiteral("/@fx")), "reopening shows effects");
    QVERIFY2(layersTest(*panel).rowExistsForTest(path + QStringLiteral("/@sf")), "reopening shows filters");
}

void LayersSmartFiltersTest::noRuleBetweenGroups()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    QVERIFY(pictura::layer_style_set(*window_->activeView(), path,
                                     QStringLiteral("dropShadow.on"), 1.0));
    pictura::layer_style_commit(*window_->activeView(), QStringLiteral("Layer Style"));
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    const QImage filter = layersTest(*panel).rowImageForTest(path + QStringLiteral("/@sf/0"));
    const QImage effect = layersTest(*panel).rowImageForTest(path + QStringLiteral("/@fx/dropShadow"));
    QVERIFY(!effect.isNull() && !filter.isNull());
    const QColor filterBottom = filter.pixelColor(filter.width() / 2, filter.height() - 1);
    const QColor filterInterior = filter.pixelColor(filter.width() / 2, filter.height() - 2);
    const QColor effectBottom = effect.pixelColor(effect.width() / 2, effect.height() - 1);
    const QColor effectInterior = effect.pixelColor(effect.width() / 2, effect.height() - 2);
    QCOMPARE(filterBottom, filterInterior);
    QVERIFY2(effectBottom.lightness() < effectInterior.lightness(),
             "the last list row closes the block");
}

void LayersSmartFiltersTest::clickingFilterRowSelectsLayer()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    // Start on a different layer so the click has to move the document target.
    panel->selectPaths({QStringLiteral("0")}, QStringLiteral("0"));
    QCOMPARE(panel->targetLayerPaths(), QStringList{QStringLiteral("0")});
    for (const QString& row :
         {path + QStringLiteral("/@sf"), path + QStringLiteral("/@sf/0")}) {
        panel->selectPaths({QStringLiteral("0")}, QStringLiteral("0"));
        QVERIFY2(layersTest(*panel).clickRowForTest(row), "click the synthetic row");
        QCoreApplication::processEvents();
        QCOMPARE(panel->currentPath(), path);
        QCOMPARE(panel->selectedPaths(), QStringList{path});
        QCOMPARE(panel->targetLayerPaths(), QStringList{path});
    }
}

void LayersSmartFiltersTest::hiddenFilterShowsFadedEye()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    const QString childPath = path + QStringLiteral("/@sf/0");
    auto* tree = panel->findChild<QTreeView*>();
    auto* delegate = static_cast<pictura::LayerRowDelegate*>(layersTest(*panel).itemDelegateForTest());
    QVERIFY(tree && delegate);
    const QModelIndex child = indexForPath(tree->model(), childPath);
    QVERIFY(child.isValid());
    const QRect vr = tree->visualRect(child);
    const QRect eye = delegate->eyeRect(QRect(0, 0, vr.width(), vr.height()), child);
    const QImage visible = layersTest(*panel).rowImageForTest(childPath);
    QVERIFY(!visible.isNull());
    QVERIFY(layersTest(*panel).clickSmartFilterEyeForTest(childPath));
    QCoreApplication::processEvents();
    const QImage hidden = layersTest(*panel).rowImageForTest(childPath);
    QVERIFY(!hidden.isNull());
    const QColor visibleEye = visible.pixelColor(eye.center());
    const QColor hiddenEye = hidden.pixelColor(eye.center());
    const QColor surface = hidden.pixelColor(hidden.width() - 4, 1);
    QVERIFY2(hiddenEye != surface, "the hidden row paints the eye-off glyph");
    QVERIFY2(hiddenEye != visibleEye, "the hidden glyph is faded");
    QVERIFY2(hiddenEye.lightness() > visibleEye.lightness(),
             "the 50% glyph blends toward the row surface");

    // The eye slot stays the toggle target: a second click re-enables the row.
    QVERIFY(layersTest(*panel).clickSmartFilterEyeForTest(childPath));
    QCoreApplication::processEvents();
    QVERIFY2(layersTest(*panel).rowVisibleForTest(childPath),
             "the second click switches the filter back on");
}

void LayersSmartFiltersTest::filterRowStillDrags()
{
    const QString path = filteredSmartObject();
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && panel);
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    const QString child = path + QStringLiteral("/@sf/0");
    QCOMPARE(layersTest(*panel).dragPathsForSyntheticForTest(child), QStringList{child});
    QVERIFY2(layersTest(*panel).dragPathsForSyntheticForTest(path + QStringLiteral("/@sf")).isEmpty(),
             "the Smart Filters header does not drag");
    QCOMPARE(layersTest(*panel).dragPathsForSyntheticForTest(path), QStringList{path});
}

PICTURA_QT_TEST_MAIN(LayersSmartFiltersTest)
#include "tst_layers_smart_filters.moc"
