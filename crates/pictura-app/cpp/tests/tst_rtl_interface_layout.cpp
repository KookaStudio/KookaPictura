#include <QtTest/QtTest>
#include <QtCore/QFile>
#include <QtCore/QDir>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QProcess>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabBar>

#include "blur_gallery_canvas.h"
#include "canvas_scrollbars.h"
#include "canvas_ruler.h"
#include "commands.h"
#include "frame.h"
#include "export_layers_dialog.h"
#include "image_view.h"
#include "localization.h"
#include "preferences.h"
#include "panels/numeric_field.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "qt_test_support.h"

using namespace pictura;

class RtlInterfaceLayoutTest : public QObject {
    Q_OBJECT
private slots:
    void importedRtl();
    void bundledRtlCatalogs();
    void bundledRtlLanguagesApplyLive();
    void bundledLanguageFallback();
    void systemRtlSelection();
    void fallbackDirection();
    void selfTestDirection();
    void chromeMirrors();
    void mirroredPanelTabDrop();
    void canvasInvariant();
    void mixedDirection();
    void numericLocale();
};

void RtlInterfaceLayoutTest::mirroredPanelTabDrop()
{
    PanelGroup group;
    for (const auto& title : {QStringLiteral("First"), QStringLiteral("Second"),
                              QStringLiteral("Third")}) {
        group.addPanel(new QWidget(&group), title, QIcon());
    }
    group.setLayoutDirection(Qt::RightToLeft);
    group.resize(320, 100);
    group.show();
    auto* bar = group.tabBar();
    QVERIFY(bar);
    QCOMPARE(bar->layoutDirection(), Qt::RightToLeft);
    const QRect first = bar->tabRect(0);
    const QRect second = bar->tabRect(1);
    const QRect third = bar->tabRect(2);
    QVERIFY(first.center().x() > second.center().x());
    QVERIFY(second.center().x() > third.center().x());

    for (int index = 0; index < bar->count(); ++index) {
        const QRect tab = bar->tabRect(index);
        const auto leading = bar->mapToGlobal(QPoint(tab.right(), tab.center().y()));
        const auto trailing = bar->mapToGlobal(QPoint(tab.left(), tab.center().y()));
        QCOMPARE(group.tabInsertionIndexAt(leading), index);
        QCOMPARE(group.tabInsertionIndexAt(trailing), index + 1);
        QCOMPARE(group.tabInsertionX(index), qMin(tab.right() + 1, bar->rect().right()));
    }
    QCOMPARE(group.tabInsertionX(bar->count()), third.left());

    const int boundary = group.tabInsertionIndexAt(group.tabInsertionGlobalPointForTest(1));
    QCOMPARE(boundary, 1);
    group.insertPanel(new QWidget(&group), QStringLiteral("Dropped"), QIcon(), boundary);
    QCOMPARE(group.titles(), (QStringList{QStringLiteral("First"), QStringLiteral("Dropped"),
                                          QStringLiteral("Second"), QStringLiteral("Third")}));
}

void RtlInterfaceLayoutTest::importedRtl()
{
    test::ScopedStateHome state;
    QTemporaryDir home;
    QVERIFY(state.isValid() && home.isValid());
    const auto old = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", home.path().toUtf8());
    const auto restore = qScopeGuard([&] { if (old.isNull()) qunsetenv("XDG_DATA_HOME"); else qputenv("XDG_DATA_HOME", old); qApp->setLayoutDirection(Qt::LeftToRight); });
    for (const auto& pair : {qMakePair(QStringLiteral("ar"), QStringLiteral("ملف")),
                             qMakePair(QStringLiteral("he"), QStringLiteral("קובץ"))}) {
        QFile source(home.filePath(pair.first + QStringLiteral(".ts")));
        QVERIFY(source.open(QIODevice::WriteOnly));
        const QByteArray data = QStringLiteral(
            "<?xml version=\"1.0\"?><TS version=\"2.1\" language=\"%1\">"
            "<context><name>PicturaCommands</name><message><source>File</source>"
            "<translation>%2</translation></message></context></TS>").arg(pair.first, pair.second).toUtf8();
        QCOMPARE(source.write(data), qint64(data.size()));
        source.close();
        QString error;
        const auto id = importUiTranslation(source.fileName(), &error);
        QVERIFY2(!id.isEmpty(), qPrintable(error));
        const auto before = loadPreferences();
        auto after = before;
        after.uiLanguage = id;
        QVERIFY(savePreferences(before, after));
        auto translator = installStartupUiTranslation(loadPreferences().uiLanguage, false,
                                                       {QStringLiteral("en")});
        QVERIFY(translator);
        QCOMPARE(qApp->layoutDirection(), Qt::RightToLeft);
        auto window = test::makeMainWindow();
        QCOMPARE(window->layoutDirection(), Qt::RightToLeft);
        QCOMPARE(QCoreApplication::translate("PicturaCommands", "File"), pair.second);
        QCOMPARE(QCoreApplication::translate("PicturaCommands", "Edit"), QStringLiteral("Edit"));
    }

}

