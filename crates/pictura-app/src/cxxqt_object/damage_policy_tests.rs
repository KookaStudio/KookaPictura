//! The described-damage policy: bounded edits use a region, unbounded ones a
//! full recomposite.

use crate::cxxqt_object::document_session::{DocumentSession, StrokeSession};
use crate::cxxqt_object::edit::{insertion_edit, presentation_of, structural_paths, Edit};
use crate::cxxqt_object::impl_layers::{changed_property_region, move_edit};
use crate::cxxqt_object::metrics::{set_for_this_thread, with};
use crate::cxxqt_object::presentation::Rebuild;
use crate::cxxqt_object::tests::{assert_display_current, pixel_layer, present_all};
use crate::cxxqt_object::PictureViewRust;
use crate::layer_target::LayerTarget;
use pictura_core::{
    BitDepth, ColorMode, Document, Knockout, Layer, LayerBlock, LayerMask, LayerStack, PsdRect,
    TypeSpec,
};
use pictura_paint::{Stroke, StrokeConfig, StrokeSample};

fn view(layers: Vec<Layer>) -> PictureViewRust {
    let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(layers);
    let view = PictureViewRust {
        session: crate::cxxqt_object::document_session::DocumentSession::with_document(doc),
        gpu_compute: false,
        ..Default::default()
    };
    present_all(&view);
    view
}

fn full_composites() -> u32 {
    with(|metrics| {
        metrics
            .phases()
            .iter()
            .find(|(label, _)| label == "recomposite_full_composite")
            .map_or(0, |(_, phase)| phase.count)
    })
}

#[test]
fn dimension_change_recomposites_fully() {
    set_for_this_thread(true);
    // The policy maps an unbounded edit to a full rebuild and a bounded edit to
    // a blit; a canvas-size change is the former.
    assert_eq!(
        presentation_of(&Edit::Full, None, true).rebuild,
        Rebuild::Sync
    );
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 8,
        right: 8,
    };
    let bounded = presentation_of(&Edit::regions(vec![rect], false), Some(rect), true);
    assert_eq!(bounded.regions, vec![rect]);
    assert!(!bounded.notify);
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    let before = full_composites();
    view.apply_edit("Canvas Size", Edit::Full);
    assert_eq!(full_composites(), before + 1);
}

#[test]
fn unbounded_adjustment_recomposites_fully() {
    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "adjustment".into(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        },
        adjustment: Some(pictura_render::encode_brightness_contrast(0, 0)),
        ..Default::default()
    });
    let mut group = pixel_layer("group", 8, 8, (9, 9, 9));
    group.set_group_children(pictura_core::LayerStack::default());
    let d = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    let mut d = d;
    d.layers = LayerStack::from_layers(vec![adjustment, group]);
    assert_eq!(
        changed_property_region(&d, &["0"], &[None]),
        None,
        "an unmasked adjustment is unbounded"
    );
    assert_eq!(
        changed_property_region(&d, &["1"], &[None]),
        None,
        "a group is unbounded"
    );
    assert_eq!(
        changed_property_region(&d, &["0", "1"], &[None, None]),
        None,
        "a mixed stack with an unbounded member is fully recomposited"
    );
}

#[test]
fn unbounded_effect_recomposites_fully() {
    let mut knockout = pixel_layer("knockout", 10, 10, (200, 10, 10));
    knockout.rect = PsdRect {
        top: 20,
        left: 20,
        bottom: 30,
        right: 30,
    };
    knockout.knockout = Knockout::Shallow;
    pictura_codec::edit_layer(knockout.as_mut(), |parts| {
        parts.extra_blocks.push(LayerBlock {
            key: *b"lfx2",
            data: Vec::new().into(),
        })
    });
    let mut d = Document::new(64, 64, ColorMode::Rgb, BitDepth::Eight);
    d.layers = LayerStack::from_layers(vec![pixel_layer("base", 64, 64, (0, 0, 0)), knockout]);
    // A knockout base is global, so the layer-local reach cannot prove a bound.
    assert_eq!(changed_property_region(&d, &["1"], &[None]), None);

    let bounded = pixel_layer("bounded", 8, 8, (0, 0, 255));
    let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![bounded]);
    let rect = PsdRect {
        top: 2,
        left: 2,
        bottom: 6,
        right: 6,
    };
    doc.layers[0].rect = rect;
    assert_eq!(
        changed_property_region(&doc, &["0"], &[None]),
        Some(Some(rect))
    );
}

fn tiny() -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: 2,
        right: 2,
    }
}

fn placed(name: &str, x: i32, y: i32, rgb: (u8, u8, u8)) -> Layer {
    let mut layer = pixel_layer(name, 6, 5, rgb);
    layer.rect = PsdRect {
        top: y,
        left: x,
        bottom: y + 5,
        right: x + 6,
    };
    layer
}

