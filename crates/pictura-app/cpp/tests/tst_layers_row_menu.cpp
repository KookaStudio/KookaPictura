// The Layers row context menu after the CS6 block rebuild: order, separators,
// per-kind rows, the brief Background menu, and the row-action wiring.

#include <QtTest/QtTest>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QtEndian>

#include "api/layers_api.h"
#include "api/type_api.h"

#include "api/layers_bridge.h"

#include "frame.h"
#include "layer_style_dialog.h"
#include "panels/layers_panel_test_access.h"
#include "qt_test_support.h"

class LayersRowMenuTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();

    void rowBlocksInOrder();
    void kindTextLists();
    void rowActionsCarryCommandIds();
    void rightClickAnchorsInsideSelection();
    void clearLayerStyleClearsSelection();
    void backgroundBriefMenu();
    void groupRows();
    void pixelMaskAndClippingRows();
    void linkRows();
    void mergeRows();
    void rasterizeRows();
    void isolationRow();
    void shapeOmitsEditAdjustment();
    void plainPixelOmitsSmartRows();
    void pixelRowFullSet();
    void groupAndAdjustmentOfferExport();
    void typeRowsOfferExport();
    void typeRows();
    void fillRows();
    void groupBlendingOptions();
    void repeatAuthoringOnImportedStyles();
    void pixelAndSmartRowsOfferExport();
    void unimplementedDisabled();

private:
    bool newDoc(const QString& name);
    QString makeLayer(const QString& name);
    QString makeTypeLayer(const QString& text);
    int indexOf(const QStringList& texts, const char* text) const;
    bool contains(const QStringList& texts, const QString& text) const;
    void refreshPanel();

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::LayersPanel* panel_ = nullptr;
};

void LayersRowMenuTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void LayersRowMenuTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
    view_ = nullptr;
    panel_ = nullptr;
}

bool LayersRowMenuTest::newDoc(const QString& name)
{
    if (!window_->newDocument(name, 16, 16, QStringLiteral("rgb"), 8, QStringLiteral("white"))) {
        return false;
    }
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    return view_ && panel_;
}

QString LayersRowMenuTest::makeLayer(const QString& name)
{
    const QString path = view_->add_layer_in(QString());
    if (!path.isEmpty()) {
        view_->set_layer_name_path(path, name);
    }
    return path;
}

QString LayersRowMenuTest::makeTypeLayer(const QString& text)
{
    pictura::TypeSetting setting{};
    setting.x = 2.0;
    setting.y = 8.0;
    setting.xx = 1.0;
    setting.yy = 1.0;
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 24.0;
    pictura::type_api::TypeSpec spec;
    spec.text = text;
    spec.font = QStringLiteral("DejaVu Sans");
    spec.setting = setting;
    spec.character = character;
    spec.paragraph = pictura::type_api::defaultParagraphSetting();
    const QString path = pictura::type_api::commitLayer(*view_, spec);
    refreshPanel();
    return path;
}

int LayersRowMenuTest::indexOf(const QStringList& texts, const char* text) const
{
    return texts.indexOf(QString::fromUtf8(text));
}

bool LayersRowMenuTest::contains(const QStringList& texts, const QString& text) const
{
    return texts.contains(text);
}

void LayersRowMenuTest::refreshPanel()
{
    panel_->refresh();
    QCoreApplication::processEvents();
}

void LayersRowMenuTest::rowBlocksInOrder()
{
    QVERIFY(newDoc(QStringLiteral("Blocks")));
    const QString path = makeLayer(QStringLiteral("Base"));
    QVERIFY(!path.isEmpty());
    QVERIFY(pictura::layer_mask_add(*view_, QStringLiteral("reveal-all")));

    const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(path);
    const int blending = indexOf(texts, "Blending Options…");
    const int duplicate = indexOf(texts, "Duplicate Layer…");
    const int quick = indexOf(texts, "Quick Export as PNG");
    const int exportAs = indexOf(texts, "Export As…");
    const int convert = indexOf(texts, "Convert to Smart Object");
    const int mask = indexOf(texts, "Add Layer Mask");
    const int link = indexOf(texts, "Link Layers");
    const int style = indexOf(texts, "Copy Layer Style");
    const int merge = indexOf(texts, "Merge Down");
    const int label = indexOf(texts, "Color Label");
    QVERIFY(blending >= 0 && duplicate > blending);
    QVERIFY(quick > duplicate && exportAs > quick);
    QVERIFY(convert > exportAs && mask > convert);
    QVERIFY(link > mask && style > link && merge > style && label > merge);
    QVERIFY2(layersTest(*panel_).rowMenuSeparatorCountForPathForTest(path) >= 6,
             "one separator between the non-empty blocks");
    QVERIFY2(!layersTest(*panel_).rowMenuHasAdjacentSeparatorsForPathForTest(path),
             "no empty command block emits a separator");
}

