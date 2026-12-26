## Context

The frame activates the pressed canvas before its tool receives the event. Match Color rejects a commit if its target is no longer active.

## Decisions

Check the canvas provided by the frame before forwarding sampler events, including input to its child widgets. Leave wheel and middle-button navigation and the refinement brush unchanged.

## Risks

Other dialog samplers share this filter. Retain normal target hover and click coverage alongside the tiled regression.