void RtlInterfaceLayoutTest::bundledRtlCatalogs()
{
    test::ScopedStateHome state;
    QVERIFY(state.isValid());
    const auto restore = qScopeGuard([] { qApp->setLayoutDirection(Qt::LeftToRight); });
    const auto options = availableUiLanguages();
    auto labelFor = [&options](const QString& selection) {
        for (const auto& option : options) {
            if (option.selection == selection) return option.label;
        }
        return QString();
    };
    QCOMPARE(labelFor(QStringLiteral("ar")), QStringLiteral("العربية"));
    QCOMPARE(labelFor(QStringLiteral("he")), QStringLiteral("עברית"));
    for (const auto& [language, arabic] : {qMakePair(QStringLiteral("ar"), true),
                                           qMakePair(QStringLiteral("he"), false)}) {
        qApp->setLayoutDirection(Qt::LeftToRight);
        auto translator = installUiTranslation(language, {QStringLiteral("en")});
        QVERIFY(translator);
        QCOMPARE(qApp->layoutDirection(), Qt::RightToLeft);
        const QString file = QCoreApplication::translate("PicturaCommands", "File");
        QVERIFY(file != QStringLiteral("File") && !file.isEmpty());
        bool rightToLeftScript = false;
        for (const QChar ch : file) {
            const ushort codepoint = ch.unicode();
            rightToLeftScript |= arabic ? (codepoint >= 0x0600 && codepoint <= 0x06ff)
                                        : (codepoint >= 0x0590 && codepoint <= 0x05ff);
        }
        QVERIFY(rightToLeftScript);
        QVERIFY(QCoreApplication::translate("PicturaUi", "Opacity:")
                != QStringLiteral("Opacity:"));
        auto window = test::makeMainWindow();
        QCOMPARE(window->layoutDirection(), Qt::RightToLeft);
        QCOMPARE(window->menuBar()->layoutDirection(), Qt::RightToLeft);
    }
}

void RtlInterfaceLayoutTest::bundledLanguageFallback()
{
    test::ScopedStateHome state;
    QVERIFY(state.isValid());
    const auto restore = qScopeGuard([] { qApp->setLayoutDirection(Qt::LeftToRight); });
    for (const auto& language : {QStringLiteral("ar"), QStringLiteral("he")}) {
        qApp->setLayoutDirection(Qt::LeftToRight);
        auto rtl = installUiTranslation(language, {QStringLiteral("en")});
        QVERIFY(rtl);
        QCOMPARE(qApp->layoutDirection(), Qt::RightToLeft);
        for (const auto& ltr : {QStringLiteral("en"), QStringLiteral("de"), QStringLiteral("fi")}) {
            qApp->setLayoutDirection(Qt::RightToLeft);
            auto translator = installUiTranslation(ltr, {language});
            if (ltr == QStringLiteral("en")) {
                QVERIFY(!translator);
            } else {
                QVERIFY(translator);
            }
            QCOMPARE(qApp->layoutDirection(), Qt::LeftToRight);
        }
        qApp->setLayoutDirection(Qt::LeftToRight);
        auto fallback = installUiTranslation(
            QStringLiteral("import:00000000-0000-0000-0000-000000000001"), {language});
        QVERIFY(fallback);
        QCOMPARE(qApp->layoutDirection(), Qt::RightToLeft);
    }
    qApp->setLayoutDirection(Qt::RightToLeft);
    auto none = installUiTranslation(
        QStringLiteral("import:00000000-0000-0000-0000-000000000001"), {QStringLiteral("en")});
    QVERIFY(!none);
    QCOMPARE(qApp->layoutDirection(), Qt::LeftToRight);
}

