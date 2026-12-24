#include <QtTest/QtTest>

#include "api/view_bridge.h"
#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "photomerge_dialog.h"
#include "qt_test_support.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>

namespace {

QStringList crops(const QTemporaryDir& directory)
{
    QImage master(312, 144, QImage::Format_RGBA8888);
    for (int y = 0; y < master.height(); ++y) {
        for (int x = 0; x < master.width(); ++x) {
            const int red = (x * 19 + y * 31 + (x / 7) * (y / 5)) % 251;
            const int green = ((x / 7) * (y / 5) * 5 + x * 3 + y * 77) % 253;
            const int alpha = x < 36 && y < 16 ? 0 : 255;
            master.setPixelColor(x, y, QColor(red, green, (red + green) % 255, alpha));
        }
    }
    const QString a = directory.filePath(QStringLiteral("b.png"));
    const QString b = directory.filePath(QStringLiteral("A.png"));
    if (!master.copy(0, 0, 192, 144).save(a) || !master.copy(120, 0, 192, 144).save(b))
        return {};
    return {a, b};
}

pictura::PhotomergeOptions reposition(const QStringList& paths)
{
    pictura::PhotomergeOptions options;
    options.files = paths;
    options.layout = 5;
    return options;
}

void checkMaskLayers(const pictura::PictureView& view)
{
    QCOMPARE(view.layer_count(), 2);
    const auto rows = view.layers_snapshot(0, true);
    QCOMPARE(rows.size(), 2u);
    QVERIFY(rows[0].has_mask);
    QVERIFY(rows[1].has_mask);
}

} // namespace

class PhotomergeTest : public QObject {
    Q_OBJECT
private slots:
    void dialogDefaults();
    void sourceOrdering();
    void layeredPsdRoundTrip();
    void closeDirtyPanorama();
    void cancelBeforePublish();
};

