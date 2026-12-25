# Design

## Context

Properties currently hides its header buttons on the adjustment page. The Layers panel can select a vector path alongside a pixel target. The boolean mask editing signal alone cannot identify the most recently clicked thumbnail.

## Goals / Non-Goals

Reuse the existing mask page and preserve adjustment edits. Leave ordinary pixel-layer navigation (#386), mask algorithms and document storage alone.

## Decisions

- Extend the existing [exclusive Qt button group](https://doc.qt.io/qt-6/qbuttongroup.html) with a vector button. Give each icon an accessible name, a tooltip and keyboard focus.
- Follow [Adobe's Vector Mask workflow](https://helpx.adobe.com/photoshop/desktop/create-masks/layer-masks/mask-layers-with-vector-masks.html) for direct access to Density and Feather. Filter the existing mask page to the requested section on adjustments.
- Route thumbnail selections through the panel host, including changes within the same layer. Use the existing layer and path targets for header actions. Track the explicit page choice separately because creation selects the mask for painting while opening adjustment controls in Properties.

## Risks / Trade-offs

A pending edit can outlive its controls. Finish the gesture and release adjustment tools when opening a mask. Re-evaluate the available targets on refresh so mask deletion cannot leave a hidden button selected.