void RtlInterfaceLayoutTest::systemRtlSelection()
{
    test::ScopedStateHome state;
    QVERIFY(state.isValid());
    const auto restore = qScopeGuard([] { qApp->setLayoutDirection(Qt::LeftToRight); });
    for (const auto& [languages, arabic] : {
             qMakePair(QStringList{QStringLiteral("ar-EG")}, true),
             qMakePair(QStringList{QStringLiteral("he-IL")}, false)}) {
        qApp->setLayoutDirection(Qt::LeftToRight);
        auto translator = installUiTranslation(QStringLiteral("system"), languages);
        QVERIFY(translator);
        QCOMPARE(qApp->layoutDirection(), Qt::RightToLeft);
        const QString file = QCoreApplication::translate("PicturaCommands", "File");
        QVERIFY(file != QStringLiteral("File") && !file.isEmpty());
        bool rightToLeftScript = false;
        for (const QChar ch : file) {
            const ushort codepoint = ch.unicode();
            rightToLeftScript |= arabic ? (codepoint >= 0x0600 && codepoint <= 0x06ff)
                                        : (codepoint >= 0x0590 && codepoint <= 0x05ff);
        }
        QVERIFY(rightToLeftScript);
    }
    qApp->setLayoutDirection(Qt::RightToLeft);
    auto english = installUiTranslation(
        QStringLiteral("system"), {QStringLiteral("en-US"), QStringLiteral("ar")});
    QVERIFY(!english);
    QCOMPARE(qApp->layoutDirection(), Qt::LeftToRight);
    QCOMPARE(QCoreApplication::translate("PicturaCommands", "File"), QStringLiteral("File"));
}

void RtlInterfaceLayoutTest::fallbackDirection()
{
    const auto restore = qScopeGuard([] { qApp->setLayoutDirection(Qt::LeftToRight); });
    QTemporaryDir home;
    QVERIFY(home.isValid());
    const auto old = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", home.path().toUtf8());
    const auto restoreHome = qScopeGuard([&] { if (old.isNull()) qunsetenv("XDG_DATA_HOME"); else qputenv("XDG_DATA_HOME", old); });
    QVERIFY(QDir().mkpath(uiTranslationsDirectory()));
    QFile invalid(QDir(uiTranslationsDirectory()).filePath(QStringLiteral("00000000-0000-0000-0000-000000000002.ts")));
    QVERIFY(invalid.open(QIODevice::WriteOnly));
    invalid.write("invalid");
    invalid.close();
    for (const auto& selection : {QStringLiteral("en"), QStringLiteral("de"), QStringLiteral("fi"), QStringLiteral("import:00000000-0000-0000-0000-000000000001"), QStringLiteral("import:00000000-0000-0000-0000-000000000002")}) {
        qApp->setLayoutDirection(Qt::RightToLeft);
        auto translator = installUiTranslation(selection, {QStringLiteral("en")});
        QCOMPARE(qApp->layoutDirection(), Qt::LeftToRight);
    }
}

void RtlInterfaceLayoutTest::selfTestDirection()
{
    qApp->setLayoutDirection(Qt::RightToLeft);
    auto translator = installStartupUiTranslation(QStringLiteral("en"), true, {QStringLiteral("ar")});
    QVERIFY(!translator);
    QCOMPARE(qApp->layoutDirection(), Qt::LeftToRight);
    QCOMPARE(QCoreApplication::translate("PicturaCommands", "File"), QStringLiteral("File"));
    QTemporaryDir home;
    QVERIFY(home.isValid());
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("LC_ALL"));
    env.insert(QStringLiteral("LC_MESSAGES"), QStringLiteral("ar_SA.UTF-8"));
    env.insert(QStringLiteral("LANG"), QStringLiteral("ar_SA.UTF-8"));
    env.insert(QStringLiteral("LANGUAGE"), QStringLiteral("ar"));
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    for (const char* key : {"XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME"}) env.insert(QString::fromLatin1(key), home.path());
    QProcess process;
    process.setProcessEnvironment(env);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(QStringLiteral(PICTURA_TEST_APP), {QStringLiteral("--headless"), QStringLiteral("--self-test")});
    QVERIFY(process.waitForStarted());
    QVERIFY(process.waitForFinished(180000));
    const auto output = process.readAll();
    QVERIFY2(process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0, output.constData());
    QVERIFY(output.contains("pictura self-test: SUMMARY"));
}

