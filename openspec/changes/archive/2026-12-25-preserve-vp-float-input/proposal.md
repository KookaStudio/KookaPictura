# Proposal

## Why

Vanishing Point can lose releases and follow-up presses during a staged float edit (#945). A no-op can also strand the current preview.

## What Changes

Finish active gestures before detaching the editor. Keep subsequent pointer gestures distinct and preserve painting during pixel refreshes. Keep the current preview available when no dirty pixels replace it.

## Capabilities

### Modified Capabilities

- `imaging/filter-application` adds requirements for pointer continuity during Vanishing Point float edits.

## Impact

Qt canvas and dialog, preview scheduling, Qt tests and the profiling script's log search. Existing document formats and filter math are unchanged.
