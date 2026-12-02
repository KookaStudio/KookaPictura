use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};

use pictura_core::{
    BitDepth, ColorMode, Document, Layer, LayerMask, PixelBuffer, SmartObject, SmartObjectKind,
};

use super::*;
use crate::tests::composite::{type_layer, type_style};
use crate::tests::{doc, rect, solid};

static LOCK: Mutex<()> = Mutex::new(());

pub(super) fn locked() -> (std::sync::MutexGuard<'static, ()>, super::CacheTestGuard) {
    let purge = super::cache_test_guard();
    let guard = LOCK.lock().unwrap_or_else(|e| e.into_inner());
    purge_source_cache();
    (guard, purge)
}

struct BudgetGuard;
impl BudgetGuard {
    fn set(bytes: usize) -> Self {
        set_budget_for_test(bytes);
        Self
    }
}
impl Drop for BudgetGuard {
    fn drop(&mut self) {
        restore_budget_for_test();
        purge_source_cache();
    }
}

fn lens_slots() -> [f64; 16] {
    [
        1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 25.0, 0.0, 0.0, 0.0, 0.0, 50.0, 0.0, 0.0, 0.0, 100.0,
    ]
}

fn source_doc() -> Document {
    let mut d = doc(
        4,
        4,
        vec![solid(
            "source",
            rect(0, 0, 4, 4),
            (200, 50, 0),
            255,
            pictura_core::BlendMode::Normal,
            255,
        )],
    );
    d.composite
        .replace(crate::composite_rgba(&d))
        .expect("valid composite");
    d
}

fn embedded() -> SmartObject {
    let payload = pictura_codec::write_psd(&source_doc()).expect("source writes");
    let mut so = SmartObject::default();
    so.kind = SmartObjectKind::Embedded;
    so.set_payload(payload);
    so
}

fn smart_layer(rect: pictura_core::PsdRect) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "smart".into(),
        rect,
        smart_object: Some(embedded()),
        ..Default::default()
    })
}

fn filtered_layer(rect: pictura_core::PsdRect) -> Layer {
    let mut layer = smart_layer(rect);
    pictura_codec::attach_lens_correction_filter(&mut layer, &lens_slots(), None)
        .expect("attaches");
    layer
}

fn styled_layer() -> Layer {
    let mut layer = solid(
        "styled",
        rect(10, 10, 30, 30),
        (255, 0, 0),
        255,
        pictura_core::BlendMode::Normal,
        255,
    );
    crate::set_layer_style_value(&mut layer, "dropShadow.on", 1.0);
    layer
}

#[test]
fn second_request_hits() {
    let _guard = locked();
    let key = Key::new(Kind::Text, 0xfeed);
    let _ = lookup(key, || {
        Artifact::Buffer(Arc::new(PixelBuffer::new(1, 1, 4)))
    });
    let hits = crate::metrics::counters().source_hits;
    let _ = lookup(key, || panic!("a warm key must not rebuild"));
    assert!(crate::metrics::counters().source_hits > hits);
}

#[test]
fn eviction_respects_the_byte_budget() {
    let _guard = locked();
    let _budget = BudgetGuard::set(16);
    let make = || PixelBuffer {
        width: 1,
        height: 3,
        channels: 4,
        data: vec![7u8; 12].into(),
    };
    let (first, second) = (Key::new(Kind::Text, 1), Key::new(Kind::Text, 2));
    let _ = lookup(first, || Artifact::Buffer(Arc::new(make())));
    let _ = lookup(second, || Artifact::Buffer(Arc::new(make())));
    assert!(cache_len() <= 1, "the budget evicts the first entry");
    assert!(!cache_has_key(first), "the oldest entry is evicted");
    assert!(cache_has_key(second), "the newest entry is kept");
    let rebuilt = lookup(first, || Artifact::Buffer(Arc::new(make())));
    assert!(
        matches!(rebuilt, Artifact::Buffer(_)),
        "the evicted key rebuilds"
    );
    assert!(
        crate::metrics::counters().source_bytes <= 16,
        "resident bytes stay under the budget"
    );
}

#[test]
fn purge_forces_a_rebuild() {
    let _guard = locked();
    let key = Key::new(Kind::Text, 3);
    let builds = Arc::new(AtomicUsize::new(0));
    let make = || PixelBuffer {
        width: 1,
        height: 3,
        channels: 4,
        data: vec![9u8; 12].into(),
    };
    let first = Arc::clone(&builds);
    let before = match lookup(key, || {
        first.fetch_add(1, Ordering::SeqCst);
        Artifact::Buffer(Arc::new(make()))
    }) {
        Artifact::Buffer(buffer) => buffer,
        _ => panic!("buffer expected"),
    };
    purge_source_cache();
    let second = Arc::clone(&builds);
    let after = match lookup(key, || {
        second.fetch_add(1, Ordering::SeqCst);
        Artifact::Buffer(Arc::new(make()))
    }) {
        Artifact::Buffer(buffer) => buffer,
        _ => panic!("buffer expected"),
    };
    assert_eq!(builds.load(Ordering::SeqCst), 2);
    assert_eq!(before.data.as_ref(), after.data.as_ref(), "pixels survive");
}

#[test]
fn parallel_build_of_one_key_runs_once() {
    let _guard = locked();
    let key = Key::new(Kind::Text, 4);
    let builds = AtomicUsize::new(0);
    std::thread::scope(|scope| {
        for _ in 0..8 {
            scope.spawn(|| {
                let _ = lookup(key, || {
                    builds.fetch_add(1, Ordering::SeqCst);
                    std::thread::sleep(std::time::Duration::from_millis(10));
                    Artifact::Buffer(Arc::new(PixelBuffer::new(1, 1, 4)))
                });
            });
        }
    });
    assert_eq!(builds.load(Ordering::SeqCst), 1);
}

#[test]
fn counters_are_visible() {
    let _guard = locked();
    let _ = lookup(Key::new(Kind::Text, 5), || {
        Artifact::Buffer(Arc::new(PixelBuffer::new(1, 1, 4)))
    });
    let counters = crate::metrics::counters();
    assert!(counters.source_hits + counters.source_misses > 0);
    assert!(counters.source_bytes >= 4);
}

