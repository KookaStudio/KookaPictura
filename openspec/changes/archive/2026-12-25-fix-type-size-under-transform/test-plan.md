# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `tcs_scale` | Take the glyph scale of uneven, rotated, slanted, mirrored and singular matrices | The height factor; 1 for a singular matrix | `pictura-render::glyph_scale_is_the_height_across_the_baseline` |
| `tcs_bar` | Commit 36 px type, Free Transform it unevenly, set 144 in the bar, undo twice | The bar shows the scaled size, 144 is the canvas size, each undo updates the bar | `tst_type_size_scale::barFollowsFreeTransform` |
| `tcs_untouched` | Leave the size and baseline shift fields, edit the tracking, retype the text | No state from leaving the fields; stored size exactly 36 | `tst_type_size_scale::untouchedFieldsKeepTheSize` |
| `tcs_panel` | Commit size 90, leading 120 and baseline shift 12 in the Character panel | Stored divided by the scale; the fields read as entered | `tst_type_size_scale::panelShowsScaledValues` |
| `tcs_past_limit` | Select a 1500 px layer, enter 2000, start new type | 1500 shows; the entry is refused; new type is 1296 | `tst_type_size_scale::barShowsSizesPastTheInputLimit` |
| `tcs_session` | Ctrl-drag a corner while typing, set a leading, set 50 in the bar, commit | The bar follows the gesture; the text measures 50 px | `tst_type_size_scale::sessionScaleUpdatesTheBar` |
| `tcs_tall` | Re-set boxed type at 144 px in a 60 px box, enlarge the box, then blank it | No ink but text, size and box kept; text returns; blank refused | `pictura-render::text_too_tall_for_its_box_still_commits_and_comes_back` |
| `tcs_tall_no_ink` | Commit warped text too tall for its box, and a blank line above a tall one; shrink both | Text and warp kept with no ink; the smaller size shows | `pictura-render::boxed_text_with_no_visible_ink_still_commits` |
| `tcs_tall_edit` | Reopen a 24 px paragraph, retype, set 144, commit, click it, set 24 | One state with the new text and size; it reopens and shows again | `tst_type_size_scale::tallTextCommitsIntoItsBox` |
| `tcs_tall_new` | Type 144 px text into a short new box and commit | One state adds the layer | `tst_type_size_scale::tallNewTextCommits` |
| `tcs_no_ghost` | Commit 24 px point type and boxed type, reopen by click or double-click, set 96, cancel | No committed ink while open; it returns on cancel | `tst_type_size_scale::resizingHidesTheCommittedText` |
| `tcs_full_preview` | Hide a layer through a preview whose damage is the whole canvas | One full rebuild; the display matches the document | `pictura-app::a_canvas_sized_preview_rebuilds_the_display` |
| CS6 readout | In Photoshop CS6, scale 36 px type with 40 px leading to W 150%, H 400% and read the Character panel | Size and leading match Kooka Pictura's | manual: needs a Photoshop CS6 installation |
