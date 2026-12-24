#include <QtTest/QtTest>
#include <QtTest/QSignalSpy>

#include "commands.h"
#include "preset_manager.h"
#include "preset_store.h"
#include "selftest_paint_fixture.h"
#include "session.h"
#include "api/layers_bridge.h"
#include "qt_test_support.h"

#include <QtCore/QAbstractItemModel>
#include <QtCore/QCoreApplication>
#include <QtCore/QDeadlineTimer>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QLockFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtCore/QtEndian>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QListView>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QToolButton>

#include <cmath>
#include <memory>

namespace {
using paint_fixture::Fixture;

template <typename T>
T* visibleChild(pictura::PicturaMainWindow& frame, const QString& name)
{
    for (T* child : frame.findChildren<T*>(name)) {
        if (child->isVisible()) return child;
    }
    return nullptr;
}

struct State {
    pictura::ToolController* tools;
    QColor foreground;
    pictura::ShapeOptions shape;
    explicit State(pictura::ToolController* t)
        : tools(t), foreground(t->foreground()),
          shape(t->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get())
    {
        tools->setForeground(Qt::red);
        tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->set({});
    }
    ~State()
    {
        tools->setForeground(foreground);
        tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->set(shape);
    }
};

template <typename Dialog, typename Answer>
std::unique_ptr<QTimer> answerNextDialog(pictura::PicturaMainWindow& frame, Answer answer,
                                         int* seen, const QString& name = {},
                                         const int* prerequisite = nullptr)
{
    auto timer = std::make_unique<QTimer>();
    timer->setInterval(5);
    QTimer* raw = timer.get();
    QObject::connect(raw, &QTimer::timeout, &frame,
                     [raw, &frame, answer, seen, name, prerequisite,
                      deadline = QDeadlineTimer(QDeadlineTimer::Forever)]() mutable {
        if (prerequisite && *prerequisite == 0) return;
        if (deadline.isForever()) deadline = QDeadlineTimer(5000);
        QWidget* modal = QApplication::activeModalWidget();
        auto* dialog = modal ? qobject_cast<Dialog*>(modal) : visibleChild<Dialog>(frame, name);
        if (dialog && (name.isEmpty() || dialog->objectName() == name)) {
            raw->stop();
            ++*seen;
            QPointer<Dialog> guarded(dialog);
            answer(dialog);
            if (guarded && guarded->isVisible()) {
                guarded->reject();
            }
            return;
        }
        if (deadline.hasExpired()) {
            raw->stop();
            QTest::qFail("Expected custom-shape dialog did not appear", __FILE__, __LINE__);
        }
    });
    timer->start();
    return timer;
}

void selectLibraryFile(QFileDialog& dialog, const QString& path)
{
    const QFileInfo file(path);
    dialog.setDirectory(file.absolutePath());
    if (!file.suffix().isEmpty()) {
        const QString glob = QStringLiteral("*.") + file.suffix();
        for (const QString& filter : dialog.nameFilters()) {
            if (filter.contains(glob, Qt::CaseInsensitive)) {
                dialog.selectNameFilter(filter);
                break;
            }
        }
    }
    dialog.selectFile(file.fileName());
}

QByteArray trianglePreset(pictura::PictureView& view)
{
    if (!pictura::path_append_corner(view, 8, 8, false)
        || !pictura::path_append_corner(view, 30, 8, false)
        || !pictura::path_append_corner(view, 20, 32, false)
        || !pictura::path_close(view)) return {};
    const auto encoded = pictura::custom_shape_preset(view, QStringLiteral("Triangle"));
    return QByteArray(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
}

QRectF subpathBounds(const Fixture& f, int sp)
{
    const ::rust::Vec<double> b = pictura::path_subpath_bounds(*f.view, sp);
    return b.size() == 4 ? QRectF(QPointF(b[0], b[1]), QPointF(b[2], b[3])) : QRectF();
}
QByteArray withInitialFill(QByteArray bytes, bool initial)
{
    const auto read32 = [&](int pos) {
        return qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(bytes.constData() + pos));
    };
    if (bytes.size() < 34) return {};
    const int section = 30 + int(read32(26));
    if (section < 30 || section + 4 > bytes.size()) return {};
    const quint32 sectionSize = read32(section);
    int cursor = section + 4;
    const int end = cursor + int(sectionSize);
    if (end > bytes.size()) return {};
    while (cursor + 12 <= end) {
        const auto* raw = reinterpret_cast<const uchar*>(bytes.constData());
        const quint16 id = qFromBigEndian<quint16>(raw + cursor + 4);
        const int nameBytes = int(raw[cursor + 6]);
        const int nameLength = (nameBytes + 2) & ~1;
        const int lengthPos = cursor + 6 + nameLength;
        if (lengthPos + 4 > end) return {};
        const quint32 length = read32(lengthPos);
        const int dataPos = lengthPos + 4;
        if (dataPos + int(length) > end) return {};
        if (id == 1025 && length >= 26) {
            QByteArray record(26, '\0');
            record[1] = 8;
            record[3] = char(initial);
            bytes.insert(dataPos + 26, record);
            qToBigEndian<quint32>(length + 26, reinterpret_cast<uchar*>(bytes.data() + lengthPos));
            qToBigEndian<quint32>(sectionSize + 26, reinterpret_cast<uchar*>(bytes.data() + section));
            return bytes;
        }
        cursor = dataPos + int(length) + int(length % 2);
    }
    return {};
}
} // namespace

class CustomShapeLibrariesTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void cleanupTestCase();
    void customShapeLibraries();
    void pickerSaveConfirmsFinalPath();
    void pickerViewsAndGroups();
    void pickerSelectionActions();
    void defineCustomShape();
    void customShapeGeometry();
    void authoredProportions();
    void nonzeroShapeModes();
    void standardPathFillReopen();
    void initialFillPathUi();
    void customShapeAppearance();
private:
    void rejectStalledDialog();

    QTimer dialogWatchdog_;
    QPointer<QDialog> watchedDialog_;
    QDeadlineTimer dialogDeadline_;
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void CustomShapeLibrariesTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    connect(&dialogWatchdog_, &QTimer::timeout, this, &CustomShapeLibrariesTest::rejectStalledDialog);
    dialogWatchdog_.start(100);
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void CustomShapeLibrariesTest::cleanupTestCase()
{
    window_.reset();
    dialogWatchdog_.stop();
}

