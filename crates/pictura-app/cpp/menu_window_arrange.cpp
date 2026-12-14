// Window menu registration: the Arrange commands and the open-document list.
// The window operations live in DocumentRegistry; this file wires the command
// ids to them and owns the list's transient actions.

#include <QtCore/QCoreApplication>
#include "menu_registrar.h"

#include "document_registry.h"

#include "commands.h"

#include <QtGui/QAction>
#include <QtWidgets/QMenu>

namespace pictura {

namespace {

const QString kArrangeCascade = QStringLiteral("window.arrange.cascade");
const QString kArrangeTile = QStringLiteral("window.arrange.tile");
const QString kArrangeConsolidate = QStringLiteral("window.arrange.consolidate.all.to.tabs");
const QString kArrangeFloat = QStringLiteral("window.arrange.float.in.window");
const QString kArrangeFloatAll = QStringLiteral("window.arrange.float.all.in.windows");
const QString kArrangeMatchZoom = QStringLiteral("window.arrange.match.zoom");
const QString kArrangeMatchLocation = QStringLiteral("window.arrange.match.location");
const QString kArrangeMatchRotation = QStringLiteral("window.arrange.match.rotation");
const QString kArrangeMatchAll = QStringLiteral("window.arrange.match.all");
const QString kArrangeNewWindow = QStringLiteral("window.arrange.new.window.for.file");
const QString kArrangeTileAllVertically = QStringLiteral("window.arrange.tile.all.vertically");
const QString kArrangeTileAllHorizontally =
    QStringLiteral("window.arrange.tile.all.horizontally");
const QString kArrangeTwoUpHorizontal = QStringLiteral("window.arrange.2.up.horizontal");
const QString kArrangeTwoUpVertical = QStringLiteral("window.arrange.2.up.vertical");
const QString kArrangeThreeUpHorizontal = QStringLiteral("window.arrange.3.up.horizontal");
const QString kArrangeThreeUpVertical = QStringLiteral("window.arrange.3.up.vertical");
const QString kArrangeThreeUpStacked = QStringLiteral("window.arrange.3.up.stacked");
const QString kArrangeFourUp = QStringLiteral("window.arrange.4.up");
const QString kArrangeSixUp = QStringLiteral("window.arrange.6.up");

} // namespace

void MenuRegistrar::wireWindowArrange()
{
    const auto hasDocuments = [this]() { return documents_ && documents_->count() > 0; };
    commands_->setHandler(kArrangeFloat,
                          [this]() { documents_->floatWindow(documents_->activeWindow()); });
    commands_->setEnabledProvider(kArrangeFloat, [this]() {
        DocWindow* active = documents_ ? documents_->activeWindow() : nullptr;
        return active && documents_->windows().contains(active)
            && active->kind != DocWindow::Host::Float && !active->doc->loading;
    });
    commands_->setHandler(kArrangeFloatAll, [this]() { documents_->floatAllWindows(); });
    commands_->setEnabledProvider(kArrangeFloatAll, hasDocuments);
    commands_->setHandler(kArrangeConsolidate,
                          [this]() { consolidateAllToTabs(nullptr); });
    commands_->setEnabledProvider(kArrangeConsolidate, hasDocuments);
    commands_->setHandler(kArrangeCascade, [this]() { documents_->cascadeWindows(); });
    commands_->setEnabledProvider(kArrangeCascade, hasDocuments);

    const auto canArrange = [this]() {
        return documents_ && documents_->windows().size() > 1;
    };
    const auto arrange = [this, canArrange](const QString& id,
                                            DocumentTileHost::Layout layout) {
        commands_->setHandler(id, [this, layout]() { documents_->tileWindows(layout); });
        commands_->setEnabledProvider(id, canArrange);
    };
    arrange(kArrangeTile, DocumentTileHost::Layout::Grid);
    arrange(kArrangeTileAllVertically, DocumentTileHost::Layout::TileAllVertically);
    arrange(kArrangeTileAllHorizontally, DocumentTileHost::Layout::TileAllHorizontally);
    arrange(kArrangeTwoUpHorizontal, DocumentTileHost::Layout::TwoUpHorizontal);
    arrange(kArrangeTwoUpVertical, DocumentTileHost::Layout::TwoUpVertical);
    arrange(kArrangeThreeUpHorizontal, DocumentTileHost::Layout::ThreeUpHorizontal);
    arrange(kArrangeThreeUpVertical, DocumentTileHost::Layout::ThreeUpVertical);
    arrange(kArrangeThreeUpStacked, DocumentTileHost::Layout::ThreeUpStacked);
    arrange(kArrangeFourUp, DocumentTileHost::Layout::FourUp);
    arrange(kArrangeSixUp, DocumentTileHost::Layout::SixUp);

    const auto canMatch = [this]() {
        DocWindow* active = documents_ ? documents_->activeWindow() : nullptr;
        return documents_ && documents_->windows().size() > 1 && active && active->canvas;
    };
    commands_->setHandler(kArrangeMatchZoom,
                          [this]() { documents_->matchWindows(true, false); });
    commands_->setEnabledProvider(kArrangeMatchZoom, canMatch);
    commands_->setHandler(kArrangeMatchLocation,
                          [this]() { documents_->matchWindows(false, true); });
    commands_->setEnabledProvider(kArrangeMatchLocation, canMatch);
    commands_->setHandler(kArrangeMatchRotation,
                          [this]() { documents_->matchWindows(false, false, true); });
    commands_->setEnabledProvider(kArrangeMatchRotation, canMatch);
    commands_->setHandler(kArrangeMatchAll,
                          [this]() { documents_->matchWindows(true, true); });
    commands_->setEnabledProvider(kArrangeMatchAll, canMatch);

    commands_->setHandler(kArrangeNewWindow, [this]() {
        if (DocWindow* active = documents_ ? documents_->activeWindow() : nullptr) {
            documents_->addDocumentWindow(active->doc);
        }
    });
    commands_->setEnabledProvider(kArrangeNewWindow, [this]() {
        DocWindow* active = documents_ ? documents_->activeWindow() : nullptr;
        return active && !active->doc->loading;
    });
    commands_->setLabelProvider(kArrangeNewWindow, [this]() {
        const QString label = QCoreApplication::translate("PicturaCommands", "New Window For");
        DocWindow* active = documents_ ? documents_->activeWindow() : nullptr;
        if (!active) {
            return label;
        }
        QString name = documentDisplayName(*active->doc);
        return label + QLatin1Char(' ') + name.replace(QLatin1Char('&'), QStringLiteral("&&"));
    });
}

void MenuRegistrar::refreshWindowDocumentList(QMenu* menu)
{
    for (QAction* action : windowDocumentActions_) {
        menu->removeAction(action);
        delete action;
    }
    windowDocumentActions_.clear();
    if (!documents_ || documents_->windows().isEmpty()) {
        return;
    }

    auto* separator = new QAction(menu);
    separator->setObjectName(QStringLiteral("windowDocumentSeparator"));
    separator->setSeparator(true);
    windowDocumentActions_.append(separator);
    for (DocWindow* window : documents_->windows()) {
        QString text = fullLabel(window);
        text.replace(QLatin1Char('&'), QStringLiteral("&&"));
        auto* entry = new QAction(text, menu);
        entry->setObjectName(QStringLiteral("windowDocumentEntry"));
        entry->setCheckable(true);
        entry->setChecked(window == documents_->activeWindow());
        connect(entry, &QAction::triggered, this, [this, window]() {
            if (documents_ && documents_->windows().contains(window)) {
                documents_->activateDocWindow(window);
            }
        });
        windowDocumentActions_.append(entry);
    }
    menu->addActions(windowDocumentActions_);
}

} // namespace pictura
