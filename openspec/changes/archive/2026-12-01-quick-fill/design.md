# Design

## Context

The existing Edit Fill bridge applies selection, target, mask, lock and history policies, including Quick Mask. Backspace already has tool, text and mask-specific routing. See the proposal for motivation.

## Goals / Non-Goals

**Goals:** Reuse the fill pipeline and keep input ownership intact.

**Non-Goals:** Change Fill dialog settings or unmodified Delete/Backspace behavior.

## Decisions

Register four window shortcuts, gated while an editable field or type session owns input and respecting tool shortcut overrides. Resolve the current foreground/background at activation, then call the existing solid Normal 100% fill with Shift passed as preserve transparency. Reusing the bridge avoids duplicating selection, depth, mask and history handling. Do not treat modified Backspace as the unmodified Delete command. Refresh after an accepted edit.

## Risks / Trade-offs

Shortcut interception can precede tool handling → exercise real key events in canvas, text, tool and workspace contexts. Mask and Quick Mask have different targets → test each through the shortcut, including undo.