void CustomShapeLibrariesTest::rejectStalledDialog()
{
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) {
        for (auto* widget : QApplication::topLevelWidgets()) {
            dialog = qobject_cast<QDialog*>(widget);
            if (dialog && dialog->isVisible()) break;
            dialog = nullptr;
        }
    }
    if (dialog != watchedDialog_.data()) {
        watchedDialog_ = dialog;
        dialogDeadline_ = QDeadlineTimer(6000);
        return;
    }
    if (!dialog || !dialogDeadline_.hasExpired()) return;

    // Queued import errors can open a nested event loop inside QTRY's event processing.
    const auto* message = qobject_cast<QMessageBox*>(dialog);
    const auto detail = QStringLiteral("Stalled %1 dialog \"%2\": %3")
        .arg(QString::fromLatin1(dialog->metaObject()->className()), dialog->windowTitle(),
             message ? message->text() : dialog->objectName());
    watchedDialog_.clear();
    QTest::qFail(qPrintable(detail), __FILE__, __LINE__);
    dialog->reject();
}

void CustomShapeLibrariesTest::customShapeLibraries()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("custom_shape_library"));
    QVERIFY(f.ok());
    const State state(f.tools);
    frame.setActiveTool(pictura::ToolId::CustomShape);
    auto* picker = visibleChild<QToolButton>(frame, QStringLiteral("optionsShapeCustom"));
    QVERIFY(picker && picker->menu());
    auto* gear = picker->menu()->findChild<QToolButton*>(QStringLiteral("optionsShapeCustomGear"));
    QVERIFY(gear && gear->menu());
    for (const QString& name : {QStringLiteral("optionsShapeCustomLoad"),
                                QStringLiteral("optionsShapeCustomSave"),
                                QStringLiteral("optionsShapeCustomReplace")}) {
        const auto* action = gear->menu()->findChild<QAction*>(name);
        QVERIFY(action && action->isEnabled());
    }
    QTemporaryDir files;
    QVERIFY(files.isValid());
    auto& store = pictura::PresetStore::current();
    const auto before = store.rows(pictura::PresetType::CustomShapes);
    const auto restore = qScopeGuard([&] { store.replace(pictura::PresetType::CustomShapes, before); });
    const QString path = files.filePath(QStringLiteral("shapes.kpset"));
    QString error;
    QVERIFY(pictura::savePresetFile(path, pictura::PresetType::CustomShapes, before, &error));
    const auto loaded = pictura::readPresetFile(path, pictura::PresetType::CustomShapes);
    QVERIFY(loaded.ok);
    QCOMPARE(loaded.rows.size(), before.size());
    for (qsizetype i = 0; i < before.size(); ++i) {
        QCOMPARE(loaded.rows.at(i).name, before.at(i).name);
        QCOMPARE(loaded.rows.at(i).native, before.at(i).native);
    }
    const auto invalid = pictura::readPresetFile(files.filePath(QStringLiteral("missing.csh")),
                                                  pictura::PresetType::CustomShapes);
    QVERIFY(!invalid.ok);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    QVERIFY(store.replace(pictura::PresetType::CustomShapes, {}));
    QCOMPARE(f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().custom, -1);
    QVERIFY(picker->icon().isNull());
    pictura::ShapeSpec empty{};
    empty.kind = 5;
    empty.custom = -1;
    empty.x1 = 20;
    empty.y1 = 20;
    QVERIFY(pictura::shape_outline(empty).empty());
    {
        auto reopened = pictura::test::makeMainWindow();
        QVERIFY(reopened);
        auto* tools = reopened->findChild<pictura::ToolController*>();
        QVERIFY(tools);
        QCOMPARE(tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().custom, -1);
    }
    auto runPicker = [&](const QString& name, const QString& file, bool expectWarning = false) {
        auto* action = gear->menu()->findChild<QAction*>(name);
        QVERIFY(action);
        int seen = 0;
        int warnings = 0;
        std::unique_ptr<QTimer> warningTimer;
        if (expectWarning) {
            warningTimer = answerNextDialog<QMessageBox>(frame, [](QMessageBox* warning) {
                QCOMPARE(warning->icon(), QMessageBox::Warning);
                QCOMPARE(warning->windowTitle(), QObject::tr("Preset Manager"));
                warning->accept();
            }, &warnings, {}, &seen);
        }
        auto timer = answerNextDialog<QFileDialog>(frame, [&](QFileDialog* dialog) {
            selectLibraryFile(*dialog, file);
            QCOMPARE(dialog->selectedFiles(), QStringList{file});
            static_cast<QDialog*>(dialog)->accept();
        }, &seen);
        action->trigger();
        QCOMPARE(seen, 1);
        if (expectWarning) QTRY_COMPARE(warnings, 1);
    };
    runPicker(QStringLiteral("optionsShapeCustomLoad"), path);
    QTRY_COMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    QCOMPARE(f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().custom, 0);
    QVERIFY(!picker->icon().isNull());
    runPicker(QStringLiteral("optionsShapeCustomLoad"), path);
    QTRY_COMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() * 2);
    runPicker(QStringLiteral("optionsShapeCustomReplace"), path);
    QTRY_COMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    const QString saved = files.filePath(QStringLiteral("picker.kpset"));
    runPicker(QStringLiteral("optionsShapeCustomSave"), saved);
    QTRY_VERIFY(pictura::readPresetFile(saved, pictura::PresetType::CustomShapes).ok);
    const auto restored = pictura::readPresetFile(saved, pictura::PresetType::CustomShapes);
    QCOMPARE(restored.rows.size(), before.size());
    pictura::PresetManager manager(store, pictura::PresetType::CustomShapes);
    auto* managerList = manager.findChild<QListView*>(QStringLiteral("presetList"));
    QVERIFY(managerList);
    QCOMPARE(managerList->model()->rowCount(), before.size());
    int cancelled = 0;
    auto cancel = answerNextDialog<QFileDialog>(frame, [](QFileDialog* dialog) {
        dialog->reject();
    }, &cancelled);
    gear->menu()->findChild<QAction*>(QStringLiteral("optionsShapeCustomLoad"))->trigger();
    QCOMPARE(cancelled, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    const QString bad = files.filePath(QStringLiteral("bad.csh"));
    QFile corrupt(bad);
    QVERIFY(corrupt.open(QIODevice::WriteOnly));
    QCOMPARE(corrupt.write("invalid"), qint64(7));
    corrupt.close();
    runPicker(QStringLiteral("optionsShapeCustomReplace"), bad, true);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    runPicker(QStringLiteral("optionsShapeCustomLoad"), path);
    QTRY_COMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() * 2);
    QTRY_COMPARE(managerList->model()->rowCount(), before.size() * 2);
    int resetSeen = 0;
    auto reset = answerNextDialog<QMessageBox>(frame, [](QMessageBox* message) {
        auto* yes = message->button(QMessageBox::Yes);
        QVERIFY(yes);
        yes->click();
    }, &resetSeen);
    gear->menu()->findChild<QAction*>(QStringLiteral("optionsShapeCustomReset"))->trigger();
    QCOMPARE(resetSeen, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    QCOMPARE(managerList->model()->rowCount(), before.size());
    const auto word = [](quint16 value) { return QByteArray(1, char(value >> 8)) + char(value); };
    const auto number = [&](quint32 value) { return word(quint16(value >> 16)) + word(quint16(value)); };
    QByteArray body = QByteArray("\4test", 5);
    for (quint32 value : {0u, 0u, 20u, 40u}) body += number(value);
    body += word(0) + word(4) + QByteArray(22, '\0');
    for (const auto& point : QList<QPair<quint32, quint32>>{{0, 0}, {0x1000000u, 0},
             {0x1000000u, 0x1000000u}, {0, 0x1000000u}}) {
        body += word(2);
        for (int i = 0; i < 3; ++i) body += number(point.second) + number(point.first);
    }
    while (body.size() % 4) body += char(0);
    QByteArray csh("cush\0\0\0\2", 8);
    csh += number(1) + number(5);
    for (const auto c : QStringLiteral("Knot")) csh += word(c.unicode());
    csh += word(0) + word(0) + number(1) + number(body.size()) + body;
    const QString cshPath = files.filePath(QStringLiteral("sample.csh"));
    QFile cshFile(cshPath);
    QVERIFY(cshFile.open(QIODevice::WriteOnly));
    QCOMPARE(cshFile.write(csh), qint64(csh.size()));
    cshFile.close();
    runPicker(QStringLiteral("optionsShapeCustomLoad"), cshPath);
    QTRY_COMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() + 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).last().name, QStringLiteral("Knot"));
    pictura::ShapeSpec imported{};
    imported.kind = 5; imported.boxed = true; imported.x1 = 40; imported.y1 = 20;
    for (const unsigned char byte : store.rows(pictura::PresetType::CustomShapes).last().native) {
        imported.custom_preset.push_back(byte);
    }
    QCOMPARE(pictura::shape_custom_rule(imported), 0);
    QVERIFY(!pictura::shape_outline(imported).empty());
    runPicker(QStringLiteral("optionsShapeCustomReplace"), path);
    QTRY_COMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    QLockFile lock(QFileInfo(pictura::sessionFilePath()).absolutePath()
                   + QStringLiteral("/preset-current/active.lock"));
    QVERIFY(lock.tryLock());
    runPicker(QStringLiteral("optionsShapeCustomLoad"), path, true);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    int resetWarning = 0;
    int resetPrompt = 0;
    std::unique_ptr<QTimer> resetFailure;
    auto warnReset = answerNextDialog<QMessageBox>(frame, [&](QMessageBox* question) {
        auto* yes = question->button(QMessageBox::Yes);
        QVERIFY(yes);
        resetFailure = answerNextDialog<QMessageBox>(frame, [](QMessageBox* warning) {
            warning->accept();
        }, &resetWarning);
        yes->click();
    }, &resetPrompt);
    gear->menu()->findChild<QAction*>(QStringLiteral("optionsShapeCustomReset"))->trigger();
    QCOMPARE(resetPrompt, 1);
    QCOMPARE(resetWarning, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size());
    lock.unlock();
}

