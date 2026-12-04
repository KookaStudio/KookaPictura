# Design

Keep the HUD as a mouse-transparent child of the bound canvas. A tool-owned
controller admits the painting gesture and supplies the existing foreground,
Eyedropper and foreground-commit operations. The invoking button captures
the drag. Intercept its canvas mouse/context events, and the active gesture's
Space, Escape and Alt key events before the frame shortcuts. Cancel on focus
loss, mouse-grab loss, a document change, or a tool change. Consume the release
of a cancelled gesture before handing canvas input back. A fresh press or
rebinding clears a pending release guard, including when the window system
never delivered the cancelled release.

Use the current document's standard tool set, foreground colour and scoped
Eyedropper sampling. The hue strip maps vertical position to hue and the
wheel uses angle. Each layout has a two-dimensional saturation/value field.
Track the last changed axis so Space briefly holds it while the user changes
the other. Re-pressing Alt after releasing the invocation modifiers samples
the image under the pointer. Keeping the original Alt held leaves colour
selection active.

The layout is a Qt raster child, clamped within its canvas. No rendering
backend capability gate is needed for the HUD. The product decision for this
implementation resolves the Qt6/Wayland open question in the CS6 feature
notes. Verify native implicit mouse capture and context delivery on Wayland
and XCB as well as dispatch behaviour in Qt Test. Use the existing typed
preferences defaulting to Hue Strip.
