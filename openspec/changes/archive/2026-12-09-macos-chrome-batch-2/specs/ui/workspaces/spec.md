# Spec Delta: ui/workspaces

## ADDED Requirements

### Requirement: Workspace switcher shows the full name

The Options-bar workspace switcher SHALL re-fit whenever the active workspace
changes, and SHALL be at least as wide as the workspace name plus its chevron
padding, limited only by the Options bar's width, so the name is not elided.

#### Scenario: A longer name widens the switcher [workspace_switcher_full_name]

- **WHEN** the active workspace changes to a longer name
- **THEN** the switcher widens at once and fits the name and its chevron
