//! Canon CR2 small raws (#1875): sRAW1 (mRAW) and sRAW2 (sRAW) hold
//! camera-demosaiced YCbCr as a lossless JPEG whose luma is sampled 2 × 2 or
//! 2 × 1. Read into linear camera RGB, like a linear DNG.
//!
//! Ported from LibRaw 0.22.1 (tag `0.22.1`, commit
//! b860248a89d9082b8e0a1e202e516f46af9adb29): `canon_sraw_load_raw` in
//! `src/decoders/decoders_dcraw.cpp`, the `sRAW_WB` ColorData reader in
//! `src/metadata/canon.cpp`, and the sRAW size rules in
//! `src/metadata/identify.cpp` and `src/utils/open.cpp`.
//! Copyright 2019-2025 LibRaw LLC; LibRaw uses code from dcraw.c, copyright
//! 1997-2018 by Dave Coffin. LibRaw is dual-licensed LGPL-2.1 or CDDL-1.0; this port takes
//! the LGPL-2.1 and is distributed under GPL-3.0-or-later as its section 3
//! permits. See assets/PROVENANCE.md.

use super::cr2::{active_area, as_shot_neutral, is_cr2, raw_strip, sensor_info, COLOR_DATA, MODEL};
use super::levels::Area;
use super::ljpeg::{self, Header};
use super::tiff::Tiff;
use super::vendor::{camera_color, maker_note_ifd};
use super::{CameraRgb, DngCrop, LinearDng, Tags, MAKE, ORIENTATION};
use crate::error::PsdError;
use crate::probe::ImageBudget;

const SLICES: u16 = 0xC640;
const FIRMWARE: u16 = 0x0007;
const MODEL_ID: u16 = 0x0010;
const EOS_5D_MARK_II: u64 = 0x8000_0218;
const EOS_1D_MARK_IV: u64 = 0x8000_0281;
/// The bodies whose YCbCr LibRaw converts with its hue-offset formula: the
/// EOS 5D Mark II, 7D, 50D, 1D Mark IV and 60D.
const HUE_BODIES: [u64; 5] = [
    EOS_5D_MARK_II,
    0x8000_0250,
    0x8000_0261,
    EOS_1D_MARK_IV,
    0x8000_0287,
];
/// LibRaw's `maximum` for an sRAW.
const WHITE: u32 = 0x3FFF;

fn invalid(what: &str) -> PsdError {
    PsdError::Invalid(format!("CR2 sRAW: {what}"))
}

/// Whether `bytes` is a CR2 whose raw strip is a subsampled (sRAW or mRAW)
/// lossless JPEG.
pub fn is_cr2_sraw(bytes: &[u8]) -> bool {
    if !is_cr2(bytes) {
        return false;
    }
    let Ok((tiff, _)) = Tiff::parse(bytes) else {
        return false;
    };
    raw_strip(bytes, &tiff)
        .ok()
        .and_then(|(_, data)| ljpeg::header(data).ok())
        .is_some_and(|h| h.subsampled())
}

/// Where the units land: a `grid_w × grid_h` image filled from columns below
/// `raw_w`, then cropped to `crop`.
struct Geometry {
    raw_w: usize,
    grid_w: usize,
    grid_h: usize,
    crop: Area,
}

fn whole(width: usize, height: usize) -> Area {
    Area {
        top: 0,
        left: 0,
        width,
        height,
    }
}

/// LibRaw's sRAW size: the frame's, with its per-body fixes.
fn geometry(h: &Header, model: Option<&str>, info: Option<&[f64]>) -> Result<Geometry, PsdError> {
    let (mut raw_w, mut raw_h) = (h.width, h.height);
    let mut width = match raw_w {
        3344 => 3272,
        3872 => 3866,
        w => w,
    };
    let mut height = raw_h;
    if height > width {
        std::mem::swap(&mut height, &mut width);
        std::mem::swap(&mut raw_h, &mut raw_w);
    }
    // EOS 5DS and 5DS R.
    if (width, height) == (7200, 3888) {
        (raw_w, width, raw_h, height) = (6480, 6480, 4320, 4320);
    }
    let ratio = raw_h as f32 / raw_w as f32;
    let sensor = info.filter(|v| v[1] > 1.0 && v[2] > 1.0);
    if let (true, Some(v)) = (!(0.57..=0.75).contains(&ratio), sensor) {
        let (w, h) = (v[1] as usize, v[2] as usize);
        return Ok(Geometry {
            raw_w: w,
            grid_w: w,
            grid_h: h,
            crop: active_area(Some(v), w, h)?,
        });
    }
    let is_80d = model.is_some_and(|m| m.trim().eq_ignore_ascii_case("Canon EOS 80D"));
    if (raw_w, raw_h) == (4032, 3402) && is_80d {
        return Ok(Geometry {
            raw_w: 4536,
            grid_w: 4536,
            grid_h: 3024,
            crop: Area {
                top: 8,
                left: 28,
                width: 4508,
                height: 3016,
            },
        });
    }
    Ok(Geometry {
        raw_w,
        grid_w: width,
        grid_h: height,
        crop: whole(width, height),
    })
}

