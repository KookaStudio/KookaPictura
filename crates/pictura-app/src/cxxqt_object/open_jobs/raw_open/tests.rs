//! The raw open's seed, preview and develop (`document/raw-open`, #400) on a
//! minimal uncompressed DNG written here.

use super::imp::*;
use super::store::{RawStores, StoreKind};
use cxx_qt_lib::QString;
use pictura_codec::ImageBudget;
use pictura_color::chroma;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU32, Ordering};

static COUNTER: AtomicU32 = AtomicU32::new(0);

/// A fresh, empty directory for one test's files.
pub(super) fn temp_dir() -> PathBuf {
    let n = COUNTER.fetch_add(1, Ordering::Relaxed);
    let dir = std::env::temp_dir().join(format!("pictura-raw-open-{}-{n}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    dir
}

pub(super) const PACKET_4300: &str = r#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" crs:Temperature="4300"/></rdf:RDF></x:xmpmeta>"#;

enum Value {
    Short(Vec<u16>),
    Long(Vec<u32>),
    Byte(Vec<u8>),
    Ascii(&'static str),
    Rational(Vec<(u32, u32)>),
    SRational(Vec<(i32, i32)>),
}

/// A little-endian, single-IFD, uncompressed 16-bit RGGB DNG, `width ×
/// height`, a smooth ramp; `ColorMatrix1` (XYZ-D50-to-ProPhoto at D50) when
/// `with_colour`, and an XMP packet when given.
pub(super) fn fixture_dng(
    width: u32,
    height: u32,
    with_colour: bool,
    xmp: Option<&str>,
) -> Vec<u8> {
    fixture_dng_edited(width, height, with_colour, xmp, |_| {})
}

/// The fixture as a CMYG sensor (#1796): planes cyan, magenta, yellow,
/// green, a 4 × 3 `ColorMatrix1` (the sRGB primaries' sums, a third each)
/// and a four-entry `AsShotNeutral`.
pub(super) fn fixture_cmyg_dng(width: u32, height: u32) -> Vec<u8> {
    fixture_dng_edited(width, height, false, None, |tags| {
        tags.retain(|(tag, _)| ![33422, 50728].contains(tag));
        let matrix: [i32; 12] = [
            -303, 560, 367, 1100, -580, 187, 757, 113, -153, -323, 627, 13,
        ];
        tags.extend([
            (33422, Value::Byte(vec![0, 1, 3, 2])),
            (50710, Value::Byte(vec![3, 4, 5, 1])),
            (
                50721,
                Value::SRational(matrix.iter().map(|&v| (v, 1000)).collect()),
            ),
            (50728, Value::Rational(vec![(1, 1), (1, 1), (1, 1), (1, 2)])),
        ]);
    })
}

/// The fixture with an `OpcodeList2` gain map (1 at the top left, 2 at
/// the bottom right) and an `OpcodeList3` radial vignette (#1814).
/// With `trim`, list 2 also holds a `TrimBounds` that drops the last two
/// columns before list 3.
pub(super) fn fixture_opcode_dng(width: u32, height: u32, trim: bool) -> Vec<u8> {
    let words = |v: &[u32]| v.iter().flat_map(|w| w.to_be_bytes()).collect::<Vec<u8>>();
    let list = |ops: &[(u32, Vec<u8>)]| {
        let mut out = words(&[ops.len() as u32]);
        for (id, params) in ops {
            out.extend(words(&[*id, 0x0104_0000, 0, params.len() as u32]));
            out.extend(params);
        }
        out
    };
    let doubles = |v: &[f64]| v.iter().flat_map(|d| d.to_be_bytes()).collect::<Vec<u8>>();
    let mut gain = words(&[0, 0, height, width, 0, 1, 1, 1, 2, 2]);
    gain.extend(doubles(&[1.0, 1.0, 0.0, 0.0]));
    gain.extend(words(&[1]));
    gain.extend([1f32, 1.5, 1.5, 2.0].iter().flat_map(|v| v.to_be_bytes()));
    let mut two = vec![(9, gain)];
    if trim {
        two.push((6, words(&[0, 0, height, width - 2])));
    }
    let vignette = doubles(&[0.4, 0.0, 0.0, 0.0, 0.0, 0.5, 0.5]);
    fixture_dng_edited(width, height, true, None, |tags| {
        tags.extend([
            (51009, Value::Byte(list(&two))),
            (51022, Value::Byte(list(&[(3, vignette)]))),
        ]);
    })
}

fn fixture_dng_edited(
    width: u32,
    height: u32,
    with_colour: bool,
    xmp: Option<&str>,
    edit: impl FnOnce(&mut Vec<(u16, Value)>),
) -> Vec<u8> {
    let mut samples = Vec::with_capacity((width * height * 2) as usize);
    for y in 0..height {
        for x in 0..width {
            let v = 8000 + (x * 40000 / width.max(1)) as u16 + (y * 9000 / height.max(1)) as u16;
            samples.extend(v.to_le_bytes());
        }
    }
    let strip_at = 8u32;
    let ifd_at = strip_at + samples.len() as u32;
    let mut tags: Vec<(u16, Value)> = vec![
        (254, Value::Long(vec![0])),
        (256, Value::Long(vec![width])),
        (257, Value::Long(vec![height])),
        (258, Value::Short(vec![16])),
        (259, Value::Short(vec![1])),
        (262, Value::Short(vec![32803])),
        (273, Value::Long(vec![strip_at])),
        (277, Value::Short(vec![1])),
        (278, Value::Long(vec![height])),
        (279, Value::Long(vec![samples.len() as u32])),
        (33421, Value::Short(vec![2, 2])),
        (33422, Value::Byte(vec![0, 1, 1, 2])),
        (50706, Value::Byte(vec![1, 4, 0, 0])),
        (50708, Value::Ascii("Test Cam")),
        (50728, Value::Rational(vec![(1, 1), (1, 1), (1, 1)])),
        (50778, Value::Short(vec![23])),
    ];
    if with_colour {
        let m = chroma::xyz_d50_to_pro_photo();
        let values = m
            .iter()
            .flatten()
            .map(|&v| ((v * 10000.0).round() as i32, 10000))
            .collect();
        tags.push((50721, Value::SRational(values)));
    }
    if let Some(packet) = xmp {
        tags.push((700, Value::Byte(packet.as_bytes().to_vec())));
    }
    edit(&mut tags);
    let mut out = b"II".to_vec();
    out.extend(42u16.to_le_bytes());
    out.extend(ifd_at.to_le_bytes());
    out.extend(&samples);
    append_fixture_ifd(&mut out, tags);
    out
}

fn append_fixture_ifd(out: &mut Vec<u8>, mut tags: Vec<(u16, Value)>) -> u32 {
    tags.sort_by_key(|(tag, _)| *tag);
    let ifd_at = out.len() as u32;
    let table_len = 2 + tags.len() as u32 * 12 + 4;
    let mut blob_at = ifd_at + table_len;
    let mut table = Vec::new();
    let mut blobs = Vec::new();
    table.extend((tags.len() as u16).to_le_bytes());
    for (tag, value) in &tags {
        let (typ, count, bytes) = match value {
            Value::Short(v) => (
                3u16,
                v.len(),
                v.iter().flat_map(|x| x.to_le_bytes()).collect(),
            ),
            Value::Long(v) => (4, v.len(), v.iter().flat_map(|x| x.to_le_bytes()).collect()),
            Value::Byte(v) => (1, v.len(), v.clone()),
            Value::Ascii(s) => {
                let mut b = s.as_bytes().to_vec();
                b.push(0);
                (2, b.len(), b)
            }
            Value::Rational(v) => (
                5,
                v.len(),
                v.iter()
                    .flat_map(|(n, d)| [n.to_le_bytes(), d.to_le_bytes()].concat())
                    .collect(),
            ),
            Value::SRational(v) => (
                10,
                v.len(),
                v.iter()
                    .flat_map(|(n, d)| [n.to_le_bytes(), d.to_le_bytes()].concat())
                    .collect::<Vec<u8>>(),
            ),
        };
        table.extend(tag.to_le_bytes());
        table.extend(typ.to_le_bytes());
        table.extend((count as u32).to_le_bytes());
        if bytes.len() <= 4 {
            let mut inline = bytes.clone();
            inline.resize(4, 0);
            table.extend(inline);
        } else {
            table.extend(blob_at.to_le_bytes());
            blob_at += bytes.len() as u32;
            blobs.extend(bytes);
        }
    }
    table.extend(0u32.to_le_bytes());
    out.extend(table);
    out.extend(blobs);
    ifd_at
}

pub(super) fn fixture_orf() -> Vec<u8> {
    let width = 16u32;
    let height = 12u32;
    let mut out = b"IIRO\0\0\0\0".to_vec();
    for i in 0..width * height {
        out.extend((8000u16 + i as u16 * 170).to_le_bytes());
    }
    let mut note = b"OLYMPUS\0II\x03\0".to_vec();
    append_fixture_ifd(
        &mut note,
        vec![
            (0x1011, Value::Short(vec![256, 0, 0, 0, 256, 0, 0, 0, 256])),
            (0x1017, Value::Short(vec![256])),
            (0x1018, Value::Short(vec![256])),
        ],
    );
    let exif = append_fixture_ifd(
        &mut out,
        vec![
            (37500, Value::Byte(note)),
            (0xa302, Value::Byte(vec![2, 0, 2, 0, 0, 1, 1, 2])),
        ],
    );
    let first = append_fixture_ifd(
        &mut out,
        vec![
            (256, Value::Long(vec![width])),
            (257, Value::Long(vec![height])),
            (258, Value::Short(vec![16])),
            (259, Value::Short(vec![1])),
            (273, Value::Long(vec![8])),
            (278, Value::Long(vec![height])),
            (279, Value::Long(vec![width * height * 2])),
            (34665, Value::Long(vec![exif])),
        ],
    );
    out[4..8].copy_from_slice(&first.to_le_bytes());
    out
}

pub(super) fn write(dir: &Path, name: &str, bytes: &[u8]) -> PathBuf {
    let path = dir.join(name);
    std::fs::write(&path, bytes).unwrap();
    path
}

/// Stores with `preferred` first and the database in `dir/db`.
pub(super) fn stores(dir: &Path, preferred: StoreKind) -> RawStores {
    RawStores {
        preferred,
        ignore_dng_sidecar: false,
        database: Some(dir.join("db")),
    }
}

pub(super) fn pending_with(path: &Path, stores: &RawStores) -> PendingRaw {
    decode_pending(
        path.to_str().unwrap(),
        &ImageBudget::default(),
        stores,
        &|_, _| {},
    )
    .expect("fixture decodes")
}

fn pending(path: &Path) -> PendingRaw {
    pending_with(path, &stores(path.parent().unwrap(), StoreKind::Database))
}

/// A packet whose one description carries `attributes`.
pub(super) fn crs_packet(attributes: &str) -> String {
    format!(
        r#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" {attributes}/></rdf:RDF></x:xmpmeta>"#
    )
}

#[test]
fn raw_sniff_detects_by_signature() {
    let dir = temp_dir();
    let dng = write(&dir, "shot.tif", &fixture_dng(16, 12, true, None));
    let mut plain = fixture_dng(16, 12, true, None);
    // Rename the DNGVersion tag so the file is a plain TIFF.
    let at = plain
        .windows(4)
        .position(|w| w == [0x12, 0xC6, 1, 0])
        .expect("DNGVersion entry");
    plain[at..at + 2].copy_from_slice(&0xC5FFu16.to_le_bytes());
    let tiff = write(&dir, "plain.tif", &plain);
    // A TIFF whose IFD0 names make SONY is a Sony ARW, whatever its name.
    let mut sony =
        b"II*\0\x08\0\0\0\x01\0\x0F\x01\x02\0\x05\0\0\0\x1A\0\0\0\0\0\0\0SONY\0".to_vec();
    let arw = write(&dir, "sony.tif", &sony);
    sony[26..30].copy_from_slice(b"SANY");
    let other = write(&dir, "other.tif", &sony);
    // An Olympus header is enough to name an ORF.
    let olympus = write(&dir, "olympus.tif", b"IIRO\x08\0\0\0\0\0\0\0\0\0");
    // So is a Panasonic one for an RW2.
    let panasonic = write(&dir, "panasonic.tif", b"IIU\0\x08\0\0\0\0\0\0\0\0\0");
    // A CR3 is an ISO media file of brand `crx `; another brand is not.
    let canon = write(
        &dir,
        "IMG_0001.mp4",
        b"\0\0\0\x18ftypcrx \0\0\0\x01crx isom",
    );
    let movie = write(&dir, "clip.cr3", b"\0\0\0\x18ftypisom\0\0\x02\0isomiso2");
    // A Fujifilm header names a RAF, whatever the extension.
    let fuji = write(&dir, "fuji.dat", b"FUJIFILMCCD-RAW 0201FF000000");
    // A Panasonic `.RAW` routes by its header; a Photoshop Raw `.RAW` (bare
    // interleaved pixels) does not.
    let panasonic_raw = write(&dir, "P1000001.RAW", b"IIU\0\x08\0\0\0\0\0\0\0\0\0");
    let photoshop_raw = write(&dir, "pixels.RAW", &[0x80u8; 48]);
    let sniff = |p: &Path| raw_sniff_path(&QString::from(p.to_str().unwrap()));
    assert!(sniff(&panasonic_raw));
    assert!(!sniff(&photoshop_raw));
    assert!(sniff(&dng));
    assert!(sniff(&arw));
    assert!(sniff(&olympus));
    assert!(sniff(&panasonic));
    assert!(sniff(&canon));
    assert!(sniff(&fuji));
    assert!(!sniff(&movie));
    assert!(!sniff(&other));
    assert!(!sniff(&tiff));
    assert!(!sniff(&dir.join("missing.dng")));
}

#[test]
fn raw_sniff_detects_past_prefix_ifd0() {
    let dir = temp_dir();
    let path = write(&dir, "late.dng", &fixture_dng(480, 320, true, None));
    let bytes = std::fs::read(&path).unwrap();
    assert!(!pictura_codec::sniff_raw_prefix(&bytes[..256 * 1024]));
    assert!(raw_sniff_path(&QString::from(path.to_str().unwrap())));
}

#[test]
fn raw_sniff_detects_straddling_ifd0() {
    let dir = temp_dir();
    let bytes = fixture_dng_edited(360, 320, true, None, |tags| {
        tags.extend((1000..4000u16).map(|tag| (tag, Value::Long(vec![0]))));
    });
    let path = write(&dir, "straddle.dng", &bytes);
    assert!(!pictura_codec::sniff_raw_prefix(&bytes[..256 * 1024]));
    assert!(raw_sniff_path(&QString::from(path.to_str().unwrap())));
}

#[test]
fn develop_matches_codec_at_seed() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let pending = pending(&path);
    let seed = pending.seed.clone();
    let codec = pictura_codec::develop_raw(
        pending.source.camera.clone(),
        &pending.source.look,
        pictura_codec::WhiteBalance {
            temperature: seed.basic.temperature.unwrap(),
            tint: seed.basic.tint.unwrap(),
        },
    )
    .unwrap();
    let app = develop_pixels(
        pending.source.camera.clone(),
        &pending.source.look,
        pending.source.as_shot,
        &seed,
    )
    .unwrap();
    assert_eq!((app.width, app.height), (16, 12));
    assert_eq!(app.rgb, codec.rgb);
}

#[test]
fn seed_uses_as_shot_white_balance() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let pending = pending(&path);
    let as_shot = pending.source.as_shot;
    assert_eq!(
        pending.seed.basic.temperature,
        Some(as_shot.temperature.round())
    );
    assert_eq!(pending.seed.basic.tint, Some(as_shot.tint.round()));
    assert_eq!(pending.seed.basic.exposure, None);
}

#[test]
fn sidecar_overrides_seed() {
    let dir = temp_dir();
    let path = write(
        &dir,
        "shot.dng",
        &fixture_dng(16, 12, true, Some(PACKET_4300)),
    );
    write(
        &dir,
        "shot.xmp",
        br#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" crs:Temperature="3200" crs:Exposure2012="+1.00"/></rdf:RDF></x:xmpmeta>"#,
    );
    let pending = pending(&path);
    assert_eq!(pending.seed.basic.temperature, Some(3200.0));
    assert_eq!(pending.seed.basic.exposure, Some(1.0));
}

#[test]
fn embedded_xmp_seeds_without_sidecar() {
    let dir = temp_dir();
    let path = write(
        &dir,
        "shot.dng",
        &fixture_dng(16, 12, true, Some(PACKET_4300)),
    );
    assert_eq!(pending(&path).seed.basic.temperature, Some(4300.0));
}

#[test]
fn preview_follows_temperature() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(32, 24, true, None));
    let pending = pending(&path);
    let ratio = |kelvin: f64| {
        let mut settings = pending.seed.clone();
        settings.basic.temperature = Some(kelvin);
        let (rgba, w, h) = preview_rgba(&pending, &settings, 16).expect("preview");
        assert!(w.max(h) <= 16);
        let (mut r, mut b) = (0f64, 0f64);
        for px in rgba.as_chunks::<4>().0.iter() {
            r += px[0] as f64;
            b += px[2] as f64;
        }
        r / b.max(1.0)
    };
    assert!(ratio(9000.0) > ratio(3000.0));
}

