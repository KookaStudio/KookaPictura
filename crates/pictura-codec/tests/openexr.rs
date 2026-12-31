//! OpenEXR import and export (#1507) against fixtures written by
//! `scripts/generate-exr-fixtures.py` and the OpenEXR library, neither of
//! which uses the `exr` crate. ImageMagick reads the application's output and
//! self-skips when it is missing.

use std::path::{Path, PathBuf};

use pictura_codec::{
    decode_exr, decode_exr_document, document_pixel_aspect_ratio, is_exr, save_document, save_exr,
    supports_exr, ExrDocument, ExrOptions, ImageBudget, PsdError, SaveKind, SaveOptions,
};
use pictura_color::{Chromaticities, Profile};
use pictura_core::{
    BitDepth, ColorMode, Document, LayerStack, PixelBuffer, PsdRect, Samples, SourcePlanes,
};
use pictura_testkit::oracle;

const W: usize = 16;
const H: usize = 12;
const HALF_MAX: f32 = 65504.0;

fn fixture(name: &str) -> Vec<u8> {
    std::fs::read(
        PathBuf::from(env!("CARGO_MANIFEST_DIR"))
            .join("tests/fixtures/exr")
            .join(name),
    )
    .expect("read fixture")
}

/// The generator's formula.
fn rgb(x: usize, y: usize) -> [f32; 3] {
    [
        x as f32 * 0.25,
        y as f32 * 0.125 - 0.25,
        (x + y) as f32 / 16.0,
    ]
}

fn alpha(x: usize) -> f32 {
    (x % 4 + 1) as f32 / 4.0
}

fn decode(bytes: &[u8]) -> Result<ExrDocument, PsdError> {
    decode_exr_document(bytes, "test", ImageBudget::default())
}

fn open(name: &str) -> Document {
    match decode(&fixture(name)) {
        Ok(image) => image.doc,
        Err(e) => panic!("{name}: {e}"),
    }
}

fn refusal(bytes: &[u8]) -> String {
    match decode(bytes) {
        Ok(_) => panic!("the file was opened"),
        Err(e) => e.to_string(),
    }
}

/// The document's planar 32-bit samples.
fn samples(doc: &Document) -> Vec<f32> {
    match &doc.source.planes().as_ref().expect("native planes").samples {
        Samples::F32(v) => v.to_vec(),
        _ => panic!("expected 32-bit native planes"),
    }
}

/// The merged pixels as straight RGBA.
fn rgba(doc: &Document) -> Vec<[f32; 4]> {
    let n = doc.width as usize * doc.height as usize;
    let data = samples(doc);
    let colours = doc.mode.color_channels() as usize;
    (0..n)
        .map(|i| {
            let c = |c: usize| data[c.min(colours - 1) * n + i];
            let a = data.get(colours * n + i).copied().unwrap_or(1.0);
            [c(0), c(1), c(2), a]
        })
        .collect()
}

fn assert_formula(doc: &Document, size: (usize, usize), tolerance: f32, what: &str) {
    assert_eq!((doc.width as usize, doc.height as usize), size, "{what}");
    assert_eq!(doc.mode, ColorMode::Rgb, "{what}");
    assert_eq!(doc.source.depth(), Some(BitDepth::ThirtyTwo), "{what}");
    for (i, pixel) in rgba(doc).iter().enumerate() {
        let (x, y) = (i % size.0, i / size.0);
        for (got, want) in pixel.iter().zip(rgb(x, y)) {
            assert!(
                (got - want).abs() <= tolerance,
                "{what} at ({x}, {y}): {pixel:?}"
            );
        }
        assert_eq!(pixel[3], 1.0, "{what}");
    }
}

/// A 32-bit document of `pixels`, tagged with `profile`.
fn document(mode: ColorMode, size: (u32, u32), profile: Option<Profile>) -> Document {
    let n = (size.0 * size.1) as usize * mode.color_channels() as usize;
    let mut doc = Document::new(size.0, size.1, mode, BitDepth::Eight);
    doc.composite
        .replace(PixelBuffer {
            width: size.0,
            height: size.1,
            channels: mode.color_channels(),
            data: vec![0u8; n].into(),
        })
        .unwrap();
    doc.source
        .set_native(
            Some(BitDepth::ThirtyTwo),
            Some(SourcePlanes {
                depth: BitDepth::ThirtyTwo,
                width: size.0,
                height: size.1,
                samples: Samples::F32(vec![0f32; n].into()),
            }),
        )
        .unwrap();
    doc.source
        .set_working_profile(profile.map(|p| p.to_icc().into()));
    doc.layers = LayerStack::from_layers(vec![]);
    doc
}

