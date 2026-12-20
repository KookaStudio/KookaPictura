//! Save Image (`document/raw-save-image`, #402): the worker's output, its
//! refusals and cancellation, and the default name, on the minimal DNG of
//! `tests.rs`, a minimal SuperCCD RAF (#1621), and a CMYG and a lossy save,
//! and a lossy source saved again (#1796), and a Canon sRAW (#1875), and a
//! DNG with opcode lists (#1814).

use super::imp::PendingRaw;
use super::save_dng::{
    default_dng_path, save_dng, DngOptions, DngOutcome, DngRequest, PreviewSize,
};
use super::store::StoreKind;
use super::tests::{
    crs_packet, fixture_cmyg_dng, fixture_dng, fixture_opcode_dng, pending_with, stores, temp_dir,
    write,
};
use pictura_codec::{DngCompatibility, ImageBudget};
use pictura_core::PicturaRawSettings;
use std::path::{Path, PathBuf};

/// The start of the `image` crate's baseline JPEG (SOI then a JFIF APP0);
/// lossless-JPEG tiles start with a DHT instead.
const JFIF: &[u8] = &[0xFF, 0xD8, 0xFF, 0xE0];

fn options(
    target: PathBuf,
    preview: PreviewSize,
    embed_original: bool,
    linear: bool,
) -> DngOptions {
    DngOptions {
        target,
        compatibility: DngCompatibility::default(),
        preview,
        embed_original,
        linear,
        lossy: false,
    }
}

fn save(
    pending: &PendingRaw,
    settings: PicturaRawSettings,
    options: DngOptions,
    cancelled: bool,
) -> Result<DngOutcome, String> {
    let request = DngRequest::new(pending, settings, options);
    save_dng(&request, &ImageBudget::default(), &|_| {}, &|| cancelled)
}

fn contains(haystack: &[u8], needle: &[u8]) -> bool {
    haystack.windows(needle.len()).any(|w| w == needle)
}

fn setup(name: &str) -> (PathBuf, PathBuf, Vec<u8>, PendingRaw) {
    let dir = temp_dir();
    let bytes = fixture_dng(16, 12, true, None);
    let path = write(&dir, name, &bytes);
    let pending = pending_with(&path, &stores(&dir, StoreKind::Database));
    (dir, path, bytes, pending)
}

// raw_save_default_path
#[test]
fn default_dng_path_skips_taken_names() {
    let dir = temp_dir();
    write(&dir, "shot.dng", b"x");
    write(&dir, "shot-1.dng", b"x");
    assert_eq!(
        default_dng_path(&dir.join("shot.dng")),
        dir.join("shot-2.dng")
    );
    let empty = temp_dir();
    assert_eq!(
        default_dng_path(&empty.join("frame.cr2")),
        empty.join("frame.dng")
    );
}

// raw_save_dng_contents
#[test]
fn saved_mosaic_dng_holds_settings_and_original() {
    let (dir, _, bytes, pending) = setup("shot.dng");
    let mut settings = pending.seed.clone();
    settings.basic.exposure = Some(0.5);
    let target = dir.join("out.dng");
    assert_eq!(
        save(
            &pending,
            settings,
            options(target.clone(), PreviewSize::Medium, true, false),
            false
        ),
        Ok(DngOutcome::Written)
    );
    let out = std::fs::read(&target).unwrap();
    let budget = ImageBudget::default();
    let written = pictura_codec::read_dng(&out, &budget).unwrap();
    let source = pictura_codec::read_raw(&bytes, &budget).unwrap();
    assert_eq!(written.samples, source.samples);
    assert_eq!(written.cfa, source.cfa);
    assert_eq!(written.default_crop, source.default_crop);
    assert_eq!(written.orientation, source.orientation);
    assert_eq!(written.color, source.color);
    let xmp = pictura_codec::raw_xmp(&out).expect("settings embedded");
    assert_eq!(
        pictura_codec::pictura_raw_from_xmp(&xmp).basic.exposure,
        Some(0.5)
    );
    assert!(contains(&out, JFIF), "Medium preview written");
    assert_eq!(pictura_codec::read_original_raw(&out), Some(bytes));
}

// raw_save_dng_linear
#[test]
fn saved_linear_dng_holds_camera_rgb() {
    let (dir, _, bytes, pending) = setup("shot.dng");
    let target = dir.join("linear.dng");
    assert_eq!(
        save(
            &pending,
            pending.seed.clone(),
            options(target.clone(), PreviewSize::None, false, true),
            false
        ),
        Ok(DngOutcome::Written)
    );
    let out = std::fs::read(&target).unwrap();
    let budget = ImageBudget::default();
    let written = pictura_codec::read_linear_dng(&out, &budget).unwrap();
    let source = pictura_codec::decode_raw_source(&bytes, &budget).unwrap();
    assert_eq!(written.camera, source.camera);
    assert!(!contains(&out, JFIF), "no preview IFD");
    assert_eq!(pictura_codec::read_original_raw(&out), None);
}