/// The column spans of the CR2 slices, as LibRaw walks them.
fn slice_spans(slices: Option<&[u64]>, unit: usize, raw_w: usize) -> Vec<(usize, usize)> {
    let (n, w) = match slices {
        Some(&[n, w, _]) => (n as usize, w as usize),
        _ => (0, 0),
    };
    let mut spans = Vec::with_capacity(n.min(64) + 1);
    let mut ecol = 0usize;
    for _ in 0..=n.min(raw_w) {
        let scol = ecol;
        ecol = ecol.saturating_add(w.saturating_mul(2) / unit);
        if n == 0 || ecol >= raw_w {
            ecol = raw_w & !1;
        }
        if scol < ecol {
            spans.push((scol, ecol));
        }
    }
    spans
}

/// Places units in LibRaw's order: slice by slice, rows `v` apart, column
/// pairs left to right. Pixels are `[Y, Cb, Cr]`, chroma offset by −16384.
struct Fill {
    image: Vec<[i16; 3]>,
    grid_w: usize,
    grid_h: usize,
    luma: (usize, usize),
    spans: Vec<(usize, usize)>,
    slice: usize,
    row: usize,
    col: usize,
}

impl Fill {
    fn units(&self) -> usize {
        let rows = self.grid_h.div_ceil(self.luma.1);
        self.spans
            .iter()
            .map(|&(s, e)| rows * (e - s).div_ceil(2))
            .sum()
    }

    fn put(&mut self, unit: &[u16]) {
        let Some(&(scol, ecol)) = self.spans.get(self.slice) else {
            return;
        };
        let (row, col) = (self.row, self.col);
        if col < self.grid_w {
            let n = self.luma.0 * self.luma.1;
            for (c, &y) in unit[..n].iter().enumerate() {
                let (x, r) = (col + (c & 1), row + (c >> 1));
                if x < self.grid_w && r < self.grid_h {
                    self.image[r * self.grid_w + x][0] = y as i16;
                }
            }
            let p = &mut self.image[row * self.grid_w + col];
            p[1] = (unit[n] as i32 - 16384) as i16;
            p[2] = (unit[n + 1] as i32 - 16384) as i16;
        }
        self.col += 2;
        if self.col >= ecol {
            self.row += self.luma.1;
            self.col = scol;
            if self.row >= self.grid_h {
                self.row = 0;
                self.slice += 1;
                if let Some(&(next, _)) = self.spans.get(self.slice) {
                    self.col = next;
                }
            }
        }
    }
}

/// Sets pixel `at`'s chroma to `a`'s, or to the rounded mean of `a`'s and
/// `b`'s.
fn chroma_from(image: &mut [[i16; 3]], at: usize, a: usize, b: Option<usize>) {
    let mean = |c: usize| match b {
        Some(b) => ((image[a][c] as i32 + image[b][c] as i32 + 1) >> 1) as i16,
        None => image[a][c],
    };
    let (cb, cr) = (mean(1), mean(2));
    image[at][1] = cb;
    image[at][2] = cr;
}

/// Fills the chroma of the pixels no unit set: odd rows from the rows above
/// and below (mRAW), then odd columns from their neighbours.
fn interpolate(image: &mut [[i16; 3]], w: usize, h: usize, odd_rows: bool) {
    for row in 0..h {
        let at = row * w;
        if odd_rows && row & 1 == 1 {
            for col in (0..w).step_by(2) {
                let below = (row < h - 1).then_some(at + col + w);
                chroma_from(image, at + col, at + col - w, below);
            }
        }
        for col in (1..w).step_by(2) {
            let right = (col < w - 1).then_some(at + col + 1);
            chroma_from(image, at + col, at + col - 1, right);
        }
    }
}

