# Design

## Context

The [CS6 panel capture on page 156 of Understanding Adobe Photoshop CS6](https://ptgmedia.pearsoncmg.com/images/9780321834621/samplepages/0321834623.pdf#page=25)
shows a sun, a downward triangle, scales and a horizontal tonal ramp. The
current Sol glyphs for Brightness/Contrast, Vibrance and Color Balance already
use these motifs. The capture has no separate Gradient fill button.

## Goals / Non-Goals

Make Gradient Map recognizable next to Gradient fill. Keep the existing
controls, source attributions and interactions. The capture informs the
choice of symbols only. All geometry is project artwork.

## Decisions

Retain the square Sol Gradient glyph shared with the Gradients panel. Draw
a wide Gradient Map frame on the project’s 24-unit canvas with an inset
outline and local currentColor opacity stops. The [Lucide design guide](https://lucide.dev/contribute/icons/design-principles)
supports simple geometry with edge padding and consistent stroke weight.
Use opposite ramp directions to further distinguish the pair. Keep the
original MIT attribution and synchronize the site and offline preview.

## Risks / Trade-offs

A few flat bands can look like Posterize. Sample the interior at both
densities to detect banding without tying the test to antialiased edges.
