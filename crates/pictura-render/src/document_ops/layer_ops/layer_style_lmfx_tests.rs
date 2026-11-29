//! Photoshop CC's `lmfx` encoding of repeated effects: written for a repeated
//! type, read (with the older Pictura lists) and rendered, and carried by the
//! style commands. A 16x16 white document with an 8x8 red square at `(4, 4)`.

use super::*;
use crate::{resolve_path, resolve_path_mut};
use pictura_core::{BitDepth, ColorMode, PsdRect};
use pictura_testkit::oracle;

fn pixel_layer(name: &str, rect: PsdRect, rgb: [u8; 3]) -> Layer {
    let n = (rect.width() * rect.height()) as usize;
    let mut channels: Vec<Channel> = (0..3)
        .map(|i| Channel {
            id: i,
            data: vec![rgb[i as usize]; n].into(),
        })
        .collect();
    channels.push(Channel {
        id: -1,
        data: vec![255; n].into(),
    });
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.into(),
        rect,
        opacity: 255,
        fill: 255,
        visible: true,
        channels,
        ..Default::default()
    })
}

fn rect(top: i32, left: i32, bottom: i32, right: i32) -> PsdRect {
    PsdRect {
        top,
        left,
        bottom,
        right,
    }
}

/// Backdrop at path `"0"`, the square at `"1"`, a plain layer at `"2"`.
fn doc() -> Document {
    let mut d = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    d.layers = pictura_core::LayerStack::from_layers(vec![
        pixel_layer("Backdrop", rect(0, 0, 16, 16), [255, 255, 255]),
        pixel_layer("Square", rect(4, 4, 12, 12), [255, 0, 0]),
        pixel_layer("Plain", rect(0, 0, 2, 2), [0, 0, 255]),
    ]);
    d
}

fn square(d: &mut Document) -> &mut Layer {
    resolve_path_mut(d, "1").unwrap()
}

fn set(layer: &mut Layer, key: &str, value: f64) {
    assert!(set_layer_style_value(layer, key, value), "{key} = {value}");
}

fn get(layer: &Layer, key: &str) -> f64 {
    layer_style_value(layer, key).unwrap_or_else(|| panic!("{key} unknown"))
}

fn blocks(layer: &Layer) -> Vec<[u8; 4]> {
    layer.extra_blocks().iter().map(|b| b.key).collect()
}

fn top_of(layer: &Layer, key: &[u8; 4]) -> DescValue {
    let data = &layer.extra_block(key).unwrap().data;
    assert_eq!(&data[..4], &[0, 0, 0, 0], "block version 0");
    pictura_codec::read_descriptor(&data[4..]).unwrap()
}

fn list_len(top: &DescValue, key: &[u8]) -> usize {
    match desc_item(top, key) {
        Some(DescValue::List(list)) => list.len(),
        other => panic!("{} is {other:?}", String::from_utf8_lossy(key)),
    }
}

fn block(key: [u8; 4], items: Vec<(Vec<u8>, DescValue)>) -> LayerBlock {
    let mut data = 0u32.to_be_bytes().to_vec();
    data.extend_from_slice(&pictura_codec::write_descriptor(&DescValue::Object {
        name: String::new(),
        class_id: b"null".to_vec(),
        items,
    }));
    LayerBlock {
        key,
        data: data.into(),
    }
}

fn replace_style(layer: &mut Layer, new: Vec<LayerBlock>) {
    pictura_codec::edit_layer(layer, |parts| {
        parts
            .extra_blocks
            .retain(|b| !matches!(&b.key, b"lfx2" | b"lmfx"));
        parts.extra_blocks.extend(new);
    });
}

/// Two switched-on Inner Shadows on the square: opacities `a` then `b`.
fn two_inner_shadows(layer: &mut Layer, a: f64, b: f64) {
    set(layer, "innerShadow.on", 1.0);
    set(layer, "innerShadow.opacity", a);
    assert!(edit_layer_style_instances(layer, "innerShadow", 0, "add"));
    set(layer, "innerShadow#1.opacity", b);
}

