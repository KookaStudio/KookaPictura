## Design

### One-time default-action upgrade

`ActionLibrary::upgrade_default_actions()` finds the loaded `Default Actions`
set and inserts every compiled-in default action whose name is missing. The
new Vignette action is inserted at the front; other missing defaults append.
Revision 2 sets whole-layer scope on an existing Vignette Fill step, and
revision 3 clears `with_dialog` and required dialog options from an existing
Vignette action's command steps so a palette saved by the earlier default
replays without its step dialogs. Existing actions, edits, and order are left
intact.

`SessionState` gains an additive `actionsDefaultRevision` key (default `0`).
When the panel builds and the stored revision is below the current revision
(`3`), `PanelHost` calls `ActionsEngineBridge::upgradeDefaultActions()` and
records the current revision on the Actions panel. The panel's existing
debounced/exit persistence writes the palette and session together. Persisting
the revision prevents a later deliberate deletion of Vignette from being
reversed on every launch.

### Toolbar selection refresh

`ActionsPanel` already updates toolbar enablement from selection predicates in
`updateToolbar()`, but only called it on refresh/engine changes. The tree
selection model's `selectionChanged` handler now also calls `updateToolbar()`
when not restoring state, so selecting an action, set, or step immediately
enables Play/Record/Delete as appropriate.
