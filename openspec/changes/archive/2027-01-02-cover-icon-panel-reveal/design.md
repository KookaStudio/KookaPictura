## Context

The [Window menu](https://helpx.adobe.com/photoshop/desktop/get-started/learn-the-basics/add-remove-panels.html) shows panels and [individual icons](https://helpx.adobe.com/id_en/photoshop/desktop/get-started/learn-the-basics/collapse-expand-icons.html) expand in a collapsed dock. These current Adobe references and `docs/02-ui-ux/workspace-and-docks.md` leave the precise CS6 menu-to-flyout transition unverified. Help Search is a Pictura extension.

## Goals / Non-Goals

Cover #838 with the default History placement. Leave workspace restoration, panel chrome hiding and checkmark semantics unchanged.

## Decisions

Both MenuRegistrar and showPanelForSearch call PanelHost::setPanelVisible. It restores placement and calls revealPanelContent on the current column. Keep this shared path. Exercise both callers in the Search suite with the same panel and use the existing outline geometry check.

## Risks / Trade-offs

A checked action can mask a collapsed panel. Assert widget visibility and flyout ancestry as well. Close the flyout after the test to leave the shared window usable.
