## Context

A pixel layer stores no rotation: a committed Free Transform resamples the
pixels. The panel drives a Free Transform session (`ToolController`) whose
reference point it pins to the top-left anchor so X/Y read the origin.

## Decisions

- **Rotation pivot.** Each angle change moves the reference point to the centre
  anchor, sets the angle, and moves it back to the top-left anchor. The set-pivot
  path keeps the quad in place, so only the rotation's centre changes.
- **Readout box.** Idle W/H/X/Y read `controls_box_extents`, the box a session
  on the layer starts from (content-trimmed for pixel layers, the full buffer for
  kinds the session does not trim). In session they read the quad's bounding
  box. A typed X/Y moves the session by its difference from the shown box, so
  the readout and the move agree for every layer kind and at any angle.
- **Angle memory.** Without a stable layer identity on the Qt side, a reading is
  stored against the history step its commit created: the step index, that
  step's label, the layer path, and the box. It holds while the step is at or
  before the current state, its label still matches, and the box is unchanged;
  the newest such step wins. Recording drops entries at or past the new step (a
  replaced branch), and a view's entries go when the view is destroyed. A
  reading is recorded only when the commit added a history step, so a cancelled
  progress window or refused memory gate records nothing.
- **Dial mapping.** The dial measures counter-clockwise with 90° up and shows
  where the layer's top points (Rotate View's mapping); a drag previews live and
  its release commits once through the dial's new `released` signal.

## Risks / Trade-offs

- A layer reorder that gives another layer the same path, at the same box,
  could inherit a reading. A layer identity on the bridge would remove this;
  it is out of scope here.
- Readings live for the session only; a reopened document reads 0.