void CustomShapeLibrariesTest::pickerSaveConfirmsFinalPath()
{
    auto& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("custom_shape_save"));
    QVERIFY(f.ok());
    frame.setActiveTool(pictura::ToolId::CustomShape);
    auto* picker = visibleChild<QToolButton>(frame, QStringLiteral("optionsShapeCustom"));
    QVERIFY(picker && picker->menu());
    auto* gear = picker->menu()->findChild<QToolButton*>(QStringLiteral("optionsShapeCustomGear"));
    QVERIFY(gear && gear->menu());
    auto* action = gear->menu()->findChild<QAction*>(QStringLiteral("optionsShapeCustomSave"));
    QVERIFY(action);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString target = directory.filePath(QStringLiteral("shapes.kpset"));
    QFile file(target);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray original("existing shape set");
    QCOMPARE(file.write(original), qint64(original.size()));
    file.close();

    int pickerCount = 0;
    int confirmationCount = 0;
    bool declined = false;
    QString selected;
    auto answerConfirmation = answerNextDialog<QMessageBox>(frame, [&](QMessageBox* message) {
        QCOMPARE(pickerCount, 1);
        auto* no = message->button(QMessageBox::No);
        QVERIFY(no);
        declined = true;
        no->click();
    }, &confirmationCount, {}, &pickerCount);
    auto answerPicker = answerNextDialog<QFileDialog>(frame, [&](QFileDialog* dialog) {
        selectLibraryFile(*dialog, directory.filePath(QStringLiteral("shapes")));
        selected = dialog->selectedFiles().value(0);
        static_cast<QDialog*>(dialog)->accept();
    }, &pickerCount);
    action->trigger();

    QCOMPARE(pickerCount, 1);
    QCOMPARE(selected, target);
    QCOMPARE(confirmationCount, 1);
    QVERIFY(declined);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original);
}

