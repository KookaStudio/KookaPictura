// #1679: Blending Options on every Layers panel row — the row-menu entry per
// layer kind, the adjustment row's menu and padding double-click, the content
// thumbnail keeping its own gesture, and the locked Background's inert entry.

#include <QtTest/QtTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QListWidget>

#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/type_api.h"

#include "frame.h"
#include "layer_style_dialog.h"
#include "panels/layers_panel_test_access.h"
#include "qt_test_support.h"

namespace {

const QString kBlending = QStringLiteral("Blending Options…");

QString pageTitle(const pictura::LayerStyleDialog& dialog)
{
    const QListWidgetItem* item = dialog.effectList()->currentItem();
    return item ? item->text() : QString();
}

} // namespace

class LayersBlendingRowsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();

    void everyKindOffersBlendingOptions();
    void adjustmentMenuOpensBlendingOptions();
    void adjustmentPaddingOpensBlendingOptions();
    void adjustmentThumbnailKeepsProperties();
    void backgroundEntryDisabled();
    void backgroundPaddingDoesNotConvert();

private:
    bool newDoc(const QString& name, const QString& fill);
    QString addAdjustment(const QString& kind);
    QString addTypeLayer();
    void refreshPanel();
    bool isBackground(const QString& path);
    // Arm the panel's dialog driver to record the Layer Style page it opens.
    void recordStylePage(QString* page);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::LayersPanel* panel_ = nullptr;
};

void LayersBlendingRowsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1280, 800);
    window_->show();
    QTest::qWait(0);
}

void LayersBlendingRowsTest::cleanup()
{
    if (panel_) {
        layersTest(*panel_).setDialogDriverForTest(nullptr);
    }
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
    view_ = nullptr;
    panel_ = nullptr;
}

bool LayersBlendingRowsTest::newDoc(const QString& name, const QString& fill)
{
    if (!window_->newDocument(name, 32, 32, QStringLiteral("rgb"), 8, fill)) {
        return false;
    }
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    if (!view_ || !panel_) {
        return false;
    }
    panel_->setView(view_);
    refreshPanel();
    return true;
}

QString LayersBlendingRowsTest::addAdjustment(const QString& kind)
{
    if (!view_->add_adjustment(kind)) {
        return QString();
    }
    refreshPanel();
    return panel_->currentPath();
}

QString LayersBlendingRowsTest::addTypeLayer()
{
    pictura::TypeSetting setting{};
    setting.x = 2.0;
    setting.y = 8.0;
    setting.xx = 1.0;
    setting.yy = 1.0;
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 24.0;
    pictura::type_api::TypeSpec spec;
    spec.text = QStringLiteral("Type");
    spec.font = QStringLiteral("DejaVu Sans");
    spec.setting = setting;
    spec.character = character;
    spec.paragraph = pictura::type_api::defaultParagraphSetting();
    const QString path = pictura::type_api::commitLayer(*view_, spec);
    refreshPanel();
    return path;
}

void LayersBlendingRowsTest::refreshPanel()
{
    QCoreApplication::processEvents();
    panel_->refresh();
    QCoreApplication::processEvents();
}

bool LayersBlendingRowsTest::isBackground(const QString& path)
{
    return pictura::layers_api::rowForPath(*view_, path).kind == QLatin1String("background");
}

void LayersBlendingRowsTest::recordStylePage(QString* page)
{
    layersTest(*panel_).setDialogDriverForTest([page](QDialog& dialog) {
        if (auto* style = qobject_cast<pictura::LayerStyleDialog*>(&dialog)) {
            *page = pageTitle(*style);
        }
        return false;
    });
}

void LayersBlendingRowsTest::everyKindOffersBlendingOptions()
{
    QVERIFY(newDoc(QStringLiteral("EveryKind"), QStringLiteral("transparent")));
    // Each row is checked right after it is made: later layers may renumber it.
    const auto check = [this](const QString& path, const char* kind) {
        QVERIFY2(!path.isEmpty(), kind);
        const QStringList texts = layersTest(*panel_).rowMenuTextsForPathForTest(path);
        QVERIFY2(texts.contains(kBlending), kind);
        QVERIFY2(layersTest(*panel_).rowMenuEnabledForPathForTest(path, kBlending), kind);
        for (const char* row : {"Copy Layer Style", "Paste Layer Style", "Clear Layer Style"}) {
            QVERIFY2(texts.contains(QString::fromLatin1(row)), kind);
        }
    };

    check(view_->add_layer_in(QString()), "pixel");
    check(view_->add_group_in(QString()), "group");
    check(addTypeLayer(), "type");

    pictura::ShapeSpec spec{};
    spec.kind = 0;
    spec.boxed = true;
    spec.x0 = 2;
    spec.y0 = 2;
    spec.x1 = 8;
    spec.y1 = 8;
    const QString shape = pictura::shape_add_layer(*view_, spec, 0xffff0000u);
    refreshPanel();
    check(shape, "shape");

    const QString smart = view_->add_layer_in(QString());
    QVERIFY(view_->convert_to_smart_object(smart));
    refreshPanel();
    check(panel_->currentPath(), "smart object");

    check(addAdjustment(QStringLiteral("levels")), "levels adjustment");
    check(addAdjustment(QStringLiteral("curves")), "curves adjustment");

    const QString fill = view_->add_solid_fill(0xff00ff00u);
    refreshPanel();
    check(fill, "solid fill");
}