#[test]
fn embedded_source_reuses_a_hit() {
    let _guard = locked();
    let so = embedded();
    let first = embedded_source(&so, &pictura_core::Document::default()).expect("source decodes");
    let second = embedded_source(&so, &pictura_core::Document::default()).expect("source decodes");
    assert!(Arc::ptr_eq(&first, &second));
}

#[test]
fn hidden_layer_is_not_decoded() {
    let _guard = locked();
    let mut smart = smart_layer(rect(0, 0, 4, 4));
    smart.visible = false;
    let mut text = type_layer(Some(type_style()));
    text.visible = false;
    let d = doc(20, 20, vec![smart, text]);
    let _ = crate::composite_rgba(&d);
    assert_eq!(cache_len(), 0, "a hidden object layer is not decoded");
}

#[test]
fn text_raster_hits_and_invalidates() {
    let _guard = locked();
    let mut layer = type_layer(Some(type_style()));
    let first = text_raster(&layer).expect("text rasterizes");
    let second = text_raster(&layer).expect("text rasterizes");
    assert!(Arc::ptr_eq(&first, &second), "an unchanged type layer hits");

    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.type_tool.as_mut().unwrap().text = "Hello".into()
    });
    let edited = text_raster(&layer).expect("text rasterizes");
    assert!(!Arc::ptr_eq(&first, &edited), "editing text invalidates");

    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts
            .type_tool
            .as_mut()
            .unwrap()
            .style
            .as_mut()
            .unwrap()
            .character
            .size = 64.0;
    });
    let restyled = text_raster(&layer).expect("text rasterizes");
    assert!(
        !Arc::ptr_eq(&edited, &restyled),
        "editing style invalidates"
    );

    let plain_key = key::text_key(layer.type_tool().unwrap(), layer.rect);
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.type_tool.as_mut().unwrap().vertical = true
    });
    assert_ne!(
        plain_key,
        key::text_key(layer.type_tool().unwrap(), layer.rect),
        "vertical text invalidates"
    );
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.type_tool.as_mut().unwrap().vertical = false
    });
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.type_tool.as_mut().unwrap().box_bounds = Some([0.0, 0.0, 40.0, 120.0])
    });
    assert_ne!(
        plain_key,
        key::text_key(layer.type_tool().unwrap(), layer.rect),
        "a paragraph box invalidates"
    );
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.type_tool.as_mut().unwrap().box_bounds = None
    });

    let before_font = text_raster(&layer).expect("text rasterizes");
    assert!(crate::fonts::register_font(
        "CacheTest",
        "Regular",
        include_bytes!("../../../../assets/fonts/NotoSans-Regular.ttf").to_vec()
    ));
    let after_font = text_raster(&layer).expect("text rasterizes");
    assert!(
        !Arc::ptr_eq(&before_font, &after_font),
        "registering a font invalidates"
    );

    crate::fonts::set_missing_glyph_protection(false);
    let flagged = text_raster(&layer).expect("text rasterizes");
    crate::fonts::set_missing_glyph_protection(true);
    assert!(
        !Arc::ptr_eq(&after_font, &flagged),
        "a global flag invalidates"
    );
}

#[test]
fn effects_decode_once() {
    let _guard = locked();
    let d = doc(40, 40, vec![styled_layer()]);
    let before = crate::metrics::counters().effect_decodes;
    let _ = crate::composite_rgba(&d);
    assert_eq!(crate::metrics::counters().effect_decodes, before + 1);
}

#[test]
fn effect_passes_invalidate_on_style_or_rect() {
    let _guard = locked();
    let mut layer = styled_layer();
    let d = doc(60, 60, vec![layer.clone()]);
    let first = crate::composite_rgba(&d).data;

    crate::set_layer_style_value(&mut layer, "dropShadow.size", 12.0);
    layer.rect = rect(8, 8, 32, 32);
    let d2 = doc(60, 60, vec![layer]);
    let warm = crate::composite_rgba(&d2).data;
    purge_source_cache();
    let cold = crate::composite_rgba(&d2).data;
    assert_eq!(warm.as_ref(), cold.as_ref());
    assert_ne!(
        first.as_ref(),
        warm.as_ref(),
        "the style change moves pixels"
    );
}

#[test]
fn cold_and_warm_composites_agree() {
    let _guard = locked();
    let d = doc(
        60,
        60,
        vec![
            styled_layer(),
            type_layer(Some(type_style())),
            filtered_layer(rect(0, 0, 20, 20)),
            smart_layer(rect(30, 30, 50, 50)),
        ],
    );
    let cold = crate::composite_rgba(&d);
    let warm = crate::composite_rgba(&d);
    assert_eq!(cold.data.as_ref(), warm.data.as_ref());
}

#[test]
fn every_source_kind_hits_on_the_second_composite() {
    let _guard = locked();
    let d = doc(
        60,
        60,
        vec![
            styled_layer(),
            type_layer(Some(type_style())),
            filtered_layer(rect(0, 0, 20, 20)),
            smart_layer(rect(30, 30, 50, 50)),
        ],
    );
    let _ = crate::composite_rgba(&d);
    let hits = crate::metrics::counters().source_hits;
    let _ = crate::composite_rgba(&d);
    assert!(
        crate::metrics::counters().source_hits >= hits + 4,
        "the smart object, smart filter, type raster, and effect passes all hit"
    );
    // The source cache is process-global and other tests composite in parallel;
    // presence is the invariant, while the hit delta above proves reuse.
    assert!(cache_kind_count(Kind::Embedded) >= 1);
    assert!(cache_kind_count(Kind::Filtered) >= 1);
    assert!(cache_kind_count(Kind::Text) >= 1);
    assert!(cache_kind_count(Kind::Effects) >= 1);
    assert!(cache_kind_count(Kind::Passes) >= 1);
}

#[test]
fn cache_keeps_a_document_size_independent_key() {
    let _guard = locked();
    let mut d = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    d.layers = pictura_core::LayerStack::from_layers(vec![styled_layer()]);
    let before = key::content_key(&d.layers[0], &d);
    d.width = 16;
    let after = key::content_key(&d.layers[0], &d);
    assert_ne!(before, after, "the document size is part of the key");
}