/// A 16 × 24 SuperCCD RAF of 14-bit words from a FinePix S7000, a body the
/// colour table holds: the header, a camera JPEG holding only make and
/// model, the directory records, and the words.
fn superccd_raf() -> Vec<u8> {
    let mut tiff = b"II*\0\x08\0\0\0\x02\0".to_vec();
    for (tag, at, text) in [
        (271u16, 38u32, "FUJIFILM\0\0"),
        (272, 48, "FinePix S7000\0"),
    ] {
        tiff.extend(tag.to_le_bytes());
        tiff.extend(2u16.to_le_bytes());
        tiff.extend((text.trim_end_matches('\0').len() as u32 + 1).to_le_bytes());
        tiff.extend(at.to_le_bytes());
    }
    tiff.extend(0u32.to_le_bytes());
    tiff.extend(b"FUJIFILM\0\0FinePix S7000\0");
    let mut jpeg = vec![0xFF, 0xD8, 0xFF, 0xE1];
    jpeg.extend(((tiff.len() + 8) as u16).to_be_bytes());
    jpeg.extend(b"Exif\0\0");
    jpeg.extend(tiff);
    jpeg.extend([0xFF, 0xD9]);

    let records: [(u16, Vec<u8>); 4] = [
        (
            0x0100,
            [24u16, 16].iter().flat_map(|v| v.to_be_bytes()).collect(),
        ),
        (
            0x0121,
            [12u16, 32].iter().flat_map(|v| v.to_be_bytes()).collect(),
        ),
        (0x0130, vec![0x80, 0x81, 0x82, 0x83]),
        (
            0x2FF0,
            [80u16, 167, 80, 119]
                .iter()
                .flat_map(|v| v.to_be_bytes())
                .collect(),
        ),
    ];
    let mut directory = (records.len() as u32).to_be_bytes().to_vec();
    for (tag, value) in records {
        directory.extend(tag.to_be_bytes());
        directory.extend((value.len() as u16).to_be_bytes());
        directory.extend(value);
    }
    let words: Vec<u8> = (0..16 * 24u32)
        .flat_map(|i| ((i.wrapping_mul(2_654_435_761) >> 18) as u16 % 15000 + 400).to_le_bytes())
        .collect();

    let mut out = b"FUJIFILMCCD-RAW 0201FF000000".to_vec();
    let mut name = b"FinePix S7000".to_vec();
    name.resize(32, 0);
    out.extend(name);
    out.extend(b"0100");
    out.resize(0x94, 0);
    for (i, body) in [jpeg, directory, words].into_iter().enumerate() {
        let (at, len) = (out.len() as u32, body.len() as u32);
        out[0x54 + 8 * i..0x58 + 8 * i].copy_from_slice(&at.to_be_bytes());
        out[0x58 + 8 * i..0x5C + 8 * i].copy_from_slice(&len.to_be_bytes());
        out.extend(body);
    }
    out
}

// raw_save_superccd_linear
#[test]
fn superccd_raw_saves_linear() {
    let dir = temp_dir();
    let bytes = superccd_raf();
    let path = write(&dir, "shot.raf", &bytes);
    let pending = pending_with(&path, &stores(&dir, StoreKind::Database));
    let target = dir.join("out.dng");
    assert_eq!(
        save(
            &pending,
            pending.seed.clone(),
            options(target.clone(), PreviewSize::None, false, false),
            false
        ),
        Ok(DngOutcome::Written)
    );
    let out = std::fs::read(&target).unwrap();
    let budget = ImageBudget::default();
    let written = pictura_codec::read_linear_dng(&out, &budget).expect("a linear DNG");
    let source = pictura_codec::decode_raw_source(&bytes, &budget).unwrap();
    assert_eq!((source.camera.width, source.camera.height), (21, 16));
    assert_eq!(written.camera, source.camera);
}