fn bounded_view() -> PictureViewRust {
    let mut doc = Document::new(200, 120, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        pixel_layer("base", 8, 8, (0, 0, 0)),
        placed("a", 1, 1, (20, 0, 0)),
        placed("b", 2, 2, (0, 20, 0)),
    ]);
    let view = PictureViewRust {
        session: crate::cxxqt_object::document_session::DocumentSession::with_document(doc),
        gpu_compute: false,
        ..Default::default()
    };
    present_all(&view);
    view
}

fn assert_bounded(label: &str, apply: fn(&mut PictureViewRust) -> Edit) {
    set_for_this_thread(true);
    let mut view = bounded_view();
    let edit = apply(&mut view);
    let before = full_composites();
    let applied = view.apply_edit(label, edit);
    assert_eq!(full_composites(), before, "{label} used a full composite");
    assert!(!applied.regions.is_empty(), "{label} did not use a region");
    assert_display_current(&view);
}

fn delete_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let damage = pictura_render::damage::influence(doc, "1");
    assert_eq!(pictura_render::delete_paths(doc, &["1"]), 1);
    Edit::Structural {
        damage: damage.map(|rect| vec![rect]),
    }
}

fn reorder_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let before = pictura_render::damage::influence(doc, "1");
    assert!(pictura_render::move_path(doc, "1", 1));
    let after = pictura_render::damage::influence(doc, "2");
    Edit::Structural {
        damage: pictura_render::damage::union(before, after).map(|rect| vec![rect]),
    }
}

fn duplicate_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let before = pictura_render::damage::influence(doc, "1");
    let created = pictura_render::duplicate_layer(doc, 1);
    assert!(created >= 0);
    let after = pictura_render::damage::influence(doc, &created.to_string());
    Edit::Structural {
        damage: pictura_render::damage::union(before, after).map(|rect| vec![rect]),
    }
}

fn group_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let before = pictura_render::damage::influence_paths(doc, &["1", "2"]);
    let group = pictura_render::group_paths(doc, &["1", "2"]).expect("group");
    let after = pictura_render::damage::influence(doc, &group);
    structural_paths(before, after.map(|rect| vec![rect]))
}

fn merge_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let before = pictura_render::damage::influence_paths(doc, &["1", "2"]);
    let outcome = pictura_render::merge_scope(doc, pictura_render::MergeScope::Down("2"))
        .expect("merge down");
    let after = pictura_render::damage::influence(doc, &outcome.path);
    structural_paths(before, after.map(|rect| vec![rect]))
}

fn type_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let spec = TypeSpec::new("Type", "Liberation Sans", 32.0);
    let path = pictura_render::add_type_layer(doc, "", &spec);
    assert!(!path.is_empty());
    let before = pictura_render::damage::influence(doc, &path);
    assert!(pictura_render::render_text_layer(doc, &path));
    let after = pictura_render::damage::influence(doc, &path);
    Edit::Structural {
        damage: pictura_render::damage::union(before, after).map(|rect| vec![rect]),
    }
}

fn batch_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let edit = Edit::changing_layers(doc, vec!["1".into(), "2".into()], true);
    assert!(pictura_render::set_opacity_paths(doc, &["1", "2"], 128) > 0);
    edit
}

fn insert_edit(view: &mut PictureViewRust) -> Edit {
    let doc = view.session.doc.as_mut().expect("document");
    let rgba = [255u8; 4 * 4 * 4];
    let created = pictura_render::add_raster_layer_from_rgba(doc, "inserted", 4, 4, &rgba);
    assert!(!created.is_empty());
    let damage = pictura_render::damage::influence(doc, &created);
    Edit::Structural {
        damage: damage.map(|rect| vec![rect]),
    }
}

#[test]
fn bounded_delete_refreshes_only_its_region() {
    assert_bounded("Delete", delete_edit);
}

#[test]
fn bounded_reorder_refreshes_only_its_region() {
    assert_bounded("Reorder", reorder_edit);
}

#[test]
fn bounded_duplicate_refreshes_only_its_region() {
    assert_bounded("Duplicate", duplicate_edit);
}

#[test]
fn bounded_group_and_ungroup_refresh_only_their_region() {
    assert_bounded("Group", group_edit);
    // Ungrouping the created group changes only its children's union.
    set_for_this_thread(true);
    let mut view = bounded_view();
    let edit = {
        let doc = view.session.doc.as_mut().expect("document");
        let group = pictura_render::group_paths(doc, &["1", "2"]).expect("group");
        let group_rect = pictura_render::damage::influence(doc, &group);
        let ungrouped = pictura_render::ungroup_paths(doc, &[&group]);
        assert_eq!(ungrouped, 1);
        let after = pictura_render::damage::influence_paths(doc, &["1", "2"]);
        structural_paths(group_rect.map(|rect| vec![rect]), after)
    };
    let before = full_composites();
    let applied = view.apply_edit("Ungroup", edit);
    assert_eq!(full_composites(), before);
    assert!(!applied.regions.is_empty());
    assert_display_current(&view);
}