/// The colour data's sRAW white balance (R, G, B), scaled as LibRaw scales
/// it; the word offset follows the colour data's length.
fn sraw_mul(color_data: &[u16]) -> Option<[i32; 3]> {
    let at = match color_data.len() {
        674 | 692 | 702 | 1227 | 1250 | 1251 | 1337 | 1338 | 1346 => 0x4E,
        1273 | 1275 => 0x62,
        1312 | 1313 | 1316 | 1506 => 0x7B,
        1560 | 1592 | 1353 | 1602 => 0x80,
        _ => return None,
    };
    let &[r, g1, g2, b] = color_data.get(at..at + 4)? else {
        return None;
    };
    let scale = r.max(g1).max(g2).max(b) as f32 / 1024.0;
    let mul = [r, g1, b].map(|v| (v as f32 * scale) as u16 as i32);
    mul.iter().any(|&m| m > 0).then_some(mul)
}

/// LibRaw's firmware number: the first `a.b.c` in tag `0x0007`.
fn firmware(text: Option<&str>) -> u64 {
    let text = text.unwrap_or("");
    let Some(start) = text.find(|c: char| c.is_ascii_digit()) else {
        return 0;
    };
    let mut parts = [0u64; 3];
    for (k, part) in text[start..].split('.').take(3).enumerate() {
        let digits: String = part.chars().take_while(char::is_ascii_digit).collect();
        match digits.parse() {
            Ok(v) => parts[k] = v,
            Err(_) => break,
        }
        if digits.len() != part.len() {
            break;
        }
    }
    parts[0]
        .saturating_mul(1000)
        .saturating_add(parts[1])
        .saturating_mul(1000)
        .saturating_add(parts[2])
}

/// YCbCr to camera RGB as LibRaw converts it for `model_id`, scaled by `mul`
/// and clipped to 15 bits.
fn to_rgb(p: [i16; 3], model_id: u64, hue: i32, mul: [i32; 3]) -> [i32; 3] {
    let [mut y, mut cb, mut cr] = p;
    let pix = if HUE_BODIES.contains(&model_id) {
        cb = (((cb as i32) << 2) + hue) as i16;
        cr = (((cr as i32) << 2) + hue) as i16;
        let (y, cb, cr) = (y as i32, cb as i32, cr as i32);
        [
            y + ((50 * cb + 22929 * cr) >> 14),
            y + ((-5640 * cb - 11751 * cr) >> 14),
            y + ((29040 * cb - 101 * cr) >> 14),
        ]
    } else {
        if model_id < EOS_5D_MARK_II {
            y = (y as i32 - 512) as i16;
        }
        let (y, cb, cr) = (y as i32, cb as i32, cr as i32);
        [y + cr, y + ((-778 * cb - (cr << 11)) >> 12), y + cb]
    };
    std::array::from_fn(|c| ((pix[c] * mul[c]) >> 10).clamp(0, 32767))
}