/// The first SubIFD's `(tag, value or offset)` entries.
fn image_entries(dng: &[u8]) -> Vec<(u64, u64)> {
    let le = |at: usize, n: usize| -> u64 {
        dng[at..at + n]
            .iter()
            .rev()
            .fold(0, |acc, &b| (acc << 8) | b as u64)
    };
    let entries = |ifd: usize| (0..le(ifd, 2) as usize).map(move |i| ifd + 2 + 12 * i);
    let ifd0 = le(4, 4) as usize;
    let Some(sub) = entries(ifd0).find(|&e| le(e, 2) == 330) else {
        return Vec::new();
    };
    let first = match le(sub + 4, 4) {
        1 => le(sub + 8, 4),
        _ => le(le(sub + 8, 4) as usize, 4),
    } as usize;
    entries(first).map(|e| (le(e, 2), le(e + 8, 4))).collect()
}

/// The compression of the writer's full-resolution image: IFD0's first
/// SubIFD, little-endian, its tag 259 (SHORT) read from the entry table.
fn image_compression(dng: &[u8]) -> Option<u64> {
    let le = |at: usize, n: usize| -> u64 {
        dng[at..at + n]
            .iter()
            .rev()
            .fold(0, |acc, &b| (acc << 8) | b as u64)
    };
    let entries = |ifd: usize| (0..le(ifd, 2) as usize).map(move |i| ifd + 2 + 12 * i);
    let ifd0 = le(4, 4) as usize;
    let sub = entries(ifd0).find(|&e| le(e, 2) == 330)?;
    let first = match le(sub + 4, 4) {
        1 => le(sub + 8, 4),
        _ => le(le(sub + 8, 4) as usize, 4),
    } as usize;
    entries(first)
        .find(|&e| le(e, 2) == 259)
        .map(|e| le(e + 8, 2))
}

// raw_save_lossy
#[test]
fn lossy_save_writes_linear_lossy() {
    let (dir, _, bytes, pending) = setup("shot.dng");
    let target = dir.join("lossy.dng");
    let mut opts = options(target.clone(), PreviewSize::None, false, false);
    opts.lossy = true;
    assert_eq!(
        save(&pending, pending.seed.clone(), opts, false),
        Ok(DngOutcome::Written)
    );
    let out = std::fs::read(&target).unwrap();
    assert_eq!(image_compression(&out), Some(34892));
    let budget = ImageBudget::default();
    let written = pictura_codec::read_linear_dng(&out, &budget).expect("a linear DNG");
    let source = pictura_codec::decode_raw_source(&bytes, &budget).unwrap();
    assert_eq!(
        (written.camera.width, written.camera.height),
        (source.camera.width, source.camera.height)
    );
}

// raw_save_linear_source
#[test]
fn lossy_source_saves_with_default_options() {
    let (dir, _, _, pending) = setup("shot.dng");
    let lossy = dir.join("lossy.dng");
    let mut opts = options(lossy.clone(), PreviewSize::None, false, false);
    opts.lossy = true;
    assert_eq!(
        save(&pending, pending.seed.clone(), opts, false),
        Ok(DngOutcome::Written)
    );
    // Reopened, the lossy DNG is linear: Save Image with every box off keeps
    // it linear instead of asking it for a mosaic.
    let reopened = pending_with(&lossy, &stores(&dir, StoreKind::Database));
    let target = dir.join("again.dng");
    assert_eq!(
        save(
            &reopened,
            reopened.seed.clone(),
            options(target.clone(), PreviewSize::None, false, false),
            false
        ),
        Ok(DngOutcome::Written)
    );
    let out = std::fs::read(&target).unwrap();
    assert_eq!(image_compression(&out), Some(7));
    let budget = ImageBudget::default();
    let written = pictura_codec::read_linear_dng(&out, &budget).expect("a linear DNG");
    let source = pictura_codec::read_linear_dng(&std::fs::read(&lossy).unwrap(), &budget).unwrap();
    assert_eq!(written.camera, source.camera);
}

// raw_save_cmyg_linear
#[test]
fn cmyg_raw_saves_linear() {
    let dir = temp_dir();
    let bytes = fixture_cmyg_dng(16, 12);
    let path = write(&dir, "cmyg.dng", &bytes);
    let pending = pending_with(&path, &stores(&dir, StoreKind::Database));
    let target = dir.join("out.dng");
    assert_eq!(
        save(
            &pending,
            pending.seed.clone(),
            options(target.clone(), PreviewSize::None, false, false),
            false
        ),
        Ok(DngOutcome::Written)
    );
    let out = std::fs::read(&target).unwrap();
    let budget = ImageBudget::default();
    let written = pictura_codec::read_linear_dng(&out, &budget).expect("a linear DNG");
    let source = pictura_codec::decode_raw_source(&bytes, &budget).unwrap();
    assert_eq!(written.camera, source.camera);
}