void CustomShapeLibrariesTest::pickerViewsAndGroups()
{
    auto& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("custom_shape_picker_views"));
    QVERIFY(f.ok());
    const State state(f.tools);
    const auto kind = pictura::PresetType::CustomShapes;
    auto& store = pictura::PresetStore::current();
    const auto before = store.rows(kind);
    const auto restore = qScopeGuard([&] { store.replace(kind, before); });
    QVERIFY(store.reset(kind, false));
    const QByteArray preset = trianglePreset(*f.view);
    QVERIFY(!preset.isEmpty());
    const auto imported = pictura::readPresetLibrary(kind, QStringLiteral("kpset"), preset);
    QVERIFY(imported.ok);
    QVERIFY(store.append(kind, imported.rows));
    frame.setActiveTool(pictura::ToolId::CustomShape);
    auto* picker = visibleChild<QToolButton>(frame, QStringLiteral("optionsShapeCustom"));
    QVERIFY(picker && picker->menu());
    auto* menu = picker->menu();
    const auto close = qScopeGuard([menu] { menu->close(); });
    menu->popup(picker->mapToGlobal(QPoint(0, picker->height())));
    auto* panel = menu->findChild<QWidget*>(QStringLiteral("optionsShapeCustomPanel"));
    auto* grip = menu->findChild<QWidget*>(QStringLiteral("optionsShapeCustomResize"));
    auto* gear = menu->findChild<QToolButton*>(QStringLiteral("optionsShapeCustomGear"));
    auto* group = menu->findChild<QToolButton*>(QStringLiteral("optionsShapeCustomDefaults"));
    auto* defaults = menu->findChild<QListWidget*>(QStringLiteral("optionsShapeCustomDefaultGrid"));
    auto* custom = menu->findChild<QListWidget*>(QStringLiteral("optionsShapeCustomGrid"));
    QVERIFY(panel && grip && group && defaults && custom && gear && gear->menu());
    QTRY_VERIFY(panel->isVisible());
    QVERIFY(defaults->count() > 0);
    QCOMPARE(custom->count(), 1);
    QTest::mouseClick(custom->viewport(), Qt::LeftButton, Qt::NoModifier,
                      custom->visualItemRect(custom->item(0)).center());
    auto* shape = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
    QCOMPARE(shape->get().customPreset, preset);
    auto options = shape->get();
    options.geometry = 4;
    shape->set(options);

    group->click();
    QVERIFY(defaults->isHidden());
    QVERIFY(custom->isVisible());
    group->click();
    QVERIFY(defaults->isVisible());
    auto* scroll = panel->findChild<QScrollArea*>();
    QVERIFY(scroll && menu->windowHandle());
    const QSize originalWindow = menu->size();
    const QSize originalViewport = scroll->viewport()->size();
    const auto dragGrip = [grip](const QPoint& shift) {
        const QPoint start = grip->rect().center();
        const QPoint end = grip->mapToGlobal(start) + shift;
        QTest::mousePress(grip, Qt::LeftButton, Qt::NoModifier, start);
        QMouseEvent drag(QEvent::MouseMove, grip->mapFromGlobal(end), end,
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(grip, &drag);
        QTest::mouseRelease(grip, Qt::LeftButton, Qt::NoModifier, grip->mapFromGlobal(end));
    };
    const auto checkPopup = [&] {
        QCOMPARE(menu->windowHandle()->size(), menu->size());
        QVERIFY(menu->screen()->availableGeometry().contains(menu->geometry()));
        for (auto* control : {panel, grip, static_cast<QWidget*>(gear), static_cast<QWidget*>(scroll)}) {
            QVERIFY(control->isVisible());
            QVERIFY(menu->rect().contains(QRect(control->mapTo(menu, QPoint()), control->size())));
        }
    };
    const QPoint growth(44, 30);
    dragGrip(growth);
    const QSize enlargedWindow = originalWindow + QSize(growth.x(), growth.y());
    QTRY_COMPARE(menu->size(), enlargedWindow);
    QTRY_COMPARE(scroll->viewport()->size(), originalViewport + QSize(growth.x(), growth.y()));
    checkPopup();
    menu->close();
    menu->popup(picker->mapToGlobal(QPoint(0, picker->height())));
    QTRY_VERIFY(grip->isVisible());
    QCOMPARE(menu->size(), enlargedWindow);
    checkPopup();
    dragGrip(-growth);
    QTRY_COMPARE(menu->size(), originalWindow);
    QTRY_COMPARE(scroll->viewport()->size(), originalViewport);
    checkPopup();

    struct Presentation { const char* action; QListView::ViewMode layout; int iconWidth; bool showsName; };
    for (const auto& mode : {Presentation{"Text", QListView::ListMode, 0, true},
                             Presentation{"SmallThumbnail", QListView::IconMode, 26, false},
                             Presentation{"LargeThumbnail", QListView::IconMode, 48, false},
                             Presentation{"SmallList", QListView::ListMode, 26, true},
                             Presentation{"LargeList", QListView::ListMode, 48, true}}) {
        auto* action = gear->menu()->findChild<QAction*>(QStringLiteral("optionsShapeCustom")
                                                        + QString::fromLatin1(mode.action));
        QVERIFY(action);
        action->trigger();
        QVERIFY(action->isChecked());
        QCOMPARE(custom->viewMode(), mode.layout);
        QCOMPARE(custom->iconSize().width(), mode.iconWidth);
        QCOMPARE(custom->item(0)->text(), mode.showsName ? QStringLiteral("Triangle") : QString());
        QCOMPARE(custom->item(0)->icon().isNull(), mode.iconWidth == 0);
        QCOMPARE(shape->get().customPreset, preset);
        QCOMPARE(shape->get().geometry, 4);
    }
}