fn linear() -> Option<Profile> {
    Profile::linear_rgb(&Chromaticities::REC709)
}

fn temp(tag: &str) -> PathBuf {
    std::env::temp_dir().join(format!("pictura-exr-{}-{tag}.exr", std::process::id()))
}

fn save(doc: &Document, pixels: &[[f32; 4]], options: ExrOptions, tag: &str) -> Vec<u8> {
    let path = temp(tag);
    save_exr(doc, pixels, options, &path, None).expect("save OpenEXR");
    let bytes = std::fs::read(&path).unwrap();
    let _ = std::fs::remove_file(&path);
    assert!(is_exr(&bytes));
    bytes
}

fn options(half: bool, compression: u8) -> ExrOptions {
    ExrOptions { half, compression }
}

/// Values no half float holds exactly, below 0 and well above 1.
fn uneven(width: usize, height: usize) -> Vec<[f32; 4]> {
    (0..width * height)
        .map(|i| {
            let (x, y) = ((i % width) as f32, (i / width) as f32);
            [x * 0.137 - 0.3, y * 1.913 + 0.1, (x * y).sin() * 3.7, 1.0]
        })
        .collect()
}

/// A smooth image the lossy codecs are meant for.
fn smooth(width: usize, height: usize) -> Vec<[f32; 4]> {
    (0..width * height)
        .map(|i| {
            let (x, y) = ((i % width) as f32, (i / width) as f32);
            [0.5 + x / 100.0, 0.5 + y / 100.0, 1.0 + (x + y) / 200.0, 1.0]
        })
        .collect()
}

#[test]
fn exr_opens_half_and_float_rgb() {
    for name in ["rgb-half.exr", "rgb-float-zip.exr"] {
        let doc = open(name);
        assert_formula(&doc, (W, H), 0.0, name);
        let layer = &doc.layers.as_slice()[0];
        assert!(layer.background && layer.name == "Background", "{name}");
        assert_eq!(doc.layers.as_slice().len(), 1);
        let native = layer.source_channels.as_ref().expect("native channels");
        assert_eq!(native.depth, BitDepth::ThirtyTwo);
    }
    assert_eq!(document_pixel_aspect_ratio(&open("rgb-float-zip.exr")), 2.0);
    // An integer channel, a missing one read as 0, and one that is left out.
    let mixed = decode(&fixture("mixed.exr")).unwrap();
    for (i, pixel) in rgba(&mixed.doc).iter().enumerate() {
        let (x, y) = (i % W, i / W);
        assert_eq!(*pixel, [x as f32, 0.0, rgb(x, y)[2], 1.0]);
    }
    assert!(mixed.omitted.expect("Z is left out").contains("channel Z"));
}

#[test]
fn exr_opens_every_compression() {
    assert_formula(&open("rgb-half-zips.exr"), (W, H), 0.0, "ZIPS");
    assert_formula(&open("rgb-float-zip.exr"), (W, H), 0.0, "ZIP");
    // The OpenEXR library's own B44 and DWAA decodes err by 0.0625 and 0.095.
    for (name, tolerance) in [
        ("rle", 0.0),
        ("piz", 0.0),
        ("pxr24", 0.0),
        ("b44", 0.07),
        ("dwaa", 0.12),
    ] {
        assert_formula(&open(&format!("big-{name}.exr")), (64, 48), tolerance, name);
    }
}

#[test]
fn exr_opens_tiled_and_mipmapped() {
    for name in ["tiled.exr", "mipmap.exr"] {
        let image = decode(&fixture(name)).unwrap();
        assert_formula(&image.doc, (W, H), 0.0, name);
        assert_eq!(image.omitted, None);
    }
}

#[test]
fn exr_opens_alpha_as_straight() {
    let doc = open("rgba-float.exr");
    for (i, pixel) in rgba(&doc).iter().enumerate() {
        let (x, y) = (i % W, i / W);
        assert_eq!(pixel[3], alpha(x));
        for (got, want) in pixel.iter().zip(rgb(x, y)) {
            assert!((got - want).abs() <= 1e-6 * want.abs(), "{pixel:?}");
        }
    }
    let layer = &doc.layers.as_slice()[0];
    assert!(!layer.background && layer.name == "test");

    let opaque = open("rgba-opaque.exr");
    assert_formula(&opaque, (W, H), 0.0, "opaque");
    assert!(opaque.layers.as_slice()[0].background);
    assert_eq!(opaque.composite.channels, 3);
}