#[test]
fn bounded_merge_refreshes_only_its_region() {
    assert_bounded("Merge Down", merge_edit);
}

#[test]
fn bounded_type_rasterize_refreshes_only_its_region() {
    assert_bounded("Rasterize Type", type_edit);
}

#[test]
fn bounded_batch_refreshes_only_its_region() {
    assert_bounded("Opacity", batch_edit);
}

#[test]
fn bounded_non_neutral_insertion_refreshes_only_its_region() {
    assert_bounded("Insert", insert_edit);
}

#[test]
fn unbounded_structural_rebuilds() {
    set_for_this_thread(true);
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    let before = full_composites();
    view.apply_edit("Delete", Edit::Structural { damage: None });
    assert_eq!(full_composites(), before + 1);
}

#[test]
fn large_bounded_structural_edit_rebuilds_fully() {
    set_for_this_thread(true);
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    let canvas = PsdRect {
        top: 0,
        left: 0,
        bottom: 8,
        right: 8,
    };
    let before = full_composites();
    view.apply_edit(
        "Delete",
        Edit::Structural {
            damage: Some(vec![canvas]),
        },
    );
    assert_eq!(full_composites(), before + 1);
}

#[test]
fn structural_edit_during_live_session_rebuilds() {
    set_for_this_thread(true);
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    view.session.force_test_session();
    let before = full_composites();
    view.apply_edit(
        "Delete",
        Edit::Structural {
            damage: Some(vec![tiny()]),
        },
    );
    assert_eq!(full_composites(), before + 1);
}

#[test]
fn structural_edit_with_pending_preview_rebuilds() {
    set_for_this_thread(true);
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    view.session.pending_previews.opacity_changed = true;
    let before = full_composites();
    view.apply_edit(
        "Delete",
        Edit::Structural {
            damage: Some(vec![tiny()]),
        },
    );
    assert_eq!(full_composites(), before + 1);
}

#[test]
fn inserted_edit_with_pending_preview_rebuilds() {
    set_for_this_thread(true);
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    view.session.pending_previews.opacity_changed = true;
    let before = full_composites();
    let applied = view.apply_edit("New Layer", Edit::Inserted);
    assert_eq!(
        applied.declaration,
        Some(Edit::Structural { damage: None }),
        "a pending preview must upgrade a content-neutral edit to a full rebuild"
    );
    assert_eq!(full_composites(), before + 1);
}

#[test]
fn structural_region_edit_with_solo_mask_rebuilds() {
    set_for_this_thread(true);
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    view.layers.set_solo(Some("0".into()));
    let before = full_composites();
    view.apply_edit(
        "Delete",
        Edit::Structural {
            damage: Some(vec![tiny()]),
        },
    );
    assert_eq!(full_composites(), before + 1);
}

#[test]
fn effect_reach_is_bounded() {
    let mut styled = pixel_layer("styled", 10, 10, (200, 10, 10));
    styled.rect = PsdRect {
        top: 20,
        left: 20,
        bottom: 30,
        right: 30,
    };
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.on", 1.0);
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.size", 6.0);
    let mut doc = Document::new(64, 64, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![styled]);
    let bounds = pictura_render::damage::influence(&doc, "0").expect("bounded");
    assert!(bounds.width() > 10 && bounds.width() < 64, "{bounds:?}");
}

#[test]
fn group_and_effect_visibility_are_bounded() {
    let mut child = pixel_layer("child", 4, 4, (20, 20, 20));
    pictura_render::set_layer_style_value(&mut child, "dropShadow.on", 1.0);
    pictura_render::set_layer_style_value(&mut child, "dropShadow.size", 6.0);
    let mut group = pixel_layer("group", 8, 8, (9, 9, 9));
    group.set_group_children(pictura_core::LayerStack::default());
    group.set_group_children(LayerStack::from_layers(vec![child]));
    let mut doc = Document::new(64, 64, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![group]);
    let bounds = pictura_render::damage::influence(&doc, "0").expect("bounded group");
    assert!(bounds.width() > 4, "the child effect reach is included");
}

