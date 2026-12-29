## Context

[Adobe's pointer guide](https://helpx.adobe.com/uk/photoshop/desktop/get-started/settings-and-preferences/change-tool-pointers.html) confirms Alt + right drag and the two axes. [Adobe's Photoshop reference](https://helpx.adobe.com/content/dam/help/en/pdf/photoshop_reference.pdf) lists this shortcut under painting tools. The local contract is docs/03-tools/brush-and-pencil.md, UI surface and Parameters & ranges.

## Decisions

Bind a transparent child overlay alongside the HUD color picker. Filter the exact chord before stroke dispatch and suppress mouse context menus through release. Use Qt logical pixels for motion. Keep the footprint and three-row tooltip at the press while hiding the system cursor. Resume normal cursor routing at the actual pointer position without warping. Right adds one diameter pixel and down adds one hardness point per pixel. Sensitivity and the view-transformed radial preview are approximations, with a diameter guide for fixed tips. Share tip eligibility with the preset picker. Publish through PaintOptions setters only on release.

## Risks and scope

Escape, focus loss and tool changes discard the draft and consume its trailing release. Releasing Alt alone keeps the gesture active. Restrict to Brush and Pencil. Opacity is read-only. Other tool families and Liquify are outside #1719.