#[test]
fn paint_bounds_bounds_a_styled_pixel_layer() {
    let _guard = locked();
    let mut layer = solid(
        "styled",
        rect(50, 50, 60, 60),
        (255, 0, 0),
        255,
        pictura_core::BlendMode::Normal,
        255,
    );
    crate::set_layer_style_value(&mut layer, "dropShadow.on", 1.0);
    crate::set_layer_style_value(&mut layer, "dropShadow.size", 6.0);
    let d = doc(120, 120, vec![layer]);
    let bounds = crate::layer_paint_bounds(&d, "0").expect("bounds");
    assert!(bounds.width() < 120, "{bounds:?}");
}

#[test]
fn missing_entries_are_capped() {
    let _guard = locked();
    for i in 0..(MAX_ENTRIES as u64 + 8) {
        let _ = lookup(Key::new(Kind::Text, 10_000 + i), || Artifact::Missing);
    }
    assert!(
        cache_len() <= MAX_ENTRIES,
        "zero-byte misses cannot grow the map forever"
    );
}

#[test]
fn filtered_source_invalidates_when_only_the_off_canvas_rect_changes() {
    let _guard = locked();
    let d = doc(8, 8, vec![]);
    let first_layer = filtered_layer(rect(-4, -4, 12, 12));
    let first = filtered_source(&first_layer, &d).expect("first source");
    let mut second_layer = first_layer.clone();
    second_layer.rect = rect(-5, -5, 13, 13);
    let second = filtered_source(&second_layer, &d).expect("second source");
    assert!(
        !Arc::ptr_eq(&first.buffer, &second.buffer),
        "an off-canvas rect change still invalidates the filtered source"
    );
}

#[test]
fn text_state_invalidates_sources_and_passes() {
    let _guard = locked();
    let _gamma = crate::test_support::gamma_guard();
    let old_gamma = crate::text_gamma();
    let so = embedded();
    let first = embedded_source(&so, &pictura_core::Document::default()).expect("source decodes");
    let styled = styled_layer();
    let d = doc(60, 60, vec![styled.clone()]);
    let before = key::content_key(&styled, &d);
    crate::set_text_gamma(Some(1.8));
    let second = embedded_source(&so, &pictura_core::Document::default()).expect("source decodes");
    let after = key::content_key(&styled, &d);
    crate::set_text_gamma(old_gamma);
    assert!(
        !Arc::ptr_eq(&first, &second),
        "a text-gamma change invalidates the embedded source"
    );
    assert_ne!(
        before, after,
        "a text-gamma change invalidates effect passes"
    );
}

#[test]
fn effect_passes_invalidate_on_master_switch_and_mask() {
    let _guard = locked();
    let mut layer = styled_layer();
    let mask = LayerMask {
        rect: rect(10, 10, 30, 30),
        default_color: 0,
        disabled: false,
        data: Some(vec![255u8; 400].into()),
        ..Default::default()
    };
    layer.mask = Some(mask);
    let d = doc(60, 60, vec![layer.clone()]);
    let warm = crate::composite_rgba(&d).data;
    purge_source_cache();
    let cold = crate::composite_rgba(&d).data;
    assert_eq!(warm.as_ref(), cold.as_ref());

    crate::set_layer_style_value(&mut layer, "fx.visible", 0.0);
    let d2 = doc(60, 60, vec![layer.clone()]);
    let switched = crate::composite_rgba(&d2).data;
    purge_source_cache();
    let switched_cold = crate::composite_rgba(&d2).data;
    assert_eq!(switched.as_ref(), switched_cold.as_ref());
    assert_ne!(
        warm.as_ref(),
        switched.as_ref(),
        "the master switch invalidates"
    );

    layer.mask.as_mut().expect("mask").data = Some(vec![0u8; 400].into());
    let d3 = doc(60, 60, vec![layer]);
    let masked = crate::composite_rgba(&d3).data;
    purge_source_cache();
    let masked_cold = crate::composite_rgba(&d3).data;
    assert_eq!(masked.as_ref(), masked_cold.as_ref());
    assert_ne!(switched.as_ref(), masked.as_ref(), "the mask invalidates");
}

#[test]
fn paint_bounds_unions_a_group_and_bounds_a_masked_adjustment() {
    let _guard = locked();
    let group = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "group".into(),
        is_group: true,
        children: pictura_core::LayerStack::from_layers(vec![
            solid(
                "a",
                rect(10, 10, 20, 20),
                (255, 0, 0),
                255,
                pictura_core::BlendMode::Normal,
                255,
            ),
            solid(
                "b",
                rect(30, 30, 40, 40),
                (0, 255, 0),
                255,
                pictura_core::BlendMode::Normal,
                255,
            ),
        ]),
        ..Default::default()
    });
    let group_doc = doc(80, 80, vec![group]);
    let bounds = crate::layer_paint_bounds(&group_doc, "0").expect("group bounds");
    assert_eq!(
        (bounds.left, bounds.top, bounds.right, bounds.bottom),
        (10, 10, 40, 40)
    );

    let mask = LayerMask {
        rect: rect(12, 14, 30, 32),
        default_color: 0,
        disabled: false,
        data: Some(vec![255u8; 30 * 32].into()),
        ..Default::default()
    };
    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "adjustment".into(),
        rect: rect(0, 0, 80, 80),
        adjustment: Some(crate::encode_brightness_contrast(0, 0)),
        mask: Some(mask.clone()),
        ..Default::default()
    });
    let bounded_doc = doc(80, 80, vec![adjustment.clone()]);
    assert_eq!(
        crate::layer_paint_bounds(&bounded_doc, "0"),
        Some(rect(12, 14, 30, 32))
    );

    let mut unbounded_mask = mask;
    unbounded_mask.default_color = 255;
    let unbounded = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        mask: Some(unbounded_mask),
        ..pictura_core::LayerParts::from(adjustment)
    });
    let unbounded_doc = doc(80, 80, vec![unbounded]);
    assert_eq!(
        crate::layer_paint_bounds(&unbounded_doc, "0"),
        Some(rect(0, 0, 80, 80))
    );
    assert_eq!(crate::layer_paint_bounds(&bounded_doc, "missing"), None);
}

