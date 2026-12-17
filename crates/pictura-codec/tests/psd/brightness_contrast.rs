//! Brightness/Contrast in `brit` and `CgEd`, as Photoshop stores them (#1871).

use pictura_codec::{
    decode_adjustment, encode_brightness_contrast, encode_brightness_contrast_legacy, read_psd,
    write_psd, DescValue,
};
use pictura_core::{
    Adjustment, AdjustmentData, BitDepth, BrightnessContrastParams, Channel, ColorMode, Document,
    Layer, LayerBlock, LayerParts, LayerStack, PsdRect,
};

fn layer(adjustment: AdjustmentData, extra_blocks: Vec<LayerBlock>) -> Layer {
    pictura_codec::layer_from_parts(LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 2,
            right: 2,
        },
        channels: [0, 1, 2, -1]
            .into_iter()
            .map(|id| Channel {
                id,
                data: vec![90; 4].into(),
            })
            .collect(),
        adjustment: Some(adjustment),
        extra_blocks,
        ..Default::default()
    })
}

fn save(layer: Layer) -> Vec<u8> {
    let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![layer]);
    write_psd(&doc).unwrap()
}

fn params(layer: &Layer) -> BrightnessContrastParams {
    match layer.adjustment().and_then(decode_adjustment) {
        Some(Adjustment::BrightnessContrast(p)) => p,
        other => panic!("not Brightness/Contrast: {other:?}"),
    }
}

fn bc(brightness: i16, contrast: i16, use_legacy: bool) -> BrightnessContrastParams {
    BrightnessContrastParams {
        brightness,
        contrast,
        use_legacy,
    }
}

/// Each `8BIM<key>` tagged block in `bytes`, in file order, with its payload.
fn tagged(bytes: &[u8], keys: &[&[u8; 4]]) -> Vec<([u8; 4], Vec<u8>)> {
    let mut found = Vec::new();
    for at in 0..bytes.len().saturating_sub(12) {
        if &bytes[at..at + 4] != b"8BIM" {
            continue;
        }
        let key: [u8; 4] = bytes[at + 4..at + 8].try_into().unwrap();
        if keys.contains(&&key) {
            let len = u32::from_be_bytes(bytes[at + 8..at + 12].try_into().unwrap()) as usize;
            found.push((key, bytes[at + 12..at + 12 + len].to_vec()));
        }
    }
    found
}

fn cged_block(items: Vec<(Vec<u8>, DescValue)>) -> LayerBlock {
    LayerBlock {
        key: *b"CgEd",
        data: pictura_codec::write_descriptor(&DescValue::Object {
            name: String::new(),
            class_id: b"null".to_vec(),
            items,
        })
        .into(),
    }
}

#[test]
fn cged_brightness_contrast_reads_values_and_flag() {
    for legacy in [false, true] {
        let cged = cged_block(vec![
            (b"Vrsn".to_vec(), DescValue::Long(1)),
            (b"Brgh".to_vec(), DescValue::Long(-40)),
            (b"Cntr".to_vec(), DescValue::Long(29)),
            (b"means".to_vec(), DescValue::Long(127)),
            (b"useLegacy".to_vec(), DescValue::Bool(legacy)),
        ]);
        // Photoshop's form: a zeroed `brit` and then `CgEd`.
        let zeroed = AdjustmentData {
            key: *b"brit",
            data: vec![0; 8].into(),
        };
        let back = read_psd(&save(layer(zeroed, vec![cged]))).unwrap();
        let read = &back.layers[0];
        assert_eq!(params(read), bc(-40, 29, legacy));
        assert_eq!(read.adjustment().unwrap().key, *b"CgEd");
        assert!(read.extra_blocks().iter().all(|b| b.key != *b"CgEd"));
    }
}

