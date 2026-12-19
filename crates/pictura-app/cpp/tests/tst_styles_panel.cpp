// Styles panel (#512): the dock surface, thumbnails and display modes, apply
// and Shift-append on the selected layers, drag apply on Layers rows and the
// canvas, create/clear/rename/delete, `.asl` save, defaults and libraries.

#include <QtTest/QtTest>

#include "api/layers_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "panels/layers_panel.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "panels/styles_panel.h"
#include "preset_store.h"
#include "qt_test_support.h"

#include <QtCore/QDir>
#include <QtCore/QMimeData>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QDragMoveEvent>
#include <QtGui/QDropEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>

#include <memory>

using namespace pictura;

namespace {

constexpr int kNameRole = Qt::UserRole + 1;

const PresetRows& styles()
{
    return PresetStore::current().rows(PresetType::Styles);
}

int styleRow(const QString& name)
{
    for (int i = 0; i < styles().size(); ++i) {
        if (styles().at(i).name == name) {
            return i;
        }
    }
    return -1;
}

QStringList styleNames()
{
    QStringList names;
    for (const auto& row : styles()) {
        names.push_back(row.name);
    }
    return names;
}

} // namespace

class StylesPanelTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void windowCommandToggles();
    void listsPresetsWithThumbnails();
    void displayModesChangePresentation();
    void clickReplacesOnSelectedLayers();
    void shiftClickAppends();
    void backgroundTakesNoStyle();
    void dropOnLayersRowApplies();
    void dropOnCanvasAppliesToLayerUnderPointer();
    void dropOnBackgroundRowRefused();
    void createCapturesActiveLayerStyle();
    void createNeedsAStyledLayer();
    void clearStyleRemovesEffects();
    void renameAndDeleteChangeSharedList();
    void saveStylesWritesAsl();
    void defaultSetShipsAndResets();
    void discoveredLibrariesListed();

private:
    // A white Background "0" under pixel layers "1" and "2", both a 10x10
    // square at (10, 10); layer "1" carries a Stroke.
    void setupLayers();
    void showPanel();
    void clickRow(int row, Qt::KeyboardModifiers modifiers);
    bool on(const QString& path, const QString& effect) const;
    std::unique_ptr<QMimeData> styleMime(const QString& name) const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
    PictureView* view_ = nullptr;
    StylesPanel* panel_ = nullptr;
    LayersPanel* layers_ = nullptr;
};

void StylesPanelTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    window_->resize(1200, 800);
    window_->show();
    panel_ = window_->findChild<StylesPanel*>(QStringLiteral("stylesPanel"));
    layers_ = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel_ && layers_);
}

void StylesPanelTest::init()
{
    QString error;
    QVERIFY2(PresetStore::current().reset(PresetType::Styles, false, &error), qPrintable(error));
    panel_->setDisplayMode(StylesPanel::DisplayMode::SmallThumbnail);
}

void StylesPanelTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
}

