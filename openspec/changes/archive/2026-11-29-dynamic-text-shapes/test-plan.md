# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dt_apply_circle` | Commit point type, make it current, choose Circle from the options-bar Dynamic Text menu, then undo | One "Dynamic Text" state; the layer is on-path type on a closed path reporting Circle; undo restores point type | `tst_dynamic_text::optionsMenuAppliesCircle` |
| `dt_on_path` | Check On Path for point type; commit type on a Work Path and choose On Path | Disabled for point type; enabled for path type, which becomes dynamic with unchanged path points | `tst_dynamic_text::onPathKeepsPath` |
| `dt_preset_paths` | Build Circle, Arch and Bow in a 200 px frame | Circle closed, 200 across, starting leftmost; Arch open, 200×100, rising from its ends; Bow open, 200 wide, about 33 tall | `pictura-render::dynamic_preset_paths` |
| `dt_switch_frame` | Turn point type into Circle, then cycle None, Circle, Arch, None, Bow, Circle | Every path is as wide as the first Circle | `pictura-render::dynamic_switching_keeps_the_frame` |
| `dt_fit` | Lay out a short word and a long sentence dynamically on one open path | Both advances are within 1% of the path length with no overflow; the sentence is smaller | `pictura-render::dynamic_fit_fills_path` |
| `dt_fit_typing` | Reopen a dynamic Arch layer, type more, commit | Still dynamic Arch; stored size is smaller | `tst_dynamic_text::typingRefitsSize` |
| `dt_size_locked` | Make a dynamic layer current, then point type | Character panel size is disabled, then enabled | `tst_dynamic_text::characterSizeDisabled` |
| `dt_position` | Lay out the same text Above, Center and Below a horizontal path | Center pens sit (ascent − descent)/2 lower; Below pens one ascent lower | `pictura-render::dynamic_position_offsets` |
| `dt_reverse` | Lay out text on a left-to-right path with and without Reverse | Reversed glyphs advance right to left, rotated by π | `pictura-render::dynamic_reverse_flips_direction` |
| `dt_properties` | Make a type layer current; set Shape Circle, Position Below Path, check Reverse Direction | Section visible; each edit adds one "Dynamic Text" state; the layer reports Circle, Below, reversed | `tst_dynamic_text::propertiesSectionEdits` |
| `dt_properties_hidden` | Make a pixel layer current | The Dynamic Text section is hidden | `tst_dynamic_text::propertiesSectionEdits` |
| `dt_transform` | Scale a dynamic Arch layer 2× horizontally, 1× vertically | Still dynamic Arch; path twice as wide; size is the fit for the new length, not the √2 scale | `pictura-render::dynamic_transform_refits` |
| `dt_transform_app` | Free Transform a dynamic Circle layer, stretching its right edge out by half its width | Still dynamic Circle; path and size grow | `tst_dynamic_text::transformRefits` |
| `dt_none` | Make a Bow layer, choose None | On-path type with the same path points and size; no Dynamic Text shape | `tst_dynamic_text::noneKeepsPath` |
| `dt_shape_click` | Draw an ellipse shape layer (no Work Path), keep it selected, click its edge with Horizontal Type, type, commit | The new layer is on-path type on a closed path; the shape layer is unchanged | `tst_dynamic_text::shapeLayerClickStartsPathType` |
| `dt_psd_roundtrip` | Add a dynamic Circle layer (Below, reversed), write the PSD, read it back | Same shape, position, direction, closed path and fitted size | `pictura-render::dynamic_survives_save_and_open` |
| `dt_psd_descriptor` | Author a Bow/Center/reversed spec and a plain on-path spec; decode both descriptors | Bow, Center, reversed; the plain one decodes as none with no `picturaDynamicText` | `pictura-codec::dynamic_text_descriptor_round_trips` |
| `dt_psd_closed` | Write on-path type on a closed four-anchor path and read it back | The path is closed with four anchors | `pictura-codec::closed_on_path_frame_reopens_closed` |
| Visual match to CC | Apply Circle, Arch and Bow to the same word in Pictura and in Photoshop 28 | The shapes and fitted sizes look like CC's family | manual: no CC oracle; the preset geometry and the fit are documented approximations |
| Photoshop CC interop | Save a dynamic Circle layer in Pictura and open it in Photoshop 28 | Photoshop shows plain type on a circular path at the fitted size; nothing is lost on its re-save that Pictura wrote in `Txt2` | manual: needs a licensed Photoshop 28; CC's own Dynamic Text keys are undocumented |
| Options-bar menu and Properties look | Open the Dynamic Text menu and the Properties section in light and dark themes | Labels read None / Circle / Arch / Bow / On Path and Above Path / Center / Below Path; icons legible | manual: the offscreen suites check state, not appearance |
