use super::{
    cache_test_guard, restore_budget_for_test, set_source_cache_budget, source_info_decodes,
    SOURCE_RASTER_DECODES,
};
use pictura_core::{BitDepth, Channel, ColorMode, Document, LayerParts, PsdRect, StackMode};

fn psb_with_frames(frames: usize) -> Vec<u8> {
    let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    for frame in 0..frames {
        let layer = pictura_codec::layer_from_parts(LayerParts {
            name: format!("Frame {frame}"),
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 4,
                right: 4,
            },
            visible: true,
            channels: (0..3)
                .map(|id| Channel {
                    id,
                    data: vec![64; 16].into(),
                })
                .collect(),
            ..Default::default()
        });
        doc.layers.push(layer).expect("add frame");
    }
    // The direct writer stores the supplied merged image. A new document's
    // black composite would override the gray layers when the PSB is opened.
    doc.composite
        .replace_data(vec![64; 3 * 16].into())
        .expect("merged RGB fixture");
    pictura_codec::write_psb(&doc).expect("fixture PSB")
}

fn fixture() -> (Document, String) {
    let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    let path = crate::place_smart_object(&mut doc, "source.psb", &psb_with_frames(1))
        .expect("place source");
    (doc, path)
}

#[test]
fn edited_source_availability_reuses_worker_validation() {
    let _guard = cache_test_guard();
    let (mut doc, path) = fixture();
    let baseline = source_info_decodes();
    assert!(crate::apply_embedded_editor_source(
        &mut doc,
        &path,
        "saved.psb",
        psb_with_frames(2),
    ));

    // Repeated command refreshes must stay on the worker's cached facts.
    for _ in 0..8 {
        assert!(crate::can_edit_smart_object_contents(&doc, &path));
        assert!(crate::can_reset_smart_object_transform(&doc, &path));
        assert!(crate::can_convert_smart_object_to_layers(&doc, &path));
        assert!(crate::can_materialize_smart_source(&doc, &doc.layers[0]));
        assert!(crate::can_set_smart_object_stack_mode(
            &doc,
            &path,
            Some(StackMode::Mean),
        ));
    }
    assert_eq!(source_info_decodes(), baseline);
}

#[test]
fn embedded_source_availability_is_cached_by_payload_revision() {
    let _guard = cache_test_guard();
    let (mut doc, path) = fixture();
    let sibling = doc.layers[0].clone();
    doc.layers.push(sibling).expect("add sharing instance");
    let baseline = source_info_decodes();
    assert!(crate::can_edit_smart_object_contents(&doc, &path));
    assert!(crate::can_convert_smart_object_to_layers(&doc, "1"));
    assert_eq!(source_info_decodes(), baseline + 1);

    pictura_codec::edit_layer(&mut doc.layers[0], |parts| {
        let source = parts.smart_object.as_mut().expect("embedded source");
        source
            .payload_mut()
            .as_mut()
            .expect("payload")
            .as_mut_slice()[0] = 0;
    });
    assert!(!crate::can_edit_smart_object_contents(&doc, &path));
    assert!(!crate::can_reset_smart_object_transform(&doc, &path));
    assert!(!crate::can_materialize_smart_source(&doc, &doc.layers[0]));
    assert!(crate::can_edit_smart_object_contents(&doc, "1"));
    assert_eq!(source_info_decodes(), baseline + 2);
}

