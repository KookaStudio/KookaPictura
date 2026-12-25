use super::smart_object::{embedded, payload_2x2, smart_layer};
use super::*;
use pictura_codec::{
    encode_puppet_warp_filter, PuppetWarpFilter, PuppetWarpPin, PUPPET_WARP_FILTER_ID,
    PUPPET_WARP_FILTER_NAME,
};
use pictura_core::SmartFilter;

#[test]
fn puppet_smart_filter_warps_chain_input() {
    let layer = smart_layer(
        "smart",
        rect(0, 0, 4, 4),
        embedded(payload_2x2([
            [255, 0, 0],
            [0, 255, 0],
            [0, 0, 255],
            [255, 255, 255],
        ])),
        Vec::new(),
    );
    let mut doc = doc(4, 4, vec![layer]);
    let before = composite_rgba(&doc);
    let filter = SmartFilter {
        filter_id: PUPPET_WARP_FILTER_ID,
        name: PUPPET_WARP_FILTER_NAME.to_string(),
        enabled: true,
        options: encode_puppet_warp_filter(&PuppetWarpFilter {
            pins: vec![PuppetWarpPin {
                rest: [1.0, 1.0],
                target: [2.0, 2.0],
                angle: Some(0.0),
                ordinal: 0,
            }],
            mode: 1,
            density: 1,
            expansion: 0,
            source: [4, 4],
        })
        .into(),
        ..Default::default()
    };
    assert!(apply_smart_filter(&mut doc, "0", filter, None));
    let after = composite_rgba(&doc);
    assert_ne!(before.data.as_slice(), after.data.as_slice());
    let smart = doc.layers[0].smart_object().expect("smart object");
    assert_eq!(smart.smart_filters.len(), 1);
    assert!(decode_smart_filter(&smart.smart_filters[0]).is_some());
}

#[test]
fn puppet_smart_filter_decodes_only_its_record() {
    let filter = SmartFilter {
        filter_id: PUPPET_WARP_FILTER_ID,
        name: PUPPET_WARP_FILTER_NAME.to_string(),
        enabled: true,
        options: vec![1, 2, 3].into(),
        ..Default::default()
    };
    assert!(decode_smart_filter(&filter).is_none());
}

#[test]
fn puppet_filter_renders_the_unclipped_source() {
    use super::smart_object::{embedded, payload_2x2, smart_layer};
    use pictura_core::{BitDepth, ColorMode, Document, LayerStack, PsdRect};

    let layer = smart_layer(
        "smart",
        PsdRect {
            left: -2,
            top: -2,
            right: 2,
            bottom: 2,
        },
        embedded(payload_2x2([
            [255, 0, 0],
            [0, 255, 0],
            [0, 0, 255],
            [255, 255, 255],
        ])),
        Vec::new(),
    );
    let filter = SmartFilter {
        filter_id: PUPPET_WARP_FILTER_ID,
        name: PUPPET_WARP_FILTER_NAME.to_string(),
        enabled: true,
        options: encode_puppet_warp_filter(&PuppetWarpFilter {
            pins: vec![PuppetWarpPin {
                rest: [1.0, 1.0],
                target: [3.0, 3.0],
                angle: Some(0.0),
                ordinal: 0,
            }],
            mode: 1,
            density: 1,
            expansion: 0,
            source: [4, 4],
        })
        .into(),
        ..Default::default()
    };
    let mut layer = layer;
    let prefix = crate::smart_filter_record(
        &[pictura_codec::FilterStep {
            kind: "gaussian-blur".into(),
            slots: vec![1.0],
            resources: Vec::new(),
        }],
        false,
    )
    .expect("encode a Smart Filter prefix");
    pictura_codec::append_smart_filter(&mut layer, prefix, None).expect("append the prefix");
    let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
    let _cache = crate::layer_source::cache_test_guard();
    let warm = crate::layer_source::filtered_source(&layer, &doc).expect("warm the prefix cache");
    assert_eq!((warm.buffer.width, warm.buffer.height), (2, 2));

    pictura_codec::append_smart_filter(&mut layer, filter, None).expect("append Puppet Warp");
    doc.layers = LayerStack::from_layers(vec![layer.clone()]);

    let so = layer.smart_object().expect("smart object");
    let full = crate::smart_source::render_smart_source(so, &doc, layer.rect, layer.rect)
        .expect("full source");
    let chained = crate::smart_filter::apply_smart_filter_chain(
        &full,
        &so.smart_filters,
        so.smart_filters_enabled,
    );
    let mut expected = PixelBuffer::new(2, 2, chained.channels);
    let source_plane = chained.pixel_count();
    for channel in 0..chained.channels as usize {
        for row in 0..2usize {
            let from = channel * source_plane + (row + 2) * 4 + 2;
            let to = channel * 4 + row * 2;
            expected.data[to..to + 2].copy_from_slice(&chained.data[from..from + 2]);
        }
    }

    let filtered = crate::layer_source::filtered_source(&layer, &doc).expect("filtered source");
    assert_eq!(
        filtered.rect,
        PsdRect {
            left: 0,
            top: 0,
            right: 2,
            bottom: 2,
        }
    );
    assert_eq!(filtered.buffer.data.as_slice(), expected.data.as_slice());
}