void CustomShapeLibrariesTest::pickerSelectionActions()
{
    auto& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("custom_shape_picker_actions"));
    QVERIFY(f.ok());
    const State state(f.tools);
    const auto kind = pictura::PresetType::CustomShapes;
    auto& store = pictura::PresetStore::current();
    const auto before = store.rows(kind);
    const auto restore = qScopeGuard([&] { store.replace(kind, before); });
    const QByteArray preset = trianglePreset(*f.view);
    QVERIFY(!preset.isEmpty());
    const auto imported = pictura::readPresetLibrary(kind, QStringLiteral("kpset"), preset);
    QVERIFY(imported.ok);
    QVERIFY(store.replace(kind, imported.rows));
    frame.setActiveTool(pictura::ToolId::CustomShape);
    auto* picker = visibleChild<QToolButton>(frame, QStringLiteral("optionsShapeCustom"));
    QVERIFY(picker && picker->menu());
    auto* gear = picker->menu()->findChild<QToolButton*>(QStringLiteral("optionsShapeCustomGear"));
    auto* defaults = picker->menu()->findChild<QListWidget*>(QStringLiteral("optionsShapeCustomDefaultGrid"));
    QVERIFY(gear && gear->menu() && defaults);
    const auto action = [gear](const char* suffix) {
        return gear->menu()->findChild<QAction*>(QStringLiteral("optionsShapeCustom")
                                                  + QString::fromLatin1(suffix));
    };
    auto* shape = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
    auto options = shape->get();
    options.geometry = 4;
    shape->set(options);
    QVERIFY(action("Append") && action("Rename") && action("Delete") && action("Export"));
    action("Append")->trigger();
    QVERIFY(defaults->count() > 1);
    QCOMPARE(store.rows(kind).size(), defaults->count() + 1);
    QVERIFY(action("Rename")->isEnabled());
    int renameSeen = 0;
    auto rename = answerNextDialog<QInputDialog>(frame, [](QInputDialog* dialog) {
        dialog->setTextValue(QStringLiteral("Renamed triangle"));
        dialog->accept();
    }, &renameSeen);
    action("Rename")->trigger();
    QCOMPARE(renameSeen, 1);
    QCOMPARE(store.rows(kind).first().name, QStringLiteral("Renamed triangle"));
    QCOMPARE(picker->accessibleName(), QStringLiteral("Renamed triangle"));
    QCOMPARE(shape->get().customPreset, preset);
    QCOMPARE(shape->get().geometry, 4);
    for (const auto reply : {QMessageBox::No, QMessageBox::Yes}) {
        int deleteSeen = 0;
        auto confirm = answerNextDialog<QMessageBox>(frame, [reply](QMessageBox* dialog) {
            dialog->button(reply)->click();
        }, &deleteSeen);
        action("Delete")->trigger();
        QCOMPARE(deleteSeen, 1);
        QCOMPARE(store.rows(kind).size(), defaults->count() + (reply == QMessageBox::No ? 1 : 0));
    }
    QVERIFY(shape->get().customPreset.isEmpty());
    QVERIFY(shape->get().geometry != 4);

    defaults->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    defaults->item(1)->setSelected(true);
    QVERIFY(!action("Rename")->isEnabled());
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString target = directory.filePath(QStringLiteral("selected.kpset"));
    int exportSeen = 0;
    auto exportDialog = answerNextDialog<QFileDialog>(frame, [&](QFileDialog* dialog) {
        selectLibraryFile(*dialog, target);
        static_cast<QDialog*>(dialog)->accept();
    }, &exportSeen);
    action("Export")->trigger();
    QCOMPARE(exportSeen, 1);
    QTRY_VERIFY(pictura::readPresetFile(target, kind).ok);
    const auto exported = pictura::readPresetFile(target, kind);
    QCOMPARE(exported.rows.size(), 2);
    QCOMPARE(exported.rows.at(0).name, store.rows(kind).at(0).name);
    QCOMPARE(exported.rows.at(1).name, store.rows(kind).at(1).name);
}

void CustomShapeLibrariesTest::defineCustomShape()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("define_custom_shape"));
    QVERIFY(f.ok());
    const State state(f.tools);
    auto& store = pictura::PresetStore::current();
    const auto before = store.rows(pictura::PresetType::CustomShapes);
    const auto restore = qScopeGuard([&] { store.replace(pictura::PresetType::CustomShapes, before); });
    auto* registry = frame.registry();
    QVERIFY(registry);
    auto* action = registry->action(QStringLiteral("edit.define.custom.shape"));
    QVERIFY(action);
    registry->refresh();
    QVERIFY(!action->isEnabled());
    QVERIFY(pictura::path_append_corner(*f.view, 10, 10, false));
    QVERIFY(pictura::path_append_corner(*f.view, 40, 10, false));
    QVERIFY(pictura::path_append_corner(*f.view, 25, 30, false));
    QVERIFY(pictura::path_close(*f.view));
    registry->refresh();
    QVERIFY(action->isEnabled());
    int seen = 0;
    auto answer = answerNextDialog<QInputDialog>(frame, [](QInputDialog* dialog) {
        dialog->setTextValue(QStringLiteral("Triangle"));
        dialog->accept();
    }, &seen, QStringLiteral("defineCustomShapeDialog"));
    action->trigger();
    QCOMPARE(seen, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() + 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).last().name, QStringLiteral("Triangle"));
    seen = 0;
    auto cancel = answerNextDialog<QInputDialog>(frame, [](QInputDialog* dialog) {
        dialog->reject();
    }, &seen, QStringLiteral("defineCustomShapeDialog"));
    action->trigger();
    QCOMPARE(seen, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() + 1);
    QLockFile lock(QFileInfo(pictura::sessionFilePath()).absolutePath()
                   + QStringLiteral("/preset-current/active.lock"));
    QVERIFY(lock.tryLock());
    int warningSeen = 0;
    seen = 0;
    std::unique_ptr<QTimer> saveFailure;
    auto failSave = answerNextDialog<QInputDialog>(frame, [&](QInputDialog* dialog) {
        dialog->setTextValue(QStringLiteral("Cannot save"));
        saveFailure = answerNextDialog<QMessageBox>(frame, [](QMessageBox* warning) {
            warning->accept();
        }, &warningSeen);
        dialog->accept();
    }, &seen, QStringLiteral("defineCustomShapeDialog"));
    action->trigger();
    QCOMPARE(seen, 1);
    QCOMPARE(warningSeen, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() + 1);
    lock.unlock();
    QCOMPARE(pictura::paths_save_work(*f.view, QStringLiteral("Saved")), 0);
    registry->refresh();
    seen = 0;
    auto saved = answerNextDialog<QInputDialog>(frame, [](QInputDialog* dialog) {
        dialog->setTextValue(QStringLiteral("Saved path"));
        dialog->accept();
    }, &seen, QStringLiteral("defineCustomShapeDialog"));
    action->trigger();
    QCOMPARE(seen, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() + 2);
    const QString layer = f.view->add_solid_fill(0xff2244aau);
    QVERIFY(!layer.isEmpty());
    pictura::layer_mask_delete_path(*f.view, layer);
    QVERIFY(f.view->rasterize_fill_content(layer));
    frame.selectLayerPath(layer);
    QVERIFY(pictura::vector_mask_add(*f.view, QStringLiteral("reveal-all")));
    QVERIFY(pictura::paths_set_active(*f.view, -4));
    registry->refresh();
    seen = 0;
    auto mask = answerNextDialog<QInputDialog>(frame, [](QInputDialog* dialog) {
        dialog->setTextValue(QStringLiteral("Mask"));
        dialog->accept();
    }, &seen, QStringLiteral("defineCustomShapeDialog"));
    action->trigger();
    QCOMPARE(seen, 1);
    QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), before.size() + 3);
}