#[test]
fn knockout_or_passthrough_effect_is_unbounded() {
    let mut knockout = pixel_layer("knockout", 8, 8, (20, 20, 20));
    knockout.knockout = Knockout::Shallow;
    let mut doc = Document::new(64, 64, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![pixel_layer("base", 8, 8, (0, 0, 0)), knockout]);
    assert_eq!(pictura_render::damage::influence(&doc, "1"), None);

    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "adjustment".into(),
        adjustment: Some(pictura_render::encode_brightness_contrast(10, 0)),
        ..Default::default()
    });
    let mut pass = pixel_layer("pass", 8, 8, (9, 9, 9));
    pass.set_group_children(pictura_core::LayerStack::default());
    pass.blend = pictura_core::BlendMode::PassThrough;
    pass.set_group_children(LayerStack::from_layers(vec![adjustment]));
    let mut doc = Document::new(64, 64, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![pass]);
    assert_eq!(pictura_render::damage::influence(&doc, "0"), None);
}

#[test]
fn neutral_insertion_still_yields_inserted() {
    let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    let created = pictura_render::add_layer(&mut doc, 0, "Layer");
    assert!(created >= 0);
    assert_eq!(
        insertion_edit(&doc, &created.to_string()),
        Edit::Inserted,
        "a content-neutral insertion must not recomposite"
    );
}

#[test]
fn neutral_move_still_yields_inserted() {
    set_for_this_thread(true);
    let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        pixel_layer("base", 8, 8, (0, 0, 0)),
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            clipping: true,
            ..pictura_core::LayerParts::from(pixel_layer("clip", 8, 8, (10, 20, 30)))
        }),
    ]);
    doc.composite
        .replace(pictura_render::composite_rgba(&doc))
        .expect("valid composite");
    let inserted = pictura_render::add_layer_in(&mut doc, "", "");
    assert!(!inserted.is_empty());
    let before_doc = doc.clone();
    let moved = pictura_render::move_path_to_result(&mut doc, &inserted, "1", 1)
        .expect("move into the run");
    assert!(doc.layers[1].clipping, "the empty layer joins the run");
    let edit = move_edit(Some(&before_doc), Some(&doc), &inserted, Some(&moved), None);
    assert_eq!(
        edit,
        Edit::Inserted,
        "a content-neutral move must not recomposite"
    );
    assert_eq!(doc.composite, pictura_render::composite_rgba(&doc));

    let mut view = PictureViewRust {
        session: DocumentSession::with_document(doc),
        gpu_compute: false,
        ..Default::default()
    };
    let before = full_composites();
    view.apply_edit("Move Layer", edit);
    assert_eq!(full_composites(), before, "the neutral move composited");
}

#[test]
fn bounded_panel_commit_notifies() {
    let rect = tiny();
    let presentation = presentation_of(&Edit::regions(vec![rect], true), Some(rect), true);
    assert_eq!(presentation.regions, vec![rect]);
    assert!(presentation.notify);
}

#[test]
fn bounded_edits_equal_full_recomposite() {
    assert_bounded("Delete", delete_edit);
    assert_bounded("Reorder", reorder_edit);
    assert_bounded("Duplicate", duplicate_edit);
    assert_bounded("Group", group_edit);
    assert_bounded("Merge Down", merge_edit);
    assert_bounded("Rasterize Type", type_edit);
    assert_bounded("Opacity", batch_edit);
    assert_bounded("Insert", insert_edit);
}

#[test]
fn shrinking_feather_equals_full_recomposite() {
    let mask = |feather: f64| LayerMask {
        rect: PsdRect {
            top: 14,
            left: 14,
            bottom: 18,
            right: 18,
        },
        default_color: 0,
        disabled: false,
        data: Some(vec![255u8; 16].into()),
        density: 255,
        feather_bits: feather.to_bits(),
        ..Default::default()
    };
    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "adjustment".into(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 32,
            right: 32,
        },
        adjustment: Some(pictura_render::encode_brightness_contrast(30, 0)),
        mask: Some(mask(8.0)),
        ..Default::default()
    });
    let mut doc = Document::new(32, 32, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![adjustment]);
    let before = pictura_render::damage::influence(&doc, "0");
    doc.layers[0].mask.as_mut().expect("mask").set_feather(2.0);
    let after = pictura_render::damage::influence(&doc, "0");
    let damage = pictura_render::damage::union(before, after).expect("bounded");
    let full = pictura_render::composite_rgba(&doc);
    let region = pictura_render::composite(pictura_render::CompositeRequest::region(
        &doc, damage, false,
    ))
    .0;
    let fw = full.width as usize;
    let fp = fw * full.height as usize;
    let rw = region.width as usize;
    let rp = rw * region.height as usize;
    for y in 0..damage.height() as usize {
        for x in 0..damage.width() as usize {
            let fi = (damage.top as usize + y) * fw + damage.left as usize + x;
            let ri = y * rw + x;
            for c in 0..4 {
                assert_eq!(
                    region.data.as_slice()[c * rp + ri],
                    full.data.as_slice()[c * fp + fi],
                    "pixel ({x}, {y}) channel {c}"
                );
            }
        }
    }
}

