# Tasks

- [x] Engine: `MirrorAxis`, `Subpath::mirrored`, `VectorPath::mirror_subpath` with the join rules, plus unit tests.
- [x] Bridge: `path_set_mirror`; a mirrored subpath tracked from `begin_drawing` and cleared by `path_resume`; close, finish, freeform and magnetic apply it before committing; "Mirror Path" on an open finish.
- [x] Bridge: `ShapeSpec.mirror_axis` / `.mirror_at` / `.outline`; `outlines` mirrors or decodes the override; `live_shape` is `None` when mirrored.
- [x] C++: `path_mirror.{h,cpp}` axis helper; `PathOverlay.mirrorAxis` painted; `PenOptions` / `ShapeOptions` mirror fields with JSON keys.
- [x] C++: Pen handler: axis drag, anchor snap, mirrored preview, `path_set_mirror` on press.
- [x] C++: Shape handler: axis drag, mirrored preview, union override when the shape overlaps its reflection.
- [x] Options bars: the Mirror combo on the Pen and Shape bars.
- [x] Qt tests: `tst_path_mirror`.
- [x] ROADMAP.md Kooka-extension line; PARITY.md Pen note; parity-gap register if needed.
