// The General, Interface, File Handling, Units & Rulers and Guides, Grid, &
// Slices settings the Preferences dialog stores by itself, driven through its
// controls and observed where each one takes effect.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QHelpEvent>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolTip>

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/type_api.h"
#include "canvas_preferences.h"
#include "commands.h"
#include "dialogs.h"
#include "new_document_dialog.h"
#include "panels/character_panel.h"
#include "preferences.h"
#include "preferences_dialog.h"
#include "selftest_paint_fixture.h"
#include "theme.h"
#include "toolbox.h"

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;
using pictura::PreferencesDialog;
using ScreenMode = pictura::PicturaMainWindow::ScreenMode;

QImage seed()
{
    QImage image(400, 300, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

template <typename Widget>
Widget* control(PreferencesDialog* dialog, const char* name)
{
    return dialog->findChild<Widget*>(QString::fromLatin1(name));
}

// Pick a combo row as the user does; the colour combos ignore programmatic
// index changes.
void pick(QComboBox* combo, const QString& text)
{
    const int index = combo->findText(text);
    QVERIFY2(index >= 0, qPrintable(text));
    combo->setCurrentIndex(index);
    emit combo->activated(index);
}

bool hasColor(const QImage& image, const QColor& color)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).rgb() == color.rgb()) {
                return true;
            }
        }
    }
    return false;
}

int differingPixels(const QImage& a, const QImage& b, const QRect& area)
{
    int count = 0;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        for (int x = area.left(); x <= area.right(); ++x) {
            if (a.valid(x, y) && a.pixel(x, y) != b.pixel(x, y)) {
                ++count;
            }
        }
    }
    return count;
}

} // namespace

class PreferencePanesTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void controlsSitOnTheirPanes();
    void menuOpensEveryFilledPane();
    void settingsSurviveARestart();
    void exportClipboardOffKeepsTheSystemClipboard();
    void resetWarningsRestoresEveryMessage();
    void canvasColorPerScreenMode();
    void toolTipsFollowTheSetting();
    void transformationValuesFollowTheSide();
    void saveAsFollowsTheFolderSetting();
    void acceptedDialogsSetTheLastUsedFolder();
    void recentListHonoursItsLength();
    void typeFieldsUseTheTypeUnit();
    void presetsUseThePresetResolutions();
    void overlaysFollowTheChosenAppearance();

