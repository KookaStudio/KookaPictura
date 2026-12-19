use super::*;

#[test]
fn cached_smart_filter_prefix_is_reused_before_later_filters() {
    let _guard = locked();
    let mut layer = smart_layer(rect(0, 0, 16, 16));
    let make = |kind: &str, slots: Vec<f64>| {
        crate::smart_filter_record(
            &[pictura_codec::FilterStep {
                kind: kind.into(),
                slots,
                resources: Vec::new(),
            }],
            false,
        )
        .unwrap()
    };
    pictura_codec::append_smart_filter(&mut layer, make("gaussian-blur", vec![1.0]), None).unwrap();
    pictura_codec::append_smart_filter(&mut layer, make("solarize", vec![]), None).unwrap();
    let document = doc(16, 16, vec![layer.clone()]);
    let prefix = filtered_source(&layer, &document).unwrap().buffer;
    let prefix_hash = filtered_hash(layer.smart_object().unwrap(), layer.rect, &document, 2);
    let cached = cached_buffer_if_ready(Kind::Filtered, prefix_hash).expect("cached prefix");
    assert!(Arc::ptr_eq(&prefix, &cached));
    let suffix = make("gaussian-blur", vec![2.0]);
    let expected =
        crate::smart_filter::apply_smart_filter_chain(&prefix, std::slice::from_ref(&suffix), true);
    pictura_codec::append_smart_filter(&mut layer, suffix, None).unwrap();
    let before = PREFIX_REUSES.with(std::cell::Cell::get);
    let actual = filtered_source(&layer, &document).unwrap().buffer;
    assert_eq!(
        PREFIX_REUSES.with(std::cell::Cell::get),
        before + 1,
        "the cached prefix was consumed"
    );
    assert_eq!(*actual, expected);
}

#[test]
fn middle_smart_filter_reedit_consumes_cached_preview_prefix() {
    let _guard = locked();
    let mut layer = smart_layer(rect(0, 0, 16, 16));
    let make = |kind: &str, slots: Vec<f64>| {
        crate::smart_filter_record(
            &[pictura_codec::FilterStep {
                kind: kind.into(),
                slots,
                resources: Vec::new(),
            }],
            false,
        )
        .unwrap()
    };
    for record in [
        make("solarize", vec![]),
        make("gaussian-blur", vec![1.0]),
        make("solarize", vec![]),
    ] {
        pictura_codec::append_smart_filter(&mut layer, record, None).unwrap();
    }
    for filter in &layer.smart_object().unwrap().smart_filters {
        filter.options.ident();
    }
    let before = layer.smart_object().unwrap().smart_filters.clone();
    let document = doc(16, 16, vec![layer.clone()]);
    let mut preview = layer.clone();
    let edited = make("gaussian-blur", vec![3.0]);
    pictura_codec::edit_layer(&mut preview, |parts| {
        let so = parts.smart_object.as_mut().unwrap();
        so.smart_filters.truncate(1);
        so.smart_filters.push(edited);
    });
    let prefix = filtered_source(&preview, &document).unwrap().buffer;
    let edited = preview
        .smart_object()
        .unwrap()
        .smart_filters
        .last()
        .unwrap()
        .clone();
    pictura_codec::replace_smart_filter(&mut layer, 1, edited).unwrap();
    let after = &layer.smart_object().unwrap().smart_filters;
    assert_eq!(after.len(), 3);
    assert_eq!(after[0], before[0]);
    assert_eq!(after[2], before[2]);
    let expected = crate::smart_filter::apply_smart_filter_chain(&prefix, &after[2..], true);
    let hits = PREFIX_REUSES.with(std::cell::Cell::get);
    let actual = filtered_source(&layer, &document).unwrap().buffer;
    assert_eq!(
        PREFIX_REUSES.with(std::cell::Cell::get),
        hits + 1,
        "middle edit consumed its preview prefix"
    );
    assert_eq!(*actual, expected);
}

#[test]
fn smart_filter_crop_stops_after_a_chunk() {
    let source = PixelBuffer::new(8193, 1, 4);
    let source_rect = rect(0, 0, 1, 8193);
    let visible = rect(0, 1, 1, 8193);
    let mut checks = 0;
    let cropped = crop_buffer(&source, source_rect, visible, || {
        checks += 1;
        checks == 2
    });
    assert!(cropped.is_none());
    assert_eq!(checks, 2, "cancellation is checked within a wide row");
}