void LayersRowMenuTest::kindTextLists()
{
    // Layout-only: the helper passes an empty path, so the group-specific
    // Duplicate/Delete/Merge labels fall back to the layer forms here.
    // groupRows() is the path-based label coverage.
    QVERIFY(newDoc(QStringLiteral("KindLists")));
    QCOMPARE(layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("pixel")),
             (QStringList{QStringLiteral("Rename"),
                          QStringLiteral("Blending Options…"),
                          QStringLiteral("Duplicate Layer…"),
                          QStringLiteral("Delete Layer"),
                          QStringLiteral("Group from Layers…"),
                          QStringLiteral("New Layer"),
                          QStringLiteral("New Group"),
                          QStringLiteral("Move Layer Up"),
                          QStringLiteral("Move Layer Down"),
                          QStringLiteral("Quick Export as PNG"),
                          QStringLiteral("Export As…"),
                          QStringLiteral("Convert to Smart Object"),
                          QStringLiteral("Add Layer Mask"),
                          QStringLiteral("Delete Layer Mask"),
                          QStringLiteral("Enable Layer Mask"),
                          QStringLiteral("Disable Layer Mask"),
                          QStringLiteral("Add Vector Mask"),
                          QStringLiteral("Delete Vector Mask"),
                          QStringLiteral("Enable Vector Mask"),
                          QStringLiteral("Disable Vector Mask"),
                          QStringLiteral("Create Clipping Mask"),
                          QStringLiteral("Link Layers"),
                          QStringLiteral("Select Linked Layers"),
                          QStringLiteral("Copy Layer Style"),
                          QStringLiteral("Paste Layer Style"),
                          QStringLiteral("Clear Layer Style"),
                          QStringLiteral("Merge Down"),
                          QStringLiteral("Merge Visible"),
                          QStringLiteral("Merge Clipping Mask"),
                          QStringLiteral("Flatten Image"),
                          QStringLiteral("Color Label")}));
    QCOMPARE(layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("group")),
             (QStringList{QStringLiteral("Rename"),
                          QStringLiteral("Blending Options…"),
                          QStringLiteral("Copy CSS"),
                          QStringLiteral("Copy SVG"),
                          QStringLiteral("Duplicate Layer…"),
                          QStringLiteral("Delete Layer"),
                          QStringLiteral("Group from Layers…"),
                          QStringLiteral("New Layer"),
                          QStringLiteral("New Group"),
                          QStringLiteral("Ungroup Layers"),
                          QStringLiteral("Move Layer Up"),
                          QStringLiteral("Move Layer Down"),
                          QStringLiteral("Quick Export as PNG"),
                          QStringLiteral("Export As…"),
                          QStringLiteral("Artboard from Layers…"),
                          QStringLiteral("Frame from Layers…"),
                          QStringLiteral("Convert to Frame"),
                          QStringLiteral("Convert to Smart Object"),
                          QStringLiteral("Add Layer Mask"),
                          QStringLiteral("Delete Layer Mask"),
                          QStringLiteral("Enable Layer Mask"),
                          QStringLiteral("Disable Layer Mask"),
                          QStringLiteral("Add Vector Mask"),
                          QStringLiteral("Delete Vector Mask"),
                          QStringLiteral("Enable Vector Mask"),
                          QStringLiteral("Disable Vector Mask"),
                          QStringLiteral("Link Layers"),
                          QStringLiteral("Select Linked Layers"),
                          QStringLiteral("Copy Layer Style"),
                          QStringLiteral("Paste Layer Style"),
                          QStringLiteral("Clear Layer Style"),
                          QStringLiteral("Merge Down"),
                          QStringLiteral("Merge Visible"),
                          QStringLiteral("Merge Clipping Mask"),
                          QStringLiteral("Flatten Image"),
                          QStringLiteral("Color Label")}));
    QCOMPARE(layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("adjustment")),
             (QStringList{QStringLiteral("Rename"),
                          QStringLiteral("Blending Options…"),
                          QStringLiteral("Edit Adjustment…"),
                          QStringLiteral("Copy CSS"),
                          QStringLiteral("Copy SVG"),
                          QStringLiteral("Duplicate Layer…"),
                          QStringLiteral("Delete Layer"),
                          QStringLiteral("Group from Layers…"),
                          QStringLiteral("New Layer"),
                          QStringLiteral("New Group"),
                          QStringLiteral("Move Layer Up"),
                          QStringLiteral("Move Layer Down"),
                          QStringLiteral("Quick Export as PNG"),
                          QStringLiteral("Export As…"),
                          QStringLiteral("Artboard from Layers…"),
                          QStringLiteral("Frame from Layers…"),
                          QStringLiteral("Convert to Frame"),
                          QStringLiteral("Convert to Smart Object"),
                          QStringLiteral("Add Layer Mask"),
                          QStringLiteral("Delete Layer Mask"),
                          QStringLiteral("Enable Layer Mask"),
                          QStringLiteral("Disable Layer Mask"),
                          QStringLiteral("Add Vector Mask"),
                          QStringLiteral("Delete Vector Mask"),
                          QStringLiteral("Enable Vector Mask"),
                          QStringLiteral("Disable Vector Mask"),
                          QStringLiteral("Create Clipping Mask"),
                          QStringLiteral("Link Layers"),
                          QStringLiteral("Select Linked Layers"),
                          QStringLiteral("Copy Layer Style"),
                          QStringLiteral("Paste Layer Style"),
                          QStringLiteral("Clear Layer Style"),
                          QStringLiteral("Merge Down"),
                          QStringLiteral("Merge Visible"),
                          QStringLiteral("Merge Clipping Mask"),
                          QStringLiteral("Flatten Image"),
                          QStringLiteral("Color Label")}));
    QCOMPARE(layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("type")),
             (QStringList{QStringLiteral("Rename"),
                          QStringLiteral("Blending Options…"),
                          QStringLiteral("Copy CSS"),
                          QStringLiteral("Copy SVG"),
                          QStringLiteral("Duplicate Layer…"),
                          QStringLiteral("Delete Layer"),
                          QStringLiteral("Group from Layers…"),
                          QStringLiteral("New Layer"),
                          QStringLiteral("New Group"),
                          QStringLiteral("Move Layer Up"),
                          QStringLiteral("Move Layer Down"),
                          QStringLiteral("Quick Export as PNG"),
                          QStringLiteral("Export As…"),
                          QStringLiteral("Artboard from Layers…"),
                          QStringLiteral("Frame from Layers…"),
                          QStringLiteral("Convert to Frame"),
                          QStringLiteral("Convert to Smart Object"),
                          QStringLiteral("Rasterize Type"),
                          QStringLiteral("Link Layers"),
                          QStringLiteral("Select Linked Layers"),
                          QStringLiteral("Copy Layer Style"),
                          QStringLiteral("Paste Layer Style"),
                          QStringLiteral("Clear Layer Style"),
                          QStringLiteral("Merge Visible"),
                          QStringLiteral("Merge Clipping Mask"),
                          QStringLiteral("Flatten Image"),
                          QStringLiteral("Color Label")}));
}

