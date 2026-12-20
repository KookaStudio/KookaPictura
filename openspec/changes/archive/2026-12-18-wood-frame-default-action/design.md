## Design

### Action steps and replay

`Wood Frame - 50 pixel` is compiled into `ActionLibrary::default_set()` after
`Frame Channel - 50 pixel` (third action). Its steps are app-native command
steps except the inserted Play step, all with dialog replay off. The Play step
references `Frame Channel - 50 pixel` in the same set, so the existing Player
nested-Play path runs that action (including its Stop with Continue) first.

New or extended app-native commands:

- `panel.color.foreground` sets the foreground colour from CMYK or RGB params.
- `layer.style.set` applies global light and layer-style fields (Bevel & Emboss
  and Inner Shadow in the default action) and commits one style history state.
- `panel.channels.delete` deletes a named alpha channel.
- `layer.select.forward` selects the next layer toward the front of the stack,
  wrapping from the top layer to the bottom layer.
- `image.crop` replay with no recorded bounds crops to the active selection
  bounds.
- `select.set` accepts `none` to clear the selection.
- `filter.noise.add.noise` and `filter.blur.motion.blur` replay through the
  existing filter executor using their recorded `kind` and `params` values;
  the default action also records named display fields.

### Tree labels

`actions_tree_params` gains labels for the Play step name, Make layer's
`Using: layer` and `Name: “Frame”`, CMYK foreground colour fields, foreground
fill, Add Noise/Motion Blur parameters, layer-style rows, and
`To: none`. Channel delete steps show their name in the step row and hide the
internal channel parameter.

### Palette upgrade

The compiled-in default-actions revision advances to 5. Revision 5 inserts a
missing `Wood Frame - 50 pixel` in default order (after Frame Channel and before
Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 5 is recorded.