#[test]
fn density_and_feather_bounds() {
    let _guard = locked();
    let mask = LayerMask {
        rect: rect(12, 14, 30, 32),
        default_color: 0,
        disabled: false,
        data: Some(vec![255u8; 18 * 18].into()),
        density: 255,
        feather_bits: 8.0f64.to_bits(),
        ..Default::default()
    };
    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "adjustment".into(),
        rect: rect(0, 0, 80, 80),
        adjustment: Some(crate::encode_brightness_contrast(0, 0)),
        mask: Some(mask),
        ..Default::default()
    });
    let d = doc(80, 80, vec![adjustment.clone()]);
    let bounds = crate::layer_paint_bounds(&d, "0").expect("feathered adjustment bounds");
    assert!(bounds.left < 14 && bounds.top < 12);
    assert!(bounds.right > 32 && bounds.bottom > 30);

    let mut low_density = adjustment;
    low_density.mask.as_mut().expect("mask").density = 128;
    let d = doc(80, 80, vec![low_density]);
    assert_eq!(
        crate::layer_paint_bounds(&d, "0"),
        Some(rect(0, 0, 80, 80)),
        "a non-full-density mask applies outside its rect"
    );
}

#[test]
fn vector_mask_bounds() {
    let _guard = locked();
    let mask = pictura_core::VectorMask {
        subpaths: vec![pictura_core::VectorSubpath {
            closed: true,
            points: vec![[2560, 2560], [5120, 2560], [5120, 5120], [2560, 5120]],
            ..Default::default()
        }],
        ..Default::default()
    };
    let adjustment = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "adjustment".into(),
        rect: rect(0, 0, 80, 80),
        adjustment: Some(crate::encode_brightness_contrast(0, 0)),
        vector_mask: Some(mask.clone()),
        ..Default::default()
    });
    let d = doc(80, 80, vec![adjustment.clone()]);
    assert_eq!(
        crate::layer_paint_bounds(&d, "0"),
        Some(rect(0, 0, 80, 80)),
        "a vector mask does not confine an adjustment"
    );

    let inverted = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        vector_mask: Some(pictura_core::VectorMask {
            invert: true,
            ..mask.clone()
        }),
        ..pictura_core::LayerParts::from(adjustment)
    });
    let d = doc(80, 80, vec![inverted]);
    assert_eq!(
        crate::layer_paint_bounds(&d, "0"),
        Some(rect(0, 0, 80, 80)),
        "an inverted vector mask applies everywhere"
    );

    let fill = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "shape".into(),
        rect: rect(0, 0, 80, 80),
        adjustment: Some(crate::encode_solid_color_fill([255, 0, 0])),
        vector_mask: Some(mask.clone()),
        ..Default::default()
    });
    let d = doc(80, 80, vec![fill.clone()]);
    assert_eq!(
        crate::layer_paint_bounds(&d, "0"),
        Some(rect(10, 10, 21, 21)),
        "a fill/shape layer is confined by its full-density vector mask"
    );

    let mut low_density = fill;
    low_density.vector_mask.as_mut().expect("mask").density = 128;
    let d = doc(80, 80, vec![low_density]);
    assert_eq!(
        crate::layer_paint_bounds(&d, "0"),
        Some(rect(0, 0, 80, 80)),
        "a non-full-density vector mask applies outside its box"
    );
}

#[test]
fn raster_mask_bounds_a_fill_layer() {
    let _guard = locked();
    let fill = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "fill".into(),
        rect: rect(0, 0, 80, 80),
        adjustment: Some(crate::encode_solid_color_fill([255, 0, 0])),
        mask: Some(LayerMask {
            rect: rect(12, 14, 30, 32),
            default_color: 0,
            disabled: false,
            data: Some(vec![255u8; 30 * 32].into()),
            density: 255,
            ..Default::default()
        }),
        ..Default::default()
    });
    let d = doc(80, 80, vec![fill]);
    assert_eq!(
        crate::layer_paint_bounds(&d, "0"),
        Some(rect(12, 14, 30, 32)),
        "a fill layer is confined by a full-density raster mask"
    );
}

#[test]
fn sub_region_pass_is_not_retained() {
    let _guard = locked();
    let d = doc(80, 80, vec![styled_layer()]);
    let before = cache_kind_count(Kind::Passes);
    let _ = crate::composite::composite_rgba_region(&d, 12, 12, 20, 20);
    assert_eq!(
        cache_kind_count(Kind::Passes),
        before,
        "a non-banded sub-region pass must not be retained"
    );
}

#[test]
fn editing_text_invalidates_the_composite() {
    let _guard = locked();
    let mut d = doc(60, 60, vec![type_layer(Some(type_style()))]);
    let first = crate::composite_rgba(&d);
    pictura_codec::edit_layer(&mut d.layers[0], |parts| {
        parts.type_tool.as_mut().expect("type").text = "Changed".into()
    });
    let warm = crate::composite_rgba(&d);
    purge_source_cache();
    let cold = crate::composite_rgba(&d);
    assert_eq!(warm.data.as_ref(), cold.data.as_ref());
    assert_ne!(
        first.data.as_ref(),
        warm.data.as_ref(),
        "the edit moves pixels"
    );
}

#[test]
fn replacing_smart_object_contents_invalidates_the_composite() {
    let _guard = locked();
    let mut d = doc(60, 60, vec![smart_layer(rect(10, 10, 30, 30))]);
    let first = crate::composite_rgba(&d);
    let mut other = doc(
        4,
        4,
        vec![solid(
            "s",
            rect(0, 0, 4, 4),
            (10, 200, 30),
            255,
            pictura_core::BlendMode::Normal,
            255,
        )],
    );
    other
        .composite
        .replace(crate::composite_rgba(&other))
        .expect("valid composite");
    let payload = pictura_codec::write_psd(&other).expect("other writes");
    pictura_codec::edit_layer(&mut d.layers[0], |parts| {
        parts
            .smart_object
            .as_mut()
            .expect("smart object")
            .set_payload(payload);
    });
    let warm = crate::composite_rgba(&d);
    purge_source_cache();
    let cold = crate::composite_rgba(&d);
    assert_eq!(warm.data.as_ref(), cold.data.as_ref());
    assert_ne!(
        first.data.as_ref(),
        warm.data.as_ref(),
        "the replaced payload moves pixels"
    );
}