#[test]
fn edited_source_caches_exact_placement_when_full_source_exceeds_budget() {
    let _guard = cache_test_guard();
    let (mut doc, path) = fixture();
    let placed = PsdRect {
        top: 0,
        left: 0,
        bottom: 2,
        right: 2,
    };
    let region = PsdRect { left: 1, ..placed };
    doc.layers[0].rect = placed;
    let payload = psb_with_frames(2);
    let decoded = pictura_codec::read_psd(&payload).expect("fixture source");
    let pixels = crate::smart_object_document_pixels(&decoded).expect("source pixels");
    let expected = crate::smart_source::scale_smart_source(&pixels, placed, region);
    let before = SOURCE_RASTER_DECODES.with(std::cell::Cell::get);
    set_source_cache_budget(16);
    let applied = crate::apply_embedded_editor_source(&mut doc, &path, "saved.psb", payload);
    let object = doc.layers[0].smart_object().expect("embedded source");
    let full = super::embedded_source_if_ready(object, &doc);
    let placed_buffer = super::ready_edited_placement(object, &doc, placed);
    let rendered = crate::smart_source::render_smart_source(object, &doc, placed, region);
    restore_budget_for_test();
    assert!(applied);
    assert!(full.is_none());
    assert_eq!(placed_buffer.expect("prepared placement").data.len(), 16);
    assert_eq!(rendered, expected);
    assert_eq!(SOURCE_RASTER_DECODES.with(std::cell::Cell::get), before);
}

fn camera_raw_fixture() -> (Document, String) {
    let (mut doc, path) = fixture();
    let mut settings = pictura_core::PicturaRawSettings::default();
    settings.basic.exposure = Some(1.0);
    pictura_codec::attach_pictura_raw_filter(&mut doc.layers[0], &settings, None).unwrap();
    (doc, path)
}

#[test]
fn edited_source_prepares_camera_raw_once() {
    let _guard = cache_test_guard();
    let (mut doc, path) = camera_raw_fixture();
    doc.layers[0].rect.left = -1;
    // Enough for the filtered result and a small panel thumbnail, but
    // admitting the unfiltered native raster again would evict the chain.
    struct Reset;
    impl Drop for Reset {
        fn drop(&mut self) {
            restore_budget_for_test();
        }
    }
    let _reset = Reset;
    set_source_cache_budget(80);
    let before = super::FILTER_BUILDS.with(std::cell::Cell::get);
    assert!(crate::apply_embedded_editor_source(
        &mut doc,
        &path,
        "saved.psb",
        psb_with_frames(2),
    ));
    let ready = super::filtered_source_if_ready(&doc.layers[0], &doc).expect("prepared chain");
    assert_eq!(ready.rect.left, 0);
    assert_eq!(ready.buffer.width, 4);
    // +1 EV doubles linear light, mapping sRGB 64 to 90 after rounding.
    assert_eq!(&ready.buffer.data[..48], &[90; 48]);
    assert_eq!(&ready.buffer.data[48..], &[255; 16]);
    let decodes = SOURCE_RASTER_DECODES.with(std::cell::Cell::get);
    for opacity in [255, 125, 255] {
        let thumb = crate::smart_object_thumbnail_source(&doc.layers[0], 2, 2).unwrap();
        assert_eq!(thumb.data[0], 64);
        doc.layers[0].opacity = opacity;
        let _ = crate::composite_region(&doc, ready.rect);
        let hit = super::filtered_source_if_ready(&doc.layers[0], &doc).unwrap();
        assert!(std::sync::Arc::ptr_eq(&ready.buffer, &hit.buffer));
    }
    assert_eq!(
        SOURCE_RASTER_DECODES.with(std::cell::Cell::get),
        decodes + 1
    );
    assert_eq!(super::FILTER_BUILDS.with(std::cell::Cell::get), before + 1);
}

#[test]
fn edited_source_skips_oversized_filter_warmup() {
    let _guard = cache_test_guard();
    let (mut doc, path) = camera_raw_fixture();
    doc.layers[0].rect.right = 8;
    doc.width = 8;
    let before = super::FILTER_BUILDS.with(std::cell::Cell::get);
    set_source_cache_budget(64);
    let applied =
        crate::apply_embedded_editor_source(&mut doc, &path, "saved.psb", psb_with_frames(2));
    restore_budget_for_test();
    assert!(applied);
    assert_eq!(super::FILTER_BUILDS.with(std::cell::Cell::get), before);
}
