//! AVIF import and export (#1834) against fixtures encoded by libaom (ffmpeg)
//! and libavif (Pillow), and against Pillow's AVIF decoder as an independent
//! reader of the application's output. Pillow checks self-skip when Pillow
//! lacks AVIF support.

#![allow(clippy::needless_range_loop)] // channel loops index parallel pixel arrays

use std::path::{Path, PathBuf};

use pictura_codec::{
    decode_avif, decode_avif_document, decode_image_resources, is_avif, save_document,
    save_document_with_jpeg_guarded, AvifOptions, ImageBudget, SaveKind, SaveOptions, EXIF_DATA_1,
    XMP_METADATA,
};
use pictura_core::{BitDepth, ColorMode, Document, Samples, SourcePlanes};
use pictura_testkit::oracle;

const W: usize = 16;
const H: usize = 12;

fn fixture(name: &str) -> Vec<u8> {
    std::fs::read(
        PathBuf::from(env!("CARGO_MANIFEST_DIR"))
            .join("tests/fixtures/avif")
            .join(name),
    )
    .expect("read fixture")
}

fn rgb16(x: usize, y: usize) -> [u32; 3] {
    [
        x as u32 * 4000 + 2000,
        y as u32 * 5000 + 3000,
        (x + y) as u32 * 2000 + 4000,
    ]
}

fn gray16(x: usize, y: usize) -> u32 {
    (x + y) as u32 * 2400 + 1000
}

fn grid16(x: usize, y: usize) -> [u32; 3] {
    [
        x as u32 * 500 + 1000,
        y as u32 * 500 + 1000,
        (x + y) as u32 * 250 + 1000,
    ]
}

fn to8(v: u32) -> i32 {
    ((v * 255 + 32767) / 65535) as i32
}

fn open(name: &str) -> Document {
    decode_avif_document(&fixture(name), "test", ImageBudget::default())
        .unwrap_or_else(|| panic!("{name} decodes"))
}

/// The composite as interleaved RGBA, whatever its channel layout.
fn rgba(doc: &Document) -> Vec<[u8; 4]> {
    let n = (doc.width * doc.height) as usize;
    let data = doc.composite.data.to_vec();
    let channels = doc.composite.channels as usize;
    (0..n)
        .map(|i| {
            let c = |k: usize| data[k * n + i];
            match channels {
                1 => [c(0), c(0), c(0), 255],
                2 => [c(0), c(0), c(0), c(1)],
                3 => [c(0), c(1), c(2), 255],
                _ => [c(0), c(1), c(2), c(3)],
            }
        })
        .collect()
}

fn native16(doc: &Document) -> Vec<u16> {
    match &doc.source.planes().as_ref().expect("native planes").samples {
        Samples::U16(v) => v.to_vec(),
        _ => panic!("expected 16-bit native planes"),
    }
}

fn assert_near(actual: i32, expected: i32, tolerance: i32, what: &str) {
    assert!(
        (actual - expected).abs() <= tolerance,
        "{what}: {actual} vs {expected} (±{tolerance})"
    );
}

/// The fixtures are lossy libaom encodes of the formula, so the formula is
/// checked on average and against a loose worst case: Pillow's own decode of
/// them errs by up to 13 levels at the steep edges, with a mean under 2.
/// `scale` is 1 for 8-bit samples and 257 for 16-bit ones.
fn assert_near_formula(name: &str, pairs: impl IntoIterator<Item = (i32, i32)>, scale: i32) {
    let (mut sum, mut max, mut count) = (0i64, 0i32, 0i64);
    for (actual, expected) in pairs {
        let error = (actual - expected).abs();
        sum += i64::from(error);
        max = max.max(error);
        count += 1;
    }
    let mean = sum as f64 / count as f64 / f64::from(scale);
    assert!(mean <= 3.0, "{name}: mean error {mean} levels");
    assert!(max <= 16 * scale, "{name}: worst error {max}");
}

fn temp(tag: &str) -> PathBuf {
    std::env::temp_dir().join(format!("pictura-avif-{}-{tag}.avif", std::process::id()))
}

