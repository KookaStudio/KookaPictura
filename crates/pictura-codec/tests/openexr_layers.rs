//! OpenEXR files that hold several images (#2068): each part and channel group
//! opens as a layer. The fixtures are written by
//! `scripts/generate-exr-fixtures.py`.

use std::path::PathBuf;

use pictura_codec::{decode_exr, decode_exr_document, ExrDocument, ImageBudget, PsdError};
use pictura_core::{BitDepth, ColorMode, Document, Layer, PsdRect, Samples};

fn fixture(name: &str) -> Vec<u8> {
    std::fs::read(
        PathBuf::from(env!("CARGO_MANIFEST_DIR"))
            .join("tests/fixtures/exr")
            .join(name),
    )
    .expect("read fixture")
}

fn decode(name: &str, budget: ImageBudget) -> Result<ExrDocument, PsdError> {
    decode_exr_document(&fixture(name), "file", budget)
}

fn open(name: &str) -> ExrDocument {
    decode(name, ImageBudget::default()).unwrap_or_else(|e| panic!("{name}: {e}"))
}

/// The generator's formula, in data-window coordinates.
fn rgb(x: usize, y: usize) -> [f32; 3] {
    [
        x as f32 * 0.25,
        y as f32 * 0.125 - 0.25,
        (x + y) as f32 / 16.0,
    ]
}

fn names(doc: &Document) -> Vec<&str> {
    let layers = doc.layers.as_slice().iter();
    layers.map(|layer| layer.name.as_str()).collect()
}

fn plane(layer: &Layer, id: i16) -> Vec<f32> {
    let native = layer.source_channels.as_ref().expect("native channels");
    assert_eq!(native.depth, BitDepth::ThirtyTwo);
    let found = native.planes.iter().find(|(found, _)| *found == id);
    match &found.expect("the channel").1 {
        Samples::F32(samples) => samples.to_vec(),
        _ => panic!("expected 32-bit samples"),
    }
}

/// `layer` holds `want(x, y)` within `tolerance`, as colour and alpha.
fn assert_layer(layer: &Layer, tolerance: f32, want: impl Fn(usize, usize) -> [f32; 4]) {
    let (width, height) = (layer.rect.width() as usize, layer.rect.height() as usize);
    let planes = [0, 1, 2, -1].map(|id| plane(layer, id));
    for (c, plane) in planes.iter().enumerate() {
        assert_eq!(plane.len(), width * height, "{}", layer.name);
        for (i, got) in plane.iter().enumerate() {
            let (x, y) = (i % width, i / width);
            assert!(
                (got - want(x, y)[c]).abs() <= tolerance,
                "{} channel {c} at ({x}, {y}): {got} for {:?}",
                layer.name,
                want(x, y)
            );
        }
    }
}

fn formula(x: usize, y: usize) -> [f32; 4] {
    let [r, g, b] = rgb(x, y);
    [r, g, b, 1.0]
}

fn covered(x: usize, y: usize) -> [f32; 4] {
    let [r, g, b] = rgb(x, y);
    [r, g, b, (x % 4 + 1) as f32 / 4.0]
}

fn gray(x: usize, y: usize) -> [f32; 4] {
    let v = rgb(x, y)[0];
    [v, v, v, 1.0]
}

/// The document's merged red samples.
fn merged_red(doc: &Document) -> Vec<f32> {
    let planes = doc.source.planes().as_ref().expect("native planes");
    let Samples::F32(samples) = &planes.samples else {
        panic!("expected 32-bit native planes");
    };
    samples.to_vec()[..(doc.width * doc.height) as usize].to_vec()
}

#[test]
fn exr_opens_parts_as_layers() {
    let image = open("parts.exr");
    let doc = &image.doc;
    assert_eq!((doc.width, doc.height, doc.mode), (16, 12, ColorMode::Rgb));
    assert_eq!(names(doc), ["beauty", "small", "wide", "light.glow"]);
    let layers = doc.layers.as_slice();
    let visible: Vec<bool> = layers.iter().map(|l| l.visible).collect();
    assert_eq!(visible, [true, false, false, false]);
    assert!(layers.iter().all(|l| !l.background));

    let rect = |left, top, width, height| PsdRect {
        top,
        left,
        bottom: top + height,
        right: left + width,
    };
    let rects: Vec<PsdRect> = layers.iter().map(|l| l.rect).collect();
    assert_eq!(
        rects,
        [
            rect(0, 0, 16, 12),
            rect(4, 2, 8, 6),
            rect(-2, -1, 20, 14),
            rect(8, 6, 16, 10)
        ]
    );
    assert_layer(&layers[0], 0.005, covered);
    assert_layer(&layers[1], 0.0, formula);
    assert_layer(&layers[2], 0.0, gray);
    assert_layer(&layers[3], 0.005, |x, y| {
        let level = 0.25 + (x + y) as f32 / 16.0;
        [level, level * 0.5, level * 1.5, 1.0]
    });
    // The canvas shows the main image alone.
    assert_eq!(merged_red(doc), plane(&layers[0], 0));

    let omitted = image.omitted.expect("the depth part is left out");
    assert!(omitted.ends_with("left out: channel depth.Z."), "{omitted}");
    assert_eq!(
        image.overwrite_loses.as_deref(),
        Some("3 other layers; channel depth.Z")
    );
}