// raw_save_refuses
#[test]
fn save_refuses_source_and_changed_file() {
    let (dir, path, _, pending) = setup("shot.dng");
    let onto_source = save(
        &pending,
        pending.seed.clone(),
        options(path.clone(), PreviewSize::None, false, false),
        false,
    )
    .unwrap_err();
    assert!(onto_source.contains("shot.dng"), "{onto_source}");

    let rewritten = fixture_dng(
        16,
        12,
        true,
        Some(&crs_packet(r#"crs:Exposure2012="+1.00""#)),
    );
    std::fs::write(&path, &rewritten).unwrap();
    let changed = save(
        &pending,
        pending.seed.clone(),
        options(dir.join("out.dng"), PreviewSize::None, false, false),
        false,
    )
    .unwrap_err();
    assert!(changed.contains("changed"), "{changed}");
    assert_eq!(std::fs::read(&path).unwrap(), rewritten);
    assert!(!dir.join("out.dng").exists());
}

fn listing(dir: &Path) -> Vec<String> {
    let mut names: Vec<String> = std::fs::read_dir(dir)
        .unwrap()
        .map(|e| e.unwrap().file_name().to_string_lossy().into_owned())
        .collect();
    names.sort();
    names
}

// raw_save_cancel
#[test]
fn cancelled_save_leaves_no_file() {
    let (dir, _, _, pending) = setup("shot.dng");
    let before = listing(&dir);
    assert_eq!(
        save(
            &pending,
            pending.seed.clone(),
            options(dir.join("out.dng"), PreviewSize::Medium, true, false),
            true
        ),
        Ok(DngOutcome::Cancelled)
    );
    assert_eq!(listing(&dir), before);
}

/// Little-endian IFD entries `(tag, type, count, value bytes)`; values over
/// four bytes are appended after the IFD.
fn ifd_at(out: &mut Vec<u8>, entries: &[(u16, u16, u32, Vec<u8>)]) -> u32 {
    let at = out.len() as u32;
    let mut extra_at = at + 2 + 12 * entries.len() as u32 + 4;
    let mut extra: Vec<u8> = Vec::new();
    out.extend((entries.len() as u16).to_le_bytes());
    for (tag, typ, count, value) in entries {
        out.extend(tag.to_le_bytes());
        out.extend(typ.to_le_bytes());
        out.extend(count.to_le_bytes());
        if value.len() <= 4 {
            let mut inline = value.clone();
            inline.resize(4, 0);
            out.extend(inline);
        } else {
            out.extend(extra_at.to_le_bytes());
            extra.extend(value);
            extra_at += value.len() as u32;
        }
    }
    out.extend(0u32.to_le_bytes());
    out.extend(extra);
    at
}

/// A 16 × 4 EOS 7D sRAW2 CR2 (#1875) whose every lossless JPEG difference is
/// zero under a one-code Huffman table: flat grey luma, zero chroma.
fn sraw_cr2() -> Vec<u8> {
    let mut out = b"II*\0\0\0\0\0CR\x02\0\0\0\0\0".to_vec();
    let mut color = vec![0u16; 1337];
    color[0] = 7;
    color[63..67].copy_from_slice(&[2166, 1024, 1024, 1524]);
    color[0x4E..0x52].copy_from_slice(&[512; 4]);
    let note = ifd_at(
        &mut out,
        &[
            (0x0010, 4, 1, 0x8000_0250u32.to_le_bytes().to_vec()),
            (
                0x4001,
                3,
                1337,
                color.iter().flat_map(|w| w.to_le_bytes()).collect(),
            ),
        ],
    );
    let note_len = out.len() as u32 - note;
    let exif = ifd_at(
        &mut out,
        &[(0x927C, 7, note_len, note.to_le_bytes().to_vec())],
    );
    let ifd0 = ifd_at(
        &mut out,
        &[
            (271, 2, 6, b"Canon\0".to_vec()),
            (272, 2, 13, b"Canon EOS 7D\0".to_vec()),
            (34665, 4, 1, exif.to_le_bytes().to_vec()),
        ],
    );
    let mut jpeg = vec![0xFF, 0xD8];
    for id in [0u8, 1] {
        jpeg.extend([0xFF, 0xC4, 0, 20, id, 1]);
        jpeg.extend([0u8; 15]);
        jpeg.push(0);
    }
    jpeg.extend([0xFF, 0xC3, 0, 17, 15, 0, 4, 0, 16, 3]);
    jpeg.extend([1, 0x21, 0, 2, 0x11, 0, 3, 0x11, 0]);
    jpeg.extend([0xFF, 0xDA, 0, 12, 3, 1, 0x00, 2, 0x10, 3, 0x10, 1, 0, 0]);
    jpeg.extend([0u8; 16]);
    jpeg.extend([0xFF, 0xD9]);
    let strip = out.len() as u32;
    out.extend(&jpeg);
    let raw = ifd_at(
        &mut out,
        &[
            (259, 3, 1, 6u16.to_le_bytes().to_vec()),
            (273, 4, 1, strip.to_le_bytes().to_vec()),
            (279, 4, 1, (jpeg.len() as u32).to_le_bytes().to_vec()),
        ],
    );
    out[4..8].copy_from_slice(&ifd0.to_le_bytes());
    out[12..16].copy_from_slice(&raw.to_le_bytes());
    out
}

// raw_save_sraw_linear
#[test]
fn sraw_saves_linear() {
    let dir = temp_dir();
    let bytes = sraw_cr2();
    let budget = ImageBudget::default();
    let source = pictura_codec::read_cr2_sraw(&bytes, &budget).expect("the sRAW reads");
    let path = write(&dir, "small.cr2", &bytes);
    let pending = pending_with(&path, &stores(&dir, StoreKind::Database));
    let target = dir.join("out.dng");
    assert_eq!(
        save(
            &pending,
            pending.seed.clone(),
            options(target.clone(), PreviewSize::None, false, false),
            false
        ),
        Ok(DngOutcome::Written)
    );
    let out = std::fs::read(&target).unwrap();
    let written = pictura_codec::read_linear_dng(&out, &budget).expect("a linear DNG");
    assert_eq!(written.camera, source.camera);
}

/// Saves the opcode fixture without Convert to Linear Image at
/// `compatibility`, returning the source and the output.
fn save_opcode_fixture(compatibility: DngCompatibility, trim: bool) -> (Vec<u8>, Vec<u8>) {
    let dir = temp_dir();
    let bytes = fixture_opcode_dng(16, 12, trim);
    let path = write(&dir, "lens.dng", &bytes);
    let pending = pending_with(&path, &stores(&dir, StoreKind::Database));
    let target = dir.join("out.dng");
    let mut opts = options(target.clone(), PreviewSize::None, false, false);
    opts.compatibility = compatibility;
    assert_eq!(
        save(&pending, pending.seed.clone(), opts, false),
        Ok(DngOutcome::Written)
    );
    (bytes, std::fs::read(&target).unwrap())
}

// raw_save_opcode_list3
#[test]
fn mosaic_save_keeps_list3() {
    let (bytes, out) = save_opcode_fixture(DngCompatibility::CameraRaw6_6, false);
    let budget = ImageBudget::default();
    let source = pictura_codec::read_raw(&bytes, &budget).unwrap();
    let written = pictura_codec::read_dng(&out, &budget).expect("a mosaic DNG");
    assert!(!source.opcodes.list3().is_empty());
    assert_eq!(written.opcodes.list3(), source.opcodes.list3());
    assert_eq!(written.samples, source.samples, "list 2 applied once");
    let tags: Vec<u64> = image_entries(&out).iter().map(|e| e.0).collect();
    assert!(tags.contains(&51022) && !tags.contains(&51009), "{tags:?}");
}

// raw_save_opcode_list3_old
#[test]
fn old_compatibility_applies_list3() {
    let (bytes, out) = save_opcode_fixture(DngCompatibility::CameraRaw4_6, false);
    let budget = ImageBudget::default();
    let written = pictura_codec::read_linear_dng(&out, &budget).expect("a linear DNG");
    let source = pictura_codec::decode_raw_source(&bytes, &budget).unwrap();
    assert_eq!(written.camera, source.camera, "list 3 applied");
    let tags: Vec<u64> = image_entries(&out).iter().map(|e| e.0).collect();
    assert!(
        !tags.iter().any(|t| [51008, 51009, 51022].contains(t)),
        "{tags:?}"
    );
}

// raw_save_opcode_list3_trimmed
#[test]
fn trimmed_list3_saves_applied() {
    let (bytes, out) = save_opcode_fixture(DngCompatibility::CameraRaw6_6, true);
    let budget = ImageBudget::default();
    assert!(pictura_codec::read_raw(&bytes, &budget)
        .unwrap()
        .opcodes
        .list3_trimmed());
    let written = pictura_codec::read_linear_dng(&out, &budget).expect("a linear DNG");
    let source = pictura_codec::decode_raw_source(&bytes, &budget).unwrap();
    assert_eq!(
        written.camera, source.camera,
        "list 3 applied on its bounds"
    );
    let tags: Vec<u64> = image_entries(&out).iter().map(|e| e.0).collect();
    assert!(!tags.contains(&51022), "{tags:?}");
}
