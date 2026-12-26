use super::*;

fn document() -> Document {
    let mut doc = Document::new(
        40,
        40,
        pictura_core::ColorMode::Rgb,
        pictura_core::BitDepth::Eight,
    );
    let mut channels = Vec::new();
    for id in [0, 1, 2, -1] {
        channels.push(Channel {
            id,
            data: vec![255; 16 * 16].into(),
        });
    }
    doc.layers = pictura_core::LayerStack::from_layers(vec![pictura_codec::layer_from_parts(
        pictura_core::LayerParts {
            rect: pictura_core::PsdRect {
                top: 12,
                left: 12,
                bottom: 28,
                right: 28,
            },
            channels,
            ..Default::default()
        },
    )]);
    doc
}

#[test]
fn repeated_effects_survive_psd_and_psb() {
    for (kind, field, first, second) in [
        ("stroke", "size", 1.0, 9.0),
        ("innerShadow", "distance", 1.0, 4.0),
        ("colorOverlay", "color", 0x123456 as f64, 0x345678 as f64),
        ("gradientOverlay", "angle", 35.0, 90.0),
        ("dropShadow", "distance", 1.0, 9.0),
    ] {
        let mut doc = document();
        let layer = &mut doc.layers[0];
        assert!(set_layer_style_value(layer, &format!("{kind}.on"), 1.0));
        assert!(set_layer_style_value(
            layer,
            &format!("{kind}.{field}"),
            first
        ));
        let before = crate::composite_rgba(&doc).data;
        let layer = &mut doc.layers[0];
        assert!(edit_layer_style_instances(layer, kind, 0, "add"));
        assert!(set_layer_style_value(
            layer,
            &format!("{kind}#1.{field}"),
            second
        ));
        let rendered = crate::composite_rgba(&doc);
        assert_ne!(before, rendered.data, "{kind} repeat should render");
        doc.composite.replace(rendered.clone()).unwrap();
        doc.composite.set_merged_output(true);
        doc.composite.set_signed_merged_alpha(true);
        for bytes in [
            pictura_codec::write_psd(&doc).unwrap(),
            pictura_codec::write_psb(&doc).unwrap(),
        ] {
            let reopened = pictura_codec::read_psd(&bytes).unwrap();
            let layer = &reopened.layers[0];
            assert_eq!(layer_style_instance_count(layer, kind), 2);
            assert_eq!(
                layer_style_value(layer, &format!("{kind}.{field}")),
                Some(first)
            );
            assert_eq!(
                layer_style_value(layer, &format!("{kind}#1.{field}")),
                Some(second)
            );
            assert_eq!(
                reopened.composite.buffer().data,
                rendered.data,
                "{kind} merged image"
            );
            assert_eq!(crate::composite_rgba(&reopened), rendered, "{kind}");
        }
    }
}

#[test]
fn repeat_refuses_unreadable_and_legacy_styles() {
    for key in [*b"lmfx", *b"lrFX", *b"lfx2"] {
        let mut doc = document();
        let layer = &mut doc.layers[0];
        pictura_codec::edit_layer(layer, |parts| {
            parts.extra_blocks.push(LayerBlock {
                key,
                data: vec![1, 2, 3].into(),
            })
        });
        assert!(!edit_layer_style_instances(layer, "dropShadow", 0, "add"));
        assert_eq!(layer.extra_block(&key).unwrap().data.as_ref(), [1, 2, 3]);
    }
}

