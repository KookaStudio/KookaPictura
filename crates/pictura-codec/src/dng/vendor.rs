//! The camera raw entry point (#399): names a container by its signature and
//! reads any supported one (DNG, Canon CR2 and CR3, Nikon NEF, Sony ARW,
//! Olympus ORF, Panasonic RW2, Fujifilm RAF) into the same normalized CFA image as `read_dng`.
//! Also the helpers the TIFF-based vendor containers share.

use super::camera_jpeg_matrices::JPEG_CAMERAS;
use super::camera_matrices::CAMERAS;
use super::fujifilm_camera_jpeg_matrices::FUJIFILM_JPEG_CAMERAS;
use super::levels::Area;
use super::sony_camera_jpeg_matrices::SONY_JPEG_CAMERAS;
use super::tiff::{Entry, Ifd, Tiff};
use super::{
    arw, cr2, cr3, nef, orf, raf, read_dng, rw2, to_usize, DngColor, DngImage, Tags, DNG_VERSION,
};
use crate::error::PsdError;
use crate::probe::ImageBudget;

const EXIF_IFD: u16 = 34665;
const MAKER_NOTE: u16 = 0x927C;

/// A camera raw container `read_raw` reads.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RawFormat {
    Dng,
    Cr2,
    Cr3,
    Nef,
    Arw,
    Orf,
    Rw2,
    Raf,
}

/// Names the raw container `bytes` hold, from its signature and, for a DNG,
/// IFD0's `DNGVersion` tag, for an ARW its `Make`.
pub fn sniff_raw(bytes: &[u8]) -> Option<RawFormat> {
    if cr2::is_cr2(bytes) {
        return Some(RawFormat::Cr2);
    }
    if cr3::is_cr3(bytes) {
        return Some(RawFormat::Cr3);
    }
    if orf::is_orf(bytes) {
        return Some(RawFormat::Orf);
    }
    if rw2::is_rw2(bytes) {
        return Some(RawFormat::Rw2);
    }
    if raf::is_raf(bytes) {
        return Some(RawFormat::Raf);
    }
    let (tiff, first) = Tiff::parse(bytes).ok()?;
    let ifd0 = tiff.ifd(first).ok()?;
    if ifd0.get(DNG_VERSION).is_some() {
        return Some(RawFormat::Dng);
    }
    nef::is_nef(&tiff, first)
        .then_some(RawFormat::Nef)
        .or_else(|| arw::is_arw(&tiff, first).then_some(RawFormat::Arw))
}

/// Whether an embedded file is a camera raw. [`sniff_raw`] names a NEF or an
/// ARW by its `Make`, which an exported TIFF keeps too, so those must also hold
/// a sensor image.
pub fn holds_raw_image(bytes: &[u8]) -> bool {
    let holds = |check: fn(&Tiff, u64) -> bool| {
        Tiff::parse(bytes).is_ok_and(|(tiff, first)| check(&tiff, first))
    };
    match sniff_raw(bytes) {
        Some(RawFormat::Nef) => holds(nef::has_sensor_image),
        Some(RawFormat::Arw) => holds(arw::has_sensor_image),
        found => found.is_some(),
    }
}

/// Whether `prefix`, the start of a file, is a supported raw container. Only
/// IFD0's entry table (and, for a NEF or an ARW, its `Make` value) is read, so the
/// prefix need not hold the other values.
pub fn sniff_raw_prefix(prefix: &[u8]) -> bool {
    if cr2::is_cr2(prefix)
        || cr3::is_cr3(prefix)
        || orf::is_orf(prefix)
        || rw2::is_rw2(prefix)
        || raf::is_raf(prefix)
    {
        return true;
    }
    Tiff::parse(prefix).is_ok_and(|(tiff, first)| {
        tiff.lists_tag(first, DNG_VERSION) || nef::is_nef(&tiff, first) || arw::is_arw(&tiff, first)
    })
}

/// The offset of IFD0 when `prefix` holds a TIFF or BigTIFF header. A failed
/// `sniff_raw_prefix` may mean IFD0 starts past the prefix, that its table runs
/// past the prefix's end, or that its `Make` value does, so the caller retries
/// at this offset whenever the header parses.
pub fn raw_ifd0_offset(prefix: &[u8]) -> Option<u64> {
    Tiff::parse(prefix).ok().map(|(_, first)| first)
}

/// Whether `prefix` and `window`, the file bytes from `window_at` on, name a
/// supported raw container whose IFD0 sits at `ifd0_at`. Reads IFD0's entry
/// table and its `Make` value, so a DNG, NEF or ARW whose IFD0 lies past the
/// prefix is still named.
pub fn sniff_raw_ifd0(prefix: &[u8], ifd0_at: u64, window_at: u64, window: &[u8]) -> bool {
    let Ok((header, _)) = Tiff::parse(prefix) else {
        return false;
    };
    let Some(window) = header.window(window, window_at) else {
        return false;
    };
    window.lists_tag(ifd0_at, DNG_VERSION)
        || nef::is_nef(&window, ifd0_at)
        || arw::is_arw(&window, ifd0_at)
}

/// The TIFF holding a raw file's shooting data (Exif IFD0 and its Exif IFD):
/// a RAF's camera-JPEG Exif, else the file itself (the TIFF-based containers).
pub fn raw_exif(bytes: &[u8]) -> &[u8] {
    raf::exif(bytes).unwrap_or(bytes)
}