fn assert_pending_preview_forces_full_capture(mask_refine: bool) {
    let mut view = view(vec![pixel_layer("base", 8, 8, (0, 0, 0))]);
    view.session.record(&LayerTarget::default(), "Open");
    // A pixel outside the edit's region: only a full capture records it.
    if let Some(doc) = view.session.doc.as_mut() {
        doc.layers[0].channels_mut()[0].data.as_mut_slice()[45] = 200;
    }
    if mask_refine {
        view.session.pending_previews.mask_refine = Some("Mask Feather");
    } else {
        view.session.pending_previews.opacity_changed = true;
    }
    view.apply_edit("Opacity", Edit::regions(vec![tiny()], true));
    let live = view.session.doc.as_ref().expect("document").layers[0].channels()[0]
        .data
        .as_slice()
        .to_vec();
    let captured = view
        .session
        .history
        .current_snapshot()
        .expect("state")
        .doc
        .layers[0]
        .channels()[0]
        .data
        .as_slice()
        .to_vec();
    assert_eq!(
        captured, live,
        "the pending preview was not captured in full"
    );
}

#[test]
fn bounded_region_after_pending_preview_passes_no_hint() {
    assert_pending_preview_forces_full_capture(false);
}

#[test]
fn mask_refine_commit_after_preview_passes_no_hint() {
    assert_pending_preview_forces_full_capture(true);
}

fn view_sized(w: u32, h: u32, layers: Vec<Layer>) -> PictureViewRust {
    let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(layers);
    let view = PictureViewRust {
        session: crate::cxxqt_object::document_session::DocumentSession::with_document(doc),
        gpu_compute: false,
        ..Default::default()
    };
    present_all(&view);
    view
}

fn styled_layer_at(at: PsdRect, effects: &[(&str, f64)]) -> Layer {
    let mut layer = pixel_layer(
        "styled",
        at.width() as u32,
        at.height() as u32,
        (200, 10, 10),
    );
    layer.rect = at;
    for (key, value) in effects {
        pictura_render::set_layer_style_value(&mut layer, key, *value);
    }
    layer
}

fn write_layer_dab(doc: &mut Document, path: &str, dab: PsdRect) {
    let layer = pictura_render::resolve_path_mut(doc, path).expect("layer");
    let w = layer.rect.width() as usize;
    for y in dab.top..dab.bottom {
        for x in dab.left..dab.right {
            let li = (y - layer.rect.top) as usize * w + (x - layer.rect.left) as usize;
            for channel in layer.channels_mut().iter_mut() {
                if channel.id == -1 {
                    channel.data.as_mut_slice()[li] = 0;
                }
            }
        }
    }
}

fn commit_region_equals_full(mut view: PictureViewRust, dab: PsdRect, pad: i32) {
    write_layer_dab(view.session.doc.as_mut().expect("doc"), "1", dab);
    let grown = dab.grow(pad);
    view.apply_edit("Paint", Edit::regions(vec![grown], false));
    assert_display_current(&view);
}

#[test]
fn styled_layer_dab_commit_equals_full_recomposite() {
    let layer = styled_layer_at(
        PsdRect {
            top: 20,
            left: 20,
            bottom: 30,
            right: 30,
        },
        &[("dropShadow.on", 1.0), ("dropShadow.distance", 6.0)],
    );
    let view = view_sized(64, 64, vec![pixel_layer("base", 64, 64, (0, 0, 0)), layer]);
    let pad = pictura_render::paint_reach(
        pictura_render::resolve_path(view.session.doc.as_ref().expect("doc"), "1").expect("layer"),
    );
    commit_region_equals_full(
        view,
        PsdRect {
            top: 24,
            left: 24,
            bottom: 26,
            right: 26,
        },
        pad,
    );
}

#[test]
fn inner_effect_dab_commit_equals_full_recomposite() {
    let layer = styled_layer_at(
        PsdRect {
            top: 20,
            left: 20,
            bottom: 30,
            right: 30,
        },
        &[
            ("innerShadow.on", 1.0),
            ("innerShadow.distance", 6.0),
            ("innerShadow.size", 8.0),
        ],
    );
    let view = view_sized(64, 64, vec![pixel_layer("base", 64, 64, (0, 0, 0)), layer]);
    let pad = pictura_render::paint_reach(
        pictura_render::resolve_path(view.session.doc.as_ref().expect("doc"), "1").expect("layer"),
    );
    commit_region_equals_full(
        view,
        PsdRect {
            top: 24,
            left: 24,
            bottom: 26,
            right: 26,
        },
        pad,
    );
}