fn save(doc: &Document, options: &SaveOptions, tag: &str) -> Vec<u8> {
    let path = temp(tag);
    save_document(SaveKind::Avif, doc, options, &path).expect("save AVIF");
    let bytes = std::fs::read(&path).expect("read saved AVIF");
    std::fs::remove_file(&path).expect("remove saved AVIF");
    bytes
}

fn avif_options(f: impl FnOnce(&mut AvifOptions)) -> SaveOptions {
    let mut options = SaveOptions::default();
    f(&mut options.avif);
    options
}

fn reopen(bytes: &[u8]) -> Document {
    decode_avif_document(bytes, "reopened", ImageBudget::default()).expect("reopen AVIF")
}

/// A deterministic textured RGBA picture with a graded alpha edge.
fn picture(width: u32, height: u32, alpha: bool) -> Document {
    let mut data = Vec::new();
    for y in 0..height {
        for x in 0..width {
            data.extend_from_slice(&[
                (x * 7 + y * 3) as u8,
                ((x ^ y) * 11) as u8,
                (200 - (x + y) % 180) as u8,
                if alpha {
                    (x * 255 / width.max(1)) as u8
                } else {
                    255
                },
            ]);
        }
    }
    Document::from_rgba("picture", width, height, &data)
}

/// A deterministic 16-bit RGBA document whose native planes carry a graded
/// alpha edge. The 8-bit composite only satisfies the save raster; the AVIF
/// writer reads the native planes.
fn picture16(width: u32, height: u32) -> Document {
    let (w, h) = (width as usize, height as usize);
    let n = w * h;
    let mut rgba = Vec::with_capacity(n * 4);
    let mut planes = vec![0u16; n * 4];
    for y in 0..h {
        for x in 0..w {
            let i = y * w + x;
            let r = ((x * 7 + y * 3) % 256) as u16 * 257;
            let g = (((x ^ y) * 11) % 256) as u16 * 257;
            let b = (200 - (x + y) % 180) as u16 * 257;
            let a = (x * 65535 / w.max(1)) as u16;
            planes[i] = r;
            planes[n + i] = g;
            planes[2 * n + i] = b;
            planes[3 * n + i] = a;
            rgba.extend_from_slice(&[
                (r >> 8) as u8,
                (g >> 8) as u8,
                (b >> 8) as u8,
                (a >> 8) as u8,
            ]);
        }
    }
    let mut doc = Document::from_rgba("picture16", width, height, &rgba);
    doc.source
        .set_native(
            Some(BitDepth::Sixteen),
            Some(SourcePlanes {
                depth: BitDepth::Sixteen,
                width,
                height,
                samples: Samples::U16(planes.into()),
            }),
        )
        .expect("valid 16-bit native source");
    doc
}

// ---- Pillow, the independent decoder ----

fn pillow_avif() -> bool {
    static AVAILABLE: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    *AVAILABLE.get_or_init(|| {
        oracle::Command::new("python3")
            .args([
                "-c",
                "from PIL import features; assert features.check('avif')",
            ])
            .output()
            .is_ok_and(|o| o.status.success())
    })
}

struct Pillow {
    mode: String,
    width: usize,
    height: usize,
    pixels: Vec<u8>,
    info: String,
}

fn pillow_read(path: &Path) -> Pillow {
    let script = r#"
import sys
from PIL import Image
im = Image.open(sys.argv[1]); im.load()
info = {k: len(v) if isinstance(v, (bytes, str)) else v for k, v in im.info.items()}
xmp = im.info.get("xmp", b"")
print(im.mode, im.size[0], im.size[1])
print(im.tobytes().hex())
print(sorted(info), (xmp.decode("utf-8", "replace") if isinstance(xmp, bytes) else xmp).replace("\n", " "))
print(im.info.get("icc_profile", b"").hex())
print((im.info.get("exif") or b"").hex())
"#;
    let out = oracle::Command::new("python3")
        .arg("-c")
        .arg(script)
        .arg(path)
        .output()
        .expect("run python3");
    assert!(
        out.status.success(),
        "{}",
        String::from_utf8_lossy(&out.stderr)
    );
    let text = String::from_utf8(out.stdout).expect("utf-8");
    let mut lines = text.lines();
    let head: Vec<&str> = lines.next().expect("head").split(' ').collect();
    let pixels = hex(lines.next().unwrap_or(""));
    let info = lines.collect::<Vec<_>>().join("\n");
    Pillow {
        mode: head[0].to_string(),
        width: head[1].parse().expect("width"),
        height: head[2].parse().expect("height"),
        pixels,
        info,
    }
}