#[test]
fn repeated_effects_participate_in_render_paths() {
    let mut doc = document();
    let layer = &mut doc.layers[0];
    assert!(set_layer_style_value(layer, "dropShadow.on", 1.0));
    assert!(set_layer_style_value(layer, "dropShadow.distance", 1.0));
    let before = crate::layer_effects::effects_pad(layer);
    assert!(edit_layer_style_instances(layer, "dropShadow", 0, "add"));
    assert!(set_layer_style_value(layer, "dropShadow#1.distance", 16.0));
    assert!(crate::layer_effects::effects_pad(layer) > before);
    assert!(scale_layer_style(layer, 0.5, false));
    assert_eq!(layer_style_value(layer, "dropShadow#1.distance"), Some(8.0));
    assert!(set_layer_style_value(layer, "dropShadow.on", 0.0));
    let first = crate::composite_rgba(&doc).data;
    assert!(set_document_global_light(&mut doc, 90, 30));
    let rendered = crate::composite_rgba(&doc);
    assert_ne!(rendered.data, first);
    assert_eq!(crate::composite_rgba(&doc), rendered);
    let layer = &doc.layers[0];
    let effects = crate::layer_effects::decode_layer_effects(layer);
    assert_eq!(
        crate::layer_effects::style_passes(layer, &doc, &effects).len(),
        1
    );
    let mut exploded = doc.clone();
    assert_eq!(create_style_layers(&mut exploded, "0").len(), 1);
    let mut baked = doc.clone();
    assert!(crate::rasterize_layer_style(&mut baked, "0"));
    assert_eq!(crate::composite_rgba(&baked), rendered);
}

#[test]
fn bevel_texture_round_trips_and_renders() {
    let mut doc = document();
    let layer = &mut doc.layers[0];
    assert!(set_layer_style_value(layer, "bevel.on", 1.0));
    let before = crate::composite_rgba(&doc).data;
    let layer = &mut doc.layers[0];
    assert!(set_layer_style_value(layer, "bevel.textureOn", 1.0));
    assert!(set_layer_style_value(layer, "bevel.textureDepth", 60.0));
    let after = crate::composite_rgba(&doc).data;
    assert_ne!(before, after);
    let reopened = pictura_codec::read_psd(&pictura_codec::write_psd(&doc).unwrap()).unwrap();
    assert_eq!(
        layer_style_value(&reopened.layers[0], "bevel.textureDepth"),
        Some(60.0)
    );
    assert_eq!(crate::composite_rgba(&reopened).data, after);
}

#[test]
fn scaling_positioned_patterns_respects_disabled_effects() {
    let mut doc = document();
    assert!(set_document_layer_style_value(
        &mut doc,
        "0",
        "patternOverlay.on",
        1.0
    ));
    let layer = &mut doc.layers[0];
    for (field, value) in [
        ("patternOverlay.on", 0.0),
        ("patternOverlay.phaseX", 40.0),
        ("bevel.on", 1.0),
        ("bevel.textureOn", 1.0),
        ("bevel.textureLink", 0.0),
        ("bevel.textureDepth", 60.0),
        ("bevel.phaseX", -16.0),
        ("bevel.phaseY", 24.0),
    ] {
        assert!(set_layer_style_value(layer, field, value));
    }
    assert_eq!(scale_layer_effects(&mut doc, &["0"], 50.0), 1);
    let layer = &mut doc.layers[0];
    assert_eq!(layer_style_value(layer, "bevel.textureScale"), Some(50.0));
    assert_eq!(layer_style_value(layer, "bevel.phaseX"), Some(-8.0));
    assert_eq!(layer_style_value(layer, "bevel.phaseY"), Some(12.0));
    assert!(set_layer_style_value(layer, "bevel.textureOn", 0.0));
    scale_layer_effects(&mut doc, &["0"], 50.0);
    let layer = &doc.layers[0];
    assert_eq!(
        layer_style_value(layer, "patternOverlay.phaseX"),
        Some(40.0)
    );
    assert_eq!(layer_style_value(layer, "bevel.phaseX"), Some(-8.0));

    crate::resize_document_with_styles(&mut doc, 20, 20, pictura_ops::Resample::Nearest, true)
        .unwrap();
    let layer = &doc.layers[0];
    assert_eq!(layer_style_value(layer, "patternOverlay.on"), Some(0.0));
    assert_eq!(layer_style_value(layer, "patternOverlay.scale"), Some(50.0));
    assert_eq!(
        layer_style_value(layer, "patternOverlay.phaseX"),
        Some(20.0)
    );
    assert_eq!(layer_style_value(layer, "bevel.textureOn"), Some(0.0));
    assert_eq!(layer_style_value(layer, "bevel.textureScale"), Some(25.0));
    assert_eq!(layer_style_value(layer, "bevel.phaseX"), Some(-4.0));
    assert_eq!(layer_style_value(layer, "bevel.phaseY"), Some(6.0));
    assert_eq!(layer_style_value(layer, "bevel.textureDepth"), Some(60.0));
    assert_eq!(layer_style_value(layer, "bevel.textureLink"), Some(0.0));
}

