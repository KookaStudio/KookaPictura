# Design

Keep the common mask stroke on the canvas-sized grayscale document. An exact brush stroke publishes the working coverage plane by sharing its tiles for display. Commit patches the affected area into the original retained mask, and cancellation restores the pre-stroke layer.

The renderer reuses the filter chain's cached result. CPU region compositing renders the unfiltered embedded input over the dirty intersection. GPU region compositing crops the filtered output to that intersection before mixing and uploading the raster. Whole-document GPU rendering keeps its content cache.
