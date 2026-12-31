//! Luminance/chroma OpenEXR images (#2067). ImageMagick wrote the 38-row `yc-*`
//! files with the OpenEXR library, and that library's own reader decoded them to
//! the `*-reference.exr` RGB files; see `scripts/generate-exr-fixtures.py`.

use std::path::PathBuf;

use pictura_codec::{decode_exr_document, ExrDocument, ImageBudget, PsdError};
use pictura_color::Profile;
use pictura_core::{BitDepth, ColorMode, Document, PsdRect, Samples};

/// Each luminance/chroma file and the library's decode of it.
const FILES: [(&str, &str); 10] = [
    ("yc-none.exr", "yc-zip-reference.exr"),
    ("yc-rle.exr", "yc-zip-reference.exr"),
    ("yc-zips.exr", "yc-zip-reference.exr"),
    ("yc-zip.exr", "yc-zip-reference.exr"),
    ("yc-piz.exr", "yc-piz-reference.exr"),
    ("yc-pxr24.exr", "yc-zip-reference.exr"),
    ("yc-b44.exr", "yc-b44-reference.exr"),
    ("yc-b44a.exr", "yc-b44a-reference.exr"),
    ("yc-dwaa.exr", "yc-dwaa-reference.exr"),
    ("yc-dwab.exr", "yc-dwab-reference.exr"),
];

fn fixture(name: &str) -> Vec<u8> {
    std::fs::read(
        PathBuf::from(env!("CARGO_MANIFEST_DIR"))
            .join("tests/fixtures/exr")
            .join(name),
    )
    .expect("read fixture")
}

fn decode(bytes: &[u8], budget: ImageBudget) -> Result<ExrDocument, PsdError> {
    decode_exr_document(bytes, "test", budget)
}

fn open(name: &str) -> Document {
    match decode(&fixture(name), ImageBudget::default()) {
        Ok(image) => {
            assert_eq!(image.omitted, None, "{name}");
            let doc = image.doc;
            assert_eq!(doc.mode, ColorMode::Rgb, "{name}");
            assert_eq!(doc.source.depth(), Some(BitDepth::ThirtyTwo), "{name}");
            doc
        }
        Err(e) => panic!("{name}: {e}"),
    }
}

/// The merged pixels as straight RGBA.
fn rgba(doc: &Document) -> Vec<[f32; 4]> {
    let n = doc.width as usize * doc.height as usize;
    let planes = doc.source.planes().as_ref().expect("native planes");
    let Samples::F32(data) = &planes.samples else {
        panic!("expected 32-bit native planes");
    };
    let data = data.to_vec();
    (0..n)
        .map(|i| std::array::from_fn(|c| data.get(c * n + i).copied().unwrap_or(1.0)))
        .collect()
}

fn assert_near(name: &str, found: &Document, wanted: &[[f32; 4]], tolerance: f32) {
    let pixels = rgba(found);
    assert_eq!(pixels.len(), wanted.len(), "{name}");
    for (i, (got, want)) in pixels.iter().zip(wanted).enumerate() {
        let at = (i % found.width as usize, i / found.width as usize);
        for (got, want) in got.iter().zip(want) {
            let near = (got - want).abs() <= tolerance * want.abs().max(1.0);
            assert!(
                near,
                "{name} at {at:?}: {:?} for {:?}",
                pixels[i], wanted[i]
            );
        }
    }
}

/// The library works in half float at every step; this reader does not.
const HALF_STEPS: f32 = 0.004;

#[test]
fn luma_chroma_matches_the_openexr_library() {
    for (name, reference) in FILES {
        let doc = open(name);
        let wanted = open(reference);
        let size = |d: &Document| (d.width, d.height);
        assert_eq!(size(&doc), size(&wanted), "{name}");
        assert_near(name, &doc, &rgba(&wanted), HALF_STEPS);
        assert!(doc.layers.as_slice()[0].background, "{name}");
    }
}

#[test]
fn luma_chroma_uses_the_files_primaries_and_alpha() {
    let doc = open("yc-rec2020.exr");
    let wanted = rgba(&open("yc-rec2020-reference.exr"));
    assert_near("yc-rec2020.exr", &doc, &wanted, HALF_STEPS);
    for (i, pixel) in rgba(&doc).iter().enumerate() {
        assert_eq!(pixel[3], (i % 16 % 4 + 1) as f32 / 4.0);
    }
    let icc = doc.source.working_profile().as_deref().unwrap().to_vec();
    let found = Profile::from_icc(&icc).unwrap().chromaticities().unwrap();
    for (a, b) in found.green.iter().zip([0.170, 0.797]) {
        assert!((a - b).abs() < 1e-3, "{found:?}");
    }
}

/// The generator's constant hue, in data-window coordinates.
fn hue(x: usize, y: usize) -> [f32; 4] {
    let level = 0.25 + (x + y) as f32 / 16.0;
    [level, level * 0.5, level * 1.5, 1.0]
}

#[test]
fn luma_chroma_opens_odd_sizes() {
    let doc = open("yc-window.exr");
    assert_eq!((doc.width, doc.height), (15, 11));
    let wanted = PsdRect {
        top: -2,
        left: -2,
        bottom: 12,
        right: 16,
    };
    assert_eq!(doc.layers.as_slice()[0].rect, wanted);
    let wanted: Vec<_> = (0..15 * 11).map(|i| hue(i % 15 + 2, i / 15 + 2)).collect();
    assert_near("yc-window.exr", &doc, &wanted, 0.002);
}

#[test]
fn luma_chroma_opens_mixed_pixel_types() {
    let doc = open("yc-mixed.exr");
    let wanted: Vec<_> = (0..16 * 12).map(|i| hue(i % 16, i / 16)).collect();
    assert_near("yc-mixed.exr", &doc, &wanted, 0.002);
}