#[test]
fn exr_opens_luminance_as_grayscale() {
    let doc = open("gray-half.exr");
    assert_eq!(doc.mode, ColorMode::Grayscale);
    assert_eq!(doc.source.depth(), Some(BitDepth::ThirtyTwo));
    for (i, value) in samples(&doc).iter().enumerate() {
        assert_eq!(*value, rgb(i % W, i / W)[0]);
    }
    let icc = doc.source.working_profile().as_deref().unwrap().to_vec();
    assert!(Profile::from_icc(&icc).unwrap().is_gray_space());
}

#[test]
fn exr_places_the_data_window() {
    let doc = open("window.exr");
    assert_eq!((doc.width, doc.height), (W as u32, H as u32));
    let wanted = PsdRect {
        top: 2,
        left: 4,
        bottom: 8,
        right: 12,
    };
    assert_eq!(doc.layers.as_slice()[0].rect, wanted);
    for (i, pixel) in rgba(&doc).iter().enumerate() {
        let (x, y) = (i % W, i / W);
        let inside = (4..12).contains(&x) && (2..8).contains(&y);
        if inside {
            let [r, g, b] = rgb(x - 4, y - 2);
            assert_eq!(*pixel, [r, g, b, 1.0], "({x}, {y})");
        } else {
            assert_eq!(*pixel, [0.0; 4], "({x}, {y})");
        }
    }

    // Pixels outside the display window stay on the layer, off the canvas.
    let doc = open("overscan.exr");
    assert_eq!((doc.width, doc.height), (8, 6));
    let rect = doc.layers.as_slice()[0].rect;
    assert_eq!((rect.left, rect.top), (-2, -1));
    assert_eq!((rect.width(), rect.height()), (W as i32, H as i32));
    for (i, pixel) in rgba(&doc).iter().enumerate() {
        let [r, g, b] = rgb(i % 8 + 2, i / 8 + 1);
        assert_eq!(*pixel, [r, g, b, 1.0]);
    }
}

#[test]
fn exr_replaces_non_finite_samples() {
    let doc = open("nonfinite.exr");
    let wanted = [0.0, HALF_MAX, -HALF_MAX, 0.5];
    for (i, value) in samples(&doc).iter().enumerate() {
        assert_eq!(*value, wanted[i % W % 4]);
    }
}

#[test]
fn exr_opens_main_image_and_lists_omissions() {
    let image = decode(&fixture("multipart.exr")).unwrap();
    for (i, pixel) in rgba(&image.doc).iter().enumerate() {
        let (x, y) = (i % W, i / W);
        let want = rgb(x, y);
        assert_eq!(pixel[3], alpha(x));
        assert!((pixel[0] - want[0]).abs() < 0.01 && (pixel[1] - want[1]).abs() < 0.01);
    }
    let omitted = image.omitted.expect("omissions are reported");
    assert!(omitted.contains("1 other part"), "{omitted}");
    assert!(omitted.contains("N.X"), "{omitted}");
    assert_eq!(
        image.overwrite_loses.as_deref(),
        Some("1 other part; channel N.X")
    );

    let whole = decode(&fixture("rgb-half.exr")).unwrap();
    assert_eq!((whole.omitted, whole.overwrite_loses), (None, None));
    // Off-canvas pixels are opened, but a flattened save drops them.
    let cropped = decode(&fixture("overscan.exr")).unwrap();
    assert_eq!(cropped.omitted, None);
    assert_eq!(
        cropped.overwrite_loses.as_deref(),
        Some("pixels outside the display window")
    );
    assert_eq!(
        decode(&fixture("window.exr")).unwrap().overwrite_loses,
        None
    );
}

#[test]
fn exr_reports_the_files_own_encoding() {
    for (name, half, compression) in [
        ("rgb-half.exr", true, 0),
        ("big-rle.exr", true, 1),
        ("rgb-half-zips.exr", true, 2),
        ("rgb-float-zip.exr", false, 3),
        ("big-piz.exr", true, 4),
        ("big-pxr24.exr", true, 5),
        ("big-b44.exr", true, 6),
        ("big-dwaa.exr", true, 8),
        ("mixed.exr", false, 0),
    ] {
        let found = decode(&fixture(name)).unwrap().options;
        assert_eq!(found, options(half, compression), "{name}");
    }
}