void RtlInterfaceLayoutTest::chromeMirrors()
{
    test::ScopedStateHome state;
    QVERIFY(state.isValid());
    const auto restore = qScopeGuard([] { qApp->setLayoutDirection(Qt::LeftToRight); });
    qApp->setLayoutDirection(Qt::LeftToRight);
    QJsonArray initial;
    QRect ltrMenu;
    QStringList menuTitles;
    {
        auto window = test::makeMainWindow();
        window->resize(1400, 900);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        auto* tools = window->findChild<PanelColumn*>(QStringLiteral("toolsColumn"));
        QVERIFY(tools && window->panelColumn());
        QVERIFY(tools->mapToGlobal(QPoint()).x() < window->panelColumn()->mapToGlobal(QPoint()).x());
        auto layout = window->workspaceLayoutForTest();
        bool split = false;
        for (int i = 0; i < layout.size(); ++i) {
            auto entry = layout.at(i).toObject();
            auto groups = entry.value(QStringLiteral("groups")).toArray();
            if (entry.value(QStringLiteral("side")).toString() != QStringLiteral("right")
                || entry.value(QStringLiteral("tools")).toBool() || groups.size() < 2) continue;
            QJsonObject extra = entry;
            const QJsonValue lastGroup = groups.last();
            groups.removeLast();
            extra.insert(QStringLiteral("groups"), QJsonArray{lastGroup});
            extra.insert(QStringLiteral("order"), layout.size());
            // Give the secondary rail a remembered normal width independent
            // of how the splitter distributes the current window width.
            extra.insert(QStringLiteral("railMode"), QStringLiteral("iconic"));
            extra.insert(QStringLiteral("width"), PanelColumn::maxNormalWidth());
            entry.insert(QStringLiteral("groups"), groups);
            layout[i] = entry;
            layout.append(extra);
            split = true;
            break;
        }
        QVERIFY(split);
        window->applyWorkspaceLayoutForTest(layout);
        initial = window->workspaceLayoutForTest();
        QVERIFY(!initial.isEmpty());
        const auto secondary = initial.last().toObject();
        QCOMPARE(secondary.value(QStringLiteral("railMode")).toString(),
                 QStringLiteral("iconic"));
        QCOMPARE(secondary.value(QStringLiteral("width")).toInt(), PanelColumn::maxNormalWidth());
        QVERIFY(!window->menuBar()->actions().isEmpty());
        ltrMenu = window->menuBar()->actionGeometry(window->menuBar()->actions().first());
        menuTitles = window->topLevelMenuTitles();
        window->saveSessionNow();
    }
    qApp->setLayoutDirection(Qt::RightToLeft);
    {
        auto window = test::makeMainWindow();
        window->resize(1400, 900);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        auto* tools = window->findChild<PanelColumn*>(QStringLiteral("toolsColumn"));
        QVERIFY(tools && window->panelColumn());
        QCOMPARE(window->menuBar()->layoutDirection(), Qt::RightToLeft);
        QCOMPARE(window->topLevelMenuTitles(), menuTitles);
        const QRect rtlMenu = window->menuBar()->actionGeometry(window->menuBar()->actions().first());
        QVERIFY(rtlMenu.center().x() > ltrMenu.center().x());
        QVERIFY(tools->mapToGlobal(QPoint()).x() > window->panelColumn()->mapToGlobal(QPoint()).x());
        QCOMPARE(window->sideOf(window->panelColumn()), PanelSide::Left);
        QCOMPARE(window->workspaceLayoutForTest(), initial);
        auto* column = window->panelColumn();
        auto* grip = column->findChild<QWidget*>(QStringLiteral("panelResizeGrip"));
        QVERIFY(grip && grip->isVisible());
        QVERIFY(grip->geometry().center().x() > column->width() / 2);
        const int beforeWidth = column->width();
        const int x = grip->mapToGlobal(grip->rect().center()).x();
        window->beginWidgetColumnResize(column, x);
        window->updateWidgetColumnResize(x + 24);
        window->endWidgetColumnResize();
        QVERIFY(column->width() > beforeWidth);
        auto* extra = window->createPanelColumn(PanelSide::Right, nullptr);
        QVERIFY(extra);
        QCOMPARE(window->sideOf(extra), PanelSide::Right);
        QVERIFY(window->movePanelColumn(extra, 0, window->panelColumn()));
        window->removeColumnIfEmpty(extra);
        window->applyWorkspaceLayoutForTest(initial);
        window->saveSessionNow();
    }
    qApp->setLayoutDirection(Qt::LeftToRight);
    {
        auto reopenedLtr = test::makeMainWindow();
        reopenedLtr->resize(1400, 900);
        reopenedLtr->show();
        QVERIFY(QTest::qWaitForWindowExposed(reopenedLtr.get()));
        QCOMPARE(reopenedLtr->workspaceLayoutForTest(), initial);
    }
}

