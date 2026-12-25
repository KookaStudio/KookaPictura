## Why

Reopening a hidden panel through Window or Type currently forces users back to its old group. Issue #928 asks for it beside the tabs they were last using.

## What Changes

- Place hidden panels in the last active workspace group, including rail and floating groups.
- Keep visible panels in place and use the registered group when there is no active target.
- Save the resulting group membership through the existing workspace layout.

## Capabilities

### New Capabilities

### Modified Capabilities

- `ui/panel-column` gains a placement rule for menu requests.

## Impact

The Qt panel host and column handle placement and activation. Existing panel widgets, workspace data and command identities stay compatible. Qt Test covers placement and persistence.