private:
    PreferencesDialog* dialog(const QString& page)
    {
        window_->showPreferences(page);
        return window_->preferencesDialog();
    }

    // Open a saved image, which has a path of its own.
    QString openImageFile(const QString& name = QStringLiteral("pane"))
    {
        const QString path = files_.filePath(name + QStringLiteral(".png"));
        return seed().save(path, "PNG") && window_->openDocumentAtPath(path)
            ? path
            : QString();
    }

    QTemporaryDir files_;
    std::unique_ptr<pictura::test::ScopedStateHome> stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PreferencePanesTest::init()
{
    stateHome_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(stateHome_->isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1200, 900);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

void PreferencePanesTest::cleanup()
{
    window_.reset();
    stateHome_.reset();
}

void PreferencePanesTest::controlsSitOnTheirPanes()
{
    auto* prefs = dialog(PreferencesDialog::kGeneral);
    const auto on = [prefs](const char* page, const char* name) {
        auto* holder = control<QWidget>(prefs, page);
        return holder && control<QWidget>(prefs, name)
            && holder->isAncestorOf(control<QWidget>(prefs, name));
    };
    QVERIFY(on("preferencesGeneralPage", "preferences_useShiftKeyForToolSwitch"));
    QVERIFY(on("preferencesInterfacePage", "preferences_autoCollapseIconic"));
    QVERIFY(on("preferencesInterfacePage", "preferences_autoShowHidden"));
    QVERIFY(on("preferencesInterfacePage", "preferencesBrightness"));
    QVERIFY(on("preferencesInterfacePage", "preferencesThemeFamily"));

    auto* toolbox = window_->findChild<pictura::Toolbox*>(QStringLiteral("toolsPanel"));
    QVERIFY(toolbox && toolbox->shiftKeyForToolSwitch());
    prefs->setCheckboxForTest(QStringLiteral("useShiftKeyForToolSwitch"), false);
    QVERIFY(!toolbox->shiftKeyForToolSwitch());
    QVERIFY(!pictura::loadPreferences().useShiftKeyForToolSwitch);

    auto* pages = control<QListWidget>(prefs, "preferencesPages");
    QVERIFY(pages);
    QStringList disabled;
    for (int row = 0; row < pages->count(); ++row) {
        if (!pages->item(row)->flags().testFlag(Qt::ItemIsEnabled)) {
            disabled << pages->item(row)->data(Qt::UserRole).toString();
        }
    }
    QCOMPARE(disabled, QStringList({QStringLiteral("Cursors"), QStringLiteral("3D")}));
}

void PreferencePanesTest::menuOpensEveryFilledPane()
{
    const struct {
        const char* command;
        QString page;
    } panes[] = {
        {pictura::command_ids::EditPreferencesGeneral, PreferencesDialog::kGeneral},
        {pictura::command_ids::EditPreferencesInterface, PreferencesDialog::kInterface},
        {pictura::command_ids::EditPreferencesFileHandling, PreferencesDialog::kFileHandling},
        {pictura::command_ids::EditPreferencesUnits, PreferencesDialog::kUnits},
        {pictura::command_ids::EditPreferencesGuides, PreferencesDialog::kGuides},
    };
    for (const auto& pane : panes) {
        QAction* action = window_->registry()->action(QString::fromLatin1(pane.command));
        QVERIFY2(action && action->isEnabled(), pane.command);
        action->trigger();
        QVERIFY2(window_->preferencesDialog(), pane.command);
        QCOMPARE(window_->preferencesDialog()->currentPageForTest(), pane.page);
    }
}

void PreferencePanesTest::settingsSurviveARestart()
{
    auto* prefs = dialog(PreferencesDialog::kGeneral);
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("zoomWithScrollWheel"), false));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("zoomClickedPointToCenter"), true));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("exportClipboard"), false));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("showToolTips"), false));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("saveAsToOriginalFolder"), false));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("showSliceNumbers"), false));
    control<QComboBox>(prefs, "preferencesTransformationValues")->setCurrentIndex(1);
    control<QComboBox>(prefs, "preferencesTypeUnit")->setCurrentIndex(2);
    control<QSpinBox>(prefs, "preferencesRecentFileCount")->setValue(7);
    control<QDoubleSpinBox>(prefs, "preferencesPrintResolution")->setValue(240.0);
    control<QComboBox>(prefs, "preferencesScreenResolutionUnit")->setCurrentIndex(1);
    control<QDoubleSpinBox>(prefs, "preferencesScreenResolution")->setValue(40.0);
    pick(control<QComboBox>(prefs, "preferencesCanvasStandard"), QStringLiteral("Black"));
    pick(control<QComboBox>(prefs, "preferencesCanvasFullScreenMenus"),
         QStringLiteral("Light Gray"));
    pick(control<QComboBox>(prefs, "preferencesCanvasFullScreen"), QStringLiteral("Dark Gray"));
    pick(control<QComboBox>(prefs, "preferencesSmartGuideColor"), QStringLiteral("Green"));
    pick(control<QComboBox>(prefs, "preferencesSliceColor"), QStringLiteral("Yellow"));

    window_.reset();
    window_ = pictura::test::makeMainWindow();
    const auto stored = pictura::loadPreferences();
    QVERIFY(!stored.zoomWithScrollWheel);
    QVERIFY(stored.zoomClickedPointToCenter);
    QVERIFY(!stored.exportClipboard);
    QVERIFY(!stored.showToolTips);
    QVERIFY(!stored.saveAsToOriginalFolder);
    QVERIFY(!stored.showSliceNumbers);
    QCOMPARE(stored.transformationValues, 1);
    QCOMPARE(stored.typeUnit, 2);
    QCOMPARE(stored.recentFileCount, 7);
    QCOMPARE(stored.presetPrintPpi, 240.0);
    QVERIFY(qAbs(stored.presetScreenPpi - 101.6) < 1e-6);
    QCOMPARE(stored.canvasColorStandard, QStringLiteral("#000000"));
    QCOMPARE(stored.canvasColorFullScreenMenus, QStringLiteral("#c0c0c0"));
    QCOMPARE(stored.canvasColorFullScreen, QStringLiteral("#525252"));
    QCOMPARE(stored.smartGuideColor, QStringLiteral("#4aff4a"));
    QCOMPARE(stored.sliceColor, QStringLiteral("#ffff4a"));
    QVERIFY(!pictura::canvasPreferences().zoomWithScrollWheel);

    prefs = dialog(PreferencesDialog::kGeneral);
    QVERIFY(!prefs->checkboxForTest(QStringLiteral("zoomWithScrollWheel")));
    QVERIFY(!prefs->checkboxForTest(QStringLiteral("showSliceNumbers")));
    QCOMPARE(control<QComboBox>(prefs, "preferencesTypeUnit")->currentIndex(), 2);
    QCOMPARE(control<QSpinBox>(prefs, "preferencesRecentFileCount")->value(), 7);
    QCOMPARE(control<QComboBox>(prefs, "preferencesCanvasStandard")->currentText(),
             QStringLiteral("Black"));
    QCOMPARE(control<QComboBox>(prefs, "preferencesSliceColor")->currentText(),
             QStringLiteral("Yellow"));
}