#[test]
fn exr_opens_channel_groups_as_layers() {
    let image = open("passes.exr");
    // The main image has no name of its own.
    assert_eq!(names(&image.doc), ["file", "Albedo", "spec"]);
    let layers = image.doc.layers.as_slice();
    assert_layer(&layers[0], 0.0, formula);
    assert_layer(&layers[1], 1e-6, covered);
    assert_layer(&layers[2], 0.0, gray);
    let omitted = image.omitted.expect("the data channels are left out");
    assert!(
        omitted.ends_with("left out: channels N.X, N.Y, N.Z, Z."),
        "{omitted}"
    );

    // Without an unprefixed image the first layer is the main one.
    let image = open("layers.exr");
    assert_eq!(names(&image.doc), ["diffuse", "spec"]);
    let layers = image.doc.layers.as_slice();
    assert!(layers[0].visible && !layers[1].visible);
    assert_layer(&layers[1], 0.0, formula);
    assert_eq!(image.omitted, None);
    assert_eq!(image.overwrite_loses.as_deref(), Some("1 other layer"));
}

#[test]
fn exr_mixes_luminance_and_colour() {
    let doc = open("gray-main.exr").doc;
    assert_eq!(doc.mode, ColorMode::Rgb);
    assert_eq!(names(&doc), ["file", "tint"]);
    let layers = doc.layers.as_slice();
    assert_layer(&layers[0], 0.0, gray);
    assert_layer(&layers[1], 0.0, formula);
}

#[test]
fn exr_leaves_out_images_it_cannot_open() {
    let image = open("subsampled-part.exr");
    assert_eq!(names(&image.doc), ["Background"]);
    let omitted = image.omitted.expect("the other part is left out");
    assert!(
        omitted.contains("layer broken (unsupported channel subsampling)"),
        "{omitted}"
    );

    // Room for the canvas and the main image, 3840 bytes each, but no more.
    let budget = ImageBudget {
        max_document_bytes: 8000,
        ..ImageBudget::default()
    };
    let image = decode("layers.exr", budget).expect("the main image fits");
    assert_eq!(names(&image.doc), ["Background"]);
    let omitted = image.omitted.expect("the second layer is left out");
    assert!(omitted.contains("layer spec (too large)"), "{omitted}");
}

/// Place, thumbnails and stacks take the main image.
#[test]
fn exr_flat_import_is_the_main_image() {
    let budget = ImageBudget::default();
    let (pixels, width, height) = decode_exr(&fixture("passes.exr"), budget).expect("decode");
    let (single, ..) = decode_exr(&fixture("rgb-half.exr"), budget).expect("decode");
    assert_eq!((width, height), (16, 12));
    assert_eq!(pixels, single);
}

#[test]
fn exr_layers_survive_a_psd_save() {
    let doc = open("parts.exr").doc;
    let psd = pictura_codec::write_psd(&doc).expect("write");
    let back = pictura_codec::read_psd_with(&psd, pictura_codec::Policy::Preserve).expect("read");
    assert_eq!(names(&back), names(&doc));
    for (got, want) in back.layers.as_slice().iter().zip(doc.layers.as_slice()) {
        assert_eq!((got.rect, got.visible), (want.rect, want.visible));
        for id in [0, 1, 2, -1] {
            assert_eq!(plane(got, id), plane(want, id), "{} {id}", want.name);
        }
    }
}

#[test]
fn exr_layers_survive_damage() {
    let budget = ImageBudget {
        max_alloc_bytes: 1 << 22,
        max_document_bytes: 1 << 24,
        ..ImageBudget::default()
    };
    let hook = std::panic::take_hook();
    std::panic::set_hook(Box::new(|_| {}));
    let outcome = std::panic::catch_unwind(|| {
        for name in ["parts.exr", "passes.exr"] {
            let bytes = fixture(name);
            for end in 0..bytes.len() {
                let cut = decode_exr_document(&bytes[..end], "", budget);
                assert!(cut.is_err(), "{name} cut at {end}");
            }
            for at in 0..bytes.len() {
                let mut damaged = bytes.clone();
                damaged[at] ^= 0xff;
                let _ = decode_exr_document(&damaged, "", budget);
            }
        }
    });
    std::panic::set_hook(hook);
    if let Err(panic) = outcome {
        std::panic::resume_unwind(panic);
    }
}
