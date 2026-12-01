#include <QtTest/QtTest>
#include <QtCore/QCoreApplication>
#include <QtCore/QItemSelectionModel>
#include <QtGui/QAction>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QScrollBar>
#include <QtGui/QShortcut>
#include <QtTest/QSignalSpy>
#include "document_tabs.h"
#include <QtCore/QMap>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QProxyStyle>
#include <QtWidgets/QStyleFactory>
#include <QtWidgets/QStyleOption>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QGuiApplication>
#include "api/document_bridge.h"
#include "image_view.h"

#include "api/layers_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "document_float_window.h"
#include "document_tile_host.h"
#include "frame.h"
#include "panels/layers_panel.h"
#include "qt_test_support.h"

#include <memory>

using namespace pictura;

class TabPaintCapture : public QProxyStyle {
public:
    TabPaintCapture() : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) {}
    mutable QMap<int, QString> labels;
    void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                     const QWidget* widget = nullptr) const override
    {
        if (element == CE_TabBarTab) {
            if (const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option)) {
                labels.insert(tab->tabIndex, tab->text);
            }
        }
        QProxyStyle::drawControl(element, option, painter, widget);
    }
};

class ActiveLayerTitleTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void selectionChanges();
    void rename();
    void documentSwitch();
    void noActiveLayer();
    void proof();
    void multipleSelection();
    void documentWindows();
    void undoRedo();
    void documentFacts();
    void ampersandNames();
    void newDocumentName();
    void multipleViewZoom();
    void wideTabPaint();
    void narrowTabs();
    void nativeMetadata();
    void activeTabPriority();
    void longActiveTab();
    void activeTabResizes();
private:
    bool newDoc(const QString& name);
    void select(const QStringList& paths, const QString& anchor);
    test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
    PictureView* view_ = nullptr;
    LayersPanel* panel_ = nullptr;
};

void ActiveLayerTitleTest::init()
{
    QVERIFY(stateHome_.isValid());
    window_ = test::makeMainWindow();
    QVERIFY(window_);
}

void ActiveLayerTitleTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeActiveDocument(false);
    }
    window_.reset();
}

bool ActiveLayerTitleTest::newDoc(const QString& name)
{
    if (!window_->newDocument(name, 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("transparent"))) return false;
    view_ = window_->activeView();
    panel_ = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    if (!view_ || !panel_) return false;
    if (view_->add_layer_in(QString()).isEmpty()) return false;
    if (!view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("First"))) return false;
    if (!view_->set_layer_name_path(QStringLiteral("1"), QStringLiteral("Second"))) return false;
    panel_->refresh();
    QCoreApplication::processEvents();
    return true;
}

void ActiveLayerTitleTest::select(const QStringList& paths, const QString& anchor)
{
    panel_->selectPaths(paths, anchor);
    QCoreApplication::processEvents();
}

void ActiveLayerTitleTest::selectionChanges()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    auto* tabs = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(tabs && tabs->tabText(0).contains(QStringLiteral("(First, RGB/8)")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("First")));
    const QString group = view_->add_group_in(QString());
    QVERIFY(!group.isEmpty());
    QVERIFY(view_->set_layer_name_path(group, QStringLiteral("Group")));
    const QString child = view_->add_layer_in(group);
    QVERIFY(!child.isEmpty());
    QVERIFY(view_->set_layer_name_path(child, QStringLiteral("Nested")));
    panel_->refresh();
    select({group}, group);
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Group")));
    select({child}, child);
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Nested")));
}

void ActiveLayerTitleTest::rename()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Renamed")));
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
    auto* tabs = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(tabs && tabs->tabText(0).contains(QStringLiteral("Renamed")));
}

void ActiveLayerTitleTest::documentSwitch()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(newDoc(QStringLiteral("Two")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    const QString firstName = window_->documentName(0);
    const QString secondName = window_->documentName(1);
    QVERIFY(firstName != secondName);
    window_->setActiveDocumentIndex(0);
    QTRY_VERIFY(window_->windowTitle().contains(firstName));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    window_->setActiveDocumentIndex(1);
    QTRY_VERIFY(window_->windowTitle().contains(secondName));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
}

void ActiveLayerTitleTest::noActiveLayer()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({}, {});
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("First")));
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("Second")));
    window_->closeActiveDocument(false);
    QVERIFY(!window_->windowTitle().contains(QStringLiteral("First")));
}