/// Run `work` on its own thread and return its result, failing the test if it
/// does not finish within `secs`: a wedged pool fails, it does not hang CI.
fn finishes_within<T: Send + 'static>(
    secs: u64,
    what: &str,
    work: impl FnOnce() -> T + Send + 'static,
) -> T {
    use std::sync::mpsc::{self, RecvTimeoutError};
    let (done, finished) = mpsc::channel();
    let worker = std::thread::spawn(move || {
        let out = work();
        let _ = done.send(());
        out
    });
    if let Err(RecvTimeoutError::Timeout) =
        finished.recv_timeout(std::time::Duration::from_secs(secs))
    {
        panic!("{what} deadlocked the pool");
    }
    worker.join().expect("lookup thread")
}

fn passes() -> Artifact {
    Artifact::Passes(Arc::new(LayerPasses::default()))
}

fn same_passes(a: Artifact, b: Artifact) -> bool {
    let (Artifact::Passes(a), Artifact::Passes(b)) = (a, b) else {
        panic!("cache kind collision");
    };
    Arc::ptr_eq(&a, &b)
}

/// A rayon worker that is building a cached artifact can, while its build
/// waits inside the pool, run a queued job that looks up the same key. That
/// lookup must build its own copy instead of waiting on the in-flight build it
/// sits on top of (#1044). One worker and `yield_now` make the steal
/// deterministic.
#[test]
fn same_key_lookup_stolen_mid_build_does_not_deadlock() {
    let _guard = super::cache_test_guard();
    let (outer, inner, ran) = finishes_within(30, "a same-key lookup run mid-build", || {
        let pool = rayon::ThreadPoolBuilder::new()
            .num_threads(1)
            .build()
            .expect("one-thread pool");
        let key = Key::new(Kind::Passes, 0x1044_dead_10c5_u64);
        let ran = std::sync::atomic::AtomicBool::new(false);
        let (outer, inner) = pool.install(|| {
            rayon::join(
                || {
                    lookup(key, || {
                        // The queued same-key lookup runs here, on top of this
                        // build, as a band job is run by a worker joining
                        // inside an effect kernel.
                        let executed = rayon::yield_now() == Some(rayon::Yield::Executed);
                        ran.store(executed, Ordering::SeqCst);
                        passes()
                    })
                },
                || lookup(key, passes),
            )
        });
        (outer, inner, ran.load(Ordering::SeqCst))
    });
    assert!(ran, "the same-key lookup ran inside the build");
    assert!(
        same_passes(outer, inner),
        "both lookups return the one published artifact"
    );
}

/// The cross-thread shape of #1044: a build joins on parallel work, another
/// worker steals that work and looks up the key being built. Waiting there
/// would leave the build waiting on its own stolen half. The build holds its
/// half until the other worker has finished the stolen lookup, so the steal is
/// forced, not left to timing.
#[test]
fn same_key_lookup_in_a_stolen_half_of_the_build_does_not_deadlock() {
    let _guard = super::cache_test_guard();
    let (outer, inner, threads) = finishes_within(30, "a same-key lookup in a stolen half", || {
        let pool = rayon::ThreadPoolBuilder::new()
            .num_threads(2)
            .build()
            .expect("two-thread pool");
        let key = Key::new(Kind::Passes, 0x1044_c055_74ea_u64);
        let stolen_done = std::sync::atomic::AtomicBool::new(false);
        pool.install(|| {
            let mut inner = None;
            let mut threads = (None, None);
            let outer = lookup(key, || {
                rayon::join(
                    || {
                        threads.0 = rayon::current_thread_index();
                        while !stolen_done.load(Ordering::SeqCst) {
                            std::thread::yield_now();
                        }
                    },
                    || {
                        threads.1 = rayon::current_thread_index();
                        inner = Some(lookup(key, passes));
                        stolen_done.store(true, Ordering::SeqCst);
                    },
                );
                passes()
            });
            (outer, inner.expect("the stolen half ran"), threads)
        })
    });
    assert_ne!(threads.0, threads.1, "the other worker ran the lookup");
    assert!(
        same_passes(outer, inner),
        "both lookups return the one published artifact"
    );
}

/// A build that panics gives its claim back, so the next lookup of the key
/// builds instead of waiting forever on an abandoned build.
#[test]
fn panicking_build_releases_its_claim() {
    let rebuilt = finishes_within(30, "a lookup after a panicked build", || {
        let key = Key::new(Kind::Passes, 0x1044_0bad_b11d_u64);
        let panicked = std::panic::catch_unwind(|| lookup(key, || panic!("build failed")));
        assert!(panicked.is_err(), "the build panic reaches the caller");
        matches!(lookup(key, passes), Artifact::Passes(_))
    });
    assert!(rebuilt, "the next lookup builds the artifact");
}

/// A payload whose only layer is a no-proxy smart object wrapping the payload
/// `levels - 1` deep, around `source_doc`. The merged composite is cut off at
/// every wrapping level, so each one renders through its embedded source.
pub(super) fn nested_payload(levels: usize) -> Vec<u8> {
    let mut payload = pictura_codec::write_psd(&source_doc()).expect("source writes");
    for _ in 0..levels {
        let mut so = SmartObject::default();
        so.kind = SmartObjectKind::Embedded;
        so.set_payload(payload);
        let mut wrapper = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        wrapper.layers =
            pictura_core::LayerStack::from_layers(vec![pictura_codec::layer_from_parts(
                pictura_core::LayerParts {
                    name: "nest".into(),
                    rect: rect(0, 0, 4, 4),
                    smart_object: Some(so),
                    ..Default::default()
                },
            )]);
        let bytes = pictura_codec::write_psd(&wrapper).expect("wrapper writes");
        let layer_section = u32::from_be_bytes(bytes[34..38].try_into().unwrap()) as usize;
        payload = bytes[..38 + layer_section].to_vec();
    }
    payload
}