void CustomShapeLibrariesTest::customShapeGeometry()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("custom_shape_geometry"));
    QVERIFY(f.ok());
    const State state(f.tools);
    frame.setActiveTool(pictura::ToolId::CustomShape);
    auto* gear = visibleChild<QToolButton>(frame, QStringLiteral("optionsShapeGeometry"));
    QVERIFY(gear && gear->menu());
    auto* proportional = gear->menu()->findChild<QRadioButton*>(QStringLiteral("optionsShapeGeometry3"));
    auto* definedSize = gear->menu()->findChild<QRadioButton*>(QStringLiteral("optionsShapeGeometry4"));
    QVERIFY(proportional);
    QVERIFY(definedSize);
    QVERIFY(!definedSize->isEnabled());
    auto* group = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
    auto options = group->get();
    options.mode = 1;
    options.custom = 1;
    options.geometry = 3;
    options.proportionWidth = 2;
    options.proportionHeight = 1;
    group->set(options);
    QVERIFY(proportional->isChecked());
    f.drag({QPointF(10, 10), QPointF(30, 30), QPointF(50, 50)});
    const QRectF box = subpathBounds(f, 0);
    QVERIFY(qAbs(box.width() / box.height() - 2.0) < 1e-6);
    const auto encoded = pictura::custom_shape_preset(*f.view, QStringLiteral("Defined size"));
    QVERIFY(!encoded.empty());
    options = group->get();
    options.customPreset = QByteArray(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
    options.geometry = 4;
    options.fromCenter = true;
    group->set(options);
    QVERIFY(definedSize->isEnabled());
    QVERIFY(definedSize->isChecked());
    QCOMPARE(group->get().geometry, 4);
    f.drag({QPointF(50, 50), QPointF(50, 50)});
    const QRectF defined = subpathBounds(f, 1);
    QVERIFY(qAbs(defined.width() - box.width()) < 1e-3);
    QVERIFY(qAbs(defined.height() - box.height()) < 1e-3);
    QVERIFY(qAbs(defined.center().x() - 50.0) < 1e-3);
    QVERIFY(qAbs(defined.center().y() - 50.0) < 1e-3);
    frame.setActiveTool(pictura::ToolId::Rectangle);
    auto* rectangleGear = visibleChild<QToolButton>(frame, QStringLiteral("optionsShapeGeometry"));
    QVERIFY(rectangleGear && rectangleGear->menu());
    auto* unconstrained = rectangleGear->menu()->findChild<QRadioButton*>(QStringLiteral("optionsShapeGeometry0"));
    QVERIFY(unconstrained && unconstrained->isChecked());
    frame.setActiveTool(pictura::ToolId::CustomShape);
    options = group->get();
    options.geometry = 4;
    options.customPreset.clear();
    group->set(options);
    QVERIFY(!definedSize->isEnabled());
    QSignalSpy refusal(f.tools, &pictura::ToolController::pixelEditRefused);
    const int count = pictura::path_subpath_count(*f.view);
    f.drag({QPointF(5, 5), QPointF(20, 20)});
    QCOMPARE(pictura::path_subpath_count(*f.view), count);
    QCOMPARE(refusal.size(), 1);
    QVERIFY(refusal.at(0).at(0).toString().contains(QStringLiteral("no known original size")));
}

void CustomShapeLibrariesTest::authoredProportions()
{
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("authored_shape_proportions"));
    QVERIFY(f.ok());
    const State state(f.tools);
    auto* v = f.view;
    QVERIFY(pictura::path_append_corner(*v, 10.25, 10.5, false));
    QVERIFY(pictura::path_append_corner(*v, 41.75, 10.5, false));
    QVERIFY(pictura::path_append_corner(*v, 41.75, 30.75, false));
    QVERIFY(pictura::path_append_corner(*v, 10.25, 30.75, false));
    QVERIFY(pictura::path_close(*v));
    const auto encoded = pictura::custom_shape_preset(*v, QStringLiteral("Fractional"));
    QVERIFY(!encoded.empty());
    QVERIFY(pictura::paths_set_active(*v, -2));
    window_->setActiveTool(pictura::ToolId::CustomShape);
    auto* group = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
    auto options = group->get();
    options.mode = 1; options.geometry = 1; options.alignEdges = false;
    options.customPreset = QByteArray(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
    group->set(options);
    f.drag({QPointF(5, 5), QPointF(25, 20), QPointF(45, 35)});
    const QRectF proportional = subpathBounds(f, 0);
    QVERIFY(qAbs(proportional.width() / proportional.height() - 31.5 / 20.25) < 1e-4);
    pictura::ShapeSpec shifted{};
    shifted.kind = 5; shifted.shift = true;
    shifted.x0 = 5; shifted.y0 = 50; shifted.x1 = 40; shifted.y1 = 70;
    for (const auto byte : encoded) shifted.custom_preset.push_back(byte);
    QVERIFY(pictura::shape_add_path(*v, shifted));
    const QRectF shiftBox = subpathBounds(f, 1);
    QVERIFY(qAbs(shiftBox.width() / shiftBox.height() - 31.5 / 20.25) < 1e-4);
}