void LayersRowMenuTest::backgroundBriefMenu()
{
    QVERIFY(newDoc(QStringLiteral("Brief")));
    const QStringList texts = layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("background"));
    QCOMPARE(texts,
             (QStringList{QStringLiteral("Blending Options…"),
                          QStringLiteral("Layer from Background…"),
                          QStringLiteral("Duplicate Layer…"), QStringLiteral("Delete Layer"),
                          QStringLiteral("Quick Export as PNG"), QStringLiteral("Export As…"),
                          QStringLiteral("Convert to Smart Object")}));
    QVERIFY(!texts.contains(QStringLiteral("Rename")));
    QVERIFY2(!layersTest(*panel_).rowMenuEnabledForTest(QStringLiteral("background"),
                                            QStringLiteral("Blending Options…")),
             "the locked Background's Blending Options stays disabled");
    QVERIFY(!texts.contains(QStringLiteral("Color Label")));

    // Every row is a registry command.
    const QStringList ids = layersTest(*panel_).rowMenuCommandIdsForTest(QStringLiteral("background"));
    QVERIFY2(ids.contains(QStringLiteral("layer.new.layerFromBackground")), "layer from background");
    QVERIFY2(ids.contains(QStringLiteral("layer.duplicate.layer")), "duplicate");
    QVERIFY2(ids.contains(QStringLiteral("layer.delete.layer")), "delete");
    QVERIFY2(ids.contains(QStringLiteral("file.quickExportPng")), "quick export");
    QVERIFY2(ids.contains(QStringLiteral("file.exportAs")), "export as");
    QVERIFY2(ids.contains(QStringLiteral("layer.smartObject.convertTo")), "convert");
    QVERIFY2(!layersTest(*panel_).rowMenuEnabledForTest(QStringLiteral("background"),
                                            QStringLiteral("Delete Layer")),
             "the Background's Delete stays disabled");
}