/// A stray `brit` beside a `CgEd` layer (a writer that lists `CgEd` first)
/// is dropped on read, so a save writes one `brit` and one `CgEd`.
#[test]
fn cged_layer_keeps_one_brit_through_a_round_trip() {
    let normal = encode_brightness_contrast(40, 20);
    let stray = LayerBlock {
        key: *b"brit",
        data: vec![0; 8].into(),
    };
    let back = read_psd(&save(layer(normal, vec![stray]))).unwrap();
    let read = back.layers[0].clone();
    assert_eq!(read.adjustment().unwrap().key, *b"CgEd");
    assert!(read.extra_blocks().iter().all(|b| b.key != *b"brit"));
    let blocks = tagged(&save(read), &[b"brit", b"CgEd"]);
    let keys: Vec<[u8; 4]> = blocks.iter().map(|(k, _)| *k).collect();
    assert_eq!(keys, [*b"brit", *b"CgEd"]);
}

#[test]
fn brit_only_brightness_contrast_reads_as_legacy() {
    let brit = AdjustmentData {
        key: *b"brit",
        data: vec![0, 35, 0, 0, 0, 127, 0, 0].into(),
    };
    let back = read_psd(&save(layer(brit, Vec::new()))).unwrap();
    assert_eq!(params(&back.layers[0]), bc(35, 0, true));
}

#[test]
fn modern_brightness_contrast_writes_zeroed_brit_and_cged() {
    let bytes = save(layer(encode_brightness_contrast(40, 20), Vec::new()));
    let blocks = tagged(&bytes, &[b"brit", b"CgEd"]);
    assert_eq!(blocks.len(), 2, "{blocks:?}");
    assert_eq!(blocks[0], (*b"brit", vec![0; 8]));
    assert_eq!(blocks[1].0, *b"CgEd");
    let obj = pictura_codec::read_descriptor(&blocks[1].1).unwrap();
    let DescValue::Object {
        items, class_id, ..
    } = obj
    else {
        panic!("a descriptor object");
    };
    assert_eq!(class_id, b"null");
    let item = |key: &[u8]| items.iter().find(|(k, _)| k == key).map(|(_, v)| v.clone());
    assert_eq!(item(b"Brgh"), Some(DescValue::Long(40)));
    assert_eq!(item(b"Cntr"), Some(DescValue::Long(20)));
    assert_eq!(item(b"useLegacy"), Some(DescValue::Bool(false)));
    assert_eq!(
        params(&read_psd(&bytes).unwrap().layers[0]),
        bc(40, 20, false)
    );
}

#[test]
fn legacy_brightness_contrast_writes_brit_only() {
    let bytes = save(layer(
        encode_brightness_contrast_legacy(-28, 75),
        Vec::new(),
    ));
    let blocks = tagged(&bytes, &[b"brit", b"CgEd"]);
    assert_eq!(blocks.len(), 1, "{blocks:?}");
    assert_eq!(blocks[0].0, *b"brit");
    assert_eq!(&blocks[0].1[0..4], &[0xff, 0xe4, 0, 75]);
    assert_eq!(
        params(&read_psd(&bytes).unwrap().layers[0]),
        bc(-28, 75, true)
    );
}

#[test]
fn photoshop_brightness_contrast_layers_decode() {
    let Some(dir) = std::env::var_os("PICTURA_BC_CORPUS") else {
        eprintln!("SKIP: PICTURA_BC_CORPUS is not set");
        return;
    };
    let Ok(bytes) = std::fs::read(std::path::Path::new(&dir).join("bc-layers.psd")) else {
        eprintln!("SKIP: no bc-layers.psd under PICTURA_BC_CORPUS");
        return;
    };
    let doc = read_psd(&bytes).unwrap();
    let find = |name: &str| {
        doc.layers
            .iter()
            .find(|l| l.name == name)
            .unwrap_or_else(|| panic!("layer {name}"))
    };
    assert_eq!(params(find("Brightness/Contrast 1")), bc(0, 29, false));
    assert_eq!(
        params(find("Brightness/Contrast 2 LEGACY")),
        bc(35, 0, true)
    );
}