#[test]
fn exr_opens_first_named_layer() {
    let image = decode(&fixture("layers.exr")).unwrap();
    assert_formula(&image.doc, (W, H), 0.0, "diffuse");
    let omitted = image.omitted.expect("the second layer is left out");
    assert!(omitted.contains("spec.R"), "{omitted}");
    assert!(!omitted.contains("diffuse"), "{omitted}");
}

#[test]
fn exr_tags_linear_chromaticities() {
    let rec2020 = Chromaticities {
        red: [0.708, 0.292],
        green: [0.170, 0.797],
        blue: [0.131, 0.046],
        white: [0.3127, 0.3290],
    };
    for (name, wanted) in [
        ("rgb-half.exr", Chromaticities::REC709),
        ("rec2020.exr", rec2020),
    ] {
        let doc = open(name);
        assert_formula(&doc, (W, H), 0.0, name);
        assert_near_chromaticities(&doc, wanted);
    }
}

/// A native save writes the embedded profile, not the working one, so a
/// document that only recorded the latter reopened untagged and too dark.
#[test]
fn exr_profile_survives_a_psd_save() {
    for name in ["rec2020.exr", "gray-half.exr"] {
        let doc = open(name);
        let psd = pictura_codec::write_psd(&doc).expect("write");
        let back =
            pictura_codec::read_psd_with(&psd, pictura_codec::Policy::Preserve).expect("read");
        assert!(doc.source.working_profile().is_some());
        assert_eq!(
            back.source.working_profile().as_deref(),
            doc.source.working_profile().as_deref(),
            "{name}"
        );
        assert_eq!(samples(&back), samples(&doc), "{name}");
    }
}