void LayersRowMenuTest::groupRows()
{
    QVERIFY(newDoc(QStringLiteral("GroupRows")));
    const QString group = view_->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    QVERIFY(!view_->add_layer_in(group).isEmpty());
    refreshPanel();

    const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(group);
    QVERIFY(texts.contains(QStringLiteral("Add Layer Mask")));
    QVERIFY(texts.contains(QStringLiteral("Add Vector Mask")));
    QVERIFY(texts.contains(QStringLiteral("Group from Layers…")));
    QVERIFY(texts.contains(QStringLiteral("Link Layers")));
    QVERIFY(texts.contains(QStringLiteral("Merge Layers")));
    QVERIFY(texts.contains(QStringLiteral("Quick Export as PNG")));
    QVERIFY(texts.contains(QStringLiteral("Convert to Smart Object")));
    QVERIFY(!layersTest(*panel_).rowMenuEnabledForPathForTest(group,
                                                  QStringLiteral("Convert to Smart Object")));
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(group, QStringLiteral("Blending Options…")));
    QVERIFY(texts.contains(QStringLiteral("Ungroup Layers")));
    QVERIFY(!layersTest(*panel_).rowMenuHasAdjacentSeparatorsForPathForTest(group));
}

void LayersRowMenuTest::pixelMaskAndClippingRows()
{
    QVERIFY(newDoc(QStringLiteral("MaskRows")));
    const QString base = makeLayer(QStringLiteral("Base"));
    const QString top = makeLayer(QStringLiteral("Top"));
    QVERIFY(!base.isEmpty() && !top.isEmpty());
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(base),
                     QStringLiteral("Add Vector Mask")));
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(base),
                     QStringLiteral("Create Clipping Mask")));
    QVERIFY(pictura::clipping_create(*view_, QStringList{top}) == 1);
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(top),
                     QStringLiteral("Release Clipping Mask")));
}

void LayersRowMenuTest::linkRows()
{
    QVERIFY(newDoc(QStringLiteral("LinkRows")));
    const QString path = makeLayer(QStringLiteral("Linked"));
    QVERIFY(!path.isEmpty());
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(path),
                     QStringLiteral("Link Layers")));
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(path),
                     QStringLiteral("Select Linked Layers")));
    QVERIFY(view_->link_layers(QStringList{path}, true) == 1);
    refreshPanel();
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(path),
                     QStringLiteral("Unlink Layers")));
}

void LayersRowMenuTest::mergeRows()
{
    QVERIFY(newDoc(QStringLiteral("MergeRows")));
    const QString a = makeLayer(QStringLiteral("A"));
    const QString b = makeLayer(QStringLiteral("B"));
    QVERIFY(!a.isEmpty() && !b.isEmpty());
    pictura::select_layer_path(*view_, a);
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(a),
                     QStringLiteral("Merge Down")));
    panel_->selectPaths({a, b}, b);
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(b),
                     QStringLiteral("Merge Layers")));
}

