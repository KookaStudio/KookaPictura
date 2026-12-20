//! Canon CR2 (#399): a little-endian TIFF whose raw IFD, named by the header,
//! holds the sensor plane as one lossless JPEG strip cut into vertical
//! slices; one frame row may carry several sensor rows (EOS 5DS). Built from the TIFF and Exif specifications, ITU T.81 and public
//! write-ups of the CR2 layout. The file has no colour matrix: colour comes
//! from the fitted per-camera table (#1465) and the maker note's as-shot white
//! balance. CR3 (`cr3.rs`) shares the maker-note readers.

use super::levels::{self, Area, Levels};
use super::tiff::{Ifd, Tiff};
use super::vendor::{camera_color, coord, maker_note_ifd, masked_black};
use super::{
    ljpeg, to_usize, CfaPattern, DngCrop, DngImage, Tags, COMPRESSION, IMAGE_LENGTH, IMAGE_WIDTH,
    MAKE, ORIENTATION, STRIP_BYTE_COUNTS, STRIP_OFFSETS,
};
use crate::error::PsdError;
use crate::probe::ImageBudget;

pub(super) const MODEL: u16 = 272;
const SLICES: u16 = 0xC640;
const SENSOR_INFO: u16 = 0x00E0;
pub(super) const COLOR_DATA: u16 = 0x4001;
const OLD_JPEG: u64 = 6;

fn invalid(what: &str) -> PsdError {
    PsdError::Invalid(format!("CR2: {what}"))
}

pub(super) fn is_cr2(bytes: &[u8]) -> bool {
    bytes.len() >= 16 && &bytes[..4] == b"II*\0" && &bytes[8..10] == b"CR" && bytes[10] == 2
}

/// Where the `p`-th decoded sample lands: `n` slices `w` wide, then one
/// `last` wide, each filled top to bottom.
#[derive(Clone, Copy)]
struct Slices {
    n: usize,
    w: usize,
    last: usize,
}

impl Slices {
    fn place(self, p: usize, height: usize) -> (usize, usize) {
        let full = self.n * self.w * height;
        if p < full {
            let q = p % (self.w * height);
            ((p / (self.w * height)) * self.w + q % self.w, q / self.w)
        } else {
            let q = p - full;
            (self.n * self.w + q % self.last, q / self.last)
        }
    }
}

fn slices(tags: &Tags, width: usize) -> Result<Slices, PsdError> {
    let Some(v) = tags.uints(SLICES)? else {
        return Ok(Slices {
            n: 0,
            w: width,
            last: width,
        });
    };
    let [n, w, last] = v[..] else {
        return Err(invalid("slice tag count"));
    };
    let [n, w, last] = [n, w, last].map(|v| v as usize);
    if last == 0
        || (n > 0 && w == 0)
        || n.checked_mul(w).and_then(|f| f.checked_add(last)) != Some(width)
    {
        return Err(invalid("slices do not add up to the sensor width"));
    }
    Ok(Slices { n, w, last })
}

/// The maker note's sensor information (Canon tag `0x00E0`): entries 1–2
/// are the sensor width and height, 5–8 the active area's inclusive left,
/// top, right and bottom.
pub(super) fn sensor_info(note: Option<&Tags>) -> Result<Option<Vec<f64>>, PsdError> {
    let Some(note) = note else {
        return Ok(None);
    };
    let info = note.reals(SENSOR_INFO)?;
    if info.as_ref().is_some_and(|v| v.len() < 9) {
        return Err(invalid("sensor information count"));
    }
    Ok(info)
}

/// The sensor plane's size: the raw IFD's `ImageWidth` and `ImageLength`,
/// else the sensor information's, else the frame's. A frame row may carry
/// several sensor rows, so only the sample count must agree.
fn plane_size(
    tags: &Tags,
    info: Option<&[f64]>,
    frame: (usize, usize),
) -> Result<(usize, usize), PsdError> {
    let (width, height) = match (tags.uint(IMAGE_WIDTH)?, tags.uint(IMAGE_LENGTH)?) {
        (Some(w), Some(h)) => (to_usize(w)?, to_usize(h)?),
        _ => match info {
            Some(v) => (coord(v[1])?, coord(v[2])?),
            None => frame,
        },
    };
    if width.checked_mul(height) != Some(frame.0 * frame.1) {
        return Err(invalid("the frame does not hold the sensor plane"));
    }
    Ok((width, height))
}