/// Reads any supported raw container's full-resolution CFA plane, normalized
/// and cropped to its active area, charging declared sizes to `budget` first.
pub fn read_raw(bytes: &[u8], budget: &ImageBudget) -> Result<DngImage, PsdError> {
    match sniff_raw(bytes) {
        Some(RawFormat::Dng) => read_dng(bytes, budget),
        Some(RawFormat::Cr2) => cr2::read_cr2(bytes, budget),
        Some(RawFormat::Cr3) => cr3::read_cr3(bytes, budget),
        Some(RawFormat::Nef) => nef::read_nef(bytes, budget),
        Some(RawFormat::Arw) => arw::read_arw(bytes, budget),
        Some(RawFormat::Orf) => orf::read_orf(bytes, budget),
        Some(RawFormat::Rw2) => rw2::read_rw2(bytes, budget),
        Some(RawFormat::Raf) => raf::read_raf(bytes, budget),
        None => Err(PsdError::Unsupported("camera raw format".into())),
    }
}

/// The maker note entry of IFD0's Exif IFD.
pub(super) fn maker_note(ifd0: &Tags) -> Result<Option<Entry>, PsdError> {
    let Some(exif) = ifd0.uint(EXIF_IFD)? else {
        return Ok(None);
    };
    let exif = ifd0.tiff.ifd(exif)?;
    Ok(exif.entries.into_iter().find(|e| e.tag == MAKER_NOTE))
}

/// The maker note read as a bare IFD at its value, with offsets relative to
/// the file start (Canon's layout).
pub(super) fn maker_note_ifd(ifd0: &Tags) -> Result<Option<Ifd>, PsdError> {
    maker_note(ifd0)?
        .map(|note| ifd0.tiff.ifd(note.at as u64))
        .transpose()
}

/// The maker note's bytes.
pub(super) fn maker_note_bytes<'a>(ifd0: &Tags<'_, 'a>) -> Result<Option<&'a [u8]>, PsdError> {
    Ok(maker_note(ifd0)?.map(|note| ifd0.tiff.raw(&note)))
}

/// The mean of the photosites in `mask` (raw-plane coordinates) for each
/// position of the 2 × 2 phase measured from `origin`, row-major; 0 where a
/// position has no photosite.
pub(super) fn masked_black(
    raw: &[u16],
    raw_width: usize,
    mask: Area,
    origin: (usize, usize),
) -> Vec<f64> {
    let mut sum = [0f64; 4];
    let mut count = [0u64; 4];
    for y in mask.top..mask.top + mask.height {
        let row = &raw[y * raw_width..][..raw_width];
        let py = (y as isize - origin.1 as isize).rem_euclid(2) as usize;
        for (x, &v) in row.iter().enumerate().skip(mask.left).take(mask.width) {
            let p = py * 2 + (x as isize - origin.0 as isize).rem_euclid(2) as usize;
            sum[p] += v as f64;
            count[p] += 1;
        }
    }
    (0..4)
        .map(|p| {
            if count[p] == 0 {
                0.0
            } else {
                sum[p] / count[p] as f64
            }
        })
        .collect()
}

/// `value` as a plane coordinate.
pub(super) fn coord(value: f64) -> Result<usize, PsdError> {
    if value < 0.0 || value.fract() != 0.0 {
        return Err(PsdError::Invalid(format!("raw coordinate {value}")));
    }
    to_usize(value as u64)
}

/// A make reduced for matching: its first word, upper-cased (`NIKON
/// CORPORATION` → `NIKON`). Kept in step with `scripts/gen-camera-matrices.py`.
fn make_key(make: &str) -> String {
    make.split_whitespace().next().unwrap_or("").to_uppercase()
}

/// A model reduced for matching, so a camera's market names meet one key:
/// upper-cased, `-` as a space, without a leading make word or the words
/// `EOS` and `DIGITAL` (`Canon EOS 400D DIGITAL` → `400D`). Kept in step with
/// `scripts/gen-camera-matrices.py`.
fn model_key(make: &str, model: &str) -> String {
    let make = make_key(make);
    let model = model.to_uppercase().replace('-', " ");
    let mut words: Vec<&str> = model.split_whitespace().collect();
    if words.first() == Some(&make.as_str()) {
        words.remove(0);
    }
    words.retain(|w| !matches!(*w, "EOS" | "DIGITAL"));
    words.join(" ")
}

/// The colour tags of a raw file that embeds no matrix: its camera's fitted
/// matrices (under the lights the table names) when the table knows the camera, none
/// otherwise, and the as-shot neutral the file recorded.
pub(super) fn camera_color(
    make: Option<&str>,
    model: Option<&str>,
    as_shot_neutral: Option<[f64; 3]>,
) -> DngColor {
    let mut color = DngColor {
        as_shot_neutral,
        ..DngColor::default()
    };
    let (Some(make), Some(model)) = (make, model) else {
        return color;
    };
    let (make_key, model_key) = (make_key(make), model_key(make, model));
    if let Some(camera) = CAMERAS
        .iter()
        .chain(JPEG_CAMERAS)
        .chain(SONY_JPEG_CAMERAS)
        .chain(FUJIFILM_JPEG_CAMERAS)
        .find(|c| c.make == make_key && c.models.contains(&model_key.as_str()))
    {
        for (i, &(light, matrix)) in camera.matrices.iter().take(2).enumerate() {
            color.color_matrix[i] = Some(matrix);
            color.calibration_illuminant[i] = Some(light);
        }
    }
    color
}