#[test]
fn preferred_store_is_read_first() {
    let dir = temp_dir();
    let bytes = fixture_dng(16, 12, true, None);
    let path = write(&dir, "shot.dng", &bytes);
    write(
        &dir,
        "shot.xmp",
        crs_packet(r#"crs:Exposure2012="+1.00""#).as_bytes(),
    );
    let db = dir.join("db");
    std::fs::create_dir_all(&db).unwrap();
    let key = pictura_codec::raw_settings_key(&bytes);
    write(
        &db,
        &format!("{key}.xmp"),
        crs_packet(r#"crs:Exposure2012="-1.00""#).as_bytes(),
    );
    let exposure = |kind| pending_with(&path, &stores(&dir, kind)).seed.basic.exposure;
    assert_eq!(exposure(StoreKind::Database), Some(-1.0));
    assert_eq!(exposure(StoreKind::Sidecar), Some(1.0));
}

#[test]
fn record_seeds_every_tab() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    write(
        &dir,
        "shot.xmp",
        crs_packet(r#"crs:Sharpness="55" crs:SplitToningShadowHue="210""#).as_bytes(),
    );
    let seed = pending(&path).seed;
    assert_eq!(seed.detail.sharpen_amount, Some(55));
    assert_eq!(seed.split_toning.shadow_hue, Some(210));
}

#[test]
fn as_shot_record_keeps_as_shot_balance() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    write(
        &dir,
        "shot.xmp",
        crs_packet(r#"crs:WhiteBalance="As Shot" crs:Temperature="9000""#).as_bytes(),
    );
    let pending = pending(&path);
    assert_eq!(
        pending.seed.basic.temperature,
        Some(pending.source.as_shot.temperature.round())
    );
}

/// `settings` with its Exposure set to `stops`.
fn with_exposure(
    settings: &pictura_core::PicturaRawSettings,
    stops: f64,
) -> pictura_core::PicturaRawSettings {
    let mut s = settings.clone();
    s.basic.exposure = Some(stops);
    s
}

fn mean(rgb: &[u16]) -> f64 {
    rgb.iter().map(|&v| f64::from(v)).sum::<f64>() / rgb.len() as f64
}

// raw_open_exposure_linear
#[test]
fn exposure_joins_the_baseline_before_the_clip() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let pending = pending(&path);
    let source = &pending.source;
    let seed = pending.seed.clone();
    let develop = |settings: &pictura_core::PicturaRawSettings| {
        develop_pixels(
            source.camera.clone(),
            &source.look,
            source.as_shot,
            settings,
        )
        .unwrap()
    };
    for stops in [1.0, -1.0] {
        let mut look = source.look.clone();
        look.color.baseline_exposure += stops;
        let codec = pictura_codec::develop_raw(
            source.camera.clone(),
            &look,
            pictura_codec::WhiteBalance {
                temperature: seed.basic.temperature.unwrap(),
                tint: seed.basic.tint.unwrap(),
            },
        )
        .unwrap();
        assert_eq!(
            develop(&with_exposure(&seed, stops)).rgb,
            codec.rgb,
            "{stops}"
        );
    }
    assert!(mean(&develop(&with_exposure(&seed, 1.0)).rgb) > mean(&develop(&seed).rgb));
}

// raw_open_exposure_recovers
#[test]
fn negative_exposure_recovers_clipped_highlights() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let pending = pending(&path);
    let mut look = pending.source.look.clone();
    look.color.as_shot_neutral = Some([1.0, 1.0, 1.0]);
    look.color.baseline_exposure = 2.0;
    look.crop = pictura_codec::DngCrop {
        x: 0.0,
        y: 0.0,
        width: 16.0,
        height: 12.0,
    };
    look.orientation = 1;
    let as_shot = pictura_codec::as_shot_transform(&look.color)
        .unwrap()
        .white_balance;
    let mut settings = pending.seed.clone();
    settings.basic.temperature = Some(as_shot.temperature);
    settings.basic.tint = Some(as_shot.tint);
    // Left half linear 0.3, right half 0.4: both above white at +2 stops.
    let (w, h) = (16, 12);
    let camera = pictura_codec::CameraRgb {
        width: w,
        height: h,
        rgb: (0..w * h)
            .flat_map(|i| [if i % w < w / 2 { 19661u16 } else { 26214 }; 3])
            .collect(),
    };
    let patches = |stops| {
        let out = develop_pixels(
            camera.clone(),
            &look,
            as_shot,
            &with_exposure(&settings, stops),
        )
        .unwrap();
        let px = |x: usize| out.rgb[(h / 2 * w + x) * 3..][..3].to_vec();
        (px(2), px(w - 3))
    };
    let (dim, bright) = patches(0.0);
    assert_eq!(dim, vec![65535; 3]);
    assert_eq!(bright, vec![65535; 3]);
    let (dim, bright) = patches(-2.0);
    assert!(bright.iter().all(|&v| v < 65535), "{bright:?}");
    assert!(
        dim.iter().zip(&bright).all(|(d, b)| d < b),
        "{dim:?} {bright:?}"
    );
}