void ActiveLayerTitleTest::proof()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    auto* setup = window_->registry()->action(command_ids::ViewProofSetupWorkingGray);
    auto* colors = window_->registry()->action(command_ids::ViewProofColors);
    QVERIFY(setup && colors);
    setup->trigger();
    if (!colors->isChecked()) colors->trigger();
    QVERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Working Gray")));
}

void ActiveLayerTitleTest::multipleSelection()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0"), QStringLiteral("1")}, QStringLiteral("1"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
    auto* tree = panel_->findChild<QTreeView*>();
    QVERIFY(tree && tree->selectionModel());
    const auto selected = tree->selectionModel()->selectedRows();
    QCOMPARE(selected.size(), 2);
    for (const QModelIndex& index : selected) {
        if (index.data().toString() == QStringLiteral("First")) {
            tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
            QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("First")));
            QCOMPARE(tree->selectionModel()->selectedRows().size(), 2);
            return;
        }
    }
    QFAIL("First selected row not found");
}

void ActiveLayerTitleTest::documentWindows()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    PictureView* first = view_;
    QVERIFY(newDoc(QStringLiteral("Two")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    auto* tabs = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(tabs);
    QVERIFY(tabs->tabText(0).contains(QStringLiteral("First")));
    QVERIFY(window_->floatDocumentForTest(0));
    auto* floating = window_->floatWindowForTest(0);
    QVERIFY(floating);
    QVERIFY(floating->headerText().contains(QStringLiteral("First")));
    window_->setActiveDocumentIndex(1);
    QCOMPARE(window_->activeDocumentIndex(), 1);
    const QString activeTitle = window_->windowTitle();
    QVERIFY(first->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Inactive")));
    QTRY_VERIFY(floating->headerText().contains(QStringLiteral("Inactive")));
    QCOMPARE(window_->windowTitle(), activeTitle);
    window_->setActiveDocumentIndex(0);
    select({QStringLiteral("1")}, QStringLiteral("1"));
    QTRY_VERIFY(floating->headerText().contains(QStringLiteral("Second")));
    window_->setActiveDocumentIndex(1);
    QVERIFY(window_->registry()->dispatch(QStringLiteral("window.arrange.tile")));
    QCoreApplication::processEvents();
    auto* pane = window_->tilePaneForTest(1);
    QVERIFY(pane);
    QVERIFY(pane->headerText().contains(QStringLiteral("Second")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QTRY_VERIFY(pane->headerText().contains(QStringLiteral("First")));
}

void ActiveLayerTitleTest::undoRedo()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Renamed")));
    QVERIFY(view_->undo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("First")));
    QVERIFY(view_->redo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
    select({QStringLiteral("1")}, QStringLiteral("1"));
    QCOMPARE(view_->delete_layers({QStringLiteral("1")}), 1);
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
    QVERIFY(view_->undo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Second")));
    QVERIFY(view_->redo());
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Renamed")));
}


void ActiveLayerTitleTest::documentFacts()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    window_->setDocumentNameForTest(0, QStringLiteral("Long—name&more.jpg"));
    ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    canvas->setZoom(0.5, QPointF());
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    QTRY_VERIFY(bar->accessibleTabName(0).contains(QStringLiteral("Long—name&more.jpg @ 50% (First, RGB/8)")));
    QVERIFY(bar->tabText(0).endsWith(QStringLiteral(" *")));
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("Long—name&more.jpg @ 50% (First, RGB/8)")));
    QVERIFY(convert_image_mode(*view_, QStringLiteral("grayscale")));
    QTRY_VERIFY(bar->tabText(0).contains(QStringLiteral("Grayscale/8")));
}

void ActiveLayerTitleTest::ampersandNames()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("&Quail")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    QVERIFY(bar->accessibleTabName(0).contains(QStringLiteral("&Quail")));
    QVERIFY(bar->tabText(0).contains(QStringLiteral("&&Quail")));
    QShortcut shortcut(QKeySequence(Qt::ALT | Qt::Key_Q), window_.get());
    QSignalSpy activated(&shortcut, &QShortcut::activated);
    window_->show();
    window_->activateWindow();
    window_->setFocus();
    QTest::keyClick(window_.get(), Qt::Key_Q, Qt::AltModifier);
    QTRY_COMPARE(activated.count(), 1);
}