void StylesPanelTest::setupLayers()
{
    QVERIFY(window_->newDocument(QStringLiteral("Styles"), 40, 40, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    QVERIFY(view_);
    view_->select_rect(10, 10, 10, 10, QStringLiteral("new"), 0.0);
    QCOMPARE(view_->layer_via_copy(QStringLiteral("0")), QStringLiteral("1"));
    view_->select_rect(10, 10, 10, 10, QStringLiteral("new"), 0.0);
    QCOMPARE(view_->layer_via_copy(QStringLiteral("1")), QStringLiteral("2"));
    view_->deselect();
    QVERIFY(view_->background_from_layer(QStringLiteral("0")));
    QVERIFY(layer_style_set(*view_, QStringLiteral("1"), QStringLiteral("stroke.on"), 1.0));
    layer_style_commit(*view_, QStringLiteral("Layer Style"));
    panel_->setView(view_);
    layers_->refresh();
    QCoreApplication::processEvents();
}

void StylesPanelTest::showPanel()
{
    PanelColumn* column = window_->columnForPanel(QStringLiteral("stylesPanel"));
    QVERIFY(column);
    if (!column->isPanelVisible(QStringLiteral("stylesPanel"))) {
        window_->registry()->action(QString::fromLatin1(command_ids::WindowPanelsStyles))->trigger();
    }
    PanelGroup* group = column->groupForPanel(QStringLiteral("stylesPanel"));
    QVERIFY(group && group->setCurrentPanel(QStringLiteral("stylesPanel")));
    QTRY_VERIFY(panel_->isVisible());
    QCoreApplication::processEvents();
}

void StylesPanelTest::clickRow(int row, Qt::KeyboardModifiers modifiers)
{
    QListWidget* list = panel_->listForTest();
    QVERIFY(row >= 0 && row < list->count());
    list->scrollToItem(list->item(row));
    const QRect rect = list->visualItemRect(list->item(row));
    QVERIFY(rect.isValid());
    QTest::mouseClick(list->viewport(), Qt::LeftButton, modifiers, rect.center());
    QCoreApplication::processEvents();
}

bool StylesPanelTest::on(const QString& path, const QString& effect) const
{
    return layer_style_value(*view_, path, effect + QStringLiteral(".on")) == 1.0;
}

std::unique_ptr<QMimeData> StylesPanelTest::styleMime(const QString& name) const
{
    auto mime = std::make_unique<QMimeData>();
    const int row = styleRow(name);
    if (row >= 0) {
        mime->setData(kStylePresetMimeType, styles().at(row).native);
    }
    return mime;
}

void StylesPanelTest::windowCommandToggles()
{
    PanelColumn* column = window_->columnForPanel(QStringLiteral("stylesPanel"));
    QVERIFY(column);
    QAction* action = window_->registry()->action(QString::fromLatin1(command_ids::WindowPanelsStyles));
    QVERIFY(action && action->isCheckable());
    const bool shown = column->isPanelVisible(QStringLiteral("stylesPanel"));
    action->trigger();
    QCOMPARE(column->isPanelVisible(QStringLiteral("stylesPanel")), !shown);
    QCOMPARE(action->isChecked(), !shown);
    action->trigger();
    QCOMPARE(column->isPanelVisible(QStringLiteral("stylesPanel")), shown);
    QCOMPARE(action->isChecked(), shown);
}

void StylesPanelTest::listsPresetsWithThumbnails()
{
    QListWidget* list = panel_->listForTest();
    QVERIFY(styles().size() >= 8);
    QCOMPARE(list->count(), styles().size());
    for (int i = 0; i < list->count(); ++i) {
        QListWidgetItem* item = list->item(i);
        QCOMPARE(item->data(kNameRole).toString(), styles().at(i).name);
        QCOMPARE(item->toolTip(), styles().at(i).name);
        QVERIFY(item->text().isEmpty());
        const QImage image = item->icon().pixmap(64, 64).toImage();
        QVERIFY2(!image.isNull(), qPrintable(styles().at(i).name));
        // An unstyled sample is only the white backdrop and the grey square.
        bool styled = false;
        for (int y = 0; y < image.height() && !styled; ++y) {
            for (int x = 0; x < image.width() && !styled; ++x) {
                const QRgb pixel = image.pixel(x, y) | 0xff000000u;
                styled = pixel != 0xffffffffu && pixel != 0xffccccccu;
            }
        }
        QVERIFY2(styled, qPrintable(styles().at(i).name));
    }
}

void StylesPanelTest::displayModesChangePresentation()
{
    QListWidget* list = panel_->listForTest();
    QMenu menu;
    const QStringList ids{QStringLiteral("styles.display.text"),
                          QStringLiteral("styles.display.smallThumbnail"),
                          QStringLiteral("styles.display.largeThumbnail"),
                          QStringLiteral("styles.display.smallList"),
                          QStringLiteral("styles.display.largeList")};
    for (const QString& id : ids) {
        menu.addAction(id)->setData(id);
    }
    struct Expect {
        QListView::ViewMode mode;
        int icon;
        bool text;
    };
    const Expect expected[] = {{QListView::ListMode, 0, true},
                               {QListView::IconMode, 32, false},
                               {QListView::IconMode, 64, false},
                               {QListView::ListMode, 16, true},
                               {QListView::ListMode, 32, true}};
    for (int i = 0; i < ids.size(); ++i) {
        panel_->runPresetCommand(ids.at(i));
        QCOMPARE(list->viewMode(), expected[i].mode);
        QCOMPARE(list->iconSize().width(), expected[i].icon);
        QCOMPARE(!list->item(0)->text().isEmpty(), expected[i].text);
        QCOMPARE(list->item(0)->icon().isNull(), expected[i].icon == 0);
        panel_->updatePanelMenu(&menu);
        for (QAction* action : menu.actions()) {
            if (ids.contains(action->data().toString())) {
                QCOMPARE(action->isChecked(), action->data().toString() == ids.at(i));
            }
        }
    }
}

void StylesPanelTest::clickReplacesOnSelectedLayers()
{
    setupLayers();
    showPanel();
    set_layer_target(*view_, {QStringLiteral("1"), QStringLiteral("2")}, QStringLiteral("2"));
    const int states = view_->history_count();
    clickRow(styleRow(QStringLiteral("Soft Shadow")), Qt::NoModifier);
    QVERIFY(on(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QVERIFY(on(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(!on(QStringLiteral("1"), QStringLiteral("stroke")));
    QCOMPARE(view_->history_count(), states + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Apply Style"));
}

void StylesPanelTest::shiftClickAppends()
{
    setupLayers();
    showPanel();
    select_layer_path(*view_, QStringLiteral("1"));
    clickRow(styleRow(QStringLiteral("Soft Shadow")), Qt::ShiftModifier);
    QVERIFY(on(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QVERIFY(on(QStringLiteral("1"), QStringLiteral("stroke")));
}

void StylesPanelTest::backgroundTakesNoStyle()
{
    setupLayers();
    showPanel();
    select_layer_path(*view_, QStringLiteral("0"));
    const int states = view_->history_count();
    clickRow(styleRow(QStringLiteral("Soft Shadow")), Qt::NoModifier);
    QCOMPARE(view_->history_count(), states);
    QVERIFY(!layer_style_has(*view_, QStringLiteral("0")));
}

void StylesPanelTest::dropOnLayersRowApplies()
{
    setupLayers();
    select_layer_path(*view_, QStringLiteral("2"));
    const auto mime = styleMime(QStringLiteral("Soft Shadow"));
    QVERIFY(layers_->dropMimeForTest(mime.get(), QStringLiteral("1"), Qt::NoModifier));
    QVERIFY(on(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QVERIFY(!on(QStringLiteral("1"), QStringLiteral("stroke")));
    QVERIFY(!on(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QCOMPARE(selected_layer_paths(*view_), QStringList{QStringLiteral("2")});
    // Shift at the drop keeps the layer's other effects.
    QVERIFY(layer_style_set(*view_, QStringLiteral("2"), QStringLiteral("stroke.on"), 1.0));
    layer_style_commit(*view_, QStringLiteral("Layer Style"));
    QVERIFY(layers_->dropMimeForTest(mime.get(), QStringLiteral("2"), Qt::ShiftModifier));
    QVERIFY(on(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(on(QStringLiteral("2"), QStringLiteral("stroke")));
}

void StylesPanelTest::dropOnCanvasAppliesToLayerUnderPointer()
{
    setupLayers();
    ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    const auto mime = styleMime(QStringLiteral("Soft Shadow"));
    const QPoint pos = canvas->imageToWidget(QPointF(15.5, 15.5)).toPoint();
    QDragEnterEvent enter(pos, Qt::CopyAction, mime.get(), Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(canvas, &enter);
    QDragMoveEvent move(pos, Qt::CopyAction, mime.get(), Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(canvas, &move);
    QDropEvent drop(QPointF(pos), Qt::CopyAction, mime.get(), Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(canvas, &drop);
    QVERIFY(move.isAccepted() && drop.isAccepted());
    QVERIFY(on(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(!on(QStringLiteral("1"), QStringLiteral("dropShadow")));
}

void StylesPanelTest::dropOnBackgroundRowRefused()
{
    setupLayers();
    const int states = view_->history_count();
    const auto mime = styleMime(QStringLiteral("Soft Shadow"));
    QVERIFY(!layers_->dropMimeForTest(mime.get(), QStringLiteral("0"), Qt::NoModifier));
    QCOMPARE(view_->history_count(), states);
    QVERIFY(!layer_style_has(*view_, QStringLiteral("0")));
}

void StylesPanelTest::createCapturesActiveLayerStyle()
{
    setupLayers();
    QVERIFY(layer_style_set(*view_, QStringLiteral("1"), QStringLiteral("dropShadow.on"), 1.0));
    QVERIFY(layer_style_set(*view_, QStringLiteral("1"), QStringLiteral("dropShadow.distance"),
                            9.0));
    layer_style_commit(*view_, QStringLiteral("Layer Style"));
    select_layer_path(*view_, QStringLiteral("1"));
    panel_->refresh();
    QVERIFY(panel_->createStyle(QStringLiteral("Mine")));
    QCOMPARE(styleNames().last(), QStringLiteral("Mine"));
    QCOMPARE(panel_->listForTest()->count(), styles().size());
    select_layer_path(*view_, QStringLiteral("2"));
    panel_->applyRow(styles().size() - 1, false);
    QVERIFY(on(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QCOMPARE(layer_style_value(*view_, QStringLiteral("2"), QStringLiteral("dropShadow.distance")),
             9.0);
}

void StylesPanelTest::createNeedsAStyledLayer()
{
    setupLayers();
    select_layer_path(*view_, QStringLiteral("2"));
    panel_->refresh();
    QVERIFY(!panel_->newButtonForTest()->isEnabled());
    QMenu menu;
    QAction* create = menu.addAction(QStringLiteral("New Style…"));
    create->setData(QStringLiteral("styles.new"));
    panel_->updatePanelMenu(&menu);
    QVERIFY(!create->isEnabled());
    QVERIFY(!panel_->createStyle(QStringLiteral("Nothing")));

    select_layer_path(*view_, QStringLiteral("1"));
    panel_->refresh();
    QVERIFY(panel_->newButtonForTest()->isEnabled());
    panel_->updatePanelMenu(&menu);
    QVERIFY(create->isEnabled());
}

void StylesPanelTest::clearStyleRemovesEffects()
{
    setupLayers();
    select_layer_path(*view_, QStringLiteral("1"));
    panel_->refresh();
    const int states = view_->history_count();
    panel_->clearButtonForTest()->click();
    QVERIFY(!layer_style_has(*view_, QStringLiteral("1")));
    QCOMPARE(view_->history_count(), states + 1);
}

void StylesPanelTest::renameAndDeleteChangeSharedList()
{
    showPanel();
    QListWidget* list = panel_->listForTest();
    const QString first = styles().at(0).name;
    const QString second = styles().at(1).name;
    const QString third = styles().at(2).name;
    // Answer the rename prompt whenever it opens; it opens inside the
    // double-click, after any zero-delay timer queued here has already run.
    QTimer answer;
    answer.setInterval(20);
    connect(&answer, &QTimer::timeout, this, [] {
        if (auto* prompt = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
            prompt->setTextValue(QStringLiteral("Renamed"));
            prompt->accept();
        }
    });
    answer.start();
    list->setCurrentRow(0);
    // QTest's synthesized double-click does not reach itemDoubleClicked on
    // the offscreen platform; emit the view's own signal for the row instead.
    emit list->itemDoubleClicked(list->item(0));
    QTRY_COMPARE(styles().at(0).name, QStringLiteral("Renamed"));
    QVERIFY(!styleNames().contains(first));

    list->setCurrentRow(styleRow(second));
    panel_->deleteButtonForTest()->click();
    QVERIFY(!styleNames().contains(second));

    clickRow(styleRow(third), Qt::AltModifier);
    QTRY_VERIFY(!styleNames().contains(third));
    QCOMPARE(list->count(), styles().size());
}

void StylesPanelTest::saveStylesWritesAsl()
{
    QVERIFY(presetFileFilter(PresetType::Styles, true)
                .startsWith(QStringLiteral("Photoshop Styles (*.asl)")));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("Mine.asl"));
    const QStringList names = styleNames();
    QString error;
    QVERIFY2(savePresetFile(path, PresetType::Styles, styles(), &error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(file.read(8) == QByteArray("\0\x02" "8BSL\0\x03", 8));
    file.close();

    QVERIFY(PresetStore::current().replace(PresetType::Styles, {}, &error));
    const PresetImport report = readPresetFile(path, PresetType::Styles);
    QVERIFY2(report.ok, qPrintable(report.diagnostics));
    QVERIFY(PresetStore::current().commitImport(PresetType::Styles, report, true, false, &error));
    QCOMPARE(styleNames(), names);

    setupLayers();
    select_layer_path(*view_, QStringLiteral("2"));
    panel_->applyRow(styleRow(QStringLiteral("Soft Shadow")), false);
    QVERIFY(on(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QCOMPARE(layer_style_value(*view_, QStringLiteral("2"), QStringLiteral("dropShadow.opacity")),
             50.0);
}

void StylesPanelTest::defaultSetShipsAndResets()
{
    QString error;
    QVERIFY(PresetStore::current().replace(PresetType::Styles, {}, &error));
    QCOMPARE(panel_->listForTest()->count(), 0);
    QVERIFY(PresetStore::current().reset(PresetType::Styles, false, &error));
    QCOMPARE(styles().size(), style_builtin_count());
    QCOMPARE(panel_->listForTest()->count(), styles().size());
    setupLayers();
    for (int i = 0; i < styles().size(); ++i) {
        QCOMPARE(styles().at(i).name, QString(style_builtin_name(i)));
        select_layer_path(*view_, QStringLiteral("2"));
        QVERIFY(layer_style_clear(*view_, {QStringLiteral("2")}) >= 0);
        panel_->applyRow(i, false);
        QVERIFY2(layer_style_has(*view_, QStringLiteral("2")), qPrintable(styles().at(i).name));
    }
}

void StylesPanelTest::discoveredLibrariesListed()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const QByteArray prior = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", data.path().toUtf8());
    const QString folder = presetLibraryFolder(PresetType::Styles);
    QVERIFY(QDir().mkpath(folder));
    const QString path = folder + QStringLiteral("/Studio Styles.asl");
    QString error;
    const bool saved = savePresetFile(path, PresetType::Styles, styles(), &error);
    QMenu menu;
    menu.addAction(QStringLiteral("Reset Styles"))->setData(QStringLiteral("styles.reset"));
    panel_->updatePanelMenu(&menu);
    qputenv("XDG_DATA_HOME", prior);
    QVERIFY2(saved, qPrintable(error));
    QAction* last = menu.actions().last();
    QCOMPARE(last->text(), QStringLiteral("Studio Styles"));
    QVERIFY(last->menu());
    QStringList entries;
    for (QAction* action : last->menu()->actions()) {
        entries.push_back(action->text());
    }
    QCOMPARE(entries, (QStringList{QStringLiteral("Append"), QStringLiteral("Replace")}));
}

PICTURA_QT_TEST_MAIN(StylesPanelTest)
#include "tst_styles_panel.moc"
