# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `para_drag_box` | Drag a 120 × 80 box with Horizontal Type, type a sentence wider than the box, commit, and reopen the layer. | The session shows the box, the preview wraps within it, the commit adds one paragraph layer with that box, and the reopened session shows it. | `tst_paragraph_type::dragMakesParagraphType` |
| `para_drag_box_before_font` | Make the session's font look unloaded, press, drag a box (including a Ctrl press), then release. Also send a key before releasing. | The dashed box matches the drag rectangle with no font load; the load happens on release and the text preview appears. The first key after a lost release notifies the shell. | `tst_paragraph_type::dragBoxBeforeFontLoad` |
| `para_wrap_engine` | Lay out horizontal text in a narrow box and a word wider than the box, and vertical text in a short box. | Lines break after spaces, stay within the box, the long word breaks between characters, and vertical text breaks into columns. | `pictura-render::paragraph_wraps_words_and_long_words` |

## Verification record

- `bash scripts/with-build-lock.sh -- cmake --build build --parallel --target tst_driver_type`: passed.
- `tst_paragraph_type`: 12 passed, the new case included. `tst_type_tools`: 29,
  `tst_type_placeholder`: 10, `tst_type_session_panels`: 18, `tst_type_on_path`:
  9, `tst_character_paragraph_panels`: 37, `tst_type_panels`: 5,
  `tst_type_color_preview`: 9, `tst_type_edit_damage`: 17,
  `tst_paragraph_styles_panel`: 20, `tst_character_styles_panel`: 14,
  `tst_type_preferences`: 9, `tst_warp_text`: 19, `tst_dynamic_text`: 14,
  `tst_type_path_edit`: 12, `tst_type_menu`: 35, `tst_find_replace`: 15,
  `tst_text_gamma_fonts`: 13, `tst_fonts`: 11 — all passed.
- `openspec validate --all --strict`: passed. `python3 scripts/check-test-plan.py`: passed.
- `bash scripts/check-file-size.sh`: passed (the preview ink-box and caret-distance
  helpers moved to `type_ink.h`, so `tool_type.cpp` stays under the cap).
  `bash scripts/guard.sh`: passed.
- Review follow-up: `dragBoxBeforeFontLoad` now also presses Ctrl during the
  drag and sends a key before a release, covering the Ctrl font load and the
  lost-release notification; the forced family is restored through a scope
  guard, so a failure cannot leak into the later cases.