#[test]
fn style_pattern_phase_round_trips_and_resets() {
    for effect in ["patternOverlay", "bevel"] {
        let mut doc = document();
        let key = |name: &str| format!("{effect}.{name}");
        assert!(set_document_layer_style_value(
            &mut doc,
            "0",
            &key("on"),
            1.0
        ));
        let layer = &mut doc.layers[0];
        let (scale, link) = if effect == "bevel" {
            assert!(set_layer_style_value(layer, "bevel.textureOn", 1.0));
            (key("textureScale"), key("textureLink"))
        } else {
            (key("scale"), key("link"))
        };
        assert!(set_layer_style_value(layer, &scale, 75.0));
        let anchored = crate::composite_rgba(&doc).data;
        let layer = &mut doc.layers[0];
        assert!(!set_layer_style_value(layer, &key("phaseX"), 0.0));
        assert!(set_layer_style_value(layer, &key("phaseX"), 5.0));
        assert!(set_layer_style_value(layer, &key("phaseY"), -9.0));
        let moved = crate::composite_rgba(&doc).data;
        assert_ne!(moved, anchored, "{effect}");
        let bytes = pictura_codec::write_psd(&doc).unwrap();
        let mut reopened = pictura_codec::read_psd(&bytes).unwrap();
        assert_eq!(crate::composite_rgba(&reopened).data, moved);
        let layer = &mut reopened.layers[0];
        assert_eq!(layer_style_value(layer, &key("phaseX")), Some(5.0));
        assert_eq!(layer_style_value(layer, &key("phaseY")), Some(-9.0));
        assert!(set_layer_style_value(layer, &key("phaseX"), 0.0));
        assert!(set_layer_style_value(layer, &key("phaseY"), 0.0));
        assert_eq!(layer_style_value(layer, &scale), Some(75.0));
        assert_eq!(crate::composite_rgba(&reopened).data, anchored);

        assert!(set_layer_style_value(&mut reopened.layers[0], &link, 0.0));
        let unlinked = crate::composite_rgba(&reopened).data;
        assert_ne!(unlinked, anchored, "{effect}");
        let layer = &mut reopened.layers[0];
        let (left, top) = (layer.rect.left, layer.rect.top);
        assert!(set_layer_style_value(
            layer,
            &key("phaseX"),
            f64::from(left)
        ));
        assert!(set_layer_style_value(layer, &key("phaseY"), f64::from(top)));
        assert_eq!(crate::composite_rgba(&reopened).data, anchored, "{effect}");
    }
}

#[test]
fn repeated_gradient_edits_its_own_stops() {
    let mut doc = document();
    let layer = &mut doc.layers[0];
    assert!(set_layer_style_value(layer, "gradientOverlay.on", 1.0));
    let opening = layer_style_gradient(layer, "gradientOverlay.gradient");
    assert!(edit_layer_style_instances(
        layer,
        "gradientOverlay",
        0,
        "add"
    ));
    let replacement = "0:102030 4096:405060";
    assert!(set_layer_style_gradient(
        layer,
        "gradientOverlay#1.gradient",
        replacement
    ));
    assert_eq!(
        layer_style_gradient(layer, "gradientOverlay.gradient"),
        opening
    );
    assert_eq!(
        layer_style_gradient(layer, "gradientOverlay#1.gradient").as_deref(),
        Some(replacement)
    );
}