/// Reads a CR2 sRAW's image as linear camera RGB, black 0 and white 65535.
pub fn read_cr2_sraw(bytes: &[u8], budget: &ImageBudget) -> Result<LinearDng, PsdError> {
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
    let raw = Tags {
        tiff: &tiff,
        ifd: &raw,
    };
    let header = ljpeg::header(data)?;
    if !header.subsampled() {
        return Err(invalid("the raw strip is not subsampled"));
    }
    let note = maker_note_ifd(&ifd0)?;
    let note = note.as_ref().map(|ifd| Tags { tiff: &tiff, ifd });
    let (make, model) = (ifd0.ascii(MAKE), ifd0.ascii(MODEL));
    let info = sensor_info(note.as_ref())?;
    let geo = geometry(&header, model.as_deref(), info.as_deref())?;

    let max = budget.max_dimension as usize;
    if geo.grid_w > max || geo.grid_h > max || geo.raw_w > max {
        return Err(invalid(&format!(
            "{} × {} is outside the image budget",
            geo.grid_w, geo.grid_h
        )));
    }
    let grid_bytes = (geo.grid_w * geo.grid_h * 6) as u64;
    let out_bytes = (geo.crop.width * geo.crop.height * 6) as u64;
    if grid_bytes > budget.max_alloc_bytes || grid_bytes + out_bytes > budget.max_document_bytes {
        return Err(invalid("image exceeds the allocation budget"));
    }

    let color_data = note
        .as_ref()
        .map(|n| n.words(COLOR_DATA))
        .transpose()?
        .flatten();
    let mul = color_data
        .as_deref()
        .and_then(sraw_mul)
        .ok_or_else(|| PsdError::Unsupported("CR2 sRAW without an sRAW white balance".into()))?;
    let model_id = match note.as_ref() {
        Some(n) => n.uint(MODEL_ID)?.unwrap_or(0),
        None => 0,
    };
    let sraw = (header.luma.0 * header.luma.1 - 1) as i32;
    let hue = if model_id >= EOS_1D_MARK_IV
        || (model_id == EOS_5D_MARK_II
            && firmware(note.as_ref().and_then(|n| n.ascii(FIRMWARE)).as_deref()) > 1_000_006)
    {
        sraw << 1
    } else {
        (sraw + 1) << 2
    };

    let mut fill = Fill {
        image: vec![[0i16; 3]; geo.grid_w * geo.grid_h],
        grid_w: geo.grid_w,
        grid_h: geo.grid_h,
        luma: header.luma,
        spans: slice_spans(raw.uints(SLICES)?.as_deref(), header.unit(), geo.raw_w),
        slice: 0,
        row: 0,
        col: 0,
    };
    fill.col = fill.spans.first().map_or(0, |s| s.0);
    let units = fill.units();
    // Every sample costs at least one bit (the shortest Huffman code).
    if data.len() < (units * header.unit()).div_ceil(8) {
        return Err(PsdError::Truncated);
    }
    let unit = header.unit();
    let rows = units.div_ceil(header.units_per_row());
    ljpeg::decode_subsampled(data, rows, |_, samples| {
        for u in samples.chunks_exact(unit) {
            fill.put(u);
        }
    })?;
    let Fill { mut image, .. } = fill;
    interpolate(&mut image, geo.grid_w, geo.grid_h, header.luma.1 == 2);

    let c = &geo.crop;
    let mut rgb = Vec::with_capacity(c.width * c.height * 3);
    for row in c.top..c.top + c.height {
        for p in &image[row * geo.grid_w + c.left..][..c.width] {
            for v in to_rgb(*p, model_id, hue, mul) {
                rgb.push(((v as u32 * 65535 + WHITE / 2) / WHITE).min(65535) as u16);
            }
        }
    }
    Ok(LinearDng {
        camera: CameraRgb {
            width: c.width,
            height: c.height,
            rgb,
        },
        default_crop: DngCrop {
            x: 0.0,
            y: 0.0,
            width: c.width as f64,
            height: c.height as f64,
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
    fn firmware_reads_libraw_numbers() {
        assert_eq!(firmware(Some("Firmware Version 1.0.7")), 1_000_007);
        assert_eq!(firmware(Some("Firmware 2.0.3")), 2_000_003);
        assert_eq!(firmware(Some("1.1")), 1_001_000);
        assert_eq!(firmware(None), 0);
        assert_eq!(firmware(Some("18446744073709551615.0.0")), u64::MAX);
    }

    #[test]
    fn slices_follow_libraw_columns() {
        // A 7D sRAW1: nine slices of 1296 samples, six per unit.
        let spans = slice_spans(Some(&[8, 1296, 1296]), 6, 3888);
        assert_eq!(spans.len(), 9);
        assert_eq!(spans[0], (0, 432));
        assert_eq!(spans[8], (3456, 3888));
        assert_eq!(slice_spans(None, 4, 2593), vec![(0, 2592)]);
        assert_eq!(
            slice_spans(Some(&[1, u64::MAX, 0]), 4, 2593),
            vec![(0, 2592)]
        );
    }

    #[test]
    fn sraw_mul_scales_by_its_largest_entry() {
        let mut data = vec![0u16; 1337];
        data[0x4E..0x52].copy_from_slice(&[2048, 1024, 1024, 1536]);
        assert_eq!(sraw_mul(&data), Some([4096, 2048, 3072]));
        assert_eq!(sraw_mul(&vec![0u16; 1337]), None);
        assert_eq!(sraw_mul(&vec![1u16; 796]), None);
    }
}
