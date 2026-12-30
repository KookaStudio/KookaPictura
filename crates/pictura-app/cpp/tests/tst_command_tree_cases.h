#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QFile>
#include <QtCore/QHash>
#include <QtCore/QScopeGuard>
#include <QtCore/QSet>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtTest/QtTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolButton>

#include <functional>

#include "adjustment_catalogue.h"
#include "commands.h"
#include "frame.h"
#include "api/engine_bridge.h"
#include "api/layers_api.h"
#include "icons.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "theme.h"

namespace pictura::test {

inline void crMenuCatalogue(pictura::PicturaMainWindow& window)
{
    const ::rust::Vec<pictura::CommandSpecRow> rows = pictura::command_catalogue();
    const QList<pictura::CommandInfo> infos = window.registry()->describe();
    QHash<QString, pictura::CommandInfo> byId;
    for (const pictura::CommandInfo& info : infos) {
        byId.insert(info.id, info);
    }

    int catalogueCommands = 0;
    for (const pictura::CommandSpecRow& row : rows) {
        if (row.id.isEmpty()) {
            continue;
        }
        ++catalogueCommands;
        QVERIFY2(byId.contains(row.id), qPrintable(row.id));
        const pictura::CommandInfo info = byId.value(row.id);
        if (!row.path.isEmpty()) {
            QVERIFY2(info.path.size() >= 2, qPrintable(info.id));
        }
        QCOMPARE(info.path, row.path);
        QCOMPARE(info.label, row.label);
    }
    QCOMPARE(infos.size(), catalogueCommands);

    QSet<QString> menuIds;
    std::function<void(QMenu*)> visit = [&](QMenu* menu) {
        for (QAction* action : menu->actions()) {
            if (QMenu* submenu = action->menu()) {
                visit(submenu);
            } else if (!action->data().toString().isEmpty()) {
                menuIds.insert(action->data().toString());
            }
        }
    };
    for (QAction* action : window.menuBar()->actions()) {
        if (QMenu* menu = action->menu()) {
            visit(menu);
        }
    }
    // These commands stay on the window for shortcuts and toolbar controls;
    // their catalogue categories also keep the shortcut editor navigable.
    const QSet<QString> shortcutOnly = {
        QString::fromLatin1(pictura::command_ids::WindowUiEnlarge),
        QString::fromLatin1(pictura::command_ids::WindowUiDecrease),
        QString::fromLatin1(pictura::command_ids::WindowUiReset),
        QString::fromLatin1(pictura::command_ids::ViewQuickMask)};
    for (const QString& id : shortcutOnly) {
        QVERIFY2(!menuIds.contains(id), qPrintable(id));
        QVERIFY2(window.actions().contains(window.registry()->action(id)), qPrintable(id));
    }
    for (const pictura::CommandSpecRow& row : rows) {
        if (!row.id.isEmpty() && !row.path.isEmpty() && !shortcutOnly.contains(row.id)) {
            QVERIFY2(menuIds.contains(row.id), qPrintable(row.id));
        }
    }
    QVERIFY(window.registry()->action(QString::fromLatin1(pictura::command_ids::FileNew))
            != nullptr);
}

inline void crIdentifiersStable(pictura::PicturaMainWindow& window)
{
    pictura::CommandRegistry* registry = window.registry();
    QAction* action = registry->action(QString::fromLatin1(pictura::command_ids::SelectAll));
    QVERIFY(action != nullptr);
    const QString originalText = action->text();
    const QList<QKeySequence> originalShortcuts =
        registry->shortcuts(QString::fromLatin1(pictura::command_ids::SelectAll));

    action->setText(QStringLiteral("Renamed Select All"));
    registry->setShortcuts(QString::fromLatin1(pictura::command_ids::SelectAll),
                           {QKeySequence(QStringLiteral("Ctrl+Alt+F12"))});
    QVERIFY(registry->dispatch(QString::fromLatin1(pictura::command_ids::SelectAll)));
    QVERIFY(window.activeView()->has_selection());

    registry->setShortcuts(QString::fromLatin1(pictura::command_ids::SelectAll),
                           originalShortcuts);
    action->setText(originalText);
    window.activeView()->deselect();
}

inline void crRustOnly()
{
    QVERIFY(QFINDTESTDATA("../../../../crates/pictura-app/cpp/command_tree.cpp").isEmpty());

    const QString commandsHeader =
        QFINDTESTDATA("../../../../crates/pictura-app/cpp/commands.h");
    QVERIFY(!commandsHeader.isEmpty());
    QFile header(commandsHeader);
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QByteArray text = header.readAll();
    QVERIFY(!text.contains("namespace command_ids"));
    QVERIFY(text.contains("#include \"command_ids.h\""));
    QVERIFY(!QFINDTESTDATA("../../../../crates/pictura-app/cpp/command_ids.h").isEmpty());
}

inline void crListCommands(pictura::PicturaMainWindow& window)
{
    window.registry()->refresh();
    const QList<pictura::CommandInfo> infos = window.registry()->describe();
    int expected = 0;
    for (const pictura::CommandSpecRow& row : pictura::command_catalogue()) {
        if (!row.id.isEmpty()) {
            ++expected;
        }
    }
    QCOMPARE(infos.size(), expected);
    QHash<QString, pictura::CommandInfo> byId;
    for (const pictura::CommandInfo& info : infos) {
        byId.insert(info.id, info);
    }

    int index = 0;
    for (const pictura::CommandSpecRow& row : pictura::command_catalogue()) {
        if (row.id.isEmpty()) {
            continue;
        }
        QVERIFY(index < infos.size());
        const pictura::CommandInfo info = infos.at(index);
        ++index;
        QCOMPARE(info.id, row.id);
        QCOMPARE(info.path, row.path);
        QCOMPARE(info.label, row.label);
    }
    QCOMPARE(index, expected);
    QCOMPARE(index, infos.size());

    const pictura::CommandInfo fileNew =
        byId.value(QString::fromLatin1(pictura::command_ids::FileNew));
    QCOMPARE(fileNew.path, (QStringList{QStringLiteral("File"), QStringLiteral("New…")}));
    QCOMPARE(fileNew.label, QStringLiteral("New…"));
    QVERIFY(fileNew.implemented);
    QVERIFY(fileNew.enabled);

    const pictura::CommandInfo imageSize =
        byId.value(pictura::commandIdForPath(
            {QStringLiteral("Image"), QStringLiteral("Image Size…")}));
    QVERIFY(imageSize.implemented);
    QVERIFY(imageSize.enabled);

    const pictura::CommandInfo gaussian = byId.value(pictura::commandIdForPath(
        {QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")}));
    QVERIFY(gaussian.implemented);
    QVERIFY(gaussian.enabled);

    const pictura::CommandInfo extract = byId.value(pictura::commandIdForPath(
        {QStringLiteral("Filter"), QStringLiteral("Extract…")}));
    QVERIFY(!extract.implemented);

    const pictura::CommandInfo rgbMode =
        byId.value(QString::fromLatin1(pictura::command_ids::ImageModeRgb));
    QVERIFY(rgbMode.checked);
    const pictura::CommandInfo eightBits =
        byId.value(QString::fromLatin1(pictura::command_ids::ImageMode8Bits));
    QVERIFY(eightBits.checked);

    const pictura::CommandInfo hideLayers =
        byId.value(QString::fromLatin1(pictura::command_ids::LayerHideLayers));
    QCOMPARE(hideLayers.path,
             (QStringList{QStringLiteral("Layer"), QStringLiteral("Hide Layers")}));
}

// Image > Adjustments and the Image-root Auto commands are wired from the engine
// adjustment catalogue (#272): every catalogue command is implemented with a
// handler, dialog entries carry the ellipsis, and the menu keeps the catalogue's
// relative order.
inline void imageAdjustmentsFollowCatalogue(pictura::PicturaMainWindow& window)
{
    pictura::CommandRegistry* registry = window.registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    QMenu* image = nullptr;
    for (QAction* top : window.menuBar()->actions()) {
        if (top->text().remove(QLatin1Char('&')) == QStringLiteral("Image")) {
            image = top->menu();
        }
    }
    QVERIFY(image != nullptr);
    QMenu* adjustments = nullptr;
    for (QAction* action : image->actions()) {
        if (action->menu() && action->text().remove(QLatin1Char('&')) == QStringLiteral("Adjustments")) {
            adjustments = action->menu();
        }
    }
    QVERIFY(adjustments != nullptr);
    QStringList shown;
    for (QAction* action : adjustments->actions()) {
        if (!action->isSeparator()) {
            shown << action->text()
                         .remove(QStringLiteral("\u2026"))
                         .replace(QStringLiteral("&&"), QStringLiteral("&"));
        }
    }

    QSet<QString> implemented;
    for (const pictura::CommandInfo& info : registry->describe()) {
        if (info.implemented) {
            implemented.insert(info.id);
        }
    }
    int last = -1;
    int wired = 0;
    for (const pictura::AdjustmentKind& entry : pictura::adjustmentCatalogue()) {
        if (entry.image.isEmpty()) {
            continue;
        }
        const bool root = entry.image == QLatin1String("root");
        const QString id = root ? pictura::commandIdForPath({QStringLiteral("Image"), entry.title})
                                : pictura::commandIdForPath({QStringLiteral("Image"),
                                                             QStringLiteral("Adjustments"),
                                                             entry.title});
        QVERIFY2(implemented.contains(id), qPrintable(id));
        QAction* action = registry->action(id);
        QVERIFY2(action != nullptr, qPrintable(id));
        const bool dialog = entry.image == QLatin1String("dialog");
        QString expected = dialog ? entry.title + QStringLiteral("\u2026") : entry.title;
        expected.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QCOMPARE(action->text(), expected);
        ++wired;
        if (root) {
            continue;
        }
        const int at = shown.indexOf(entry.title);
        QVERIFY2(at >= 0, qPrintable(entry.title));
        if (dialog || entry.kind == QLatin1String("invert")) {
            QVERIFY2(at > last, qPrintable(entry.title + QStringLiteral(" keeps CS6 order")));
            last = at;
        }
    }
    QCOMPARE(wired, 23);
}

inline void panelCommandAbsentFromMenuBar(pictura::PicturaMainWindow& window)
{
    pictura::CommandRegistry* registry = window.registry();
    const QString id = QString::fromLatin1(pictura::command_ids::PanelLayersNewLayer);
    QAction* action = registry->action(id);
    QVERIFY2(action != nullptr, "a panel-only command keeps an action for its shortcut");
    QVERIFY2(window.actions().contains(action), "the shortcut action is on the window");
    bool inMenu = false;
    std::function<void(QMenu*)> visit = [&](QMenu* menu) {
        for (QAction* item : menu->actions()) {
            if (item->menu()) {
                visit(item->menu());
            } else if (item->data().toString() == id) {
                inMenu = true;
            }
        }
    };
    for (QAction* item : window.menuBar()->actions()) {
        if (QMenu* menu = item->menu()) {
            visit(menu);
        }
    }
    QVERIFY2(!inMenu, "a panel-only command is absent from the menu bar");
    bool found = false;
    for (const pictura::CommandInfo& info : registry->describe()) {
        if (info.id == id) {
            found = true;
            QVERIFY(info.path.isEmpty());
        }
    }
    QVERIFY(found);
}

inline void panelCommandShortcutWired(pictura::PicturaMainWindow& window)
{
    pictura::CommandRegistry* registry = window.registry();
    const QString id = QString::fromLatin1(pictura::command_ids::PanelLayersNewLayer);
    QAction* action = registry->action(id);
    QVERIFY2(action != nullptr, "the panel command has a shortcut action");
    const QKeySequence sequence(Qt::CTRL | Qt::Key_F12);
    registry->setShortcuts(id, {sequence});
    QCOMPARE(action->shortcuts(), (QList<QKeySequence>{sequence}));
    pictura::PictureView* view = window.activeView();
    QVERIFY(view != nullptr);
    window.selectLayerPath(pictura::layers_api::rowAt(*view, 0).path);
    const int before = view->layer_count();
    action->trigger();
    QVERIFY2(view->layer_count() > before, "triggering the panel command creates a layer");
    QVERIFY(view->undo());
    QCOMPARE(view->layer_count(), before);
    registry->setShortcuts(id, {});
}

inline void panelCommandsInShortcuts(pictura::PicturaMainWindow& window)
{
    bool found = false;
    for (const pictura::CommandInfo& info : window.registry()->describe()) {
        if (info.id == QString::fromLatin1(pictura::command_ids::PanelLayersNewLayer)) {
            found = true;
            QVERIFY(info.path.isEmpty());
        }
    }
    QVERIFY(found);
}

inline void panelPreferencesNotCommands(pictura::PicturaMainWindow& window)
{
    for (const pictura::CommandInfo& info : window.registry()->describe()) {
        QVERIFY(info.id != QStringLiteral("addMaskByDefault"));
    }
}

inline void undoLabelTracksHistory(pictura::PicturaMainWindow& window)
{
    pictura::PictureView* view = window.activeView();
    pictura::CommandRegistry* registry = window.registry();
    QVERIFY(view != nullptr && registry != nullptr);
    registry->refresh();
    const QString before = registry->action(
        QString::fromLatin1(pictura::command_ids::EditUndo))->text();
    view->add_layer(-1);
    registry->refresh();
    const QString after = registry->action(
        QString::fromLatin1(pictura::command_ids::EditUndo))->text();
    QVERIFY(after != before);
    view->undo();
}

inline void panelCornerSurvivesElision(PicturaMainWindow& window)
{
    auto* column = window.columnForPanel(QStringLiteral("layersPanel"));
    QVERIFY(column);
    column->setRailMode(false);
    column->ensureGroupVisibleForTest(QStringLiteral("layersPanel"));
    auto* group = column->groupForPanel(QStringLiteral("layersPanel"));
    QVERIFY(group && group->tabBar() && group->headerMenuButtonForTest());
    auto* bar = group->tabBar();
    auto* corner = group->headerMenuButtonForTest();
    const int minWidth = column->minimumWidth();
    const int maxWidth = column->maximumWidth();
    const int tab = bar->currentIndex();
    QVERIFY(tab >= 0);
    const QString original = bar->tabText(tab);
    const auto restore = qScopeGuard([&] {
        bar->setTabText(tab, original);
        column->setMinimumWidth(minWidth);
        column->setMaximumWidth(maxWidth);
    });
    const QString longTitle = original.repeated(20);
    bar->setTabText(tab, longTitle);
    column->setFixedWidth(minWidth);
    QCoreApplication::processEvents();
    QCOMPARE(bar->elideMode(), Qt::ElideRight);
    QVERIFY(bar->tabRect(tab).width() < bar->fontMetrics().horizontalAdvance(longTitle));
    const QRect cornerInHeader(corner->mapTo(group->headerCornerForTest(), QPoint()), corner->size());
    QVERIFY(corner->isVisible());
    QVERIFY(group->headerCornerForTest()->rect().contains(cornerInHeader));
    QVERIFY(group->headerMenuAtRightForTest());
}

inline void panelGroupChrome(PicturaMainWindow& window)
{
    pictura::PanelColumn* column =
        window.columnForPanel(QStringLiteral("layersPanel"));
    QVERIFY(column != nullptr);
    column->setRailMode(false);
    column->showPanel(QStringLiteral("layersPanel"), true);
    QCoreApplication::processEvents();
    pictura::PanelGroup* group = column->groupForPanel(QStringLiteral("layersPanel"));
    QVERIFY(group != nullptr);
    const QString title = group->titleForPanel(QStringLiteral("layersPanel"));
    QVERIFY(!title.isEmpty());

    // Normal-mode tabs are iconless; the icon is retained for the iconic strip.
    QVERIFY2(!group->tabHasIconForTest(title), "normal tab carries no icon");
    QVERIFY2(!group->titleIconForTest(title).isNull(), "panel icon retained for iconic mode");
    group->setCollapsedToIconsForTest(true);
    QCoreApplication::processEvents();
    QVERIFY2(!group->iconicIconForTest(QStringLiteral("layersPanel")).isNull(),
             "iconic strip shows the panel icon");
    group->setCollapsedToIconsForTest(false);
    QCoreApplication::processEvents();

    // The corner action button draws the bundled `panel.menu` glyph, not text,
    // and keeps a right margin.
    QToolButton* corner = group->headerMenuButtonForTest();
    QVERIFY(corner != nullptr);
    QVERIFY2(!corner->icon().isNull(), "corner glyph resolves");
    QVERIFY2(corner->text().isEmpty(), "corner shows the glyph, not a character");
    QVERIFY2(corner->icon().pixmap(16, 16).toImage()
                 == pictura::icon(QStringLiteral("panel.menu")).pixmap(16, 16).toImage(),
             "corner uses panel.menu");
    QVERIFY2(group->headerCornerRightMarginForTest() > 0, "corner keeps a right margin");

    // The header band paints the inactive-tab surface behind the corner.
    QWidget* band = group->headerBandForTest();
    QWidget* cornerWidget = group->headerCornerForTest();
    QVERIFY(band != nullptr && cornerWidget != nullptr);
    QVERIFY(band->height() > 0);
    const QImage image = group->grab().toImage();
    const qreal dpr = image.devicePixelRatio();
    const QPoint gap = band->mapTo(group, QPoint(cornerWidget->x() + 2, 2));
    const QColor gapColour =
        image.pixelColor(int(gap.x() * dpr + 0.5), int(gap.y() * dpr + 0.5));
    QCOMPARE(gapColour.rgba(), QColor(QStringLiteral("#363636")).rgba());

    // The column header sits on the group-header shade with a one-step-darker
    // bottom rule; the container keeps side rules only.
    const QString sheet = qApp->styleSheet();
    const QString baseHex = QStringLiteral("#363636");
    const QString headerRuleHex =
        pictura::Theme::shade(QColor(baseHex), -1).name(QColor::HexRgb);
    QVERIFY2(sheet.contains(QStringLiteral("QWidget#panelColumnHeader { background: ")
                            + baseHex + QStringLiteral("; border: 0; border-bottom: 1px solid ")
                            + headerRuleHex + QStringLiteral("; }")),
             "column header uses the group-header shade and a darker bottom rule");
}

} // namespace pictura::test