void PreferencePanesTest::exportClipboardOffKeepsTheSystemClipboard()
{
    QVERIFY(window_->newDocument(QStringLiteral("Clip"), 8, 8, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    const QString path = view->add_solid_fill(0xff2244aau);
    QVERIFY(view->rasterize_fill_content(path));
    window_->selectLayerPath(path);
    view->select_rect(2, 2, 3, 3, QStringLiteral("new"), 0.0);
    pictura::clipboard_purge();
    QImage other(5, 4, QImage::Format_RGB32);
    other.fill(Qt::red);
    QClipboard* system = QGuiApplication::clipboard();
    system->setImage(other);

    dialog(PreferencesDialog::kGeneral)
        ->setCheckboxForTest(QStringLiteral("exportClipboard"), false);
    const auto run = [this](const char* id) {
        window_->registry()->dispatch(QString::fromLatin1(id));
    };
    run(pictura::command_ids::EditCopy);
    QCOMPARE(system->image().size(), other.size());
    const int layers = view->layer_count();
    run(pictura::command_ids::EditPasteInPlace);
    QCOMPARE(view->layer_count(), layers + 1);
    // Importing the system image instead would paint red over the fill.
    QCOMPARE(view->sample_argb(3, 3), 0xff2244aau);
    QCOMPARE(view->sample_argb(0, 0), 0xff2244aau);

    window_->preferencesDialog()->setCheckboxForTest(QStringLiteral("exportClipboard"), true);
    run(pictura::command_ids::EditCopy);
    QCOMPARE(system->image().size(), QSize(3, 3));
    system->clear();
}

void PreferencePanesTest::resetWarningsRestoresEveryMessage()
{
    auto* prefs = dialog(PreferencesDialog::kGeneral);
    auto* reset = control<QPushButton>(prefs, "preferencesResetWarnings");
    QVERIFY(reset);
    QVERIFY(!reset->isEnabled());
    const auto before = pictura::loadPreferences();
    auto after = before;
    after.confirmLiveShapeToPath = false;
    after.confirmDeleteVectorMask = false;
    after.showFullScreenMessage = false;
    after.showSmartFilterEditMessage = false;
    QVERIFY(pictura::savePreferences(before, after));
    window_->showPreferences(PreferencesDialog::kGeneral);
    QVERIFY(reset->isEnabled());
    reset->click();
    const auto stored = pictura::loadPreferences();
    QVERIFY(stored.confirmLiveShapeToPath);
    QVERIFY(stored.confirmDeleteVectorMask);
    QVERIFY(stored.showFullScreenMessage);
    QVERIFY(stored.showSmartFilterEditMessage);
    QVERIFY(!reset->isEnabled());
}

void PreferencePanesTest::canvasColorPerScreenMode()
{
    Fixture f(*window_, seed(), QStringLiteral("pane_canvas"));
    QVERIFY(f.ok());
    const auto colorIn = [&](ScreenMode mode) {
        window_->setScreenMode(mode);
        return window_->imageView()->canvasColor();
    };
    QCOMPARE(colorIn(ScreenMode::Standard), pictura::Theme::workspaceColor());
    QCOMPARE(colorIn(ScreenMode::FullWithMenuBar), QColor(128, 128, 128));
    QCOMPARE(colorIn(ScreenMode::Full), QColor(Qt::black));
    window_->setScreenMode(ScreenMode::Standard);

    auto* prefs = dialog(PreferencesDialog::kInterface);
    auto* standard = control<QComboBox>(prefs, "preferencesCanvasStandard");
    pick(standard, QStringLiteral("Light Gray"));
    pick(control<QComboBox>(prefs, "preferencesCanvasFullScreenMenus"), QStringLiteral("Black"));
    pick(control<QComboBox>(prefs, "preferencesCanvasFullScreen"), QStringLiteral("Dark Gray"));
    QCOMPARE(window_->imageView()->canvasColor(), QColor(192, 192, 192));
    QCOMPARE(colorIn(ScreenMode::FullWithMenuBar), QColor(Qt::black));
    QCOMPARE(colorIn(ScreenMode::Full), QColor(82, 82, 82));
    QCOMPARE(colorIn(ScreenMode::Standard), QColor(192, 192, 192));
    pick(standard, QStringLiteral("Default"));
    QCOMPARE(window_->imageView()->canvasColor(), pictura::Theme::workspaceColor());
}

void PreferencePanesTest::toolTipsFollowTheSetting()
{
    auto* prefs = dialog(PreferencesDialog::kInterface);
    QWidget target;
    target.setToolTip(QStringLiteral("A tool tip"));
    target.resize(80, 40);
    target.show();
    QVERIFY(QTest::qWaitForWindowExposed(&target));
    const auto hover = [&target] {
        QHelpEvent event(QEvent::ToolTip, QPoint(5, 5), target.mapToGlobal(QPoint(5, 5)));
        QApplication::sendEvent(&target, &event);
        return QToolTip::isVisible();
    };
    prefs->setCheckboxForTest(QStringLiteral("showToolTips"), false);
    QVERIFY(!hover());
    prefs->setCheckboxForTest(QStringLiteral("showToolTips"), true);
    QVERIFY(hover());
    QToolTip::hideText();
}

void PreferencePanesTest::transformationValuesFollowTheSide()
{
    Fixture f(*window_, seed(), QStringLiteral("pane_values"));
    QVERIFY(f.ok());
    auto* side = control<QComboBox>(dialog(PreferencesDialog::kInterface),
                                    "preferencesTransformationValues");
    QCOMPARE(side->currentText(), QStringLiteral("Bottom Right"));
    const QPoint pointer(f.canvas->width() / 2, f.canvas->height() / 2);
    const QImage plain = f.canvas->grab().toImage();
    const QSize reach(120, 60);
    const struct {
        const char* name;
        QRect area;
    } sides[] = {
        {"Top Left", QRect(pointer - QPoint(reach.width(), reach.height()), reach)},
        {"Top Right", QRect(pointer - QPoint(0, reach.height()), reach)},
        {"Bottom Left", QRect(pointer - QPoint(reach.width(), 0), reach)},
        {"Bottom Right", QRect(pointer, reach)},
    };
    f.canvas->setDragSizeHint(QStringLiteral("12 x 34"), f.canvas->widgetToImage(pointer));
    for (const auto& expected : sides) {
        side->setCurrentIndex(side->findText(QString::fromLatin1(expected.name)));
        const QImage shown = f.canvas->grab().toImage();
        for (const auto& area : sides) {
            const int changed = differingPixels(plain, shown, area.area);
            QVERIFY2((changed > 0) == (&area == &expected), expected.name);
        }
    }
    side->setCurrentIndex(side->findText(QStringLiteral("Never")));
    QCOMPARE(differingPixels(plain, f.canvas->grab().toImage(), plain.rect()), 0);
    f.canvas->clearDragSizeHint();
}

void PreferencePanesTest::saveAsFollowsTheFolderSetting()
{
    const QString path = openImageFile();
    QVERIFY(!path.isEmpty());
    QCOMPARE(window_->activeFilePath(), path);
    QString start;
    pictura::setSaveFileNameProviderForTest(
        [&start](QWidget*, const QString&, const QString& dir, const QStringList&, QString*) {
            start = dir;
            return QString();
        });
    const auto restore = qScopeGuard([] { pictura::setSaveFileNameProviderForTest({}); });
    const auto saveAs = [this] {
        window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FileSaveAs));
    };
    saveAs();
    QCOMPARE(start, path);
    dialog(PreferencesDialog::kFileHandling)
        ->setCheckboxForTest(QStringLiteral("saveAsToOriginalFolder"), false);
    saveAs();
    const QString lastUsed = QDir(pictura::defaultFileDialogDirectory())
                                 .filePath(QFileInfo(path).fileName());
    QVERIFY(lastUsed != path);
    QCOMPARE(start, lastUsed);
}