#[test]
fn feathered_mask_dab_commit_equals_full_recomposite() {
    let mut layer = styled_layer_at(
        PsdRect {
            top: 20,
            left: 20,
            bottom: 60,
            right: 60,
        },
        &[],
    );
    layer.mask = Some(LayerMask {
        rect: layer.rect,
        default_color: 0,
        disabled: false,
        data: Some(vec![255u8; 40 * 40].into()),
        density: 255,
        feather_bits: 8.0f64.to_bits(),
        ..Default::default()
    });
    let mut view = view_sized(
        100,
        100,
        vec![pixel_layer("base", 100, 100, (0, 0, 0)), layer],
    );
    let layer =
        pictura_render::resolve_path(view.session.doc.as_ref().expect("doc"), "1").expect("layer");
    let pad = pictura_render::paint_reach(layer)
        + layer
            .mask
            .as_ref()
            .map(pictura_render::mask_feather_reach)
            .unwrap_or(0);
    let dab = PsdRect {
        top: 30,
        left: 30,
        bottom: 40,
        right: 40,
    };
    {
        let doc = view.session.doc.as_mut().expect("doc");
        let layer = pictura_render::resolve_path_mut(doc, "1").expect("layer");
        let mask = layer.mask.as_mut().expect("mask");
        let w = mask.rect.width() as usize;
        let data = mask.data.as_mut().expect("data").as_mut_slice();
        for y in 10..20 {
            for x in 10..20 {
                data[y * w + x] = 0;
            }
        }
    }
    let grown = dab.grow(pad);
    view.apply_edit("Paint", Edit::regions(vec![grown], false));
    assert_display_current(&view);
}

#[test]
fn cancel_styled_stroke_restores_the_halo() {
    let layer = styled_layer_at(
        PsdRect {
            top: 20,
            left: 20,
            bottom: 30,
            right: 30,
        },
        &[("dropShadow.on", 1.0), ("dropShadow.distance", 6.0)],
    );
    let mut view = view_sized(64, 64, vec![pixel_layer("base", 64, 64, (0, 0, 0)), layer]);
    let pad = pictura_render::paint_reach(
        pictura_render::resolve_path(view.session.doc.as_ref().expect("doc"), "1").expect("layer"),
    );
    let mut stroke = Stroke::begin_at(
        view.session.doc.as_ref().expect("doc"),
        "1",
        StrokeConfig::default(),
    )
    .expect("stroke");
    assert!(stroke.sample(
        view.session.doc.as_mut().expect("doc"),
        StrokeSample {
            x: 25.0,
            y: 25.0,
            pressure: 1.0,
        },
    ));
    let dirty = stroke.dirty().expect("dirty");
    let grown = dirty.grow(pad);
    let _ = view.refresh_display_rect(grown);
    let session = StrokeSession {
        stroke: Some(stroke),
        paint_pad: pad,
        ..Default::default()
    };
    let restored = view.cancel_stroke_session(session).expect("restored");
    view.refresh_regions(&[restored]);
    assert_display_current(&view);
}

#[test]
fn dab_near_the_canvas_edge_clips_the_grown_rect() {
    let grown = PsdRect {
        top: 0,
        left: 0,
        bottom: 4,
        right: 4,
    }
    .grow(20);
    assert!(grown.top < 0 && grown.left < 0);
    let (x0, y0, w, h) = crate::cxxqt_object::geometry::clamp_region(grown, 8, 8).expect("clamped");
    assert_eq!((x0, y0, w, h), (0, 0, 8, 8));
}

#[test]
fn paint_present_covers_the_dab_union_plus_reach() {
    let mut layer = pixel_layer("styled", 10, 10, (200, 10, 10));
    layer.rect = PsdRect {
        top: 20,
        left: 20,
        bottom: 30,
        right: 30,
    };
    pictura_render::set_layer_style_value(&mut layer, "dropShadow.on", 1.0);
    pictura_render::set_layer_style_value(&mut layer, "dropShadow.distance", 6.0);
    let pad = pictura_render::paint_reach(&layer);
    assert!(pad >= 6, "the shadow distance is in the paint reach");
    let dab = PsdRect {
        top: 24,
        left: 24,
        bottom: 25,
        right: 25,
    };
    let present = dab.grow(pad);
    assert!(present.left <= dab.left - 6 && present.top <= dab.top - 6);
    assert!(present.right >= dab.right + 6 && present.bottom >= dab.bottom + 6);
    let session = StrokeSession {
        paint_pad: pad,
        ..Default::default()
    };
    assert_eq!(session.paint_pad, pad);
}

