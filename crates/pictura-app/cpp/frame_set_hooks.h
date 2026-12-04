#pragma once

#include "menu_set_controller.h"
#include "panel_host.h"
#include "shortcut_set_controller.h"

#include <memory>

namespace pictura {

// The workspace callbacks that capture and apply shortcut and menu sets, and
// prepare panel flyouts. The controllers are created after the panel host's
// hooks are filled in, so the callbacks read them through the owning pointers.
void addSetHooks(PanelHost::Hooks& hooks, const std::unique_ptr<ShortcutSetController>& shortcuts,
                 const std::unique_ptr<MenuSetController>& menus);

} // namespace pictura