void PreferencePanesTest::acceptedDialogsSetTheLastUsedFolder()
{
    const QString document = files_.filePath(QStringLiteral("document.png"));
    QVERIFY(QDir(files_.path()).mkpath(QStringLiteral("chosen")));
    const QString chosen = QDir(files_.path()).absoluteFilePath(QStringLiteral("chosen"));
    dialog(PreferencesDialog::kFileHandling)
        ->setCheckboxForTest(QStringLiteral("saveAsToOriginalFolder"), false);
    const auto answer = [&](bool accept) {
        QTimer::singleShot(0, window_.get(), [&chosen, accept] {
            for (QWidget* widget : QApplication::topLevelWidgets()) {
                auto* files = qobject_cast<QFileDialog*>(widget);
                if (!files || !files->isVisible()) {
                    continue;
                }
                files->setDirectory(chosen);
                files->selectFile(QStringLiteral("saved.png"));
                if (accept) {
                    static_cast<QDialog*>(files)->accept();
                } else {
                    files->reject();
                }
            }
        });
        return pictura::getSaveFileName(window_.get(), QStringLiteral("Save As"), document,
                                        {QStringLiteral("PNG (*.png)")}, nullptr);
    };
    const QString before = pictura::defaultFileDialogDirectory();
    QVERIFY(before != chosen);
    QVERIFY(answer(false).isEmpty());
    QCOMPARE(pictura::defaultFileDialogDirectory(), before);
    QCOMPARE(answer(true), QDir(chosen).filePath(QStringLiteral("saved.png")));
    QCOMPARE(pictura::saveAsStartPath(document),
             QDir(chosen).filePath(QStringLiteral("document.png")));
}