#[test]
fn luma_chroma_opens_a_full_resolution_layer() {
    let doc = open("chroma-layer.exr");
    let wanted: Vec<_> = (0..16 * 12)
        .map(|i| {
            let (x, y) = ((i % 16) as f32, (i / 16) as f32);
            let (luma, ry, by) = (x * 0.25, y * 0.125 - 0.25, (x + y) / 16.0);
            let (r, b) = ((ry + 1.0) * luma, (by + 1.0) * luma);
            [r, (luma - 0.212639 * r - 0.072192 * b) / 0.715169, b, 1.0]
        })
        .collect();
    assert_near("chroma-layer.exr", &doc, &wanted, 1e-4);
}

#[test]
fn luma_chroma_opens_with_one_chroma_channel() {
    let doc = open("yc-red-only.exr");
    let wanted: Vec<_> = (0..16 * 12)
        .map(|i| {
            let [r, g, b, _] = hue(i % 16, i / 16);
            let luma = 0.212639 * r + 0.715169 * g + 0.072192 * b;
            [
                r,
                (luma - 0.212639 * r - 0.072192 * luma) / 0.715169,
                luma,
                1.0,
            ]
        })
        .collect();
    assert_near("yc-red-only.exr", &doc, &wanted, 0.002);
}

/// Block codecs need a whole number of bytes a pixel, which one half chroma
/// channel does not give. The refusal comes before any block is decoded, so
/// the ZIP files stand in with another compression in their header.
#[test]
fn luma_chroma_refuses_one_half_chroma_in_block_codecs() {
    const ATTRIBUTE: &[u8] = b"compression\0compression\0\x01\0\0\0";
    for name in ["yc-red-only.exr", "yc-mixed.exr"] {
        let mut bytes = fixture(name);
        let at = bytes.windows(ATTRIBUTE.len()).position(|w| w == ATTRIBUTE);
        let code = at.expect("compression attribute") + ATTRIBUTE.len();
        // PIZ, PXR24, DWAA and DWAB.
        for compression in [4, 5, 8, 9] {
            bytes[code] = compression;
            match decode(&bytes, ImageBudget::default()) {
                Err(PsdError::Unsupported(reason)) => {
                    assert!(reason.contains("subsampling and compression"), "{reason}");
                }
                Err(other) => panic!("{name} {compression}: {other}"),
                Ok(_) => panic!("{name} {compression}: opened"),
            }
        }
    }
}

#[test]
fn luma_chroma_refuses_extra_bytes_in_a_b44_block() {
    for name in ["yc-b44.exr", "yc-b44a.exr"] {
        let mut bytes = fixture(name);
        let long = |b: &[u8], at: usize| u64::from_le_bytes(b[at..at + 8].try_into().unwrap());
        // Two blocks: the first starts where the offset table ends.
        let table = (0..bytes.len() - 16).find(|&at| long(&bytes, at) == at as u64 + 16);
        let last = long(&bytes, table.expect("offset table") + 8) as usize;
        let size = i32::from_le_bytes(bytes[last + 4..last + 8].try_into().unwrap());
        assert_eq!(last + 8 + size as usize, bytes.len(), "{name}");
        bytes[last + 4..last + 8].copy_from_slice(&(size + 1).to_le_bytes());
        bytes.push(0);
        match decode(&bytes, ImageBudget::default()) {
            Err(PsdError::Invalid(reason)) => assert!(reason.contains("block size"), "{reason}"),
            Err(other) => panic!("{name}: {other}"),
            Ok(_) => panic!("{name}: opened"),
        }
    }
}

/// Run `check` with the decoder's caught panics kept out of the output.
fn quietly(check: impl FnOnce(ImageBudget) + std::panic::UnwindSafe) {
    let budget = ImageBudget {
        max_alloc_bytes: 1 << 22,
        max_document_bytes: 1 << 24,
        ..ImageBudget::default()
    };
    let hook = std::panic::take_hook();
    std::panic::set_hook(Box::new(|_| {}));
    let outcome = std::panic::catch_unwind(|| check(budget));
    std::panic::set_hook(hook);
    if let Err(panic) = outcome {
        std::panic::resume_unwind(panic);
    }
}

#[test]
fn luma_chroma_refuses_truncated_and_over_budget() {
    quietly(|budget| {
        for name in ["yc-window.exr", "yc-rec2020.exr"] {
            let bytes = fixture(name);
            for end in 0..bytes.len() {
                assert!(
                    decode(&bytes[..end], budget).is_err(),
                    "{name} cut at {end}"
                );
            }
        }
    });
    let default = ImageBudget::default();
    // Fifty by 38: four planes of the canvas and the layer at 5 bytes a pixel
    // fit, and the chroma scratch on top of them does not.
    for (max_document_bytes, opens) in [(50 * 38 * 48, true), (50 * 38 * 47, false)] {
        let budget = ImageBudget {
            max_document_bytes,
            ..default
        };
        assert_eq!(decode(&fixture("yc-zip.exr"), budget).is_ok(), opens);
    }
}

/// Damage may still decode; it must not crash.
#[test]
fn luma_chroma_survives_corruption() {
    quietly(|budget| {
        for (name, _) in FILES {
            let bytes = fixture(name);
            // Every byte of one header, and a sample of every file's rest.
            let header = if name == "yc-zip.exr" {
                bytes.len().min(640)
            } else {
                0
            };
            for at in (0..header).chain((header..bytes.len()).step_by(37)) {
                let mut damaged = bytes.clone();
                damaged[at] ^= 0xff;
                let _ = decode(&damaged, budget);
            }
        }
    });
}
