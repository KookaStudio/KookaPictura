use super::*;

#[test]
fn stroke_on_an_opaque_canvas_builds_no_pass() {
    let mut layer = solid(
        "Opaque",
        full(120, 120),
        (255, 0, 0),
        255,
        BlendMode::Normal,
        255,
    );
    assert!(crate::set_layer_style_value(&mut layer, "stroke.on", 1.0));
    assert!(crate::set_layer_style_value(
        &mut layer,
        "stroke.size",
        20.0
    ));
    let d = doc(120, 120, vec![layer.clone()]);
    let effects = crate::layer_source::decoded_effects(&layer);
    let passes = crate::layer_effects::build_layer_passes(&layer, &d, &effects, None, None);
    assert!(
        passes.above.is_empty(),
        "a clipped stroke on an opaque canvas paints no band"
    );
    let plain = solid(
        "Opaque",
        full(120, 120),
        (255, 0, 0),
        255,
        BlendMode::Normal,
        255,
    );
    assert_eq!(
        composite_rgba(&d),
        composite_rgba(&doc(120, 120, vec![plain]))
    );
}

// --- Gradient and pattern fill sources -------------------------------------

/// A stroked 3x3 red layer at `(3, 3)` over a white backdrop on the 8x8
/// pattern-fixture document (which carries the 2x2 `pictura-pattern`).
pub(super) fn pattern_stroke_doc(id: &str, link: bool) -> Document {
    let mut layer = solid(
        "Stroked",
        rect(3, 3, 6, 6),
        (255, 0, 0),
        255,
        BlendMode::Normal,
        255,
    );
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.extra_blocks = vec![pattern_stroke_block(id, link)]
    });
    let mut d = pattern_fixture_doc();
    let backdrop = solid(
        "Backdrop",
        full(8, 8),
        (255, 255, 255),
        255,
        BlendMode::Normal,
        255,
    );
    d.layers = pictura_core::LayerStack::from_layers(vec![backdrop, layer]);
    d
}

#[test]
fn gradient_stroke_paints_the_band_and_leaves_the_interior() {
    let out = compose_stroke(stroke_layer(Some(gradient_stroke_block(true, true))));
    let plain = plain_stroke();
    let (x0, y0, x1, y1) = content();
    for y in y0..y1 {
        for x in x0..x1 {
            assert_eq!(px(&out, x, y), px(&plain, x, y), "interior ({x},{y})");
        }
    }
    // The ring outside the content varies along the gradient direction.
    let mut colors = std::collections::BTreeSet::new();
    for y in 2..10u32 {
        for x in 2..10u32 {
            if (x0..x1).contains(&x) && (y0..y1).contains(&y) {
                continue;
            }
            let c = rgb(&out, x, y);
            if c != [255, 255, 255] {
                colors.insert(c);
            }
        }
    }
    assert!(
        colors.len() >= 2,
        "the gradient band varies, not one flat tint: {colors:?}"
    );
    // Beyond the content padded by 2 on a 12x12 canvas is byte-identical.
    assert_eq!(rgb(&out, 0, 0), [255, 255, 255]);
    assert_eq!(px(&out, 0, 0), px(&plain, 0, 0));
}

#[test]
fn gradient_align_flag_moves_the_origin() {
    let aligned = compose_stroke(stroke_layer(Some(gradient_stroke_block(true, true))));
    let unaligned = compose_stroke(stroke_layer(Some(gradient_stroke_block(false, true))));
    assert_ne!(
        aligned, unaligned,
        "the align flag moves the gradient origin"
    );
}

#[test]
fn pattern_stroke_tiles_the_band_and_shows_the_authored_tile() {
    let out = composite_rgba(&pattern_stroke_doc("pictura-pattern", false));
    let mut band = std::collections::BTreeSet::new();
    for y in 0..8u32 {
        for x in 0..8u32 {
            band.insert(rgb(&out, x, y));
        }
    }
    // The resolved 2x2 tile contributes colours the red content cannot. White is
    // the backdrop, so it is not evidence of the tile.
    assert!(
        band.contains(&[0, 255, 0]) || band.contains(&[0, 0, 255]),
        "the authored pattern resolves in the band: {band:?}"
    );
    // An unknown id falls back to the shipped grey placeholder, not a no-op.
    let grey = composite_rgba(&pattern_stroke_doc("missing-pattern", false));
    assert!(
        (0..8u32).any(|y| (0..8u32).any(|x| rgb(&grey, x, y) == [128, 128, 128])),
        "an unknown pattern id renders the grey placeholder"
    );
}

#[test]
fn cropped_pattern_stroke_matches_its_content_support() {
    let make = |canvas_sized: bool| {
        let mut layer = if canvas_sized {
            let mut layer = solid(
                "Stroked",
                full(8, 8),
                (255, 0, 0),
                0,
                BlendMode::Normal,
                255,
            );
            {
                let alpha = layer
                    .channels_mut()
                    .iter_mut()
                    .find(|c| c.id == -1)
                    .expect("alpha plane");
                let data = alpha.data.as_mut_slice();
                for y in 3..6 {
                    for x in 3..6 {
                        data[y * 8 + x] = 255;
                    }
                }
            }
            layer
        } else {
            solid(
                "Stroked",
                rect(3, 3, 6, 6),
                (255, 0, 0),
                255,
                BlendMode::Normal,
                255,
            )
        };
        pictura_codec::edit_layer(layer.as_mut(), |parts| {
            parts.extra_blocks = vec![pattern_stroke_block("pictura-pattern", false)]
        });
        let mut d = pattern_fixture_doc();
        let backdrop = solid(
            "Backdrop",
            full(8, 8),
            (255, 255, 255),
            255,
            BlendMode::Normal,
            255,
        );
        d.layers = pictura_core::LayerStack::from_layers(vec![backdrop, layer]);
        composite_rgba(&d)
    };
    assert_eq!(make(true), make(false));
}

#[test]
fn pattern_link_flag_moves_the_anchor() {
    let unlinked = composite_rgba(&pattern_stroke_doc("pictura-pattern", false));
    let linked = composite_rgba(&pattern_stroke_doc("pictura-pattern", true));
    assert_ne!(unlinked, linked, "the pattern anchor follows the link flag");
}