fn assert_near_chromaticities(doc: &Document, wanted: Chromaticities) {
    let icc = doc.source.working_profile().as_deref().unwrap().to_vec();
    let found = Profile::from_icc(&icc).unwrap().chromaticities().unwrap();
    let points = |c: Chromaticities| [c.red, c.green, c.blue, c.white];
    let (found, wanted) = (points(found), points(wanted));
    for (a, b) in found.iter().flatten().zip(wanted.iter().flatten()) {
        assert!((a - b).abs() < 1e-3, "{found:?} for {wanted:?}");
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

/// Flip each byte of the header, the offset table and the first block's
/// leader, and every `step`th byte after them. Damage may still decode; it
/// must not crash.
fn survives_corruption(name: &str, step: usize) {
    const LEADERS: usize = 640;
    quietly(|budget| {
        let bytes = fixture(name);
        let leaders = 0..bytes.len().min(LEADERS);
        for at in leaders.chain((LEADERS..bytes.len()).step_by(step)) {
            let mut damaged = bytes.clone();
            damaged[at] ^= 0xff;
            let _ = decode_exr_document(&damaged, "", budget);
        }
    });
}

#[test]
fn exr_refuses_truncated_and_survives_corrupt() {
    quietly(|budget| {
        for name in ["rgb-float-zip.exr", "tiled.exr", "multipart.exr"] {
            let bytes = fixture(name);
            for end in 0..bytes.len() {
                assert!(
                    decode_exr_document(&bytes[..end], "", budget).is_err(),
                    "{name} cut at {end}"
                );
            }
        }
    });
    for name in ["rgb-float-zip.exr", "tiled.exr", "big-pxr24.exr"] {
        survives_corruption(name, 1);
    }
    assert!(!is_exr(b"GIF89a"));
    assert!(decode(b"GIF89a").is_err());
}

#[test]
fn exr_survives_corrupt_rle() {
    survives_corruption("big-rle.exr", 31);
}

#[test]
fn exr_survives_corrupt_piz() {
    survives_corruption("big-piz.exr", 31);
}

#[test]
fn exr_survives_corrupt_b44() {
    survives_corruption("big-b44.exr", 31);
}

/// The DWA block sizes are file data that the crate would allocate from.
#[test]
fn exr_survives_corrupt_dwaa() {
    survives_corruption("big-dwaa.exr", 31);
}

#[test]
fn exr_refuses_over_budget() {
    let bytes = fixture("rgb-half.exr");
    let default = ImageBudget::default();
    for budget in [
        ImageBudget {
            max_dimension: 15,
            ..default
        },
        ImageBudget {
            max_alloc_bytes: 100,
            ..default
        },
        ImageBudget {
            max_document_bytes: 100,
            ..default
        },
    ] {
        assert!(decode_exr_document(&bytes, "", budget).is_err());
        assert!(decode_exr(&bytes, budget).is_none());
    }
    // A tile size far beyond the image.
    let mut tiled = fixture("tiled.exr");
    let name = b"tiles\0tiledesc\0";
    let at = tiled
        .windows(name.len())
        .position(|w| w == name)
        .expect("tile description")
        + name.len()
        + 4;
    tiled[at..at + 4].copy_from_slice(&0x0010_0000u32.to_le_bytes());
    tiled[at + 4..at + 8].copy_from_slice(&0x0010_0000u32.to_le_bytes());
    assert!(decode(&tiled).is_err());
}

#[test]
fn exr_names_unsupported_features() {
    for (name, feature) in [
        ("subsampled-rgb.exr", "subsampling"),
        ("yc-odd.exr", "multiple of its channel subsampling"),
        ("deep.exr", "deep"),
        ("depth.exr", "without an RGB or luminance image"),
    ] {
        let message = refusal(&fixture(name));
        assert!(message.contains(feature), "{name}: {message}");
    }
}

#[test]
fn exr_lossless_round_trips() {
    // Taller than one 32-line block, with a partial last block.
    let size = (21u32, 45u32);
    let pixels = uneven(21, 45);
    for compression in 0..=4 {
        let doc = document(ColorMode::Rgb, size, linear());
        let bytes = save(&doc, &pixels, options(false, compression), "float");
        assert_eq!(rgba(&decode(&bytes).unwrap().doc), pixels, "{compression}");

        let gray = document(ColorMode::Grayscale, size, Some(Profile::linear_gray()));
        let grays: Vec<_> = pixels.iter().map(|p| [p[0], p[0], p[0], 1.0]).collect();
        let bytes = save(&gray, &grays, options(false, compression), "gray");
        let back = decode(&bytes).unwrap().doc;
        assert_eq!(back.mode, ColorMode::Grayscale);
        assert_eq!(rgba(&back), grays, "{compression}");
    }
    for compression in 0..=5 {
        let doc = document(ColorMode::Rgb, size, linear());
        let bytes = save(&doc, &pixels, options(true, compression), "half");
        for (got, want) in rgba(&decode(&bytes).unwrap().doc).iter().zip(&pixels) {
            for (got, want) in got.iter().zip(want) {
                // Half a unit in the last of 11 significant bits.
                let step = (want.abs() / 2048.0).max(f32::powi(2.0, -25));
                assert!(
                    (got - want).abs() <= step,
                    "{compression}: {got} for {want}"
                );
            }
        }
    }
    // Beyond the half range a value stays finite.
    let doc = document(ColorMode::Rgb, (1, 1), linear());
    let bytes = save(&doc, &[[1e9, -1e9, 0.5, 1.0]], options(true, 0), "range");
    assert_eq!(
        rgba(&decode(&bytes).unwrap().doc),
        [[HALF_MAX, -HALF_MAX, 0.5, 1.0]]
    );
}

#[test]
fn exr_alpha_round_trips() {
    let doc = open("rgba-float.exr");
    let pixels = rgba(&doc);
    let back = decode(&save(&doc, &pixels, ExrOptions::default(), "alpha"))
        .unwrap()
        .doc;
    for (got, want) in rgba(&back).iter().zip(&pixels) {
        assert_eq!(got[3], want[3]);
        for (got, want) in got.iter().zip(&want[..3]) {
            assert!((got - want).abs() <= 1e-6 * want.abs(), "{got} for {want}");
        }
    }
    // The engine's own save path writes the same document.
    assert!(supports_exr(&doc));
    let path = temp("stored");
    save_document(SaveKind::Exr, &doc, &SaveOptions::default(), &path).unwrap();
    let stored = decode(&std::fs::read(&path).unwrap()).unwrap().doc;
    let _ = std::fs::remove_file(&path);
    assert_eq!(rgba(&stored), rgba(&back));
}

/// Glows and flames are stored as colour with no coverage.
#[test]
fn exr_keeps_colour_at_zero_alpha() {
    let doc = document(ColorMode::Rgb, (4, 1), linear());
    let pixels = [
        [5.0, 2.0, -0.5, 0.0],
        [0.0, 0.0, 0.0, 0.0],
        [4.0, 1.0, 0.5, 0.5],
        [3.0, 0.25, 0.125, 1.0],
    ];
    for half in [false, true] {
        let back = decode(&save(&doc, &pixels, options(half, 3), "glow"))
            .unwrap()
            .doc;
        assert_eq!(rgba(&back), pixels);
    }
}

#[test]
fn exr_lossy_round_trips() {
    let doc = document(ColorMode::Rgb, (64, 70), linear());
    let pixels = smooth(64, 70);
    for compression in 6..=ExrOptions::MAX_COMPRESSION {
        let bytes = save(&doc, &pixels, options(true, compression), "lossy");
        for (got, want) in rgba(&decode(&bytes).unwrap().doc).iter().zip(&pixels) {
            for (got, want) in got.iter().zip(want) {
                assert!(
                    (got - want).abs() <= 0.03,
                    "{compression}: {got} for {want}"
                );
            }
        }
    }
}

#[test]
fn exr_save_linearises() {
    let near = |got: f32, want: f64| (f64::from(got) - want).abs() <= 1e-3 * want.abs().max(1.0);
    let pixels = [[0.5, 1.0, 2.0, 1.0]];
    let srgb = |v: f64| ((v + 0.055) / 1.055).powf(2.4);
    let adobe = |v: f64| v.powf(2.199_218_75);
    let adobe_primaries = Chromaticities {
        green: [0.21, 0.71],
        ..Chromaticities::REC709
    };
    for (profile, decode_value, primaries) in [
        (None, &srgb as &dyn Fn(f64) -> f64, Chromaticities::REC709),
        (
            Some(Profile::adobe_rgb()),
            &adobe as &dyn Fn(f64) -> f64,
            adobe_primaries,
        ),
    ] {
        let doc = document(ColorMode::Rgb, (1, 1), profile);
        let bytes = save(&doc, &pixels, ExrOptions::default(), "linear");
        let back = decode(&bytes).unwrap().doc;
        let [r, g, b, _] = rgba(&back)[0];
        assert!(near(r, decode_value(0.5)), "{r}");
        assert!(near(g, 1.0), "{g}");
        assert!(near(b, decode_value(2.0)), "{b}");
        assert_near_chromaticities(&back, primaries);
    }
}

#[test]
fn exr_output_reads_in_imagemagick() {
    if let Err(skip) = oracle::require(oracle::Tool::Magick) {
        skip.report();
        return;
    }
    // Whole blocks, 256 lines for DWAB: ImageMagick 7.1.1 leaves a partial last
    // block unread.
    let (width, height) = (16usize, 256usize);
    let doc = document(ColorMode::Rgb, (width as u32, height as u32), linear());
    let pixels = smooth(width, height);
    for compression in 0..=ExrOptions::MAX_COMPRESSION {
        let path = temp("magick");
        save_exr(&doc, &pixels, options(true, compression), &path, None).unwrap();
        let read = magick_pixels(&path);
        let _ = std::fs::remove_file(&path);
        assert_eq!(read.len(), width * height * 3, "{compression}");
        for (got, want) in read.as_chunks::<3>().0.iter().zip(&pixels) {
            for (got, want) in got.iter().zip(want) {
                assert!(
                    (got - want).abs() <= 0.03,
                    "{compression}: {got} for {want}"
                );
            }
        }
    }
}

fn magick_pixels(path: &Path) -> Vec<f32> {
    let out = std::process::Command::new("magick")
        .arg(path)
        .args(["-endian", "LSB", "-define", "quantum:format=floating-point"])
        .args(["-depth", "32", "rgb:-"])
        .output()
        .expect("run magick");
    assert!(out.status.success());
    out.stdout
        .as_chunks::<4>()
        .0
        .iter()
        .map(|b| f32::from_le_bytes(*b))
        .collect()
}

#[test]
fn exr_save_is_deterministic_and_guarded() {
    let doc = document(ColorMode::Rgb, (21, 45), linear());
    let pixels = uneven(21, 45);
    for compression in 0..=ExrOptions::MAX_COMPRESSION {
        let first = save(&doc, &pixels, options(true, compression), "first");
        let second = save(&doc, &pixels, options(true, compression), "second");
        assert_eq!(first, second, "{compression}");
    }
    let path = temp("guarded");
    std::fs::write(&path, b"keep").unwrap();
    let refused = save_exr(&doc, &pixels, ExrOptions::default(), &path, Some(&|| false));
    assert!(refused.is_err());
    let eight = Document::new(21, 45, ColorMode::Rgb, BitDepth::Eight);
    assert!(!supports_exr(&eight));
    assert!(save_exr(&eight, &pixels, ExrOptions::default(), &path, None).is_err());
    assert_eq!(std::fs::read(&path).unwrap(), b"keep");
    let _ = std::fs::remove_file(&path);
}
