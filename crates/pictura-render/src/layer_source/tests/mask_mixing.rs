use super::*;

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
        let expected = crop_buffer(&whole.buffer, whole.rect, region, || false).unwrap();
        assert_eq!(cropped.buffer.data, expected.data);

        let whole = crate::composite_rgba(&d);
        let cropped = crate::composite_region(&d, region);
        let expected = crop_buffer(&whole, rect(0, 0, 4, 4), region, || false).unwrap();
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
