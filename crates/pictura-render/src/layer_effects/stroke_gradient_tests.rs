//! A gradient stroke's region build generates only the gradient it samples
//! (#1952), and its samples match the whole build's.

use super::*;
use crate::layer_effects::EffectColor;
use crate::tests::{doc, full, rect, solid};

const FIXTURE: &[u8] = include_bytes!("../../../pictura-codec/tests/fixtures/stroke_gradient.psd");

fn gradient_stroke(align: bool) -> Stroke {
    let d = pictura_codec::read_psd(FIXTURE).expect("stroke_gradient.psd parses");
    let layer = d
        .layers
        .iter()
        .find(|l| l.name == "Stroked")
        .expect("Stroked layer");
    let mut stroke = decode_stroke(layer).expect("decodes the authored gradient stroke");
    match &mut stroke.fill {
        StrokeFill::Gradient {
            align_with_layer, ..
        } => *align_with_layer = align,
        other => panic!("expected a gradient fill, got {other:?}"),
    }
    stroke
}

fn build(
    layer: &Layer,
    d: &Document,
    stroke: &Stroke,
    region: Option<PsdRect>,
) -> (EffectPass, u64) {
    let before = crate::fill::GRADIENT_SAMPLES.with(|n| n.get());
    let canvas = full(d.width, d.height);
    let mut passes = build_stroke(
        layer,
        d,
        stroke,
        BuildRegion {
            region,
            mask_clip: canvas,
        },
        None,
    );
    let generated = crate::fill::GRADIENT_SAMPLES.with(|n| n.get()) - before;
    assert_eq!(passes.len(), 1, "one stroke pass");
    (passes.remove(0), generated)
}

fn sample(pass: &EffectPass, x: i32, y: i32) -> (u32, [u8; 3]) {
    let w = pass.rect.width() as usize;
    let n = w * pass.rect.height() as usize;
    let i = (y - pass.rect.top) as usize * w + (x - pass.rect.left) as usize;
    let EffectColor::PerPixel(rgb) = &pass.color else {
        panic!("a gradient stroke is per-pixel");
    };
    let alpha = pass.alpha[i];
    let color = if alpha > 0.0 {
        [rgb.data[i], rgb.data[n + i], rgb.data[2 * n + i]]
    } else {
        [0; 3]
    };
    (alpha.to_bits(), color)
}

// [epb_gradient]
#[test]
fn a_region_build_generates_only_its_gradient() {
    let (w, h) = (1200, 900);
    let layer = solid(
        "stroked",
        rect(100, 150, 700, 1000),
        (0, 0, 0),
        255,
        BlendMode::Normal,
        255,
    );
    let d = doc(w, h, vec![layer.clone()]);
    let view = rect(60, 110, 260, 330);
    for align in [true, false] {
        let stroke = gradient_stroke(align);
        let (whole, _) = build(&layer, &d, &stroke, None);
        let (part, generated) = build(&layer, &d, &stroke, Some(view));
        assert!(
            generated <= (view.width() * view.height()) as u64,
            "align={align}: a region build generated {generated} gradient samples"
        );
        let mut stroked = 0;
        for y in part.rect.top..part.rect.bottom {
            for x in part.rect.left..part.rect.right {
                let got = sample(&part, x, y);
                stroked += usize::from(got.0 != 0);
                assert_eq!(got, sample(&whole, x, y), "align={align} ({x},{y})");
            }
        }
        assert!(stroked > 0, "align={align}: the view meets the stroke");
    }
}