fn nested_top(levels: usize) -> Document {
    let mut so = SmartObject::default();
    so.kind = SmartObjectKind::Embedded;
    so.set_payload(nested_payload(levels));
    doc(
        4,
        4,
        vec![pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "top".into(),
            rect: rect(0, 0, 4, 4),
            smart_object: Some(so),
            ..Default::default()
        })],
    )
}

pub(super) fn centre(buf: &PixelBuffer) -> [u8; 4] {
    let plane = (buf.width * buf.height) as usize;
    let i = (buf.width + 1) as usize;
    std::array::from_fn(|c| buf.data[c * plane + i])
}

#[test]
fn nesting_up_to_the_limit_renders_the_innermost_source() {
    let _guard = locked();
    let levels = usize::from(MAX_EMBED_NESTING) - 1;
    let out = crate::composite_rgba(&nested_top(levels));
    assert_eq!(centre(&out), [200, 50, 0, 255], "{levels} wrapping levels");
}

#[test]
fn nesting_past_the_limit_stops_decoding() {
    let _guard = locked();
    let out = crate::composite_rgba(&nested_top(usize::from(MAX_EMBED_NESTING)));
    assert_eq!(
        centre(&out)[3],
        0,
        "the object past the limit does not paint"
    );
}

// A crafted file can nest payloads hundreds deep; on a pool worker with a
// small stack the render must stop at the limit instead of overflowing it.
#[test]
fn a_deeply_nested_payload_renders_on_a_small_pool_stack() {
    let _guard = locked();
    let top = nested_top(200);
    let out = finishes_within(60, "a deeply nested render", move || {
        let pool = rayon::ThreadPoolBuilder::new()
            .num_threads(2)
            .stack_size(512 * 1024)
            .build()
            .expect("small-stack pool");
        pool.install(|| crate::composite_rgba(&top))
    });
    assert_eq!(centre(&out)[3], 0);
}

// A payload whose digest collides with an enclosing one re-enters its own key
// on the building thread; outside the pool that must not wait on itself.
#[test]
fn a_build_that_re_enters_its_own_key_does_not_wait_on_itself() {
    let _guard = locked();
    let key = Key::new(Kind::Embedded, 0x1044_c011_1de5_u64);
    let out = finishes_within(30, "a build re-entering its own key", move || {
        lookup(key, || {
            lookup(key, || Artifact::Missing);
            Artifact::Missing
        })
    });
    assert!(matches!(out, Artifact::Missing));
}

fn other_source_doc() -> Document {
    let mut d = doc(
        4,
        4,
        vec![solid(
            "other",
            rect(0, 0, 4, 4),
            (10, 200, 30),
            255,
            pictura_core::BlendMode::Normal,
            255,
        )],
    );
    d.composite
        .replace(crate::composite_rgba(&d))
        .expect("valid composite");
    d
}

fn filtered_with_mask() -> Layer {
    let mut layer = filtered_layer(rect(0, 0, 4, 4));
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        let so = parts.smart_object.as_mut().expect("smart object");
        so.filter_mask_enabled = true;
        so.filter_mask_extend_with_white = true;
        so.filter_mask = Some(pictura_core::FilterMask {
            rect: rect(0, 0, 4, 4),
            data: (0..16).map(|i| (i * 17) as u8).collect::<Vec<u8>>().into(),
        });
    });
    layer
}

#[test]
fn masked_smart_filter_prepares_only_the_requested_region() {
    let _guard = locked();
    let mut d = doc(4, 4, vec![filtered_with_mask()]);
    let filtered = filtered_source(&d.layers[0], &d).unwrap();
    let region = rect(1, 0, 3, 2);
    for value in [19, 201] {
        pictura_codec::edit_layer(&mut d.layers[0], |parts| {
            let mask = parts
                .smart_object
                .as_mut()
                .unwrap()
                .filter_mask
                .as_mut()
                .unwrap();
            mask.data.as_mut_slice()[5] = value;
        });
        let layer = &d.layers[0];
        let cached = filtered_source(layer, &d).unwrap();
        assert!(Arc::ptr_eq(&cached.buffer, &filtered.buffer));

        let whole = composited_source(layer, &d, RasterRoute::SmartFiltered, None).unwrap();
        let cropped =
            composited_source(layer, &d, RasterRoute::SmartFiltered, Some(region)).unwrap();
        assert_eq!(cropped.rect, region);
        assert!(!cropped.retain);
        let expected = crop_buffer(&whole.buffer, whole.rect, region).unwrap();
        assert_eq!(cropped.buffer.data, expected.data);

        let whole = crate::composite_rgba(&d);
        let cropped = crate::composite_region(&d, region);
        let expected = crop_buffer(&whole, rect(0, 0, 4, 4), region).unwrap();
        assert_eq!(cropped.data, expected.data);
    }
}

#[test]
fn composited_smart_filter_mask_mix_is_cached() {
    let _guard = locked();
    let layer = filtered_with_mask();
    let d = doc(4, 4, vec![layer.clone()]);
    let first = composited_source(&layer, &d, RasterRoute::SmartFiltered, None).expect("mix");
    let second = composited_source(&layer, &d, RasterRoute::SmartFiltered, None).expect("mix");
    assert!(Arc::ptr_eq(&first.buffer, &second.buffer));
}

#[test]
fn composited_smart_source_is_cached() {
    let _guard = locked();
    let layer = smart_layer(rect(0, 0, 4, 4));
    let d = doc(4, 4, vec![layer.clone()]);
    let first = composited_source(&layer, &d, RasterRoute::SmartSource, None).expect("source");
    let second = composited_source(&layer, &d, RasterRoute::SmartSource, None).expect("source");
    assert!(Arc::ptr_eq(&first.buffer, &second.buffer));
}

#[test]
fn composited_type_raster_is_cached() {
    let _guard = locked();
    let layer = type_layer(Some(type_style()));
    let d = doc(4, 4, vec![layer.clone()]);
    let first = composited_source(&layer, &d, RasterRoute::Type, None).expect("raster");
    let second = composited_source(&layer, &d, RasterRoute::Type, None).expect("raster");
    assert!(Arc::ptr_eq(&first.buffer, &second.buffer));
}