/// The composite as packed RGB rows.
fn pixels(d: &Document) -> Vec<[u8; 3]> {
    let out = crate::composite_rgba(d);
    let plane = (out.width * out.height) as usize;
    (0..plane)
        .map(|i| [out.data[i], out.data[plane + i], out.data[2 * plane + i]])
        .collect()
}

#[test]
fn repeated_type_writes_lmfx_and_one_instance_writes_lfx2() {
    let mut d = doc();
    let layer = square(&mut d);
    set(layer, "innerShadow.on", 1.0);
    set(layer, "dropShadow.on", 1.0);
    assert_eq!(blocks(layer), vec![*b"lfx2"]);
    let single = layer.extra_block(b"lfx2").unwrap().data.clone();
    assert!(edit_layer_style_instances(layer, "innerShadow", 0, "add"));
    assert_eq!(blocks(layer), vec![*b"lmfx"]);
    let top = top_of(layer, b"lmfx");
    assert_eq!(list_len(&top, b"innerShadowMulti"), 2);
    assert_eq!(list_len(&top, b"dropShadowMulti"), 1);
    for key in [&b"IrSh"[..], b"DrSh", b"picturaInnerShadowInstances"] {
        assert!(desc_item(&top, key).is_none());
    }
    assert!(edit_layer_style_instances(
        layer,
        "innerShadow",
        1,
        "delete"
    ));
    assert_eq!(blocks(layer), vec![*b"lfx2"]);
    assert_eq!(
        layer.extra_block(b"lfx2").unwrap().data.as_ref(),
        single.as_ref(),
        "back to one instance writes the single-instance block again"
    );
}

#[test]
fn imported_lmfx_is_read_rendered_and_edited() {
    let mut source = doc();
    let layer = square(&mut source);
    set(layer, "stroke.on", 1.0);
    set(layer, "stroke.size", 2.0);
    set(layer, "dropShadow.on", 1.0);
    let top = read_style(layer).unwrap();
    let thin = desc_item(&top, b"FrFX").unwrap().clone();
    let shadow = desc_item(&top, b"DrSh").unwrap().clone();
    set(layer, "stroke.size", 5.0);
    set(layer, "stroke.color", f64::from(0x00ff00));
    let wide = desc_item(&read_style(layer).unwrap(), b"FrFX")
        .unwrap()
        .clone();

    // Photoshop CC's layout, beside a stale `lfx2` the `lmfx` overrides.
    let mut d = doc();
    replace_style(
        square(&mut d),
        vec![
            block(*b"lfx2", vec![(b"FrFX".to_vec(), wide.clone())]),
            block(
                *b"lmfx",
                vec![
                    (b"masterFXSwitch".to_vec(), DescValue::Bool(true)),
                    (b"frameFXMulti".to_vec(), DescValue::List(vec![thin, wide])),
                    (b"DrSh".to_vec(), shadow),
                    (b"numModifyingFX".to_vec(), DescValue::Long(3)),
                ],
            ),
        ],
    );
    let layer = resolve_path(&d, "1").unwrap();
    assert!(has_layer_style(layer));
    assert_eq!(layer_style_instance_count(layer, "stroke"), 2);
    assert_eq!(get(layer, "stroke.size"), 2.0);
    assert_eq!(get(layer, "stroke#1.size"), 5.0);
    assert_eq!(layer_style_instance_count(layer, "dropShadow"), 1);
    let effects = crate::layer_effects::decode_layer_effects(layer);
    assert_eq!(effects.strokes().count(), 2);
    let both = pixels(&d);

    set(square(&mut d), "stroke#1.size", 4.0);
    let layer = resolve_path(&d, "1").unwrap();
    assert_eq!(blocks(layer), vec![*b"lmfx"], "the stale lfx2 is gone");
    let top = top_of(layer, b"lmfx");
    assert_eq!(list_len(&top, b"frameFXMulti"), 2);
    assert!(desc_item(&top, b"numModifyingFX").is_none());
    assert!(edit_layer_style_instances(
        square(&mut d),
        "stroke",
        1,
        "delete"
    ));
    assert_ne!(both, pixels(&d), "the second stroke rendered");
}

