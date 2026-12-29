# ui/icon-flyout-drops Specification

## Purpose

Define drop targets, tab order, cancellation, and tear-off in an open icon-rail flyout.

## Requirements

### Requirement: Accept drops into the open icon flyout

An open icon flyout SHALL accept a tab or another group on its tab bar or body, indicate the insertion point and remain open with the incoming tab active.

#### Scenario: Insert a tab
- **WHEN** a docked tab lands on the flyout tab bar or body
- **THEN** it leaves its source and joins the flyout at the indicated position or at the end for a body drop

#### Scenario: Merge a group
- **WHEN** a docked group lands on the flyout tab bar or body
- **THEN** its panels move together in order and the empty source disappears

#### Scenario: Cancel a pending drop
- **WHEN** Escape cancels a drag over the open flyout
- **THEN** both groups retain their tabs and the marker disappears

#### Scenario: Tear off from the flyout
- **WHEN** a tab leaves the flyout and is released outside drop targets
- **THEN** it floats separately

#### Scenario: Move the last tab
- **WHEN** a docked column's only tab crosses the canvas and lands in the flyout
- **THEN** the empty dynamic column disappears and the same flyout remains attached to the active icon
- **AND** cancelling before release instead preserves the source column and the original flyout selection

#### Scenario: Cancel a tear-off of the last visible tab
- **WHEN** Escape cancels a drag of the only visible tab from a flyout over the canvas
- **THEN** the original group owns the tab again and is visible on rail expansion or immediately as an icon row in an expanded column
