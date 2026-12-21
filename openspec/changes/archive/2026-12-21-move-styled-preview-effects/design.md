# Design

`move_content_rect` sizes a single non-shape layer's moving image. For a styled
pixel layer it now grows the content rect by `pictura_render::layer_effects_pad`
(the layer's decoded effect reach) and clips that to the canvas. The moving
image therefore includes the stroke or shadow outside the pixel content, and
its preview origin follows the grown rect.

`layer_effects_pad` exposes the existing engine effect padding without changing
the compositor.