void CustomShapeLibrariesTest::nonzeroShapeModes()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("custom_shape_nonzero"));
    QVERIFY(f.ok());
    const State state(f.tools);
    auto* v = f.view;
    const auto rectangle = [&](double l, double t, double r, double b) {
        return pictura::path_append_corner(*v, l, t, false)
            && pictura::path_append_corner(*v, r, t, false)
            && pictura::path_append_corner(*v, r, b, false)
            && pictura::path_append_corner(*v, l, b, false)
            && pictura::path_close(*v);
    };
    QVERIFY(rectangle(10, 10, 70, 50));
    QVERIFY(rectangle(25, 20, 55, 40));
    const auto encoded = pictura::custom_shape_preset(*v, QStringLiteral("Compound"));
    QVERIFY(!encoded.empty());
    pictura::ShapeSpec spec{};
    spec.kind = 5;
    spec.boxed = true;
    spec.x0 = 10; spec.y0 = 10; spec.x1 = 90; spec.y1 = 90;
    spec.fill_opacity = 100;
    spec.fill_antialias = true;
    for (const auto byte : encoded) spec.custom_preset.push_back(byte);
    QCOMPARE(pictura::shape_custom_rule(spec), 1);

    const QByteArray preset(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
    const auto library = pictura::readPresetLibrary(pictura::PresetType::CustomShapes,
                                                    QStringLiteral("kpset"), preset);
    QVERIFY(library.ok);
    QCOMPARE(library.rows.size(), 1);
    auto& store = pictura::PresetStore::current();
    const auto before = store.rows(pictura::PresetType::CustomShapes);
    const auto restore = qScopeGuard([&] { store.replace(pictura::PresetType::CustomShapes, before); });
    QVERIFY(store.replace(pictura::PresetType::CustomShapes, library.rows));
    frame.setActiveTool(pictura::ToolId::CustomShape);
    auto* picker = visibleChild<QToolButton>(frame, QStringLiteral("optionsShapeCustom"));
    QVERIFY(picker && picker->menu());
    auto* grid = picker->menu()->findChild<QListWidget*>(QStringLiteral("optionsShapeCustomGrid"));
    QVERIFY(grid);
    QCOMPARE(grid->count(), 1);
    pictura::PresetManager manager(store, pictura::PresetType::CustomShapes);
    auto* list = manager.findChild<QListView*>(QStringLiteral("presetList"));
    QVERIFY(list);
    const auto entry = list->model()->index(0, 0);
    for (const auto& icon : {grid->item(0)->icon(), entry.data(Qt::DecorationRole).value<QIcon>()}) {
        const auto preview = icon.pixmap(QSize(24, 24)).toImage();
        QVERIFY(!preview.isNull());
        QCOMPARE(qAlpha(preview.pixel(preview.width() / 2, preview.height() / 2)), 255);
    }

    QVERIFY(pictura::paths_set_active(*v, -2));
    QVERIFY(pictura::shape_add_path(*v, spec));
    QCOMPARE(pictura::path_subpath_count(*v), 2);
    QVERIFY(pictura::shape_add_path(*v, spec));
    QCOMPARE(pictura::path_subpath_count(*v), 4);
    QVERIFY(pictura::paths_make_selection(*v, 0.0, QStringLiteral("new")));
    QCOMPARE(v->selection_coverage(50, 50), 255);
    v->deselect();
    pictura::ShapeSpec incompatible{};
    incompatible.kind = 5;
    incompatible.custom = 0;
    incompatible.boxed = true;
    incompatible.x1 = 10; incompatible.y1 = 10;
    const int count = pictura::path_subpath_count(*v);
    QVERIFY(!pictura::shape_add_path(*v, incompatible));
    QCOMPARE(pictura::path_subpath_count(*v), count);
    frame.setActiveTool(pictura::ToolId::CustomShape);
    auto* group = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
    auto options = group->get();
    options.mode = 1; options.custom = 0; options.customPreset.clear();
    options.geometry = 0; options.pathOperation = 0;
    group->set(options);
    QSignalSpy refusal(f.tools, &pictura::ToolController::pixelEditRefused);
    f.drag({QPointF(10, 10), QPointF(50, 50), QPointF(90, 90)});
    QCOMPARE(refusal.size(), 1);
    QVERIFY(refusal.at(0).at(0).toString().contains(QStringLiteral("incompatible")));
    QCOMPARE(pictura::path_subpath_count(*v), count);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString file = files.filePath(QStringLiteral("paths.psd"));
    QVERIFY(v->save(file));
    QVERIFY(v->open(file));
    QVERIFY(pictura::paths_set_active(*v, -1));
    QVERIFY(pictura::paths_make_selection(*v, 0.0, QStringLiteral("new")));
    QCOMPARE(v->selection_coverage(50, 50), 255);
    v->deselect();
    QVERIFY(!pictura::shape_add_layer(*v, spec, 0xffff0000u).isEmpty());
    QCOMPARE(v->composite_argb(50, 50), 0xffff0000u);
    v->set_active_layer(QStringLiteral("0"));
    QVERIFY(v->select_rect(0, 0, 100, 100, QStringLiteral("new"), 0.0));
    const QString pixelLayer = v->layer_via_copy(QStringLiteral("0"));
    QVERIFY(!pixelLayer.isEmpty());
    v->deselect();
    v->set_active_layer(pixelLayer);
    frame.setActiveTool(pictura::ToolId::CustomShape);
    options = group->get();
    options.mode = 2;
    options.customPreset = preset;
    options.pathOperation = 1;
    options.paintOpacity = 100;
    group->set(options);
    f.drag({QPointF(10, 10), QPointF(50, 50), QPointF(90, 90)});
    QCOMPARE(v->sample_argb(50, 50), 0xffff0000u);
}

void CustomShapeLibrariesTest::standardPathFillReopen()
{
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("standard_path_reopen"));
    QVERIFY(f.ok());
    auto* v = f.view;
    pictura::ShapeSpec outer{};
    outer.kind = 0; outer.boxed = true;
    outer.x0 = 10; outer.y0 = 10; outer.x1 = 90; outer.y1 = 90;
    QVERIFY(pictura::shape_add_path(*v, outer));
    auto inner = outer;
    inner.x0 = 30; inner.y0 = 30; inner.x1 = 70; inner.y1 = 70;
    QVERIFY(pictura::shape_add_path(*v, inner));
    QVERIFY(pictura::paths_make_selection(*v, 0.0, QStringLiteral("new")));
    QCOMPARE(v->selection_coverage(50, 50), 0);
    QCOMPARE(v->selection_coverage(20, 20), 255);
    v->deselect();
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString file = files.filePath(QStringLiteral("evenodd.psd"));
    QVERIFY(v->save(file));
    QVERIFY(v->open(file));
    QVERIFY(pictura::paths_set_active(*v, -1));
    QVERIFY(pictura::paths_make_selection(*v, 0.0, QStringLiteral("new")));
    QCOMPARE(v->selection_coverage(50, 50), 0);
    QCOMPARE(v->selection_coverage(20, 20), 255);
    v->deselect();
    QVERIFY(v->select_rect(0, 0, 100, 100, QStringLiteral("new"), 0.0));
    const QString layer = v->layer_via_copy(QStringLiteral("0"));
    QVERIFY(!layer.isEmpty());
    v->deselect();
    v->set_active_layer(layer);
    QVERIFY(pictura::paths_fill(*v, 0xffff0000u));
    QCOMPARE(v->sample_argb(20, 20), 0xffff0000u);
    QCOMPARE(v->sample_argb(50, 50), 0xffffffffu);
}

