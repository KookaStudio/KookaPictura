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
    };
    assert!(decode_smart_filter(&filter).is_none());
}