#[test]
fn mask_present_covers_the_feather_reach() {
    let mut layer = pixel_layer("masked", 10, 10, (200, 10, 10));
    layer.rect = PsdRect {
        top: 20,
        left: 20,
        bottom: 30,
        right: 30,
    };
    let mask = LayerMask {
        rect: layer.rect,
        default_color: 0,
        disabled: false,
        data: Some(vec![255u8; 100].into()),
        density: 255,
        feather_bits: 8.0f64.to_bits(),
        ..Default::default()
    };
    let feather = pictura_render::mask_feather_reach(&mask);
    assert!(feather > 0);
    layer.mask = Some(mask);
    let pad = pictura_render::paint_reach(&layer) + feather;
    let dab = PsdRect {
        top: 24,
        left: 24,
        bottom: 25,
        right: 25,
    };
    let present = dab.grow(pad);
    assert!(present.left <= dab.left - feather);
    assert!(present.top <= dab.top - feather);
}

#[test]
fn type_colour_preview_is_regional() {
    set_for_this_thread(true);
    let mut view = bounded_view();
    let mut spec = TypeSpec {
        origin: (30.0, 60.0),
        ..TypeSpec::new("Type", "Liberation Sans", 18.0)
    };
    let path = pictura_render::add_type_layer(view.session.doc.as_mut().unwrap(), "2", &spec);
    assert!(!path.is_empty());
    view.reset_pyramid();
    present_all(&view);
    let before = full_composites();
    let edit = view.type_change(&path);
    spec.character.fill_color = [1.0, 0.8, 0.2, 0.1];
    assert!(pictura_render::replace_type_layer(
        view.session.doc.as_mut().unwrap(),
        &path,
        &spec
    ));
    let frame = view.preview_edit(&edit);
    assert!(!frame.regions.is_empty());
    assert_eq!(before, full_composites());
    assert_display_current(&view);
}

#[test]
fn style_toggle_is_regional() {
    set_for_this_thread(true);
    let mut view = view_sized(
        512,
        512,
        vec![
            pixel_layer("base", 512, 512, (240, 240, 240)),
            placed("object", 250, 250, (10, 30, 200)),
        ],
    );
    let before = full_composites();
    for enabled in [1.0, 0.0] {
        let doc = view.session.doc.as_mut().unwrap();
        let edit = Edit::changing_layers(doc, vec!["1".into()], false);
        assert!(pictura_render::set_document_layer_style_value(
            doc,
            "1",
            "dropShadow.on",
            enabled
        ));
        if enabled > 0.0 {
            pictura_render::set_document_layer_style_value(doc, "1", "dropShadow.distance", 8.0);
        }
        let frame = view.preview_edit(&edit);
        let rect = frame.regions.first().expect("effect region");
        assert!(rect.width() > 6 && rect.width() < 512, "{rect:?}");
        assert_eq!(before, full_composites());
        assert_display_current(&view);
    }
}

#[test]
fn named_layers_include_old_positions() {
    assert_bounded("Move layers", |view| {
        let doc = view.session.doc.as_mut().unwrap();
        let edit = Edit::changing_layers(doc, vec!["1".into(), "2".into()], true);
        for i in [1usize, 2] {
            let layer = doc.layers[i].as_mut();
            layer.rect.left += 80 * i as i32;
            layer.rect.right += 80 * i as i32;
        }
        let normalized = view.resolve_layers(edit.clone());
        assert_eq!(normalized.history_hint(), None);
        let Edit::Regions { rects, .. } = normalized else {
            panic!("expected bounded damage");
        };
        assert_eq!(rects.len(), 3);
        let rect = rects.into_iter().reduce(PsdRect::union).unwrap();
        assert_eq!(
            (rect.left, rect.top, rect.right, rect.bottom),
            (1, 1, 168, 7)
        );
        edit
    });
}

#[test]
fn unknown_layer_forces_full_refresh() {
    set_for_this_thread(true);
    let mut view = bounded_view();
    let before = full_composites();
    view.apply_edit("Missing", Edit::layers(vec!["1".into(), "99".into()], true));
    assert_eq!(before + 1, full_composites());
}

#[test]
fn hidden_layers_erase_their_effects() {
    set_for_this_thread(true);
    let mut view = view_sized(
        512,
        512,
        vec![
            pixel_layer("base", 512, 512, (240, 240, 240)),
            styled_layer_at(
                PsdRect {
                    left: 80,
                    top: 80,
                    right: 128,
                    bottom: 128,
                },
                &[("dropShadow.on", 1.0), ("dropShadow.distance", 10.0)],
            ),
            placed("object", 380, 380, (10, 30, 200)),
        ],
    );
    let before = full_composites();
    for visible in [false, true] {
        let doc = view.session.doc.as_mut().unwrap();
        let (count, touched) = super::geometry::set_visible_paths(doc, &["1", "2"], visible);
        assert_eq!(count, 2);
        let frame = view.apply_edit("Visibility", Edit::layers(touched, false));
        assert!(!frame.regions.is_empty());
        assert_eq!(before, full_composites());
        assert_display_current(&view);
    }
}

