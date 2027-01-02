#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtTest/QtTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>

#include "dialogs.h"
#include "qt_test_support.h"

class FlatpakPortalsTest : public QObject {
    Q_OBJECT

private slots:
    void fallbackCancellation();
};

void FlatpakPortalsTest::fallbackCancellation()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    qputenv("FLATPAK_ID", "io.github.KookaStudio.KookaPictura");
    QVERIFY(pictura::usesPortalFileDialog());

    const QStringList filters = pictura::saveFileFilters();
    QVERIFY(!filters.isEmpty());
    for (const bool save : {false, true}) {
        bool nativeAllowed = false;
        bool modeMatches = false;
        QTimer::singleShot(0, this, [&] {
            auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (dialog) {
                nativeAllowed = !dialog->testOption(QFileDialog::DontUseNativeDialog);
                modeMatches = dialog->acceptMode()
                    == (save ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
                dialog->reject();
            }
        });
        QString selected = filters.first();
        if (save) {
            QVERIFY(pictura::getSaveFileName(nullptr, QStringLiteral("Save As"), directory.path(),
                                             filters, &selected, true, {}, 0).isEmpty());
        } else {
            QVERIFY(pictura::getOpenFileNames(nullptr, QStringLiteral("Open"), directory.path(),
                                              filters, &selected).isEmpty());
        }
        QVERIFY(modeMatches);
        QVERIFY(nativeAllowed);
    }
}

PICTURA_QT_TEST_MAIN(FlatpakPortalsTest)
#include "tst_flatpak_portals.moc"
