## Design

### Action steps and replay

`Custom RGB to Grayscale` is compiled into `ActionLibrary::default_set()`
after `Water Reflection (type)` (sixth action). Its three steps are
app-native command steps with dialog replay off: Make snapshot, Channel
Mixer, and Convert Mode.

New or extended app-native commands:

- `image.adjustments.channel.mixer` is added as an app-native command and
  replays by building a default Channel Mixer block, setting `monochrome`,
  `0.red`, `0.green`, and `0.blue` from the recorded `monochrome`, `red`,
  `green`, and `blue` parameters, and committing one Channel Mixer history
  state. It is excluded from generic auto-recording because its dialog does
  not report edited parameters yet.
- `image.mode.grayscale` already replays the recorded grayscale conversion;
  its tree row now labels the mode `To: grayscale mode`.

### Tree labels

`actions_tree_params` gains labels for Channel Mixer's `With Monochromatic`,
`Output Black: is a mixture of`, `Red: 24`, `Green: 68`, and `Blue: 8`, and
the grayscale mode label for Convert Mode.

### Palette upgrade and color

The compiled-in default-actions revision advances to 8. Revision 8 inserts a
missing `Custom RGB to Grayscale` in default order (after Water Reflection and
before Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 8 is recorded.
The action reuses the Gray palette color.