#[test]
fn adjustment_mask_shrink_erases_old_reach() {
    set_for_this_thread(true);
    let mask = |size: i32| LayerMask {
        rect: PsdRect {
            top: 16,
            left: 16,
            right: 16 + size,
            bottom: 16 + size,
        },
        default_color: 0,
        disabled: false,
        density: 255,
        data: Some(vec![255u8; (size * size) as usize].into()),
        ..Default::default()
    };
    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "adjustment".into(),
        rect: PsdRect {
            top: 0,
            left: 0,
            right: 512,
            bottom: 512,
        },
        adjustment: Some(pictura_render::encode_brightness_contrast(30, 0)),
        mask: Some(mask(360)),
        ..Default::default()
    });
    let mut view = view_sized(
        512,
        512,
        vec![pixel_layer("base", 512, 512, (110, 120, 130)), adjustment],
    );
    let before = full_composites();
    let doc = view.session.doc.as_mut().unwrap();
    let edit = Edit::mask_change(doc, "1");
    doc.layers[1].mask = Some(mask(8));
    let frame = view.apply_edit("Mask", edit);
    assert_eq!(frame.regions.first(), Some(&mask(360).rect));
    assert_eq!(before, full_composites());
    assert_display_current(&view);
}

#[test]
fn clipped_pixels_survive_redo() {
    let mut clipped = pixel_layer("clipped", 768, 8, (10, 0, 0));
    clipped.clipping = true;
    let mut view = view_sized(512, 8, vec![pixel_layer("base", 8, 8, (0, 0, 0)), clipped]);
    view.session.record(&LayerTarget::default(), "Open");
    let doc = view.session.doc.as_mut().unwrap();
    let data = doc.layers[1].channels_mut()[0].data.as_mut_slice();
    data[300] = 123;
    data[600] = 234;
    let edit = view.resolve_layers(Edit::layer("1", true));
    assert_eq!(edit.history_hint(), None);
    assert_eq!(
        Edit::region_or_full(Some(tiny()), false).history_hint(),
        None
    );
    view.apply_edit("Matting", edit);
    let before = view.session.history.undo().unwrap().doc;
    let after = view.session.history.redo().unwrap().doc;
    for (x, expected) in [(300, 123), (600, 234)] {
        assert_eq!(before.layers[1].channels()[0].data[x], 10);
        assert_eq!(after.layers[1].channels()[0].data[x], expected);
    }
}

#[test]
fn solo_mask_change_refreshes_all_tiles() {
    let mut view = bounded_view();
    let edit = Edit::mask_change(view.session.doc.as_ref().unwrap(), "1");
    assert!(matches!(
        view.resolve_layers(edit.clone()),
        Edit::Regions { .. }
    ));
    view.layers.set_solo(Some("1".into()));
    assert_eq!(view.resolve_layers(edit), Edit::Full);
}

#[test]
fn fixed_stack_keeps_base_bounded() {
    let mut knockout = pixel_layer("knockout", 8, 8, (40, 0, 0));
    knockout.knockout = Knockout::Shallow;
    let base = placed("base", 20, 20, (20, 0, 0));
    let rect = base.rect;
    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "clipped adjustment".into(),
        clipping: true,
        adjustment: Some(pictura_render::encode_brightness_contrast(30, 0)),
        ..Default::default()
    });
    let mut view = view_sized(64, 64, vec![knockout, base, adjustment]);
    let doc = view.session.doc.as_mut().unwrap();
    let edit = Edit::changing_layers(doc, vec!["1".into()], false);
    doc.layers[1].opacity = 128;
    assert_eq!(view.preview_edit(&edit).regions, vec![rect]);
    assert_display_current(&view);
}

#[test]
fn distant_targets_keep_separate_regions() {
    let first = placed("first", 0, 0, (200, 0, 0));
    let last = placed("last", 194, 115, (0, 200, 0));
    let expected = vec![first.rect, last.rect];
    let view = view_sized(200, 120, vec![first, last]);
    let doc = view.session.doc.as_ref().unwrap();
    let paths = vec!["0".into(), "1".into()];
    for edit in [
        Edit::in_place(doc, &paths, true),
        Edit::changing_layers(doc, paths.clone(), true),
        Edit::type_layers(doc, paths),
    ] {
        let Edit::Regions { rects, .. } = view.resolve_layers(edit) else {
            panic!("expected bounded damage");
        };
        assert_eq!(rects, expected);
    }
}
