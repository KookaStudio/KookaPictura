//! The Light adjustment layer (#1517) composites like a direct apply, a mask
//! gates it, and an undecodable `PkLt` block applies nothing.

use super::*;
use pictura_core::LightParams;

fn light_params() -> LightParams {
    LightParams {
        exposure: 1.0,
        shadows: 40.0,
        ..Default::default()
    }
}

fn backdrop() -> Vec<Layer> {
    vec![
        solid(
            "base",
            full(4, 2),
            (30, 90, 210),
            255,
            BlendMode::Normal,
            255,
        ),
        solid(
            "patch",
            rect(0, 0, 2, 2),
            (200, 140, 20),
            255,
            BlendMode::Normal,
            255,
        ),
    ]
}

fn light_layer(data: Vec<u8>, mask: Option<LayerMask>) -> Layer {
    adjustment_layer("Light", *b"PkLt", data, 255, mask)
}

#[test]
fn light_layer_composites_like_direct_apply() {
    let encoded = pictura_codec::encode_light(&light_params()).data.to_vec();
    let mut layers = backdrop();
    layers.push(light_layer(encoded.clone(), None));
    let out = composite_rgba(&doc(4, 2, layers));
    let mut flat = composite_rgba(&doc(4, 2, backdrop()));
    pictura_adjust::apply(&Adjustment::Light(light_params()), &mut flat).unwrap();
    for y in 0..2 {
        for x in 0..4 {
            let (got, want) = (rgb(&out, x, y), rgb(&flat, x, y));
            for c in 0..3 {
                let d = i16::from(got[c]) - i16::from(want[c]);
                assert!(d.abs() <= 1, "at {x},{y}.{c}: got {got:?} want {want:?}");
            }
        }
    }

    let plain = composite_rgba(&doc(4, 2, backdrop()));
    let black = LayerMask {
        rect: full(4, 2),
        default_color: 0,
        disabled: false,
        flags: 0,
        data: Some(vec![0; 8].into()),
        ..Default::default()
    };
    let mut layers = backdrop();
    layers.push(light_layer(encoded, Some(black)));
    let masked = composite_rgba(&doc(4, 2, layers));
    assert_eq!(
        masked.data, plain.data,
        "a black mask hides the Light layer"
    );
}

#[test]
fn light_malformed_block_composites_as_nothing() {
    let mut version_two = pictura_codec::encode_light(&light_params()).data.to_vec();
    version_two[1] = 2;
    let truncated = version_two[..9].to_vec();
    let plain = composite_rgba(&doc(4, 2, backdrop()));
    for data in [version_two, truncated] {
        let mut layers = backdrop();
        layers.push(light_layer(data, None));
        assert_eq!(composite_rgba(&doc(4, 2, layers)).data, plain.data);
    }
}

#[test]
fn clarity_dehaze_composite() {
    let params = pictura_core::ClarityDehazeParams {
        clarity: 70,
        dehaze: 45,
    };
    let block = pictura_codec::encode_clarity_dehaze(params);
    let render = |mask| {
        let mut layers = backdrop();
        layers.push(adjustment_layer(
            "Haze",
            block.key,
            block.data.to_vec(),
            255,
            mask,
        ));
        composite_rgba(&doc(4, 2, layers))
    };
    let plain = composite_rgba(&doc(4, 2, backdrop()));
    let mut expected = plain.clone();
    pictura_adjust::apply(&Adjustment::ClarityDehaze(params), &mut expected).unwrap();
    assert_ne!(expected.data, plain.data);
    assert_eq!(render(None).data, expected.data);
    let black = LayerMask {
        rect: full(4, 2),
        data: Some(vec![0; 8].into()),
        ..Default::default()
    };
    assert_eq!(render(Some(black)).data, plain.data);
}