void RtlInterfaceLayoutTest::canvasInvariant()
{
    QWidget ltrParent;
    QWidget rtlParent;
    ltrParent.setLayoutDirection(Qt::LeftToRight);
    rtlParent.setLayoutDirection(Qt::RightToLeft);
    ltrParent.resize(700, 600);
    rtlParent.resize(700, 600);
    ltrParent.show();
    rtlParent.show();
    CanvasScrollBars left(&ltrParent);
    CanvasScrollBars right(&rtlParent);
    auto* ltrView = new ImageView(&left);
    auto* rtlView = new ImageView(&right);
    left.setView(ltrView);
    right.setView(rtlView);
    left.setRulersVisible(true);
    right.setRulersVisible(true);
    left.resize(600, 500);
    right.resize(600, 500);
    QImage seed(1000, 800, QImage::Format_RGB32);
    seed.fill(Qt::white);
    ltrView->setImage(seed);
    rtlView->setImage(seed);
    left.show();
    right.show();
    QCoreApplication::processEvents();
    ltrView->setZoom(1.0, QPointF(100, 100));
    rtlView->setZoom(1.0, QPointF(100, 100));
    ltrView->setRulerOrigin(QPointF(17, 29));
    rtlView->setRulerOrigin(QPointF(17, 29));
    QCOMPARE(right.layoutDirection(), Qt::LeftToRight);
    QCOMPARE(right.horizontalBarForTest()->layoutDirection(), Qt::LeftToRight);
    QCOMPARE(right.horizontalRuler()->geometry(), left.horizontalRuler()->geometry());
    QCOMPARE(right.verticalRuler()->geometry(), left.verticalRuler()->geometry());
    auto* ltrBar = left.horizontalBarForTest();
    auto* rtlBar = right.horizontalBarForTest();
    QCOMPARE(rtlBar->maximum(), ltrBar->maximum());
    QVERIFY(ltrBar->maximum() > ltrBar->minimum());
    ltrBar->setValue(ltrBar->minimum());
    rtlBar->setValue(rtlBar->minimum());
    QCOMPARE(rtlView->widgetToImage(QPointF(100, 100)), ltrView->widgetToImage(QPointF(100, 100)));
    QCOMPARE(rtlView->rulerOrigin(), ltrView->rulerOrigin());
    const double firstOffset = rtlView->offset().x();
    ltrBar->setValue(ltrBar->maximum());
    rtlBar->setValue(rtlBar->maximum());
    QVERIFY(rtlView->offset().x() < firstOffset);
    QCOMPARE(rtlView->offset(), ltrView->offset());
    QCoreApplication::processEvents();
    QCOMPARE(right.horizontalRuler()->grab().toImage(), left.horizontalRuler()->grab().toImage());
    QCOMPARE(right.verticalRuler()->grab().toImage(), left.verticalRuler()->grab().toImage());
    QList<BlurGalleryPin> ltrPins;
    QList<BlurGalleryPin> rtlPins;
    BlurGalleryCanvas ltrGallery(&ltrPins, &ltrParent);
    BlurGalleryCanvas rtlGallery(&rtlPins, &rtlParent);
    for (auto* gallery : {&ltrGallery, &rtlGallery}) {
        gallery->resize(600, 500);
        gallery->setImage(seed);
        gallery->setDocumentSize(seed.size());
        gallery->setZoom(1.0);
        gallery->show();
    }
    QCoreApplication::processEvents();
    auto* ltrGalleryBar = ltrGallery.findChild<QScrollBar*>(QStringLiteral("blurGalleryHScroll"));
    auto* rtlGalleryBar = rtlGallery.findChild<QScrollBar*>(QStringLiteral("blurGalleryHScroll"));
    QVERIFY(ltrGalleryBar && rtlGalleryBar);
    QCOMPARE(rtlGallery.layoutDirection(), Qt::LeftToRight);
    QCOMPARE(rtlGalleryBar->layoutDirection(), Qt::LeftToRight);
    QCOMPARE(rtlGalleryBar->maximum(), ltrGalleryBar->maximum());
    QVERIFY(rtlGalleryBar->maximum() > rtlGalleryBar->minimum());
    ltrGalleryBar->setValue(ltrGalleryBar->minimum());
    rtlGalleryBar->setValue(rtlGalleryBar->minimum());
    const auto initialRect = rtlGallery.pictureRect();
    ltrGalleryBar->setValue(ltrGalleryBar->maximum());
    rtlGalleryBar->setValue(rtlGalleryBar->maximum());
    QVERIFY(rtlGallery.pictureRect().left() < initialRect.left());
    QCOMPARE(rtlGallery.pictureRect(), ltrGallery.pictureRect());
    const QPoint click(250, 200);
    QTest::mouseClick(&ltrGallery, Qt::LeftButton, Qt::NoModifier, click);
    QTest::mouseClick(&rtlGallery, Qt::LeftButton, Qt::NoModifier, click);
    QCOMPARE(ltrPins.size(), rtlPins.size());
    QVERIFY(!ltrPins.isEmpty());
    QCOMPARE(ltrPins.last().pos, rtlPins.last().pos);
}