void ActiveLayerTitleTest::newDocumentName()
{
    QTimer::singleShot(0, [] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("newDocName"));
        if (!name) { dialog->reject(); return; }
        name->setText(QStringLiteral("User named document"));
        dialog->accept();
    });
    window_->showNewDocumentDialog();
    QCOMPARE(window_->documentName(0), QStringLiteral("User named document"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("User named document")));
}

void ActiveLayerTitleTest::multipleViewZoom()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    QVERIFY(window_->registry()->dispatch(QStringLiteral("window.arrange.new.window.for.file")));
    QCOMPARE(window_->windowCountForTest(0), 2);
    auto* first = window_->windowCanvasForTest(0, 0);
    auto* second = window_->windowCanvasForTest(0, 1);
    QVERIFY(first && second);
    first->setZoom(0.5, QPointF());
    second->setZoom(2.0, QPointF());
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    QTRY_VERIFY(bar->tabText(window_->windowTabForTest(0, 0)).contains(QStringLiteral("@ 50%")));
    QTRY_VERIFY(bar->tabText(window_->windowTabForTest(0, 1)).contains(QStringLiteral("@ 200%")));
    window_->activateWindowForTest(0, 0);
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("@ 50%")));
    window_->activateWindowForTest(0, 1);
    QTRY_VERIFY(window_->windowTitle().contains(QStringLiteral("@ 200%")));
}

void ActiveLayerTitleTest::wideTabPaint()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    window_->setDocumentNameForTest(0, QStringLiteral("StLouisArchMultExpEV+1.18.jpg"));
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    auto* capture = new TabPaintCapture;
    capture->setParent(bar);
    bar->setStyle(capture);
    auto* host = window_->findChild<DocumentTabs*>(QStringLiteral("documentTabs"));
    QVERIFY(host);
    window_->show();
    host->setFixedWidth(1500);
    QCoreApplication::processEvents();
    QImage image(bar->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    bar->render(&image);
    QVERIFY(!capture->labels.isEmpty());
    QCOMPARE(capture->labels.value(0), bar->tabText(0));
    QVERIFY(bar->tabText(0).contains(QStringLiteral("(First, RGB/8)")));
    QVERIFY(bar->tabButton(0, QTabBar::RightSide));
}

void ActiveLayerTitleTest::narrowTabs()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    window_->setDocumentNameForTest(0, QStringLiteral("A-document-name-that-cannot-fit-in-a-narrow-tab.psd"));
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    auto* capture = new TabPaintCapture;
    capture->setParent(bar);
    bar->setStyle(capture);
    QVERIFY(newDoc(QStringLiteral("Two")));
    QVERIFY(newDoc(QStringLiteral("Three")));
    bar->setCurrentIndex(1);
    auto* host = window_->findChild<DocumentTabs*>(QStringLiteral("documentTabs"));
    QVERIFY(host);
    window_->show();
    host->setFixedWidth(400);
    QCoreApplication::processEvents();
    QImage image(bar->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    bar->render(&image);
    QVERIFY(!capture->labels.isEmpty());
    QVERIFY(capture->labels.value(0).contains(QChar(0x2026)));
    QVERIFY(capture->labels.value(0).endsWith(QStringLiteral(" *")));
    QVERIFY(bar->tabToolTip(0).contains(QStringLiteral("A-document-name-that-cannot-fit")));
    QVERIFY(bar->tabButton(0, QTabBar::RightSide));
    QCOMPARE(bar->count(), 3);
    bar->setCurrentIndex(0);
    QCOMPARE(bar->currentIndex(), 0);
    bar->setCurrentIndex(2);
    QCOMPARE(bar->currentIndex(), 2);
}

void ActiveLayerTitleTest::nativeMetadata()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    QCOMPARE(QGuiApplication::applicationDisplayName(), QStringLiteral("Kooka Pictura"));
    QCOMPARE(QGuiApplication::desktopFileName(), QStringLiteral("pictura"));
    QVERIFY(window_->windowTitle().contains(QStringLiteral("(First, RGB/8)")));
    QVERIFY(!window_->windowTitle().contains(QStringLiteral(" — ")));
    QVERIFY(window_->floatDocumentForTest(0));
    auto* floating = window_->floatWindowForTest(0);
    QVERIFY(floating);
    QCOMPARE(floating->windowTitle(), floating->headerText());
}