void LayersBlendingRowsTest::adjustmentMenuOpensBlendingOptions()
{
    QVERIFY(newDoc(QStringLiteral("AdjustmentMenu"), QStringLiteral("white")));
    const QString adjustment = addAdjustment(QStringLiteral("levels"));
    QVERIFY(!adjustment.isEmpty());
    QVERIFY(layersTest(*panel_).rowHasAdjustmentForTest(adjustment));
    // Opening the menu anchors the clicked row, as a right-click does.
    QVERIFY(layersTest(*panel_).rowMenuEnabledForPathForTest(adjustment, kBlending));

    // The menu entry dispatches the registry command, which runs the dialog
    // through the app's dialog runner: find it while it is shown.
    bool seen = false;
    QString page;
    QString anchor;
    QTimer poll;
    poll.setInterval(10);
    connect(&poll, &QTimer::timeout, this, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<pictura::LayerStyleDialog*>(widget);
            if (dialog && dialog->isVisible()) {
                seen = true;
                page = pageTitle(*dialog);
                anchor = pictura::layer_selection_anchor(*view_);
                poll.stop();
                dialog->reject();
                return;
            }
        }
    });
    poll.start();
    QVERIFY(layersTest(*panel_).triggerRowMenuActionForPathForTest(adjustment, kBlending));
    poll.stop();

    QVERIFY2(seen, "Blending Options… on an adjustment row opens Layer Style");
    QCOMPARE(page, QStringLiteral("Blending Options"));
    QCOMPARE(anchor, adjustment);
}

void LayersBlendingRowsTest::adjustmentPaddingOpensBlendingOptions()
{
    QVERIFY(newDoc(QStringLiteral("AdjustmentPadding"), QStringLiteral("white")));
    const QString adjustment = addAdjustment(QStringLiteral("levels"));
    QVERIFY(!adjustment.isEmpty());

    QString page;
    recordStylePage(&page);
    QVERIFY(layersTest(*panel_).doubleClickRightOfNameForTest(adjustment));
    QCOMPARE(page, QStringLiteral("Blending Options"));
    QVERIFY2(!layersTest(*panel_).inlineEditorOpenForTest(), "padding opens no inline editor");

    const QString fill = view_->add_solid_fill(0xff00ff00u);
    QVERIFY(!fill.isEmpty());
    refreshPanel();
    page.clear();
    QVERIFY(layersTest(*panel_).doubleClickRightOfNameForTest(fill));
    QCOMPARE(page, QStringLiteral("Blending Options"));
    QVERIFY2(!layersTest(*panel_).inlineEditorOpenForTest(), "padding opens no inline editor");
}

void LayersBlendingRowsTest::adjustmentThumbnailKeepsProperties()
{
    QVERIFY(newDoc(QStringLiteral("AdjustmentThumb"), QStringLiteral("white")));
    const QString adjustment = addAdjustment(QStringLiteral("levels"));
    QVERIFY(!adjustment.isEmpty());

    QString page;
    recordStylePage(&page);
    QSignalSpy edit(panel_, &pictura::LayersPanel::editContentRequested);
    QVERIFY(layersTest(*panel_).doubleClickThumbnailForTest(adjustment));
    QCOMPARE(edit.count(), 1);
    QCOMPARE(edit.at(0).at(0).toString(), adjustment);
    QVERIFY2(page.isEmpty(), "the adjustment thumbnail opens no Layer Style dialog");
}

void LayersBlendingRowsTest::backgroundEntryDisabled()
{
    QVERIFY(newDoc(QStringLiteral("BackgroundMenu"), QStringLiteral("white")));
    const QString background = QStringLiteral("0");
    QVERIFY(view_->background_from_layer(background));
    refreshPanel();
    QVERIFY(isBackground(background));

    QVERIFY(layersTest(*panel_).rowMenuTextsForPathForTest(background).contains(kBlending));
    QVERIFY2(!layersTest(*panel_).rowMenuEnabledForPathForTest(background, kBlending),
             "the locked Background's Blending Options is disabled");
    QVERIFY2(layersTest(*panel_).rowMenuToolTipForPathForTest(background, kBlending)
                 .contains(QStringLiteral("locked")),
             "the tooltip says the Background is locked");
    QVERIFY2(layersTest(*panel_).rowMenuShowsToolTipsForPathForTest(background),
             "the Background menu shows its tooltips on hover");

    QString page;
    recordStylePage(&page);
    QVERIFY(layersTest(*panel_).triggerRowMenuActionForPathForTest(background, kBlending));
    QCoreApplication::processEvents();
    QVERIFY2(page.isEmpty(), "no Layer Style dialog opens on the Background");
    QVERIFY2(isBackground(background), "the Background is not converted");
}

void LayersBlendingRowsTest::backgroundPaddingDoesNotConvert()
{
    QVERIFY(newDoc(QStringLiteral("BackgroundPadding"), QStringLiteral("white")));
    const QString background = QStringLiteral("0");
    QVERIFY(view_->background_from_layer(background));
    refreshPanel();
    QVERIFY(isBackground(background));
    const int states = view_->history_count();

    QString page;
    recordStylePage(&page);
    // Cancel the Layer from Background dialog the double-click asks for.
    layersTest(*panel_).setBackgroundConvertForTest(false, QString(), 0);
    QVERIFY(layersTest(*panel_).doubleClickRightOfNameForTest(background));
    QVERIFY2(page.isEmpty(), "no Layer Style dialog opens on the Background");
    QVERIFY2(isBackground(background), "a cancelled conversion leaves the Background");
    QCOMPARE(view_->history_count(), states);
}

PICTURA_QT_TEST_MAIN(LayersBlendingRowsTest)
#include "tst_layers_blending_rows.moc"