void LayersRowMenuTest::rasterizeRows()
{
    QVERIFY(newDoc(QStringLiteral("RasterRows")));
    const QString pixel = makeLayer(QStringLiteral("Pixel"));
    QVERIFY(!pixel.isEmpty());
    const QStringList pixelRows = layersTest(*panel_).rowMenuTextsForPathForTest(pixel);
    QVERIFY(!pixelRows.contains(QStringLiteral("Rasterize Type")));
    QVERIFY(!pixelRows.contains(QStringLiteral("Rasterize Shape")));
    QVERIFY(!pixelRows.contains(QStringLiteral("Rasterize Layer")));
    QVERIFY(!layersTest(*panel_).rowMenuHasAdjacentSeparatorsForPathForTest(pixel));

    const QStringList typeRows = layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("type"));
    QVERIFY(typeRows.contains(QStringLiteral("Rasterize Type")));

    pictura::ShapeSpec spec{};
    spec.kind = 0;
    spec.boxed = true;
    spec.x0 = 2;
    spec.y0 = 2;
    spec.x1 = 8;
    spec.y1 = 8;
    const QString shape = pictura::shape_add_layer(*view_, spec, 0xffff0000u);
    QVERIFY(!shape.isEmpty());
    refreshPanel();
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(shape),
                     QStringLiteral("Rasterize Shape")));

    const QString fill = view_->add_solid_fill(0xff00ff00u);
    QVERIFY(!fill.isEmpty());
    refreshPanel();
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(fill),
                     QStringLiteral("Rasterize Layer")));

    QVERIFY(!layersTest(*panel_).rowMenuTextsForPathForTest(pixel).contains(
        QStringLiteral("Rasterize Layer Style")));
    QVERIFY(pictura::layer_style_set(*view_, pixel, QStringLiteral("colorOverlay.on"), 1.0));
    const QStringList styled = layersTest(*panel_).rowMenuTextsForPathForTest(pixel);
    QVERIFY(styled.contains(QStringLiteral("Rasterize Layer Style")));
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(pixel,
                                                 QStringLiteral("Rasterize Layer Style")));

    // A styled fill layer has no raster pixels to bake into.
    QVERIFY(pictura::layer_style_set(*view_, fill, QStringLiteral("colorOverlay.on"), 1.0));
    refreshPanel();
    QVERIFY(layersTest(*panel_).rowMenuTextsForPathForTest(fill)
                .contains(QStringLiteral("Rasterize Layer Style")));
    QVERIFY(!layersTest(*panel_).rowMenuEnabledForPathForTest(
        fill, QStringLiteral("Rasterize Layer Style")));
}

void LayersRowMenuTest::isolationRow()
{
    QVERIFY(newDoc(QStringLiteral("Isolation")));
    const QString path = makeLayer(QStringLiteral("Solo"));
    QVERIFY(!path.isEmpty());
    panel_->selectPaths({path}, path);
    panel_->enterIsolation();
    const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(path);
    const int release = indexOf(texts, "Release from Isolation");
    const int style = indexOf(texts, "Copy Layer Style");
    const int merge = indexOf(texts, "Merge Down");
    QVERIFY(release > style && release < merge);
    panel_->releaseIsolation();
}

void LayersRowMenuTest::shapeOmitsEditAdjustment()
{
    QVERIFY(newDoc(QStringLiteral("ShapeEdit")));
    pictura::ShapeSpec spec{};
    spec.kind = 0;
    spec.boxed = true;
    spec.x0 = 2;
    spec.y0 = 2;
    spec.x1 = 8;
    spec.y1 = 8;
    const QString shape = pictura::shape_add_layer(*view_, spec, 0xffff0000u);
    QVERIFY(!shape.isEmpty());
    QVERIFY(!layersTest(*panel_).rowMenuTextsForPathForTest(shape).contains(
        QStringLiteral("Edit Adjustment…")));
}

