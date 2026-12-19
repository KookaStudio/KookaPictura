## Design

### Tool strokes

`ToolStrokeStep` already carries a shared `StrokeConfig` plus an extra
`CommandParams` block. The paint-tool begin paths now populate that block with
the tool-specific options (`native_tool`, colors, sampling, transforms, pattern
preset, history seed, eraser mode, and so on). The recorder accepts native
replay kinds only for the supported tool families. Playback reconstructs the
same engine stroke from the recorded settings and samples, then commits one
history state through the common stroke session.

### Tool commands

One-shot and gesture tools that are not continuous strokes report a completed
app-native command step through `ToolServices::recordActionCommand`. The
command executors live beside the other tool commands and call the same Rust
bridge functions as the live handlers. Gradient and Paint Bucket carry their
brush/ramp options and coordinates; selection and Move carry their geometry and
mode; healing, Magic Eraser, Perspective Crop, and Red Eye carry their committed
parameters. Refused or cancelled gestures report nothing.