void PhotomergeTest::dialogDefaults()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QCOMPARE(frame->documentCount(), 0);
    bool inspected = false;
    QTimer::singleShot(0, frame.get(), [&] {
        auto* dialog = frame->findChild<QDialog*>(QStringLiteral("photomergeDialog"));
        if (!dialog) return;
        dialog->reject();
        inspected = true;
        const auto* layouts = dialog->findChild<QComboBox*>(QStringLiteral("photomergeLayout"));
        const auto* sources = dialog->findChild<QComboBox*>(QStringLiteral("photomergeSource"));
        QVERIFY(layouts);
        QVERIFY(sources);
        QCOMPARE(layouts->count(), 6);
        QCOMPARE(layouts->currentText(), QStringLiteral("Auto"));
        QCOMPARE(sources->count(), 2);
        for (const auto& pair : {qMakePair("photomergeBlend", true),
                                 qMakePair("photomergeVignette", false),
                                 qMakePair("photomergeGeometric", false)}) {
            const auto* box = dialog->findChild<QCheckBox*>(QString::fromLatin1(pair.first));
            QVERIFY(box);
            QCOMPARE(box->isChecked(), pair.second);
        }
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.photomerge")));
    QVERIFY(inspected);
}

void PhotomergeTest::sourceOrdering()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    const auto paths = crops(directory);
    QCOMPARE(paths.size(), 2);
    QVERIFY(QDir(directory.path()).mkdir(QStringLiteral("subfolder")));
    QVERIFY(QFile::copy(paths[0], directory.filePath(QStringLiteral("subfolder/a.png"))));
    const QString alias = directory.filePath(QStringLiteral("alias.png"));
    QVERIFY(QFile::link(paths[0], alias));
    auto explicitOptions = reposition({paths[0], paths[1], alias});
    QVERIFY(frame->openImagePath(paths[1]));
    auto* opened = frame->activeView();
    bool pickerChecked = false;
    QTimer::singleShot(0, frame.get(), [&] {
        auto* dialog = frame->findChild<QDialog*>(QStringLiteral("photomergeDialog"));
        if (!dialog) return;
        dialog->reject();
        auto* list = dialog->findChild<QListWidget*>(QStringLiteral("photomergeFiles"));
        auto* addOpen = dialog->findChild<QPushButton*>(QStringLiteral("photomergeAddOpen"));
        auto* remove = dialog->findChild<QPushButton*>(QStringLiteral("photomergeRemove"));
        QVERIFY(list && addOpen && remove);
        addOpen->click();
        QCOMPARE(list->count(), 1);
        list->item(0)->setSelected(true);
        remove->click();
        QCOMPARE(list->count(), 0);
        addOpen->click();
        QCOMPARE(list->count(), 1);
        QCOMPARE(list->item(0)->data(Qt::UserRole).toString(), paths[1]);
        pickerChecked = true;
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.automate.photomerge")));
    QVERIFY(pickerChecked);
    QString error;
    QVERIFY2(pictura::runPhotomerge(*frame, explicitOptions, &error), qPrintable(error));
    auto* first = frame->activeView();
    checkMaskLayers(*first);
    QCOMPARE(first->layer_name(0), QFileInfo(paths[0]).fileName());
    QCOMPARE(first->layer_name(1), QFileInfo(paths[1]).fileName());

    auto folderOptions = reposition({});
    folderOptions.folder = directory.path();
    QVERIFY2(pictura::runPhotomerge(*frame, folderOptions, &error), qPrintable(error));
    auto* second = frame->activeView();
    checkMaskLayers(*second);
    QCOMPARE(second->layer_name(0), QFileInfo(paths[1]).fileName());
    QCOMPARE(second->layer_name(1), QFileInfo(paths[0]).fileName());
    QCOMPARE(frame->documentCount(), 3);
    QCOMPARE(frame->viewAt(0), opened);
    QVERIFY(!frame->isDocumentDirty(0));
}

void PhotomergeTest::layeredPsdRoundTrip()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    const auto paths = crops(directory);
    QCOMPARE(paths.size(), 2);
    QString error;
    QVERIFY2(pictura::runPhotomerge(*frame, reposition(paths), &error), qPrintable(error));
    QCOMPARE(frame->documentCount(), 1);
    QCOMPARE(frame->activeFilePath(), QString());
    QVERIFY(frame->isActiveDirty());
    auto* view = frame->activeView();
    checkMaskLayers(*view);
    QCOMPARE(view->document_width(), 312);
    QCOMPARE(view->document_height(), 144);
    QCOMPARE(qAlpha(view->sample_argb(0, 0)), 0);
    QCOMPARE(qAlpha(view->sample_argb(64, 64)), 255);
    const QString psd = directory.filePath(QStringLiteral("panorama.psd"));
    QVERIFY(view->save(psd));
    pictura::PictureView reopened;
    QVERIFY(reopened.open(psd));
    checkMaskLayers(reopened);
    QCOMPARE(reopened.layer_name(0), view->layer_name(0));
    QCOMPARE(reopened.layer_name(1), view->layer_name(1));
}

void PhotomergeTest::closeDirtyPanorama()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    const auto paths = crops(directory);
    QString error;
    QVERIFY2(pictura::runPhotomerge(*frame, reposition(paths), &error), qPrintable(error));
    bool prompted = false;
    pictura::setUnsavedPromptInteractive(true);
    QTimer::singleShot(0, frame.get(), [&] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (!box) return;
        for (auto* button : box->buttons()) {
            if (box->buttonRole(button) == QMessageBox::RejectRole) {
                prompted = true;
                button->click();
                return;
            }
        }
        box->reject();
    });
    QVERIFY(!frame->closeDocument(frame->activeDocumentIndex(), true));
    QVERIFY(prompted);
    QCOMPARE(frame->documentCount(), 1);
    checkMaskLayers(*frame->activeView());
    QVERIFY(frame->isActiveDirty());
}

void PhotomergeTest::cancelBeforePublish()
{
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    const auto paths = crops(directory);
    for (bool cancelCompleted : {false, true}) {
        bool sawStage = false;
        QString error;
        QVERIFY(!pictura::runPhotomerge(*frame, reposition(paths), &error, [&](bool completed) {
            sawStage |= completed == cancelCompleted;
            return completed != cancelCompleted;
        }));
        QVERIFY(sawStage);
        QCOMPARE(frame->documentCount(), 0);
        QVERIFY(!error.isEmpty());
        QVERIFY(QFileInfo::exists(paths[0]));
        QVERIFY(QFileInfo::exists(paths[1]));
    }
    QString error;
    QVERIFY(!pictura::runPhotomerge(*frame, reposition(paths), &error, [&](bool completed) {
        if (completed) frame.reset();
        return true;
    }));
    QVERIFY(!frame);
}

PICTURA_QT_TEST_MAIN(PhotomergeTest)
#include "tst_photomerge.moc"
