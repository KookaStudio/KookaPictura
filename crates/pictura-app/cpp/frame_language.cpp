// Live interface-language transitions: the window retranslates the pieces it
// owns after the localization runtime has swapped the active catalog.

#include "frame.h"

#include "commands.h"
#include "document_registry.h"
#include "frame_includes.h"
#include "frame_update.h"
#include "localization.h"
#include "menu_registrar.h"
#include "options_bar.h"
#include "panel_host.h"
#include "preferences_dialog.h"
#include "toolbox.h"

#include <QtCore/QEvent>

namespace pictura {

void PicturaMainWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
    if (event->type() != QEvent::LanguageChange) {
        return;
    }
    if (menu_) {
        menu_->commands()->retranslate();
        menu_->updateUiSizeMenu();
    }
    if (panels_) {
        panels_->refreshWorkspaceMenu(panels_->workspaceMenu());
        panels_->refreshPanels();
    }
    if (optionsBar_) {
        optionsBar_->retranslateUi();
        optionsBar_->refreshDocumentFacts();
        optionsBar_->refreshRulerReadout();
    }
    if (toolbox_) {
        toolbox_->retranslateUi();
    }
    if (documents_) {
        documents_->updateAllTabTitles();
    }
    updateToolHint();
    updateStatus();
    updateWindowTitle();
}

} // namespace pictura
