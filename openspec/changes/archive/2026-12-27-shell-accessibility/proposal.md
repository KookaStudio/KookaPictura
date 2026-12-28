# Proposal

## Why
Issue #507 covers UI-11. The painted canvas lacks a document role, colour encodes editor states and pale details disappear on light controls.

## What Changes
Expose names and state through Qt, add persistent Interface options for contrast, colour-independent cues and reduced motion, and ship a light edition of every desktop icon.

## Capabilities

### New Capabilities
- `ui/shell-accessibility` covers the Qt shell and its artwork.

## Impact
Application widgets, preferences, SVG staging and rendering, artwork tools and Qt Test. No document format changes.
