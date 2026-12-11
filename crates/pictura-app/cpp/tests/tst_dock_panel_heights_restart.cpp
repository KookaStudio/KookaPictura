// Vertically stacked dock panels keep the heights the user dragged them to
// across a restart, inside the active workspace.
#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QSplitter>

#include "frame.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "session.h"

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

QList<int> movedSizes(const QList<int>& sizes)
{
    if (sizes.size() < 2) {
        return sizes;
    }
    QList<int> custom = sizes;
    int partner = 1;
    if (custom.at(partner) < 64 && custom.size() > 2) {
        partner = custom.size() - 1;
    }
    const int delta = qMin(80, qMax(24, custom.at(partner) / 3));
    custom[0] += delta;
    custom[partner] -= delta;
    return custom;
}

void requireHeights(const QList<int>& restored, const QList<int>& saved)
{
    QCOMPARE(restored.size(), saved.size());
    for (int i = 0; i < saved.size(); ++i) {
        QVERIFY2(qAbs(restored.at(i) - saved.at(i)) <= 2,
                 qPrintable(QStringLiteral("group %1 restored %2, saved %3")
                                .arg(i)
                                .arg(restored.at(i))
                                .arg(saved.at(i))));
    }
}

bool heightsWithinAvailable(const QList<int>& restored, const QList<int>& saved)
{
    if (restored.size() != saved.size()) {
        return false;
    }
    int restoredTotal = 0;
    int savedTotal = 0;
    for (int value : restored) {
        restoredTotal += value;
    }
    for (int value : saved) {
        savedTotal += value;
    }
    for (int i = 0; i < saved.size(); ++i) {
        const int expected = savedTotal > 0
                                 ? qRound(qreal(saved.at(i)) * restoredTotal / savedTotal)
                                 : saved.at(i);
        if (qAbs(restored.at(i) - expected) > 2) {
            return false;
        }
    }
    return true;
}

// A rail->normal flip gives the splitter a different available height; the
// stored heights must be restored proportionally inside it.
void requireHeightsWithinAvailable(const QList<int>& restored, const QList<int>& saved)
{
    QCOMPARE(restored.size(), saved.size());
    int restoredTotal = 0;
    int savedTotal = 0;
    for (int value : restored) {
        restoredTotal += value;
    }
    for (int value : saved) {
        savedTotal += value;
    }
    for (int i = 0; i < saved.size(); ++i) {
        const int expected = savedTotal > 0
                                 ? qRound(qreal(saved.at(i)) * restoredTotal / savedTotal)
                                 : saved.at(i);
        QVERIFY2(qAbs(restored.at(i) - expected) <= 2,
                 qPrintable(QStringLiteral("group %1 restored %2, expected %3 from %4/%5")
                                .arg(i)
                                .arg(restored.at(i))
                                .arg(expected)
                                .arg(saved.at(i))
                                .arg(savedTotal)));
    }
}

} // namespace

class DockPanelHeightsRestartTest : public QObject {
    Q_OBJECT

private slots:
    void restartRestoresStackedPanelHeights();
    void maximizedRestartRestoresStackedPanelHeights();
    void iconicRestartRestoresStackedPanelHeights();
    void dividerDragSchedulesSessionSave();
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

        splitter->setSizes(movedSizes(defaults));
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
        requireHeights(splitter->sizes(), saved);
    }
}

void DockPanelHeightsRestartTest::maximizedRestartRestoresStackedPanelHeights()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());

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
        QVERIFY(splitter->count() >= 2);

        splitter->setSizes(movedSizes(splitter->sizes()));
        window->showMaximized();
        pump(8);
        QVERIFY2(window->isMaximized(), "the test window is maximized");
        saved = splitter->sizes();
        window->saveSession();
    }

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        window->show();
        pump(16);
        QVERIFY2(window->isMaximized(), "the session restored the maximized window");

        PanelColumn* column = window->columnForPanel(QStringLiteral("colorPanel"));
        QVERIFY(column != nullptr);
        QSplitter* splitter = groupSplitter(column);
        QVERIFY(splitter != nullptr);
        requireHeights(splitter->sizes(), saved);
    }
}

void DockPanelHeightsRestartTest::iconicRestartRestoresStackedPanelHeights()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());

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
        QVERIFY(splitter->count() >= 2);

        splitter->setSizes(movedSizes(splitter->sizes()));
        QCoreApplication::processEvents();
        saved = splitter->sizes();
        column->setRailMode(true);
        pump();
        QVERIFY(column->railModeForTest());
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
        QVERIFY2(column->railModeForTest(), "the session restored the iconic column");
        QSplitter* splitter = groupSplitter(column);
        QVERIFY(splitter != nullptr);
        column->setRailMode(false);
        QTRY_VERIFY_WITH_TIMEOUT(heightsWithinAvailable(splitter->sizes(), saved), 1000);
        requireHeightsWithinAvailable(splitter->sizes(), saved);
    }
}

void DockPanelHeightsRestartTest::dividerDragSchedulesSessionSave()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    window->resize(1100, 700);
    window->show();
    pump(8);

    PanelColumn* column = window->columnForPanel(QStringLiteral("colorPanel"));
    QVERIFY(column != nullptr);
    QSplitter* splitter = groupSplitter(column);
    QVERIFY(splitter != nullptr);
    QVERIFY(splitter->count() >= 2);
    const QList<int> before = splitter->sizes();
    QSplitterHandle* handle = nullptr;
    int handleIndex = -1;
    for (int i = 0; i + 1 < splitter->count(); ++i) {
        QSplitterHandle* candidate = splitter->handle(i);
        if (candidate && candidate->isVisible() && i + 1 < before.size()) {
            handle = candidate;
            handleIndex = i;
            break;
        }
    }
    QVERIFY2(handle != nullptr, "a visible group divider exists");

    const QPoint start = handle->rect().center();
    const int delta = qBound(16, before.at(handleIndex + 1) / 3, 60);
    const QPoint end = start + QPoint(0, delta);
    QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, start);
    // QTest's move does not carry the held button into the handle's move event,
    // so send the drag move with the left button state set.
    QMouseEvent move(QEvent::MouseMove, end, handle->mapToGlobal(end), Qt::NoButton,
                     Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(handle, &move);
    QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, end);
    pump();
    const QList<int> after = splitter->sizes();
    QVERIFY2(after != before, "the drag moved the divider");

    const int changed = after.at(handleIndex) != before.at(handleIndex)
                            ? handleIndex
                            : handleIndex + 1;
    PanelGroup* group = column->groups().value(changed);
    QVERIFY(group != nullptr);
    const QString groupName = group->objectName();
    const auto storedHeightFor = [](const QString& name) {
        const SessionState state = loadSession();
        for (const QJsonValue& columnValue : state.panelColumns) {
            const QJsonObject columnEntry = columnValue.toObject();
            for (const QJsonValue& groupValue :
                 columnEntry.value(QStringLiteral("groups")).toArray()) {
                const QJsonObject entry = groupValue.toObject();
                if (entry.value(QStringLiteral("name")).toString() == name) {
                    return entry.value(QStringLiteral("height")).toInt(-1);
                }
            }
        }
        return -1;
    };
    // The coalesced save lands after the 400 ms timer, without an explicit
    // saveSession() call.
    QTRY_COMPARE_WITH_TIMEOUT(storedHeightFor(groupName), after.at(changed), 2000);
}

PICTURA_QT_TEST_MAIN(DockPanelHeightsRestartTest)
#include "tst_dock_panel_heights_restart.moc"