void ActiveLayerTitleTest::activeTabPriority()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    window_->setDocumentNameForTest(0, QStringLiteral("First-long-document-name.psd"));
    QVERIFY(newDoc(QStringLiteral("Two")));
    window_->setDocumentNameForTest(1, QStringLiteral("Second-long-document-name.psd"));
    QVERIFY(newDoc(QStringLiteral("Three")));
    window_->setDocumentNameForTest(2, QStringLiteral("Third-long-document-name.psd"));
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    auto* capture = new TabPaintCapture;
    capture->setParent(bar);
    bar->setStyle(capture);
    auto* host = window_->findChild<DocumentTabs*>(QStringLiteral("documentTabs"));
    QVERIFY(host);
    window_->show();
    host->setFixedWidth(500);
    for (int index : {0, 1, 2}) {
        bar->setCurrentIndex(index);
        QCoreApplication::processEvents();
        QImage image(bar->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        capture->labels.clear();
        bar->render(&image);
        QCOMPARE(capture->labels.value(index), bar->tabText(index));
        QVERIFY(bar->tabRect(index).width() >= bar->fontMetrics().horizontalAdvance(bar->tabText(index)));
        QCOMPARE(bar->accessibleTabName(index), bar->tabText(index));
        QVERIFY(bar->tabRect(index).intersects(QRect(-bar->x(), 0, bar->parentWidget()->width(), bar->height())));
    }
}

void ActiveLayerTitleTest::longActiveTab()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    select({QStringLiteral("0")}, QStringLiteral("0"));
    window_->setDocumentNameForTest(0, QString(180, QLatin1Char('W')) + QStringLiteral(".psd"));
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    auto* capture = new TabPaintCapture;
    capture->setParent(bar);
    bar->setStyle(capture);
    auto* host = window_->findChild<DocumentTabs*>(QStringLiteral("documentTabs"));
    QVERIFY(host);
    window_->show();
    host->setFixedWidth(240);
    QCoreApplication::processEvents();
    QImage image(bar->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    bar->render(&image);
    QCOMPARE(capture->labels.value(0), bar->tabText(0));
    QVERIFY(bar->tabRect(0).width() > host->width());
    QVERIFY(bar->tabToolTip(0).contains(QString(180, QLatin1Char('W'))));
    auto* close = bar->tabButton(0, QTabBar::RightSide);
    QVERIFY(close);
    auto* scroll = host->findChild<QScrollBar*>(QStringLiteral("documentTabScrollBar"));
    QVERIFY(scroll);
    QTRY_VERIFY(scroll->maximum() > 0);
    scroll->setValue(scroll->maximum());
    QCOMPARE(scroll->value(), scroll->maximum());
    const int manualOffset = scroll->value();
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Renamed")));
    QTRY_VERIFY(bar->tabText(0).contains(QStringLiteral("Renamed")));
    QCoreApplication::processEvents();
    QCOMPARE(scroll->value(), manualOffset);
    scroll->setValue(scroll->maximum());
    const QPoint closeInViewport = close->mapTo(bar->parentWidget(), QPoint(0, 0));
    QVERIFY(bar->parentWidget()->rect().contains(closeInViewport));
    scroll->setValue(0);
    QCOMPARE(scroll->value(), 0);
}

void ActiveLayerTitleTest::activeTabResizes()
{
    QVERIFY(newDoc(QStringLiteral("One")));
    auto* bar = window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    QVERIFY(bar);
    auto* host = window_->findChild<DocumentTabs*>(QStringLiteral("documentTabs"));
    QVERIFY(host);
    window_->show();
    host->setFixedWidth(320);
    window_->setDocumentNameForTest(0, QStringLiteral("A.psd"));
    QCoreApplication::processEvents();
    const int oldWidth = bar->tabRect(0).width();
    window_->setDocumentNameForTest(0, QString(100, QLatin1Char('W')));
    QTRY_VERIFY(bar->tabRect(0).width() > oldWidth);
    QVERIFY(bar->tabButton(0, QTabBar::RightSide));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Different")));
    window_->imageView()->setZoom(2.0, QPointF());
    QTRY_VERIFY(bar->tabText(0).contains(QStringLiteral("@ 200%")));
    host->setFixedWidth(180);
    QCoreApplication::processEvents();
    QVERIFY(bar->tabRect(0).width() > host->width());
    QVERIFY(bar->tabText(0).endsWith(QStringLiteral(" *")));
}

PICTURA_QT_TEST_MAIN(ActiveLayerTitleTest)
#include "tst_active_layer_title.moc"