void RtlInterfaceLayoutTest::mixedDirection()
{
    test::ScopedStateHome state;
    QVERIFY(state.isValid());
    qApp->setLayoutDirection(Qt::RightToLeft);
    const auto restore = qScopeGuard([] { qApp->setLayoutDirection(Qt::LeftToRight); });
    auto window = test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Scratch"), 12, 12,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    auto spec = layersExportBatchSpec(*view, window.get(), QStringLiteral("/tmp"),
                                      QStringLiteral("test"), false, QStringLiteral("png"), false);
    const ExportTarget target{QStringLiteral("abc-שלום"), QStringLiteral("/tmp/abc-שלום.psd")};
    const auto message = spec.failureText(target);
    QVERIFY(message.contains(QChar(0x2068) + target.key + QChar(0x2069)));
    QVERIFY(message.contains(QChar(0x2068) + target.path + QChar(0x2069)));
    QCOMPARE(target.path, QStringLiteral("/tmp/abc-שלום.psd"));
}

void RtlInterfaceLayoutTest::numericLocale()
{
    const QLocale previous;
    QLocale::setDefault(QLocale(QLocale::German));
    const auto restore = qScopeGuard([&] { QLocale::setDefault(previous); });
    qApp->setLayoutDirection(Qt::RightToLeft);
    const auto resetDirection = qScopeGuard([] { qApp->setLayoutDirection(Qt::LeftToRight); });
    NumericFieldConfig config;
    config.allowFractional = true;
    NumericField field(QString(), config);
    auto* edit = field.findChild<QLineEdit*>();
    QVERIFY(edit);
    QSignalSpy commits(&field, &NumericField::valueCommitted);
    edit->clear();
    QTest::keyClicks(edit, QStringLiteral("1,5"));
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(commits.count(), 1);
    QCOMPARE(commits.constFirst().constFirst().toDouble(), 1.5);
    QCOMPARE(edit->text(), QStringLiteral("1,5"));
}

void RtlInterfaceLayoutTest::bundledRtlLanguagesApplyLive()
{
    test::ScopedStateHome state;
    QVERIFY(state.isValid());
    const auto restoreLanguage = qScopeGuard([] { installUiTranslation(QStringLiteral("en")); });
    for (const auto& [language, label] : {
             std::tuple{QStringLiteral("ar"), QStringLiteral("العربية")},
             std::tuple{QStringLiteral("he"), QStringLiteral("עברית")}}) {
        auto window = test::makeMainWindow();
        QVERIFY(window->registry()->dispatch(
            QString::fromLatin1(command_ids::EditPreferencesInterface)));
        auto* picker = window->findChild<QComboBox*>(QStringLiteral("preferencesLanguage"));
        QVERIFY(picker);
        const int index = picker->findData(language);
        QVERIFY(index >= 0);
        QCOMPARE(picker->itemText(index), label);
        picker->setCurrentIndex(index);
        emit picker->activated(index);
        QCOMPARE(loadPreferences().uiLanguage, language);
        QCOMPARE(picker->currentData().toString(), language);
        QCOMPARE(qApp->layoutDirection(), Qt::RightToLeft);
        QCOMPARE(window->layoutDirection(), Qt::RightToLeft);
        const auto translatedFile = QCoreApplication::translate("PicturaCommands", "File");
        QVERIFY(translatedFile != QStringLiteral("File"));
        QCOMPARE(window->menuBar()->actions().constFirst()->text(), translatedFile);
    }
}

PICTURA_QT_TEST_MAIN(RtlInterfaceLayoutTest)
#include "tst_rtl_interface_layout.moc"