void LayersRowMenuTest::plainPixelOmitsSmartRows()
{
    QVERIFY(newDoc(QStringLiteral("NoSmart")));
    const QString path = makeLayer(QStringLiteral("Plain"));
    const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(path);
    for (const char* row : {"Reset Transform", "Convert to Layers", "New Smart Object via Copy",
                            "Edit Contents", "Replace Contents…", "Export Contents…",
                            "Relink to Library Graphic…"}) {
        QVERIFY2(!texts.contains(QString::fromUtf8(row)), row);
    }
}

void LayersRowMenuTest::pixelRowFullSet()
{
    QVERIFY(newDoc(QStringLiteral("FullSet")));
    const QString path = makeLayer(QStringLiteral("Pixel"));
    const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(path);
    for (const char* row : {"Duplicate Layer…", "Delete Layer", "Group from Layers…",
                            "Quick Export as PNG", "Export As…", "Convert to Smart Object",
                            "Add Layer Mask", "Add Vector Mask", "Create Clipping Mask",
                            "Link Layers", "Select Linked Layers", "Copy Layer Style",
                            "Merge Down", "Flatten Image", "Color Label"}) {
        QVERIFY2(texts.contains(QString::fromUtf8(row)), row);
    }
}

void LayersRowMenuTest::groupAndAdjustmentOfferExport()
{
    QVERIFY(newDoc(QStringLiteral("ExportRows")));
    QVERIFY(layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("group"))
                .contains(QStringLiteral("Export As…")));
    QVERIFY(layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("adjustment"))
                .contains(QStringLiteral("Quick Export as PNG")));
}

void LayersRowMenuTest::typeRowsOfferExport()
{
    QVERIFY(newDoc(QStringLiteral("TypeExport")));
    const QStringList texts = layersTest(*panel_).rowMenuTextsForTest(QStringLiteral("type"));
    QVERIFY(texts.contains(QStringLiteral("Export As…")));
    QVERIFY(texts.contains(QStringLiteral("Quick Export as PNG")));
}

void LayersRowMenuTest::typeRows()
{
    QVERIFY(newDoc(QStringLiteral("TypeRows")));
    const QString path = makeTypeLayer(QStringLiteral("Type"));
    QVERIFY(!path.isEmpty());
    const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(path);
    QVERIFY(texts.contains(QStringLiteral("Create Work Path")));
    QVERIFY(texts.contains(QStringLiteral("Convert to Shape")));
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Create Work Path")));
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Shape")));
    const QStringList commandIds = layersTest(*panel_).rowMenuCommandIdsForPathForTest(path);
    QVERIFY(commandIds.contains(QStringLiteral("type.create.work.path")));
    QVERIFY(commandIds.contains(QStringLiteral("type.convert.to.shape")));
    QVERIFY(!layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Copy CSS")));
    QVERIFY(!layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Copy SVG")));
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Convert to Smart Object")));
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(path, QStringLiteral("Warp Text…")));
    QVERIFY(texts.contains(QStringLiteral("Horizontal")));
    QVERIFY(texts.contains(QStringLiteral("Vertical")));
    QVERIFY(texts.contains(QStringLiteral("None")));
    QVERIFY(texts.contains(QStringLiteral("Sharp")));
    QVERIFY(texts.contains(QStringLiteral("Convert to Paragraph Text")));

    QVERIFY(layersTest(*panel_).triggerRowMenuActionForPathForTest(path, QStringLiteral("Vertical")));
    QVERIFY(pictura::type_api::readLayer(*view_, path).spec.setting.vertical);
    QVERIFY(layersTest(*panel_).triggerRowMenuActionForPathForTest(path, QStringLiteral("None")));
    QCOMPARE(pictura::type_api::readLayer(*view_, path).spec.character.anti_alias, 0);
    QVERIFY(layersTest(*panel_).triggerRowMenuActionForPathForTest(
        path, QStringLiteral("Convert to Paragraph Text")));
    QVERIFY(pictura::type_api::isParagraph(*view_, path));
}

void LayersRowMenuTest::fillRows()
{
    QVERIFY(newDoc(QStringLiteral("FillRows")));
    const QString base = makeLayer(QStringLiteral("Base"));
    QVERIFY(!base.isEmpty());
    pictura::select_layer_path(*view_, base);
    const QString fill = view_->add_solid_fill(0xff00ff00u);
    QVERIFY(!fill.isEmpty());
    refreshPanel();
    const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(fill);
    QVERIFY(texts.contains(QStringLiteral("Duplicate Layer…")));
    QVERIFY(texts.contains(QStringLiteral("Quick Export as PNG")));
    QVERIFY(texts.contains(QStringLiteral("Delete Layer Mask")));
    QVERIFY(texts.contains(QStringLiteral("Add Vector Mask")));
    QVERIFY(texts.contains(QStringLiteral("Create Clipping Mask")));
    QVERIFY(texts.contains(QStringLiteral("Merge Layers")));
    QVERIFY(texts.contains(QStringLiteral("Rasterize Layer")));
    QVERIFY(!layersTest(*panel_).rowMenuEnabledForPathForTest(fill, QStringLiteral("Copy CSS")));
    QVERIFY(!layersTest(*panel_).rowMenuEnabledForPathForTest(fill,
                                                  QStringLiteral("Convert to Smart Object")));
    QVERIFY(!layersTest(*panel_).rowMenuHasAdjacentSeparatorsForPathForTest(fill));
}

void LayersRowMenuTest::groupBlendingOptions()
{
    QVERIFY(newDoc(QStringLiteral("GroupStyle")));
    const QString group = view_->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    refreshPanel();
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(group, QStringLiteral("Blending Options…")));
    pictura::LayerStyleDialog dialog(view_, group, QString(), nullptr);
    QCOMPARE(dialog.effectList()->count(), 11);
    for (int row = 1; row < dialog.effectList()->count(); ++row) {
        QVERIFY2(!(dialog.effectList()->item(row)->flags() & Qt::ItemIsEnabled),
                 "group effect rows are disabled until group effects render");
    }
}