fn hex(text: &str) -> Vec<u8> {
    (0..text.len() / 2)
        .map(|i| u8::from_str_radix(&text[2 * i..2 * i + 2], 16).expect("hex"))
        .collect()
}

fn pillow_of(bytes: &[u8], tag: &str) -> Pillow {
    let path = temp(tag);
    std::fs::write(&path, bytes).expect("write");
    let decoded = pillow_read(&path);
    std::fs::remove_file(&path).expect("remove");
    decoded
}

// ---- import ----

#[test]
fn avif_opens_8bit_fixtures() {
    // Bilinear chroma upsampling rounds differently between decoders, so a
    // subsampled file is compared with Pillow more loosely than a 4:4:4 one.
    for (name, tolerance) in [("rgb8-420.avif", 4), ("rgb8-444.avif", 2)] {
        let doc = open(name);
        assert_eq!((doc.width, doc.height), (W as u32, H as u32), "{name}");
        assert_eq!(doc.document_bit_depth(), BitDepth::Eight, "{name}");
        assert_eq!(doc.document_color_mode(), ColorMode::Rgb, "{name}");
        let pixels = rgba(&doc);
        let shared = &pixels;
        assert_near_formula(
            name,
            (0..W * H).flat_map(|i| {
                let expected = rgb16(i % W, i / W);
                (0..3).map(move |c| (i32::from(shared[i][c]), to8(expected[c])))
            }),
            1,
        );
        if pillow_avif() {
            let pillow = pillow_of(&fixture(name), name);
            assert_eq!((pillow.width, pillow.height), (W, H));
            for (i, p) in pixels.iter().enumerate() {
                for c in 0..3 {
                    assert_near(
                        i32::from(p[c]),
                        i32::from(pillow.pixels[i * 3 + c]),
                        tolerance,
                        &format!("{name} vs Pillow at {i}"),
                    );
                }
            }
        }
    }
}

#[test]
fn avif_opens_high_depth_as_16bit() {
    for name in ["rgb10.avif", "rgb12.avif"] {
        let doc = open(name);
        assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen, "{name}");
        assert_eq!(doc.document_color_mode(), ColorMode::Rgb, "{name}");
        let native = native16(&doc);
        let n = W * H;
        assert_eq!(native.len(), 3 * n, "{name}: three colour planes, no alpha");
        assert_near_formula(
            name,
            (0..n).flat_map(|i| {
                let expected = rgb16(i % W, i / W);
                let native = &native;
                (0..3).map(move |c| (i32::from(native[c * n + i]), expected[c] as i32))
            }),
            257,
        );
        if pillow_avif() {
            // Pillow reduces high-depth AVIF to 8 bits per sample; the
            // subsampled chroma rounds as in the 8-bit comparison.
            let pillow = pillow_of(&fixture(name), name);
            for i in 0..n {
                for c in 0..3 {
                    assert_near(
                        (i32::from(native[c * n + i]) + 128) / 257,
                        i32::from(pillow.pixels[i * 3 + c]),
                        4,
                        &format!("{name} vs Pillow at {i}"),
                    );
                }
            }
        }
        assert!(
            native.iter().any(|&v| v % 257 != 0),
            "{name}: samples carry more than 8 bits of precision"
        );
    }
}

#[test]
fn avif_opens_alpha_and_premultiplied() {
    for name in ["rgba8.avif", "rgba8-prem.avif"] {
        let doc = open(name);
        assert_eq!(doc.composite.channels, 4, "{name}");
        let pixels = rgba(&doc);
        for y in 0..H {
            for x in 0..W {
                let p = pixels[y * W + x];
                let alpha = (x * 17).min(255) as i32;
                assert_near(
                    i32::from(p[3]),
                    alpha,
                    4,
                    &format!("{name} alpha ({x},{y})"),
                );
                if alpha >= 128 {
                    for c in 0..3 {
                        assert_near(
                            i32::from(p[c]),
                            to8(rgb16(x, y)[c]),
                            10,
                            &format!("{name} straight colour ({x},{y}) {c}"),
                        );
                    }
                }
            }
        }
    }
}