void PreferencePanesTest::recentListHonoursItsLength()
{
    QStringList files;
    for (int i = 0; i < 5; ++i) {
        files << QStringLiteral("/tmp/pane_recent_%1.psd").arg(i);
    }
    window_->setRecentFiles(files);
    QCOMPARE(window_->recentFiles(), files);
    auto* count = control<QSpinBox>(dialog(PreferencesDialog::kFileHandling),
                                    "preferencesRecentFileCount");
    QCOMPARE(count->value(), 20);
    count->setValue(3);
    QCOMPARE(window_->recentFiles(), files.mid(0, 3));
    count->setValue(0);
    QVERIFY(window_->recentFiles().isEmpty());
    QVERIFY(!openImageFile().isEmpty());
    QVERIFY(window_->recentFiles().isEmpty());
    count->setValue(1);
    const QString listed = openImageFile(QStringLiteral("pane_listed"));
    QCOMPARE(window_->recentFiles(), QStringList{listed});
}

void PreferencePanesTest::typeFieldsUseTheTypeUnit()
{
    QVERIFY(!openImageFile().isEmpty());
    pictura::PictureView* view = window_->activeView();
    pictura::ImageView* canvas = window_->imageView();
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(view && canvas && tools);
    QVERIFY(pictura::image_size_apply(*view, QString(), view->document_width(),
                                      view->document_height(), 144.0, false));
    QCOMPARE(pictura::document_ppi(*view), 144.0);
    window_->setActiveTool(pictura::ToolId::HorizontalType);
    auto* group = tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType);
    pictura::TypeOptions options = group->get();
    options.size = 36.0;
    group->set(options);
    canvas->mousePressed(QPointF(20, 60), Qt::LeftButton, 0);
    canvas->mouseReleased(QPointF(20, 60));
    QTest::keyClicks(canvas, QStringLiteral("Unit"));
    QTest::keyClick(canvas, Qt::Key_Return, Qt::ControlModifier);
    QString layer;
    for (int i = 0; i < view->layer_count(); ++i) {
        if (pictura::type_api::readLayer(*view, QString::number(i)).isType) {
            layer = QString::number(i);
        }
    }
    QVERIFY(!layer.isEmpty());
    const auto stored = [&] {
        return pictura::type_api::readLayer(*view, layer).spec.character.size;
    };
    auto* panel = window_->findChild<pictura::CharacterPanel*>();
    QVERIFY(panel);
    panel->setView(view);
    QCOMPARE(panel->sizeFieldForTest()->currentText(), QStringLiteral("36 px"));

    const int history = view->history_index();
    control<QComboBox>(dialog(PreferencesDialog::kUnits), "preferencesTypeUnit")
        ->setCurrentIndex(1);
    QCOMPARE(panel->sizeFieldForTest()->currentText(), QStringLiteral("18 pt"));
    const auto bars =
        window_->findChildren<QComboBox*>(QStringLiteral("optionsTypeSize"));
    QVERIFY(!bars.isEmpty());
    for (QComboBox* bar : bars) {
        QCOMPARE(bar->currentText(), QStringLiteral("18"));
        emit bar->lineEdit()->editingFinished();
    }
    for (QLabel* unit : window_->findChildren<QLabel*>(QStringLiteral("optionsTypeSizeUnit"))) {
        QCOMPARE(unit->text(), QStringLiteral("pt"));
    }
    emit panel->sizeFieldForTest()->lineEdit()->editingFinished();
    QCOMPARE(stored(), 36.0);
    QCOMPARE(view->history_index(), history);

    const auto typeInto = [](QComboBox* combo, const QString& text) {
        combo->setEditText(text);
        emit combo->lineEdit()->editingFinished();
    };
    typeInto(panel->sizeFieldForTest(), QStringLiteral("24"));
    QVERIFY(qAbs(stored() - 48.0) < 0.05);
    typeInto(panel->sizeFieldForTest(), QStringLiteral("30 px"));
    QVERIFY(qAbs(stored() - 30.0) < 1e-3);
    QCOMPARE(panel->sizeFieldForTest()->currentText(), QStringLiteral("15 pt"));
    typeInto(bars.first(), QStringLiteral("20"));
    QVERIFY(qAbs(stored() - 40.0) < 0.05);
}