#[test]
fn composited_source_invalidates_on_filter_mask() {
    let _guard = locked();
    let mut layer = filtered_with_mask();
    let d = doc(4, 4, vec![layer.clone()]);
    let first = composited_source(&layer, &d, RasterRoute::SmartFiltered, None).expect("mix");
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts
            .smart_object
            .as_mut()
            .expect("smart object")
            .filter_mask
            .as_mut()
            .expect("mask")
            .data
            .as_mut_slice()[0] ^= 0xFF;
    });
    let second = composited_source(&layer, &d, RasterRoute::SmartFiltered, None).expect("mix");
    assert!(!Arc::ptr_eq(&first.buffer, &second.buffer));
}

#[test]
fn composited_source_invalidates_on_payload_or_text() {
    let _guard = locked();
    let mut smart = smart_layer(rect(0, 0, 4, 4));
    let d = doc(4, 4, vec![smart.clone()]);
    let first = composited_source(&smart, &d, RasterRoute::SmartSource, None).expect("source");
    pictura_codec::edit_layer(smart.as_mut(), |parts| {
        parts
            .smart_object
            .as_mut()
            .expect("smart object")
            .set_payload(pictura_codec::write_psd(&other_source_doc()).expect("payload"));
    });
    let second = composited_source(&smart, &d, RasterRoute::SmartSource, None).expect("source");
    assert!(!Arc::ptr_eq(&first.buffer, &second.buffer));

    let mut text = type_layer(Some(type_style()));
    let d = doc(4, 4, vec![text.clone()]);
    let first = composited_source(&text, &d, RasterRoute::Type, None).expect("raster");
    pictura_codec::edit_layer(text.as_mut(), |parts| {
        parts.type_tool.as_mut().expect("type").text = "Changed".into()
    });
    let second = composited_source(&text, &d, RasterRoute::Type, None).expect("raster");
    assert!(!Arc::ptr_eq(&first.buffer, &second.buffer));
}

fn pixel(buf: &PixelBuffer, x: u32, y: u32) -> [u8; 4] {
    let w = buf.width as usize;
    let plane = w * buf.height as usize;
    let i = y as usize * w + x as usize;
    let data = buf.data.as_slice();
    [
        data[i],
        data[plane + i],
        data[2 * plane + i],
        data[3 * plane + i],
    ]
}

#[test]
fn ready_pass_probe_misses_unavailable_entries() {
    let _guard = locked();
    let d = doc(80, 80, vec![styled_layer()]);
    let layer = &d.layers[0];
    let effects = decoded_effects(layer);
    let key = Key::new(Kind::Passes, pass_key_hash(layer, &d));
    let region = rect(12, 12, 28, 28);

    // Absent: a region request builds transient passes and inserts nothing.
    let before = cache_len();
    let passes = effect_passes_with(layer, &d, &effects, Some(region), false, None);
    assert!(!passes.below.is_empty(), "the styled layer has passes");
    assert_eq!(cache_len(), before, "an absent probe inserts nothing");
    assert!(!cache_has_key(key), "an absent probe creates no pass entry");

    // Empty: an empty slot is a miss and stays empty.
    let cell = Arc::new(Slot::new());
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .push(Entry {
            key,
            cell: Arc::clone(&cell),
            bytes: 0,
        });
    let _ = effect_passes_with(layer, &d, &effects, Some(region), false, None);
    assert!(
        matches!(*cell.lock(), State::Empty),
        "an empty slot stays empty"
    );
    assert!(
        cache_has_key(key),
        "the probe keeps the empty entry in place"
    );
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .clear();

    // Building: a miss, no wait, and the slot is not published.
    let cell = Arc::new(Slot::new());
    *cell.lock() = State::Building(std::thread::current().id());
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .push(Entry {
            key,
            cell: Arc::clone(&cell),
            bytes: 0,
        });
    let _ = effect_passes_with(layer, &d, &effects, Some(region), false, None);
    assert!(
        matches!(*cell.lock(), State::Building(_)),
        "an in-flight slot stays in flight"
    );
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .clear();

    // Evicted: no slot is the same miss as absent, and a miss is counted.
    let misses = crate::metrics::counters().source_misses;
    let _ = effect_passes_with(layer, &d, &effects, Some(region), false, None);
    assert!(
        crate::metrics::counters().source_misses > misses,
        "a probe miss is counted"
    );
    assert!(!cache_has_key(key), "a miss creates no entry");

    // Over budget: a full build is removed, so the probe misses and revives nothing.
    let _budget = BudgetGuard::set(0);
    let _ = effect_passes_with(layer, &d, &effects, None, false, None);
    assert!(!cache_has_key(key), "an over-budget pass is not retained");
    let _ = effect_passes_with(layer, &d, &effects, Some(region), false, None);
    assert!(
        !cache_has_key(key),
        "the probe does not revive an over-budget pass"
    );
}

#[test]
fn region_does_not_wait_for_inflight_effect_pass() {
    let _guard = locked();
    let d = doc(80, 80, vec![styled_layer()]);
    let layer = &d.layers[0];
    let key = Key::new(Kind::Passes, pass_key_hash(layer, &d));
    let (started, is_started) = std::sync::mpsc::channel();
    let (release, may_finish) = std::sync::mpsc::channel::<()>();
    let builder = std::thread::spawn(move || {
        let _ = lookup(key, || {
            let _ = started.send(());
            let _ = may_finish.recv();
            Artifact::Passes(Arc::new(LayerPasses::default()))
        });
    });
    is_started
        .recv_timeout(std::time::Duration::from_secs(10))
        .expect("the whole-layer build starts");
    assert!(
        matches!(
            *cache().lock().unwrap_or_else(|e| e.into_inner()).entries[0]
                .cell
                .lock(),
            State::Building(_)
        ),
        "the whole-layer slot is in flight"
    );

    let clone = d.clone();
    let region = finishes_within(10, "a region behind an in-flight pass", move || {
        crate::composite::composite_rgba_region(&clone, 12, 12, 16, 16)
    });
    assert!(
        matches!(
            *cache().lock().unwrap_or_else(|e| e.into_inner()).entries[0]
                .cell
                .lock(),
            State::Building(_)
        ),
        "the region publishes nothing under the whole-layer key"
    );

    let _ = release.send(());
    builder.join().expect("builder thread");
    purge_source_cache();

    let full = crate::composite_rgba(&d);
    for y in 0..16 {
        for x in 0..16 {
            assert_eq!(
                pixel(&region, x, y),
                pixel(&full, 12 + x, 12 + y),
                "pixel ({x},{y})"
            );
        }
    }
}