#[test]
fn avif_opens_monochrome_as_grayscale() {
    let doc = open("mono8.avif");
    assert_eq!(doc.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(doc.document_bit_depth(), BitDepth::Eight);
    assert_eq!(doc.composite.channels, 1);
    for (i, p) in rgba(&doc).iter().enumerate() {
        assert_near(i32::from(p[0]), to8(gray16(i % W, i / W)), 6, "mono8");
    }
    let doc = open("mono10.avif");
    assert_eq!(doc.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
    let native = native16(&doc);
    assert_eq!(native.len(), W * H);
    for (i, &v) in native.iter().enumerate() {
        assert_near(i32::from(v), gray16(i % W, i / W) as i32, 1500, "mono10");
    }
}

#[test]
fn avif_opens_grid_and_transforms() {
    let doc = open("grid.avif");
    assert_eq!((doc.width, doc.height), (128, 128));
    for (i, p) in rgba(&doc).iter().enumerate() {
        let expected = grid16(i % 128, i / 128);
        for c in 0..3 {
            assert_near(
                i32::from(p[c]),
                to8(expected[c]),
                8,
                &format!("grid {i} {c}"),
            );
        }
    }
    let check = |name: &str, size: (u32, u32), source: &dyn Fn(usize, usize) -> (usize, usize)| {
        let doc = open(name);
        assert_eq!((doc.width, doc.height), size, "{name}");
        let w = size.0 as usize;
        for (i, p) in rgba(&doc).iter().enumerate() {
            let (sx, sy) = source(i % w, i / w);
            for c in 0..3 {
                assert_near(
                    i32::from(p[c]),
                    to8(rgb16(sx, sy)[c]),
                    8,
                    &format!("{name} {i}"),
                );
            }
        }
    };
    // 90° anti-clockwise: output (X, Y) shows source (W - 1 - Y, X).
    check("irot.avif", (H as u32, W as u32), &|x, y| (W - 1 - y, x));
    check("imir.avif", (W as u32, H as u32), &|x, y| (W - 1 - x, y));
    // A 10×8 aperture centred one pixel right of and above centre.
    check("clap.avif", (10, 8), &|x, y| (x + 4, y + 1));
}

#[test]
fn avif_cicp_colour_is_tagged() {
    let plain = open("rgb8-444.avif");
    assert!(
        plain.source.working_profile().is_none(),
        "unspecified CICP is untagged"
    );
    for name in ["cicp-p3.avif", "cicp-pq.avif", "cicp-hlg.avif"] {
        let doc = open(name);
        assert_eq!(
            rgba(&doc),
            rgba(&plain),
            "{name}: code values are not tone mapped"
        );
        let icc = doc
            .source
            .working_profile()
            .as_deref()
            .map(<[u8]>::to_vec)
            .unwrap_or_else(|| panic!("{name} carries a profile"));
        let profile = pictura_color::Profile::from_icc(&icc).expect("valid profile");
        assert!(!profile.is_srgb(), "{name}");
    }
    let to_srgb = |name: &str, value: u8| -> u8 {
        let doc = open(name);
        let icc = doc.source.working_profile().as_deref().unwrap().to_vec();
        let profile = pictura_color::Profile::from_icc(&icc).unwrap();
        pictura_color::convert(
            &profile,
            &pictura_color::Profile::srgb(),
            &[value; 3],
            1,
            1,
            3,
            8,
            pictura_color::Intent::RelativeColorimetric,
            false,
        )
        .unwrap()[1]
    };
    // PQ mid code is a few percent of peak: far darker than SDR mid grey.
    assert!(to_srgb("cicp-pq.avif", 128) < 90);
    // P3 shares sRGB's curve and white: neutral grey stays put.
    assert_near(i32::from(to_srgb("cicp-p3.avif", 128)), 128, 2, "P3 grey");
}

#[test]
fn avif_imports_exif_and_xmp() {
    let doc = open("meta.avif");
    let resources = decode_image_resources(&doc);
    let exif = resources
        .iter()
        .find(|r| r.id == EXIF_DATA_1)
        .expect("EXIF resource");
    assert!(exif.data.starts_with(b"MM\0*"));
    assert!(exif.data.windows(5).any(|w| w == b"AVIF!"));
    let xmp = resources
        .iter()
        .find(|r| r.id == XMP_METADATA)
        .expect("XMP resource");
    assert!(xmp.data.windows(12).any(|w| w == b"avif-fixture"));
    let icc = std::fs::read(
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/psd_icc_rgb.icc"),
    )
    .unwrap();
    assert_eq!(
        doc.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
}

#[test]
fn avif_signature_needs_avif_brand() {
    let dir = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/avif");
    for entry in std::fs::read_dir(dir).unwrap() {
        let path = entry.unwrap().path();
        if path.extension().is_some_and(|e| e == "avif") {
            let name = path.file_name().unwrap().to_string_lossy().into_owned();
            let bytes = std::fs::read(&path).unwrap();
            assert_eq!(is_avif(&bytes), name != "heic-brand.avif", "{name}");
        }
    }
    assert!(
        decode_avif_document(&fixture("heic-brand.avif"), "x", ImageBudget::default()).is_none()
    );
    assert!(!is_avif(b"\x89PNG\r\n\x1a\n"));
    assert!(!is_avif(b""));
}

#[test]
fn avif_refuses_truncated_and_malformed() {
    for name in ["rgba8.avif", "grid.avif", "meta.avif"] {
        let bytes = fixture(name);
        for len in 0..bytes.len() {
            let _ = decode_avif_document(&bytes[..len], "t", ImageBudget::default());
        }
        assert!(
            decode_avif_document(&bytes[..bytes.len() - 1], "t", ImageBudget::default()).is_none()
        );
        // Corrupt each header byte in turn: any result but a panic is fine.
        for i in 0..bytes.len().min(400) {
            let mut corrupt = bytes.clone();
            corrupt[i] ^= 0xA5;
            let _ = decode_avif_document(&corrupt, "t", ImageBudget::default());
            let _ = decode_avif(&corrupt, ImageBudget::default());
        }
    }
}

#[test]
fn avif_refuses_over_budget_before_decode() {
    let small = ImageBudget {
        max_dimension: 8,
        ..ImageBudget::default()
    };
    assert!(decode_avif_document(&fixture("rgb8-444.avif"), "t", small).is_none());
    // Declare a 60000 × 60000 image: refused from `ispe` alone, quickly.
    let mut bytes = fixture("rgb8-444.avif");
    let at = bytes.windows(4).position(|w| w == b"ispe").expect("ispe") + 8;
    bytes[at..at + 8].copy_from_slice(&[0, 0, 0xEA, 0x60, 0, 0, 0xEA, 0x60]);
    let started = std::time::Instant::now();
    assert!(decode_avif_document(&bytes, "t", ImageBudget::default()).is_none());
    assert!(started.elapsed().as_secs() < 2);
}

#[test]
fn avif_refuses_sequence_without_still() {
    let bytes = fixture("sequence.avif");
    assert!(is_avif(&bytes));
    assert!(decode_avif_document(&bytes, "t", ImageBudget::default()).is_none());
    assert!(decode_avif(&bytes, ImageBudget::default()).is_none());
}

// ---- export ----

/// Lossless AVIF codes AV1 quantizer index 0 on the WHT path, so the round trip
/// is exact at the written depth.
fn samples8(doc: &Document) -> Vec<u16> {
    rgba(doc).into_iter().flatten().map(u16::from).collect()
}

#[test]
fn avif_lossless_8bit_is_exact() {
    let lossless = avif_options(|o| o.lossless = true);
    let source = picture(23, 17, true);
    let reopened = reopen(&save(&source, &lossless, "lossless-rgba"));
    assert_eq!(reopened.document_bit_depth(), BitDepth::Eight);
    assert_eq!(samples8(&reopened), samples8(&source), "rgba");

    let opaque = picture(9, 5, false);
    let bytes = save(&opaque, &lossless, "lossless-rgb");
    assert!(
        !bytes.windows(4).any(|w| w == b"auxC"),
        "opaque saves no alpha item"
    );
    let reopened = reopen(&bytes);
    assert_eq!(samples8(&reopened), samples8(&opaque), "rgb");

    let gray = open("mono8.avif");
    let reopened = reopen(&save(&gray, &lossless, "lossless-gray"));
    assert_eq!(reopened.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(samples8(&reopened), samples8(&gray), "gray");

    // A non-sRGB profile leaves the sRGB CICP shortcut: the lossless stream
    // carries unspecified primaries/transfer and the profile carries colour.
    let tagged = open("meta.avif");
    let icc = tagged.source.working_profile().as_deref().unwrap().to_vec();
    let options = SaveOptions {
        icc: Some(icc.clone()),
        ..lossless
    };
    let reopened = reopen(&save(&tagged, &options, "lossless-icc"));
    assert_eq!(samples8(&reopened), samples8(&tagged), "icc");
    assert_eq!(
        reopened.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
}

#[test]
fn avif_lossless_10bit_is_exact() {
    let lossless = avif_options(|o| o.lossless = true);
    // The 10-bit value each sample rounds to, scaled back to 16 bits.
    let to_ten_and_back = |v: u16| {
        let ten = (u32::from(v) * 1023 + 32767) / 65535;
        ((ten * 65535 + 511) / 1023) as u16
    };

    let source = open("rgb12.avif");
    let reopened = reopen(&save(&source, &lossless, "lossless-16"));
    assert_eq!(reopened.document_bit_depth(), BitDepth::Sixteen);
    let expected: Vec<u16> = native16(&source).into_iter().map(to_ten_and_back).collect();
    assert_eq!(native16(&reopened), expected, "10-bit colour");

    let source = picture16(23, 17);
    let reopened = reopen(&save(&source, &lossless, "lossless-16-rgba"));
    let expected: Vec<u16> = native16(&source).into_iter().map(to_ten_and_back).collect();
    assert_eq!(native16(&reopened), expected, "10-bit colour and alpha");
}

#[test]
fn avif_lossy_quality_and_chroma() {
    let source = picture(64, 48, false);
    let encode = |quality: u8, chroma444: bool, tag: &str| {
        save(
            &source,
            &avif_options(|o| {
                o.quality = quality;
                o.chroma444 = chroma444;
            }),
            tag,
        )
    };
    let low = encode(30, true, "q30");
    let high = encode(90, true, "q90");
    assert!(low.len() < high.len(), "{} vs {}", low.len(), high.len());
    let subsampled = encode(90, false, "q90-420");
    // av1C's third byte carries chroma_subsampling_x (bit 3) and _y (bit 2).
    let flags = |bytes: &[u8]| {
        let at = bytes.windows(4).position(|w| w == b"av1C").expect("av1C") + 4;
        bytes[at + 2] & 0b1100
    };
    assert_eq!(flags(&high), 0);
    assert_eq!(flags(&subsampled), 0b1100);
    let mean_error = |bytes: &[u8]| {
        let reopened = reopen(bytes);
        let (a, b) = (rgba(&reopened), rgba(&source));
        let total: i64 = a
            .iter()
            .zip(&b)
            .flat_map(|(p, q)| (0..3).map(move |c| (i64::from(p[c]) - i64::from(q[c])).abs()))
            .sum();
        total as f64 / (a.len() * 3) as f64
    };
    assert!(mean_error(&high) < 4.0, "q90 error {}", mean_error(&high));
    // The picture's green channel is high-frequency noise: subsampling alone
    // costs a mean 12.7 levels, and libavif's q90 4:2:0 encode 12.6.
    assert!(
        mean_error(&subsampled) < 15.0,
        "q90 4:2:0 error {}",
        mean_error(&subsampled)
    );
    assert!(mean_error(&low) < 25.0, "q30 error {}", mean_error(&low));
}

#[test]
fn avif_output_reads_in_pillow() {
    if !pillow_avif() {
        eprintln!("skipping: Pillow has no AVIF support");
        return;
    }
    let cases = [
        (
            "rgb",
            picture(20, 14, false),
            avif_options(|o| o.quality = 92),
            "RGB",
        ),
        (
            "rgba",
            picture(20, 14, true),
            avif_options(|o| o.lossless = true),
            "RGBA",
        ),
        (
            "gray",
            open("mono8.avif"),
            avif_options(|o| o.lossless = true),
            "L",
        ),
        (
            "ten",
            open("rgb12.avif"),
            avif_options(|o| o.quality = 95),
            "RGB",
        ),
    ];
    for (tag, doc, options, mode) in cases {
        let tolerance = if options.avif.lossless { 0 } else { 10 };
        let bytes = save(&doc, &options, tag);
        let pillow = pillow_of(&bytes, tag);
        assert_eq!(pillow.mode, mode, "{tag}");
        assert_eq!(
            (pillow.width as u32, pillow.height as u32),
            (doc.width, doc.height)
        );
        let channels = mode.len().max(1);
        let ours = rgba(&doc);
        for (i, p) in ours.iter().enumerate() {
            for c in 0..channels {
                let theirs = pillow.pixels[i * channels + c];
                let mine = if mode == "L" { p[0] } else { p[c] };
                assert_near(
                    i32::from(theirs),
                    i32::from(mine),
                    tolerance,
                    &format!("{tag} {i} {c}"),
                );
            }
        }
    }
}

#[test]
fn avif_embeds_profile_exif_xmp() {
    let doc = open("meta.avif");
    let icc = doc.source.working_profile().as_deref().unwrap().to_vec();
    let options = SaveOptions {
        icc: Some(icc.clone()),
        ..SaveOptions::default()
    };
    let embedded = save(&doc, &options, "embedded");
    let reopened = reopen(&embedded);
    assert_eq!(
        reopened.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
    let resources = decode_image_resources(&reopened);
    assert!(resources
        .iter()
        .any(|r| r.id == EXIF_DATA_1 && r.data.windows(5).any(|w| w == b"AVIF!")));
    assert!(resources
        .iter()
        .any(|r| r.id == XMP_METADATA && r.data.windows(12).any(|w| w == b"avif-fixture")));

    let bare = save(&doc, &SaveOptions::default(), "bare");
    let reopened = reopen(&bare);
    assert!(
        reopened.source.working_profile().is_none(),
        "no profile without embedding"
    );

    if pillow_avif() {
        let with = pillow_of(&embedded, "embedded-pillow");
        let mut lines = with.info.lines();
        let keys = lines.next().unwrap();
        assert!(
            keys.contains("icc_profile") && keys.contains("exif") && keys.contains("xmp"),
            "{keys}"
        );
        assert!(keys.contains("avif-fixture"), "{keys}");
        assert_eq!(hex(lines.next().unwrap()), icc);
        assert!(hex(lines.next().unwrap()).windows(5).any(|w| w == b"AVIF!"));
        let without = pillow_of(&bare, "bare-pillow");
        assert!(
            without.info.lines().nth(1).unwrap().is_empty(),
            "no ICC in Pillow's view"
        );
    }
}

#[test]
fn avif_encode_is_deterministic() {
    let doc = picture(40, 30, true);
    let lossy = avif_options(|o| o.quality = 70);
    assert_eq!(save(&doc, &lossy, "det-a"), save(&doc, &lossy, "det-b"));
    let lossless = avif_options(|o| o.lossless = true);
    assert_eq!(
        save(&doc, &lossless, "det-lossless-a"),
        save(&doc, &lossless, "det-lossless-b")
    );
}

#[test]
fn avif_guarded_save_preserves_destination() {
    let path = temp("guarded");
    std::fs::write(&path, b"keep").unwrap();
    let refuse = || false;
    let result = save_document_with_jpeg_guarded(
        SaveKind::Avif,
        &picture(8, 8, false),
        &SaveOptions::default(),
        &path,
        None,
        Some(&refuse),
    );
    assert!(result.is_err());
    assert_eq!(std::fs::read(&path).unwrap(), b"keep");
    std::fs::remove_file(&path).unwrap();
}