#[test]
fn develop_applies_tool_geometry_and_local_tools() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let pending = pending(&path);
    let source = &pending.source;
    let seed = pending.seed.clone();
    let develop = |settings: &pictura_core::PicturaRawSettings| {
        develop_pixels(
            source.camera.clone(),
            &source.look,
            source.as_shot,
            settings,
        )
        .unwrap()
    };
    let base = develop(&seed);
    assert_eq!((base.width, base.height), (16, 12));

    let mut rotated = seed.clone();
    rotated.tools.rotation = Some(1);
    let turned = develop(&rotated);
    assert_eq!((turned.width, turned.height), (12, 16));

    let mut cropped = seed.clone();
    cropped.tools.crop = Some(pictura_core::RawCrop {
        x: 0.0,
        y: 0.0,
        width: 0.5,
        height: 0.5,
        angle_deg: 0.0,
    });
    let cut = develop(&cropped);
    assert_eq!((cut.width, cut.height), (8, 6));

    let mut local = seed.clone();
    local.tools.locals.push(pictura_core::RawLocalAdjustment {
        kind: pictura_core::RawLocalKind::Brush,
        points: vec![[0.5, 0.5]],
        radius: 0.4,
        feather: 0.2,
        effects: pictura_core::RawLocalEffects {
            exposure: 1.0,
            ..Default::default()
        },
        ..Default::default()
    });
    let edited = develop(&local);
    assert_ne!(edited.rgb, base.rgb);
}