/// The active area from the sensor information; the whole plane without it.
pub(super) fn active_area(
    info: Option<&[f64]>,
    width: usize,
    height: usize,
) -> Result<Area, PsdError> {
    let Some(v) = info else {
        return Ok(Area {
            top: 0,
            left: 0,
            width,
            height,
        });
    };
    let [left, top, right, bottom] = [v[5], v[6], v[7], v[8]].map(coord);
    let (left, top, right, bottom) = (left?, top?, right?, bottom?);
    if left > right || top > bottom || right >= width || bottom >= height {
        return Err(invalid("active area outside the sensor plane"));
    }
    Ok(Area {
        top,
        left,
        width: right - left + 1,
        height: bottom - top + 1,
    })
}

/// The masked border left of the active area, else above it.
pub(super) fn mask(area: Area) -> Option<Area> {
    if area.left > 0 {
        Some(Area {
            top: area.top,
            left: 0,
            width: area.left,
            height: area.height,
        })
    } else if area.top > 0 {
        Some(Area {
            top: 0,
            left: area.left,
            width: area.width,
            height: area.top,
        })
    } else {
        None
    }
}

/// The CFA at the active corner: RGGB at the sensor plane's corner, shifted
/// by the active area's offset (observed: the EOS 450D's odd top border gives
/// GBRG, the EOS 5DS's even borders RGGB). The 18 MP APS-C sensor has RGGB
/// one row lower, on its 5344 × 3516 plane (EOS 550D, 600D, 60D, 1200D;
/// observed against the embedded previews of six bodies, #1476) and on the
/// EOS 7D's 5360 × 3516 plane (two files, #1865).
fn cfa_at_active_corner(area: Area, width: usize, height: usize) -> Vec<u8> {
    const RGGB: [u8; 4] = [0, 1, 1, 2];
    let shifted = matches!((width, height), (5344, 3516) | (5360, 3516));
    let top = area.top + usize::from(shifted);
    (0..4)
        .map(|i| RGGB[((i / 2 + top) % 2) * 2 + (i % 2 + area.left) % 2])
        .collect()
}

/// The as-shot neutral from the maker note's colour data (Canon tag
/// `0x4001`): the camera's as-shot RGGB multipliers, at an index named by the
/// array's length in the two oldest layouts and otherwise by its version in
/// entry 0 (public write-ups of the layout, confirmed on real files from
/// the 350D to the 6D Mark II). The array is 16-bit words, stored as SHORT
/// values or, on some bodies (the PowerShot G1 X Mark III), as UNDEFINED
/// bytes. `None` for any other type or layout or an unusable multiplier.
pub(super) fn as_shot_neutral(note: Option<&Tags>) -> Result<Option<[f64; 3]>, PsdError> {
    let Some(data) = note.and_then(|n| n.words(COLOR_DATA).ok().flatten()) else {
        return Ok(None);
    };
    let data: Vec<f64> = data.into_iter().map(f64::from).collect();
    let version = data.first().map_or(0, |&v| v as u16 as i16);
    let at = match (data.len(), version) {
        (582, _) => 25,
        (653, _) => 34,
        (_, 1..=15) => 63,
        (_, 16..=19 | i16::MIN..=-1) => 71,
        (_, 32 | 33) => 85,
        (_, 34 | 48 | 64..=67) => 105,
        _ => return Ok(None),
    };
    let Some(&[r, g1, g2, b]) = data.get(at..at + 4) else {
        return Ok(None);
    };
    if [r, g1, g2, b].iter().any(|&v| v <= 0.0) {
        return Ok(None);
    }
    let g = (g1 + g2) / 2.0;
    Ok(Some([g / r, 1.0, g / b]))
}

/// The raw IFD named at byte 12 and its lossless JPEG strip; any compression
/// but 6 is refused as unsupported.
pub(super) fn raw_strip<'a>(bytes: &'a [u8], tiff: &Tiff<'a>) -> Result<(Ifd, &'a [u8]), PsdError> {
    let at = bytes.get(12..16).ok_or(PsdError::Truncated)?;
    let raw = tiff.ifd(u32::from_le_bytes([at[0], at[1], at[2], at[3]]) as u64)?;
    let tags = Tags { tiff, ifd: &raw };
    let compression = tags.uint(COMPRESSION)?.unwrap_or(1);
    if compression != OLD_JPEG {
        return Err(PsdError::Unsupported(format!(
            "CR2 compression {compression}"
        )));
    }
    let start = to_usize(
        tags.uint(STRIP_OFFSETS)?
            .ok_or_else(|| invalid("missing StripOffsets"))?,
    )?;
    let len = to_usize(
        tags.uint(STRIP_BYTE_COUNTS)?
            .ok_or_else(|| invalid("missing StripByteCounts"))?,
    )?;
    let data = start
        .checked_add(len)
        .and_then(|end| bytes.get(start..end))
        .ok_or(PsdError::Truncated)?;
    Ok((raw, data))
}

