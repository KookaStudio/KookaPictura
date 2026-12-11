// Vertically stacked dock panels keep the heights the user dragged them to
// across a restart, inside the active workspace.
#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtWidgets/QSplitter>

#include "frame.h"
#include "panels/panel_column.h"

#include "qt_test_support.h"

using namespace pictura;

namespace {

void pump(int rounds = 4)
{
    for (int i = 0; i < rounds; ++i) {
        QCoreApplication::processEvents();
    }
}

QSplitter* groupSplitter(PanelColumn* column)
{
    return column ? column->findChild<QSplitter*>(QStringLiteral("panelColumnSplitter"))
                  : nullptr;
}

} // namespace

class DockPanelHeightsRestartTest : public QObject {
    Q_OBJECT

private slots:
    void restartRestoresStackedPanelHeights();
};

void DockPanelHeightsRestartTest::restartRestoresStackedPanelHeights()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());

    QList<int> defaults;
    QList<int> saved;
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        window->resize(1100, 700);
        window->show();
        pump(8);

        PanelColumn* column = window->columnForPanel(QStringLiteral("colorPanel"));
        QVERIFY(column != nullptr);
        QSplitter* splitter = groupSplitter(column);
        QVERIFY(splitter != nullptr);
        QVERIFY2(splitter->count() >= 2, "the primary column stacks at least two groups");
        defaults = splitter->sizes();
        QVERIFY(defaults.size() >= 2);

        // Move the first divider away from its default, trading height with the
        // next group so the column keeps the same total.
        int partner = 1;
        if (defaults.at(partner) < 64 && defaults.size() > 2) {
            partner = defaults.size() - 1;
        }
        QList<int> custom = defaults;
        const int delta = qMin(80, qMax(24, defaults.at(partner) / 3));
        custom[0] += delta;
        custom[partner] -= delta;
        splitter->setSizes(custom);
        QCoreApplication::processEvents();
        saved = splitter->sizes();
        QVERIFY2(saved != defaults, "the test moved a divider away from its default");
        window->saveSession();
    }

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        window->resize(1100, 700);
        window->show();
        pump(16);

        PanelColumn* column = window->columnForPanel(QStringLiteral("colorPanel"));
        QVERIFY(column != nullptr);
        QSplitter* splitter = groupSplitter(column);
        QVERIFY(splitter != nullptr);
        const QList<int> restored = splitter->sizes();
        QCOMPARE(restored.size(), saved.size());
        for (int i = 0; i < saved.size(); ++i) {
            QVERIFY2(qAbs(restored.at(i) - saved.at(i)) <= 2,
                     qPrintable(QStringLiteral("group %1 restored %2, saved %3")
                                    .arg(i)
                                    .arg(restored.at(i))
                                    .arg(saved.at(i))));
        }
    }
}

PICTURA_QT_TEST_MAIN(DockPanelHeightsRestartTest)
#include "tst_dock_panel_heights_restart.moc"