#[test]
fn pictura_instance_lists_in_lfx2_still_read() {
    let mut d = doc();
    let layer = square(&mut d);
    set(layer, "innerShadow.on", 1.0);
    let first = desc_item(&read_style(layer).unwrap(), b"IrSh")
        .unwrap()
        .clone();
    replace_style(
        layer,
        vec![block(
            *b"lfx2",
            vec![
                (b"IrSh".to_vec(), first.clone()),
                (
                    b"picturaInnerShadowInstances".to_vec(),
                    DescValue::List(vec![first]),
                ),
            ],
        )],
    );
    assert_eq!(layer_style_instance_count(layer, "innerShadow"), 2);
    assert_eq!(
        crate::layer_effects::decode_layer_effects(layer)
            .inner_shadows()
            .count(),
        2
    );
    set(layer, "innerShadow#1.opacity", 20.0);
    assert_eq!(blocks(layer), vec![*b"lmfx"]);
    let top = top_of(layer, b"lmfx");
    assert_eq!(list_len(&top, b"innerShadowMulti"), 2);
    assert!(desc_item(&top, b"picturaInnerShadowInstances").is_none());
    assert_eq!(get(layer, "innerShadow#1.opacity"), 20.0);
}

#[test]
fn copy_paste_clear_carry_lmfx() {
    let mut d = doc();
    let layer = square(&mut d);
    set(layer, "stroke.on", 1.0);
    assert!(edit_layer_style_instances(layer, "stroke", 0, "add"));
    let style = copy_layer_style(layer).unwrap();
    assert_eq!(paste_layer_style(&mut d, &["2"], &style), 1);
    let target = resolve_path(&d, "2").unwrap();
    assert_eq!(layer_style_instance_count(target, "stroke"), 2);
    assert_eq!(clear_layer_style(&mut d, &["1"]), 1);
    let source = resolve_path(&d, "1").unwrap();
    assert!(!has_layer_style(source));
}

#[test]
fn editing_a_later_lmfx_instance_redraws() {
    let mut d = doc();
    two_inner_shadows(square(&mut d), 60.0, 40.0);
    crate::purge_source_cache();
    let first = pixels(&d);
    set(square(&mut d), "innerShadow#1.opacity", 10.0);
    let edited = pixels(&d);
    crate::purge_source_cache();
    let fresh = pixels(&d);
    assert_ne!(first, edited, "the edit reached the composite");
    assert_eq!(edited, fresh, "the cached composite matches a cold one");
}

#[test]
fn two_instances_survive_psd_and_psd_tools() {
    let mut d = doc();
    two_inner_shadows(square(&mut d), 30.0, 80.0);
    let bytes = pictura_codec::write_psd(&d).unwrap();
    let back = pictura_codec::read_psd(&bytes).unwrap();
    let layer = back.layers.iter().find(|l| l.name == "Square").unwrap();
    assert_eq!(blocks(layer), vec![*b"lmfx"]);
    assert_eq!(get(layer, "innerShadow.opacity"), 30.0);
    assert_eq!(get(layer, "innerShadow#1.opacity"), 80.0);

    if let Err(skip) = oracle::require(oracle::Tool::PsdTools) {
        skip.report();
        return;
    }
    let dir = std::env::temp_dir().join(format!("pictura-render-lmfx-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("instances.psd");
    std::fs::write(&path, &bytes).unwrap();
    let script = r#"
import sys
from psd_tools import PSDImage
psd = PSDImage.open(sys.argv[1], lazy=False)
layer = [l for l in psd if l.name == "Square"][0]
for effect in layer.effects.items:
    print(type(effect).__name__, int(round(float(effect.opacity))))
"#;
    let out = oracle::Command::new("python3")
        .arg("-c")
        .arg(script)
        .arg(&path)
        .output()
        .expect("run python3");
    let _ = std::fs::remove_dir_all(&dir);
    assert!(
        out.status.success(),
        "psd-tools failed:\n{}",
        String::from_utf8_lossy(&out.stderr)
    );
    let stdout = String::from_utf8_lossy(&out.stdout);
    let lines: Vec<&str> = stdout.lines().collect();
    assert_eq!(lines, ["InnerShadow 30", "InnerShadow 80"]);
}