/// Reads a CR2's sensor plane, normalized and cropped to its active area.
// White is the frame's precision ceiling: Canon files store clipped
// photosites there, above the white levels ColorData records, which are
// not read (#1587).
// ponytail: the black is one mean per CFA position.
pub(super) fn read_cr2(bytes: &[u8], budget: &ImageBudget) -> Result<DngImage, PsdError> {
    if !is_cr2(bytes) {
        return Err(invalid("not a CR2 header"));
    }
    let (tiff, first) = Tiff::parse(bytes)?;
    let ifd0 = tiff.ifd(first)?;
    let ifd0 = Tags {
        tiff: &tiff,
        ifd: &ifd0,
    };
    let (raw, data) = raw_strip(bytes, &tiff)?;
    let tags = Tags {
        tiff: &tiff,
        ifd: &raw,
    };

    let (precision, frame_w, frame_h, components) = ljpeg::frame(data)?;
    let note = maker_note_ifd(&ifd0)?;
    let note = note.as_ref().map(|ifd| Tags { tiff: &tiff, ifd });
    let info = sensor_info(note.as_ref())?;
    let (width, height) = plane_size(&tags, info.as_deref(), (frame_w * components, frame_h))?;
    let max = budget.max_dimension as usize;
    if width > max || height > max {
        return Err(invalid(&format!(
            "{width} × {height} is outside the image budget"
        )));
    }
    let slices = slices(&tags, width)?;
    let area = active_area(info.as_deref(), width, height)?;
    let plane_bytes = (width * height * 2) as u64;
    let total = plane_bytes + (area.width * area.height * 2) as u64;
    if plane_bytes > budget.max_alloc_bytes || total > budget.max_document_bytes {
        return Err(invalid("sensor plane exceeds the allocation budget"));
    }
    // Every sample costs at least one bit (the shortest Huffman code).
    if data.len() < (width * height).div_ceil(8) {
        return Err(PsdError::Truncated);
    }

    let mut plane = vec![0u16; width * height];
    ljpeg::decode(data, width * height, |first, samples| {
        for (k, &v) in samples.iter().enumerate() {
            let (x, y) = slices.place(first + k, height);
            plane[y * width + x] = v;
        }
    })?;

    let black = match mask(area) {
        Some(m) => masked_black(&plane, width, m, (area.left, area.top)),
        None => vec![0.0; 4],
    };
    let levels = Levels {
        linearization: None,
        black,
        black_rows: 2,
        black_cols: 2,
        delta_v: Vec::new(),
        delta_h: Vec::new(),
        white: ((1u32 << precision) - 1) as f64,
    };
    let samples = levels::normalize(&plane, width, area, &levels);
    let (make, model) = (ifd0.ascii(MAKE), ifd0.ascii(MODEL));
    Ok(DngImage {
        width: area.width,
        height: area.height,
        samples,
        cfa: CfaPattern {
            width: 2,
            height: 2,
            colors: cfa_at_active_corner(area, width, height),
            reduction: None,
        },
        fuji_width: None,
        default_crop: DngCrop {
            x: 0.0,
            y: 0.0,
            width: area.width as f64,
            height: area.height as f64,
        },
        orientation: ifd0.uint(ORIENTATION)?.unwrap_or(1).min(8) as u16,
        color: camera_color(
            make.as_deref(),
            model.as_deref(),
            as_shot_neutral(note.as_ref())?,
        ),
        make,
        model,
        opcodes: super::DngOpcodes::default(),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn phase_by_plane_geometry() {
        let at = |left, top| Area {
            top,
            left,
            width: 2,
            height: 2,
        };
        assert_eq!(cfa_at_active_corner(at(152, 56), 5344, 3516), [1, 2, 0, 1]);
        assert_eq!(cfa_at_active_corner(at(153, 56), 5344, 3516), [2, 1, 1, 0]);
        assert_eq!(cfa_at_active_corner(at(152, 57), 5344, 3516), [0, 1, 1, 2]);
        assert_eq!(cfa_at_active_corner(at(168, 56), 5360, 3516), [1, 2, 0, 1]);
        assert_eq!(cfa_at_active_corner(at(84, 64), 5280, 3528), [0, 1, 1, 2]);
        assert_eq!(cfa_at_active_corner(at(72, 23), 4352, 2874), [1, 2, 0, 1]);
    }
}