void LayersRowMenuTest::repeatAuthoringOnImportedStyles()
{
    QVERIFY(newDoc(QStringLiteral("Opaque styles")));
    const QString layer = makeLayer(QStringLiteral("Styled"));
    QVERIFY(!layer.isEmpty());
    QVERIFY(pictura::layer_style_set(*view_, layer, QStringLiteral("dropShadow.on"), 1.0));
    pictura::layer_style_commit(*view_, QStringLiteral("Setup"));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString seedPath = dir.filePath(QStringLiteral("seed.psd"));
    QVERIFY(view_->save(seedPath));
    QFile seed(seedPath);
    QVERIFY(seed.open(QIODevice::ReadOnly));
    const QByteArray original = seed.readAll();
    const qsizetype offset = original.indexOf("8BIMlfx2");
    QVERIFY(offset >= 0 && offset + 12 <= original.size());
    const auto* lengthBytes = reinterpret_cast<const uchar*>(original.constData() + offset + 8);
    const quint32 length = qFromBigEndian<quint32>(lengthBytes);
    QVERIFY(quint64(length) <= quint64(original.size() - offset - 12));

    for (const QByteArray& key : {QByteArray("lrFX"), QByteArray("lmfx")}) {
        QByteArray fixture = original;
        fixture.replace(offset + 4, 4, key);
        const QString fixturePath = dir.filePath(QString::fromLatin1(key) + QStringLiteral(".psd"));
        QFile file(fixturePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(fixture), qint64(fixture.size()));
        file.close();
        QVERIFY(window_->openDocumentAtPath(fixturePath));
        auto* opened = window_->activeView();
        QVERIFY(opened);
        {
            pictura::LayerStyleDialog dialog(opened, layer, QString());
            const int row = dialog.rowKeys().indexOf(QStringLiteral("dropShadow"));
            QVERIFY(row >= 0);
            dialog.effectList()->setCurrentRow(row);
            auto* add = dialog.findChild<QPushButton*>(QStringLiteral("layerStyleAddEffect"));
            QVERIFY(add);
            // Photoshop CC's `lmfx` is read and authored; legacy `lrFX` is not.
            const bool editable = key == "lmfx";
            QCOMPARE(add->isEnabled(), editable);
            if (!editable) {
                QVERIFY(!add->toolTip().isEmpty());
            }
            dialog.reject();
        }
        const QString savedPath = dir.filePath(QString::fromLatin1(key) + QStringLiteral("-saved.psd"));
        QVERIFY(opened->save(savedPath));
        QFile saved(savedPath);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const QByteArray bytes = saved.readAll();
        const qsizetype found = bytes.indexOf(QByteArray("8BIM") + key);
        QVERIFY(found >= 0);
        QCOMPARE(bytes.mid(found, 12 + qsizetype(length)), fixture.mid(offset, 12 + qsizetype(length)));
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

void LayersRowMenuTest::pixelAndSmartRowsOfferExport()
{
    QVERIFY(newDoc(QStringLiteral("ExportRows")));
    const QString pixel = makeLayer(QStringLiteral("Pixel"));
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(pixel),
                     QStringLiteral("Quick Export as PNG")));
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(pixel),
                     QStringLiteral("Export As…")));
    QVERIFY(view_->convert_to_smart_object(pixel));
    QVERIFY(contains(layersTest(*panel_).rowMenuTextsForPathForTest(pixel),
                     QStringLiteral("Quick Export as PNG")));
}