void CustomShapeLibrariesTest::initialFillPathUi()
{
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("initial_fill_path"));
    QVERIFY(f.ok());
    auto* v = f.view;
    pictura::ShapeSpec rect{};
    rect.kind = 0; rect.boxed = true;
    rect.x0 = 20; rect.y0 = 20; rect.x1 = 80; rect.y1 = 80;
    QVERIFY(pictura::shape_add_path(*v, rect));
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString baseline = files.filePath(QStringLiteral("baseline.psd"));
    QVERIFY(v->save(baseline));
    QFile original(baseline);
    QVERIFY(original.open(QIODevice::ReadOnly));
    const QByteArray source = original.readAll();
    original.close();
    for (bool initial : {false, true}) {
        const QByteArray modified = withInitialFill(source, initial);
        QVERIFY(!modified.isEmpty());
        const QString file = files.filePath(initial ? QStringLiteral("one.psd") : QStringLiteral("zero.psd"));
        QFile output(file);
        QVERIFY(output.open(QIODevice::WriteOnly));
        QCOMPARE(output.write(modified), qint64(modified.size()));
        output.close();
        QVERIFY(v->open(file));
        QVERIFY(pictura::paths_set_active(*v, -1));
        if (initial) {
            auto& store = pictura::PresetStore::current();
            const auto count = store.rows(pictura::PresetType::CustomShapes).size();
            window_->registry()->refresh();
            auto* define = window_->registry()->action(QStringLiteral("edit.define.custom.shape"));
            QVERIFY(define && define->isEnabled());
            int warned = 0;
            auto answer = answerNextDialog<QMessageBox>(*window_, [](QMessageBox* warning) {
                QVERIFY(warning->text().contains(QStringLiteral("unsupported")));
                warning->accept();
            }, &warned);
            define->trigger();
            QCOMPARE(warned, 1);
            QCOMPARE(store.rows(pictura::PresetType::CustomShapes).size(), count);
        }
        QVERIFY(pictura::paths_make_selection(*v, 0.0, QStringLiteral("new")));
        QCOMPARE(v->selection_coverage(5, 5), initial ? 255 : 0);
        QCOMPARE(v->selection_coverage(50, 50), initial ? 0 : 255);
        v->deselect();
        QVERIFY(v->select_rect(0, 0, 100, 100, QStringLiteral("new"), 0.0));
        const QString layer = v->layer_via_copy(QStringLiteral("0"));
        QVERIFY(!layer.isEmpty());
        v->deselect();
        v->set_active_layer(layer);
        QVERIFY(pictura::paths_fill(*v, 0xffff0000u));
        QCOMPARE(v->sample_argb(5, 5), initial ? 0xffff0000u : 0xffffffffu);
        QCOMPARE(v->sample_argb(50, 50), initial ? 0xffffffffu : 0xffff0000u);
        QVERIFY(pictura::path_append_corner(*v, 95, 95, false));
        pictura::path_commit_anchor(*v);
        pictura::path_finish(*v);
        const QString edited = files.filePath(initial ? QStringLiteral("edited-one.psd") : QStringLiteral("edited-zero.psd"));
        QVERIFY(v->save(edited));
        QVERIFY(v->open(edited));
        QVERIFY(pictura::paths_set_active(*v, -1));
        QVERIFY(pictura::paths_make_selection(*v, 0.0, QStringLiteral("new")));
        QCOMPARE(v->selection_coverage(5, 5), initial ? 255 : 0);
        QCOMPARE(v->selection_coverage(50, 50), initial ? 0 : 255);
    }
}

void CustomShapeLibrariesTest::customShapeAppearance()
{
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("custom_shape_appearance"));
    QVERIFY(f.ok());
    const State state(f.tools);
    window_->setActiveTool(pictura::ToolId::CustomShape);
    auto* group = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
    auto options = group->get();
    options.mode = 0; options.custom = 3; options.customPreset.clear();
    options.fillEnabled = true; options.fillKind = 2;
    options.fillGradient = QStringLiteral("linear|0|100|0|0:ff0000,4096:0000ff");
    options.strokeEnabled = true; options.strokeKind = 3;
    options.strokePattern = QStringLiteral("pictura-shape|100|1|0|0");
    options.strokeWidth = 4;
    group->set(options);
    f.drag({QPointF(10, 10), QPointF(50, 50), QPointF(90, 90)});
    const auto before = pictura::shape_active_outline(*f.view);
    QVERIFY(!before.empty());
    const auto style = QJsonDocument::fromJson(pictura::shape_active_style(*f.view).toUtf8()).object();
    QCOMPARE(style.value(QStringLiteral("fill")).toObject().value(QStringLiteral("kind")).toInt(), 2);
    QCOMPARE(style.value(QStringLiteral("stroke")).toObject().value(QStringLiteral("kind")).toInt(), 3);
    const auto prior = f.view->composite_argb(50, 50);
    const ::rust::Str empty("", 0);
    QVERIFY(pictura::shape_set_active_fill_style(*f.view, 1, 0xff00ff00u, empty, empty));
    QCOMPARE(f.view->composite_argb(50, 50), 0xff00ff00u);
    QVERIFY(prior != f.view->composite_argb(50, 50));
    const auto oldStroke = f.view->composite_argb(50, 10);
    QVERIFY(pictura::shape_set_active_stroke_style(*f.view, 1, 0xff0000ffu, empty, empty, 8.0, 1, 0));
    QCOMPARE(f.view->composite_argb(50, 10), 0xff0000ffu);
    QVERIFY(oldStroke != f.view->composite_argb(50, 10));
    const auto after = pictura::shape_active_outline(*f.view);
    QCOMPARE(after.size(), before.size());
    for (size_t i = 0; i < before.size(); ++i) {
        QVERIFY((std::isnan(before[i]) && std::isnan(after[i])) || before[i] == after[i]);
    }
}

PICTURA_QT_TEST_MAIN(CustomShapeLibrariesTest)
#include "tst_custom_shape_libraries.moc"
