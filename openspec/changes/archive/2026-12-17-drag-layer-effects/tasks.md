## 1. Test sources

- [x] 1.1 Add `pictura-render` unit tests for `move_layer_effects`: single move, copy, same-type replace, repeat instance, Effects bar move / copy, Blending Options untouched, refused targets.
- [x] 1.2 Add `tst_layers_effect_drag` cases for panel drags, Alt-copy, refusal, undo and canvas drops.

## 2. Implementation

- [x] 2.1 Add `move_layer_effects` in `layer_style_drag.rs` and export it from `pictura-render`.
- [x] 2.2 Add the `layer_effects_drop` bridge invokable with one history state per drop.
- [x] 2.3 Make `/@fx` and `/@fx/<key>` rows drag sources with the effect MIME type; validate and handle effect drops in the Layers panel tree.
- [x] 2.4 Add `FileDropRouter::routeEffectDrag` for same-document canvas drops using `auto_select_layer`.

## 3. Follow-up

- [x] 3.1 Compile and run the affected tests and repository gates.
- [x] 3.2 Update `PARITY.md` / `ROADMAP.md` rows, then archive this change.