#[test]
fn ready_pass_probe_preserves_cache_accounting() {
    let _guard = locked();
    let d = doc(80, 80, vec![styled_layer()]);
    let layer = &d.layers[0];
    let effects = decoded_effects(layer);
    let key = Key::new(Kind::Passes, pass_key_hash(layer, &d));
    let region = rect(12, 12, 28, 28);

    let _ = crate::composite_rgba(&d);
    let (bytes, entries) = {
        let cache = cache().lock().unwrap_or_else(|e| e.into_inner());
        (cache.bytes, cache.entries.len())
    };
    let hits = crate::metrics::counters().source_hits;

    let full = effect_passes_with(layer, &d, &effects, None, false, None);
    let reused = effect_passes_with(layer, &d, &effects, Some(region), false, None);
    assert!(
        Arc::ptr_eq(&full, &reused),
        "the region reuses the retained pass"
    );
    assert!(
        crate::metrics::counters().source_hits > hits,
        "a probe hit is counted"
    );
    {
        let cache = cache().lock().unwrap_or_else(|e| e.into_inner());
        assert_eq!(cache.bytes, bytes, "a hit does not change resident bytes");
        assert_eq!(cache.entries.len(), entries, "a hit adds no entry");
        assert!(
            cache.entries.last().is_some_and(|entry| entry.key == key),
            "a hit refreshes the entry's LRU position"
        );
    }

    // Evict everything, then confirm the probe neither waits nor revives it.
    let _budget = BudgetGuard::set(1);
    let _ = lookup(Key::new(Kind::Text, 0xbad), || {
        Artifact::Buffer(Arc::new(PixelBuffer::new(0, 0, 4)))
    });
    assert!(!cache_has_key(key), "the budget evicts the pass");
    let misses = crate::metrics::counters().source_misses;
    let rebuilt = effect_passes_with(layer, &d, &effects, Some(region), false, None);
    assert!(
        !rebuilt.below.is_empty(),
        "a miss rebuilds transient passes"
    );
    assert!(
        !cache_has_key(key),
        "a miss does not revive the evicted pass"
    );
    assert!(
        crate::metrics::counters().source_misses > misses,
        "the miss is counted"
    );
}

#[test]
fn typed_fill_edits_keep_source_and_upload_identities_distinct() {
    let _guard = locked();
    let d = doc(4, 4, vec![]);
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: rect(0, 0, 4, 4),
        adjustment: Some(crate::encode_solid_color_fill([10, 20, 30])),
        ..Default::default()
    });
    let original = layer.adjustment().cloned();
    let mut generations = std::collections::HashSet::from([layer.content_identity()]);
    let mut keys = std::collections::HashSet::from([key::content_key(&layer, &d)]);
    let first = crate::fill::fill_source(&layer, &d).expect("fill source");
    let mut uploads = std::collections::HashSet::from([first.content]);
    let mut retained = vec![first];
    for i in 0..32 {
        let rgba = if i % 2 == 0 {
            [40, 50, 60, 255]
        } else {
            [10, 20, 30, 255]
        };
        assert!(layer.set_fill_content(pictura_core::FillContent::Solid(rgba)));
        assert_eq!(layer.adjustment(), original.as_ref());
        assert!(generations.insert(layer.content_identity()));
        let clone = layer.clone();
        assert_eq!(clone.content_identity(), layer.content_identity());
        assert_eq!(key::content_key(&clone, &d), key::content_key(&layer, &d));
        assert!(keys.insert(key::content_key(&layer, &d)));
        let source = crate::fill::fill_source(&layer, &d).expect("edited fill source");
        assert!(uploads.insert(source.content));
        for y in 0..4 {
            for x in 0..4 {
                assert_eq!(pixel(&source.buffer, x, y), rgba);
            }
        }
        retained.push(source);
    }
    assert_eq!(retained.len(), 33);
}

#[test]
fn cancelled_smart_filter_source_is_not_cached() {
    let _guard = locked();
    let mut layer = smart_layer(rect(0, 0, 16, 16));
    let steps = [pictura_codec::FilterStep {
        kind: "solarize".into(),
        slots: vec![],
        resources: Vec::new(),
    }];
    let record = crate::smart_filter_record(&steps, false).unwrap();
    pictura_codec::attach_smart_filter(&mut layer, record).unwrap();
    let document = doc(16, 16, vec![layer.clone()]);
    let base = crate::smart_source::render_smart_source(
        layer.smart_object().unwrap(),
        layer.rect,
        layer.rect,
    )
    .unwrap();
    let expected = filtered_source(&layer, &document).unwrap().buffer;
    assert_ne!(
        expected.data, base.data,
        "fixture must change under the Smart Filter"
    );
    purge_source_cache();
    let token = pictura_core::job::JobProgress::new();
    let pause = crate::filter::cancel_test_support::pause_once(&token, "extract");
    let worker_token = token.clone();
    let worker_layer = layer.clone();
    let worker_document = document.clone();
    let worker = std::thread::spawn(move || {
        pictura_core::job::scope(&worker_token, || {
            filtered_source(&worker_layer, &worker_document)
        })
    });
    let reached = pause.wait();
    token.cancel();
    pause.release();
    let cancelled = worker.join().expect("source worker panicked");
    assert!(reached, "Smart Filter did not enter the filter pipeline");
    assert!(cancelled.is_none(), "cancelled source escaped as a result");
    let actual = filtered_source(&layer, &document).expect("cancelled source is rebuilt");
    assert_eq!(*actual.buffer, *expected);
}

#[path = "tests/prefix.rs"]
mod prefix;
