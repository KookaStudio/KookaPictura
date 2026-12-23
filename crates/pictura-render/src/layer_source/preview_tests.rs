use super::*;
use crate::tests::{doc, rect};

struct BudgetReset;
impl Drop for BudgetReset {
    fn drop(&mut self) {
        restore_budget_for_test();
    }
}

#[test]
fn smart_preview_cache_budget() {
    let _guard = super::tests::locked();
    let mut object = SmartObject::default();
    object.kind = pictura_core::SmartObjectKind::Embedded;
    object.set_payload(vec![1, 2, 3]);
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: rect(0, 0, 4, 4),
        smart_object: Some(object),
        ..Default::default()
    });
    pictura_codec::attach_lens_correction_filter(
        &mut layer,
        &[
            1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 25.0, 0.0, 0.0, 0.0, 0.0, 50.0, 0.0, 0.0, 0.0, 100.0,
        ],
        None,
    )
    .unwrap();
    let document = doc(4, 4, vec![layer]);
    let layer = &document.layers[0];
    let before = cache_len();
    assert!(filtered_source_if_ready(layer, &document).is_none());
    assert_eq!(
        cache_len(),
        before,
        "a cold probe never schedules or builds"
    );
    let (region, _, hash) = filtered_source_key(layer, &document).unwrap();
    let key = Key::new(Kind::Filtered, hash);
    let pixels = Arc::new(PixelBuffer::new(4, 4, 4));
    let inserted = Arc::clone(&pixels);
    let _ = lookup(key, || Artifact::Buffer(inserted));
    let warm = filtered_source_if_ready(layer, &document).expect("warm source");
    assert_eq!(warm.rect, region);
    assert!(Arc::ptr_eq(&warm.buffer, &pixels));
    purge_source_cache();
    assert!(filtered_source_if_ready(layer, &document).is_none());
    assert_eq!(cache_len(), 0, "an evicted probe never rebuilds");
    set_budget_for_test(1);
    let _reset = BudgetReset;
    let _ = lookup(key, || {
        Artifact::Buffer(Arc::new(PixelBuffer::new(4, 4, 4)))
    });
    assert!(filtered_source_if_ready(layer, &document).is_none());
}

#[test]
fn smart_staged_preview_uses_pinned_source_after_eviction() {
    let _guard = super::tests::locked();
    let mut object = SmartObject::default();
    object.kind = pictura_core::SmartObjectKind::Embedded;
    object.set_payload(vec![1, 2, 3]);
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: rect(0, 0, 4, 4),
        smart_object: Some(object),
        ..Default::default()
    });
    let filter = crate::smart_filter_record(
        &[pictura_codec::FilterStep {
            kind: "gaussian-blur".to_string(),
            slots: vec![0.1],
            resources: Vec::new(),
        }],
        false,
    )
    .unwrap();
    pictura_codec::append_smart_filter(&mut layer, filter, None).unwrap();
    let mut document = doc(4, 4, vec![layer]);
    let mut source = PixelBuffer::new(4, 4, 4);
    source.data[0..16].fill(200);
    source.data[48..64].fill(255);
    let object = document.layers[0].smart_object().unwrap();
    let key = Key::new(Kind::Embedded, key::embedded_key(object, &document));
    let pinned = match lookup(key, || Artifact::Buffer(Arc::new(source))) {
        Artifact::Buffer(buffer) => buffer,
        _ => panic!("source cache entry"),
    };
    assert!(cache_has_key(key));
    purge_source_cache();
    assert!(!cache_has_key(key));
    let output = crate::filter_proxy::render_staged_with_source(&mut document, "0", &pinned, false)
        .expect("the pinned source is sufficient");
    assert_eq!(output.data[0], 200);
    assert_eq!(output.data[48], 255);
    assert_eq!(
        cache_len(),
        0,
        "staging must not look up or rebuild the evicted source"
    );
}
