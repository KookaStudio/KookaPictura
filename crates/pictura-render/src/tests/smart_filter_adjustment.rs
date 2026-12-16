use super::*;
use pictura_codec::{encode_pictura_filter, FilterStep, PICTURA_FILTER_ID};
use pictura_core::{
    ShadowsHighlightsOptions, ShadowsHighlightsParams, SmartFilter, VariationsBand,
    VariationsParams,
};

fn params() -> ShadowsHighlightsParams {
    ShadowsHighlightsParams {
        shadows_amount: 60.0,
        highlights_amount: 20.0,
        local: Some(ShadowsHighlightsOptions {
            shadows_radius: 3.0,
            highlights_radius: 3.0,
            ..ShadowsHighlightsOptions::FACTORY
        }),
    }
}

fn variations() -> VariationsParams {
    VariationsParams {
        shadows: VariationsBand {
            color: [0.0, 10.0, 0.0],
            lightness: 5.0,
        },
        midtones: VariationsBand {
            color: [25.0, -10.0, 0.0],
            lightness: -5.0,
        },
        highlights: VariationsBand {
            color: [0.0, 0.0, -15.0],
            lightness: 10.0,
        },
        saturation: 20.0,
    }
}

fn step(slots: Vec<f64>) -> FilterStep {
    FilterStep {
        kind: "shadows-highlights".into(),
        slots,
        ..Default::default()
    }
}

fn variations_step(slots: Vec<f64>) -> FilterStep {
    FilterStep {
        kind: "variations".into(),
        slots,
        ..Default::default()
    }
}

fn raw_record(steps: &[FilterStep], gallery: bool) -> SmartFilter {
    SmartFilter {
        filter_id: PICTURA_FILTER_ID,
        name: "x".into(),
        enabled: true,
        options: encode_pictura_filter(steps, gallery).into(),
        ..Default::default()
    }
}

/// A 16x16 gradient, dark to light, whose right half is partly transparent.
fn translucent() -> PixelBuffer {
    let plane = 256;
    let mut data = vec![0u8; 4 * plane];
    for i in 0..plane {
        let (x, y) = (i % 16, i / 16);
        data[i] = (x * 16) as u8;
        data[plane + i] = (y * 12) as u8;
        data[2 * plane + i] = ((x + y) * 7) as u8;
        data[3 * plane + i] = if x < 8 { 255 } else { 90 };
    }
    PixelBuffer {
        width: 16,
        height: 16,
        channels: 4,
        data: data.into(),
    }
}

/// `base` adjusted destructively, as a raster layer.
fn destructive(base: &PixelBuffer, adjustment: &Adjustment) -> Vec<u8> {
    let plane = 256;
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 16,
        right: 16,
    };
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect,
        ..Default::default()
    });
    for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
        layer.channels_mut().push(Channel {
            id,
            data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
        });
    }
    apply_adjustment_region_with_native(
        &mut layer,
        adjustment,
        None,
        rect,
        None,
        ColorBalanceMode::Rgb,
        false,
    )
    .expect("applies");
    let mut out = Vec::new();
    for id in [0i16, 1, 2, -1] {
        out.extend_from_slice(&layer.channels().iter().find(|c| c.id == id).unwrap().data);
    }
    out
}

#[test]
fn shadow_highlight_record_matches_destructive_apply() {
    let base = translucent();
    let record = smart_filter_record(&[step(params().to_slots().to_vec())], false).expect("record");
    assert_eq!(record.name, "Shadows/Highlights");
    assert!(matches!(
        decode_smart_filter(&record),
        Some(SmartFilterOp::Adjustment(_))
    ));
    let out = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_ne!(out.data.to_vec(), base.data.to_vec(), "the shadows lift");
    assert_eq!(
        out.data.to_vec(),
        destructive(&base, &Adjustment::ShadowsHighlights(params()))
    );
}

#[test]
fn bad_adjustment_step_is_undecodable() {
    let short = raw_record(&[step(params().to_slots()[..10].to_vec())], false);
    assert!(decode_smart_filter(&short).is_none());
    let gallery = raw_record(&[step(params().to_slots().to_vec())], true);
    assert!(decode_smart_filter(&gallery).is_none());
    assert!(smart_filter_record(&[step(vec![0.0; 3])], false).is_none());
}

#[test]
fn variations_record_matches_destructive_apply() {
    let base = translucent();
    let record = smart_filter_record(&[variations_step(variations().to_slots().to_vec())], false)
        .expect("record");
    assert_eq!(record.name, "Variations");
    assert!(matches!(
        decode_smart_filter(&record),
        Some(SmartFilterOp::Adjustment(_))
    ));
    let out = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_ne!(out.data.to_vec(), base.data.to_vec(), "the variation shows");
    assert_eq!(
        out.data.to_vec(),
        destructive(&base, &Adjustment::Variations(variations()))
    );
}

#[test]
fn variations_record_respects_grayscale_mode() {
    let base = translucent();
    let record = smart_filter_record(&[variations_step(variations().to_slots().to_vec())], false)
        .expect("record");
    let rgb = apply_smart_filter_chain_in_mode(
        &base,
        std::slice::from_ref(&record),
        true,
        ColorBalanceMode::Rgb,
    );
    let gray = apply_smart_filter_chain_in_mode(
        &base,
        std::slice::from_ref(&record),
        true,
        ColorBalanceMode::Grayscale,
    );
    assert_ne!(rgb.data.to_vec(), gray.data.to_vec());
}

#[test]
fn bad_variations_step_is_undecodable() {
    let short = raw_record(
        &[variations_step(variations().to_slots()[..12].to_vec())],
        false,
    );
    assert!(decode_smart_filter(&short).is_none());
    let mut out_of_range = variations().to_slots().to_vec();
    out_of_range[12] = 101.0;
    assert!(decode_smart_filter(&raw_record(&[variations_step(out_of_range)], false)).is_none());
    let gallery = raw_record(&[variations_step(variations().to_slots().to_vec())], true);
    assert!(decode_smart_filter(&gallery).is_none());
}