void PreferencePanesTest::presetsUseThePresetResolutions()
{
    auto* prefs = dialog(PreferencesDialog::kUnits);
    control<QDoubleSpinBox>(prefs, "preferencesPrintResolution")->setValue(150.0);
    control<QDoubleSpinBox>(prefs, "preferencesScreenResolution")->setValue(96.0);
    pictura::NewDocumentDialog created(QStringLiteral("Untitled-1"), QColor(Qt::white));
    auto* type = qobject_cast<QComboBox*>(created.controlForTest(QStringLiteral("newDocType")));
    QVERIFY(type);
    type->setCurrentIndex(type->findText(QStringLiteral("U.S. Paper")));
    QCOMPARE(created.spec().ppi, 150.0);
    QCOMPARE(created.widthPixels(), 1275);
    type->setCurrentIndex(type->findText(QStringLiteral("Web")));
    QCOMPARE(created.spec().ppi, 96.0);
    QCOMPARE(created.widthPixels(), 640);
}

void PreferencePanesTest::overlaysFollowTheChosenAppearance()
{
    Fixture f(*window_, seed(), QStringLiteral("pane_overlays"));
    QVERIFY(f.ok());
    auto* prefs = dialog(PreferencesDialog::kGuides);
    f.canvas->setSmartGuides({{true, 300.0}}, {});
    f.canvas->setSliceOverlay({{QRectF(40, 40, 160, 120), 1, true, false}});
    f.canvas->setSlicesVisible(true);
    const auto drawn = [&f] { return f.canvas->grab().toImage(); };
    QVERIFY(hasColor(drawn(), QColor(255, 74, 255)));
    QVERIFY(hasColor(drawn(), QColor(74, 113, 255)));

    pick(control<QComboBox>(prefs, "preferencesSmartGuideColor"), QStringLiteral("Green"));
    pick(control<QComboBox>(prefs, "preferencesSliceColor"), QStringLiteral("Light Red"));
    const QImage numbered = drawn();
    QVERIFY(hasColor(numbered, QColor(74, 255, 74)));
    QVERIFY(!hasColor(numbered, QColor(255, 74, 255)));
    QVERIFY(hasColor(numbered, QColor(255, 74, 74)));
    QVERIFY(!hasColor(numbered, QColor(74, 113, 255)));

    const QPoint badge = f.canvas->imageToWidget(QPointF(40, 40)).toPoint() + QPoint(3, 3);
    QCOMPARE(numbered.pixelColor(badge), QColor(255, 74, 74));
    prefs->setCheckboxForTest(QStringLiteral("showSliceNumbers"), false);
    const QImage bare = drawn();
    QCOMPARE(bare.pixelColor(badge), QColor(Qt::white));
    QVERIFY(hasColor(bare, QColor(255, 74, 74)));
}

PICTURA_QT_TEST_MAIN(PreferencePanesTest)
#include "tst_preference_panes.moc"