void LayersRowMenuTest::unimplementedDisabled()
{
    QVERIFY(newDoc(QStringLiteral("Unimplemented")));
    const QString group = view_->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    refreshPanel();
    QVERIFY(!layersTest(*panel_).rowMenuEnabledForPathForTest(group, QStringLiteral("Copy CSS")));
    QVERIFY(layersTest(*panel_).rowMenuToolTipForPathForTest(group, QStringLiteral("Copy CSS"))
                .contains(QStringLiteral("not implemented yet")));
}


void LayersRowMenuTest::rowActionsCarryCommandIds()
{
    QVERIFY(newDoc(QStringLiteral("CommandIds")));
    const QString path = pictura::layers_api::rowAt(*view_, 0).path;
    const QStringList ids = layersTest(*panel_).rowMenuCommandIdsForPathForTest(path);
    QVERIFY2(ids.contains(QStringLiteral("layer.duplicate.layer")), "duplicate id");
    QVERIFY2(ids.contains(QStringLiteral("layer.mask.delete")), "delete mask id");
    QVERIFY2(ids.contains(QStringLiteral("layer.smartObject.convertTo")), "convert id");
}

void LayersRowMenuTest::rightClickAnchorsInsideSelection()
{
    QVERIFY(newDoc(QStringLiteral("Anchor")));
    view_->add_layer(-1);
    panel_->refresh();
    const QString a = pictura::layers_api::rowAt(*view_, 0).path;
    const QString b = pictura::layers_api::rowAt(*view_, 1).path;
    panel_->selectPaths({a, b}, a);
    layersTest(*panel_).performRowActionForTest(QStringLiteral("clearLayerStyle"), b);
    QCOMPARE(pictura::layer_selection_anchor(*view_), b);
    QCOMPARE(pictura::selected_layer_paths(*view_).size(), 2);
}
void LayersRowMenuTest::clearLayerStyleClearsSelection()
{
    QVERIFY(newDoc(QStringLiteral("ClearStyle")));
    const QString a = view_->add_layer_in(QString());
    const QString b = view_->add_layer_in(QString());
    QVERIFY(!a.isEmpty() && !b.isEmpty());
    for (const QString& path : {a, b}) {
        QVERIFY(pictura::layer_style_set(*view_, path, QStringLiteral("colorOverlay.on"), 1.0));
        pictura::layer_style_commit(*view_, QStringLiteral("Layer Style"));
    }
    QVERIFY(pictura::layer_style_has(*view_, a));
    QVERIFY(pictura::layer_style_has(*view_, b));
    panel_->selectPaths({a, b}, a);
    // The row action dispatches the Layer-menu command, which is
    // selection-wide: both layers lose the style.
    QVERIFY(layersTest(*panel_).performRowActionForTest(QStringLiteral("clearLayerStyle"), b));
    QVERIFY2(!pictura::layer_style_has(*view_, a), "the first selected layer is cleared");
    QVERIFY2(!pictura::layer_style_has(*view_, b), "the clicked layer is cleared");
}
PICTURA_QT_TEST_MAIN(LayersRowMenuTest)
#include "tst_layers_row_menu.moc"
