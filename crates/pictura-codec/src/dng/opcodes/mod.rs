//! DNG opcode lists (#1796, #1814), built from the DNG 1.4 specification,
//! chapter 7 (Opcode List Processing). `OpcodeList1` runs on the stored
//! values over the whole image, `OpcodeList2` on the normalized active-area
//! plane, and `OpcodeList3` on the camera RGB after the demosaic.
//!
//! A list runs over a buffer of fixed size and a current bounds rectangle.
//! `TrimBounds` narrows the bounds and keeps the coordinates, as the DNG
//! SDK's `dng_image::Trim` does, so the readers intersect the default crop
//! with the final bounds instead of moving pixels.

use std::ops::Range;

use rayon::prelude::*;

use super::levels::Area;
use super::{invalid, DngCrop, RawPlane, Tags};
use crate::error::PsdError;

mod bad_pixels;
#[cfg(test)]
mod tests;
mod values;
mod warp;

const OPCODE_LIST_1: u16 = 51008;
const OPCODE_LIST_2: u16 = 51009;
const OPCODE_LIST_3: u16 = 51022;

const WARP_RECTILINEAR: u32 = 1;
const WARP_FISHEYE: u32 = 2;
const FIX_VIGNETTE_RADIAL: u32 = 3;
const FIX_BAD_PIXELS_CONSTANT: u32 = 4;
const FIX_BAD_PIXELS_LIST: u32 = 5;
const TRIM_BOUNDS: u32 = 6;
const MAP_TABLE: u32 = 7;
const MAP_POLYNOMIAL: u32 = 8;
const GAIN_MAP: u32 = 9;
const DELTA_PER_ROW: u32 = 10;
const DELTA_PER_COLUMN: u32 = 11;
const SCALE_PER_ROW: u32 = 12;
const SCALE_PER_COLUMN: u32 = 13;
const WARP_RECTILINEAR_2: u32 = 14;
/// Flag bit 0: a reader may skip the opcode.
const OPTIONAL: u32 = 1;

/// Opcodes one list may hold; each may touch every sample.
const MAX_OPS: usize = 256;
/// Map opcodes one list may hold: each builds a 128 KiB lookup, and real
/// files carry one per plane.
const MAX_MAPS: usize = 64;

/// A rectangle of pixel coordinates, bottom and right exclusive.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(super) struct Rect {
    pub top: usize,
    pub left: usize,
    pub bottom: usize,
    pub right: usize,
}

impl Rect {
    pub(super) fn full(width: usize, height: usize) -> Rect {
        Rect {
            top: 0,
            left: 0,
            bottom: height,
            right: width,
        }
    }

    fn intersect(self, other: Rect) -> Rect {
        let top = self.top.max(other.top);
        let left = self.left.max(other.left);
        Rect {
            top,
            left,
            bottom: self.bottom.min(other.bottom).max(top),
            right: self.right.min(other.right).max(left),
        }
    }

    fn width(self) -> usize {
        self.right - self.left
    }

    fn height(self) -> usize {
        self.bottom - self.top
    }

    fn is_empty(self) -> bool {
        self.width() == 0 || self.height() == 0
    }

    /// The same pixels in coordinates whose origin is `(left, top)`.
    fn moved(self, left: usize, top: usize) -> Rect {
        Rect {
            top: self.top.saturating_sub(top),
            left: self.left.saturating_sub(left),
            bottom: self.bottom.saturating_sub(top),
            right: self.right.saturating_sub(left),
        }
    }
}

/// A buffer's shape: `width × height` pixels of `spp` interleaved samples.
#[derive(Debug, Clone, Copy)]
struct Image {
    width: usize,
    height: usize,
    spp: usize,
}

/// A sample type the opcodes run on, through its unit value: `v / 65535`
/// for 16-bit samples, the stored value for floats.
pub(super) trait Sample: Copy + Send + Sync + PartialEq {
    const BYTES: u64;
    fn unit(self) -> f64;
    /// Back from a unit value; 16-bit samples clip to 0–65535.
    fn from_unit(v: f64) -> Self;
    fn mapped(self, lut: &[u16]) -> Self;
    fn equals(self, constant: u32) -> bool;
}

impl Sample for u16 {
    const BYTES: u64 = 2;
    fn unit(self) -> f64 {
        self as f64 / 65535.0
    }
    fn from_unit(v: f64) -> Self {
        (v.clamp(0.0, 1.0) * 65535.0).round() as u16
    }
    fn mapped(self, lut: &[u16]) -> Self {
        lut[self as usize]
    }
    fn equals(self, constant: u32) -> bool {
        self as u32 == constant
    }
}

impl Sample for f32 {
    const BYTES: u64 = 4;
    fn unit(self) -> f64 {
        self as f64
    }
    fn from_unit(v: f64) -> Self {
        v as f32
    }
    fn mapped(self, lut: &[u16]) -> Self {
        let i = (self.clamp(0.0, 1.0) * 65535.0).round() as usize;
        lut[i] as f32 / 65535.0
    }
    fn equals(self, constant: u32) -> bool {
        self == constant as f32
    }
}

/// Big-endian reads over an opcode list; every opcode list is big-endian.
struct Reader<'a> {
    bytes: &'a [u8],
    at: usize,
}

impl<'a> Reader<'a> {
    fn new(bytes: &'a [u8]) -> Self {
        Reader { bytes, at: 0 }
    }

    fn take(&mut self, n: usize) -> Result<&'a [u8], PsdError> {
        let end = self.at.checked_add(n).ok_or(PsdError::Truncated)?;
        let out = self.bytes.get(self.at..end).ok_or(PsdError::Truncated)?;
        self.at = end;
        Ok(out)
    }

    fn u32(&mut self) -> Result<u32, PsdError> {
        Ok(u32::from_be_bytes(self.take(4)?.try_into().unwrap()))
    }

    fn usize(&mut self) -> Result<usize, PsdError> {
        Ok(self.u32()? as usize)
    }

    fn f64(&mut self) -> Result<f64, PsdError> {
        Ok(f64::from_be_bytes(self.take(8)?.try_into().unwrap()))
    }

    fn f32(&mut self) -> Result<f32, PsdError> {
        Ok(f32::from_be_bytes(self.take(4)?.try_into().unwrap()))
    }

    fn rect(&mut self) -> Result<Rect, PsdError> {
        Ok(Rect {
            top: self.usize()?,
            left: self.usize()?,
            bottom: self.usize()?,
            right: self.usize()?,
        })
    }

    /// `n` items of `size` bytes each, checked against the bytes left first.
    fn count(&mut self, n: usize, size: usize) -> Result<usize, PsdError> {
        let need = n.checked_mul(size).ok_or(PsdError::Truncated)?;
        if need > self.bytes.len() - self.at {
            return Err(PsdError::Truncated);
        }
        Ok(n)
    }

    /// Fails unless every parameter byte was read.
    fn finish(&self) -> Result<(), PsdError> {
        if self.at == self.bytes.len() {
            Ok(())
        } else {
            Err(invalid("opcode parameter size"))
        }
    }
}

/// The samples an area opcode reaches: planes `plane..plane + planes` in
/// rows `top..bottom` stepped by `row_pitch` and columns `left..right`
/// stepped by `col_pitch`.
#[derive(Debug, Clone, Copy)]
struct AreaSpec {
    rect: Rect,
    plane: usize,
    planes: usize,
    row_pitch: usize,
    col_pitch: usize,
}

impl AreaSpec {
    fn read(p: &mut Reader) -> Result<AreaSpec, PsdError> {
        let rect = p.rect()?;
        let (plane, planes) = (p.usize()?, p.usize()?);
        let (row_pitch, col_pitch) = (p.usize()?, p.usize()?);
        if row_pitch == 0 || col_pitch == 0 {
            return Err(invalid("opcode pitch of zero"));
        }
        Ok(AreaSpec {
            rect,
            plane,
            planes,
            row_pitch,
            col_pitch,
        })
    }

    fn plane_range(&self, spp: usize) -> Range<usize> {
        self.plane.min(spp)..self.plane.saturating_add(self.planes).min(spp)
    }

    /// Calls `f(x, y, plane, sample)` for each sample the area reaches within
    /// `bounds`, rows in parallel.
    fn for_each<T: Sample>(
        &self,
        samples: &mut [T],
        image: Image,
        bounds: Rect,
        f: impl Fn(usize, usize, usize, &mut T) + Sync,
    ) {
        let r = self
            .rect
            .intersect(bounds)
            .intersect(Rect::full(image.width, image.height));
        let planes = self.plane_range(image.spp);
        if r.is_empty() || planes.is_empty() {
            return;
        }
        let first_x = r.left + (r.left - self.rect.left).next_multiple_of(self.col_pitch)
            - (r.left - self.rect.left);
        samples
            .par_chunks_mut(image.width * image.spp)
            .enumerate()
            .skip(r.top)
            .take(r.height())
            .filter(|(y, _)| (y - self.rect.top).is_multiple_of(self.row_pitch))
            .for_each(|(y, row)| {
                for x in (first_x..r.right).step_by(self.col_pitch) {
                    for p in planes.clone() {
                        f(x, y, p, &mut row[x * image.spp + p]);
                    }
                }
            });
    }
}

enum Op {
    Trim(Rect),
    Map { area: AreaSpec, lut: Vec<u16> },
    Line(values::Line),
    Gain(values::GainMap),
    BadPixels(bad_pixels::BadPixels),
    Vignette(warp::Vignette),
    Warp(warp::Warp),
}

/// One parsed opcode list.
#[derive(Default)]
struct List {
    ops: Vec<Op>,
    /// Non-optional opcodes this reader does not know, by name.
    skipped: Vec<String>,
}

fn opcode_name(id: u32) -> String {
    match id {
        WARP_RECTILINEAR_2 => "WarpRectilinear2".to_string(),
        n => format!("opcode {n}"),
    }
}

fn parse(list: &[u8]) -> Result<List, PsdError> {
    let mut r = Reader::new(list);
    let count = r.usize()?;
    if count > MAX_OPS {
        return Err(invalid("too many opcodes"));
    }
    let mut out = List::default();
    let mut maps = 0;
    for _ in 0..count {
        let id = r.u32()?;
        let _version = r.u32()?;
        let flags = r.u32()?;
        let len = r.usize()?;
        let mut p = Reader::new(r.take(len)?);
        let unknown = |id| {
            !matches!(
                id,
                WARP_RECTILINEAR
                    | WARP_FISHEYE
                    | FIX_VIGNETTE_RADIAL
                    | FIX_BAD_PIXELS_CONSTANT
                    | FIX_BAD_PIXELS_LIST
                    | TRIM_BOUNDS
                    | MAP_TABLE
                    | MAP_POLYNOMIAL
                    | GAIN_MAP
                    | DELTA_PER_ROW
                    | DELTA_PER_COLUMN
                    | SCALE_PER_ROW
                    | SCALE_PER_COLUMN
            )
        };
        if unknown(id) {
            let name = opcode_name(id);
            if flags & OPTIONAL == 0 && !out.skipped.contains(&name) {
                out.skipped.push(name);
            }
            continue;
        }
        let mut read = || -> Result<Op, PsdError> {
            let op = match id {
                WARP_RECTILINEAR | WARP_FISHEYE => {
                    Op::Warp(warp::Warp::read(&mut p, id == WARP_FISHEYE)?)
                }
                FIX_VIGNETTE_RADIAL => Op::Vignette(warp::Vignette::read(&mut p)?),
                FIX_BAD_PIXELS_CONSTANT => {
                    Op::BadPixels(bad_pixels::BadPixels::read_constant(&mut p)?)
                }
                FIX_BAD_PIXELS_LIST => Op::BadPixels(bad_pixels::BadPixels::read_list(&mut p)?),
                TRIM_BOUNDS => Op::Trim(p.rect()?),
                MAP_TABLE | MAP_POLYNOMIAL => {
                    maps += 1;
                    if maps > MAX_MAPS {
                        return Err(invalid("too many map opcodes"));
                    }
                    let area = AreaSpec::read(&mut p)?;
                    let lut = values::read_map(&mut p, id == MAP_TABLE)?;
                    Op::Map { area, lut }
                }
                GAIN_MAP => Op::Gain(values::GainMap::read(&mut p)?),
                DELTA_PER_ROW | DELTA_PER_COLUMN | SCALE_PER_ROW | SCALE_PER_COLUMN => {
                    Op::Line(values::Line::read(
                        &mut p,
                        matches!(id, DELTA_PER_ROW | SCALE_PER_ROW),
                        matches!(id, SCALE_PER_ROW | SCALE_PER_COLUMN),
                    )?)
                }
                _ => unreachable!("unknown opcodes are skipped above"),
            };
            p.finish()?;
            Ok(op)
        };
        match read() {
            Ok(op) => out.ops.push(op),
            // The DNG spec lets a reader skip an Optional opcode it cannot use.
            Err(_) if flags & OPTIONAL != 0 => {}
            Err(e) => return Err(e),
        }
    }
    Ok(out)
}

impl List {
    /// `bounds` after the list's `TrimBounds`, without touching a pixel.
    fn trimmed(&self, bounds: Rect) -> Rect {
        self.ops.iter().fold(bounds, |b, op| match op {
            Op::Trim(r) => b.intersect(*r),
            _ => b,
        })
    }

    fn copies(&self) -> bool {
        self.ops.iter().any(|op| matches!(op, Op::Warp(_)))
    }

    /// Runs the list over `samples` from `bounds`, returning the final
    /// bounds. A warp's copy must fit in `max_copy` bytes.
    fn apply<T: Sample>(
        &self,
        samples: &mut Vec<T>,
        image: Image,
        mut bounds: Rect,
        max_copy: u64,
    ) -> Result<Rect, PsdError> {
        if image.width == 0 || image.height == 0 {
            return Ok(bounds);
        }
        for op in &self.ops {
            match op {
                Op::Trim(r) => bounds = bounds.intersect(*r),
                Op::Map { area, lut } => {
                    area.for_each(samples, image, bounds, |_, _, _, s| *s = s.mapped(lut))
                }
                Op::Line(line) => line.apply(samples, image, bounds),
                Op::Gain(gain) => gain.apply(samples, image, bounds),
                Op::BadPixels(bad) => bad.apply(samples, image, bounds)?,
                Op::Vignette(vignette) => vignette.apply(samples, image, bounds),
                Op::Warp(warp) => {
                    if samples.len() as u64 * T::BYTES > max_copy {
                        return Err(invalid("warp exceeds the allocation budget"));
                    }
                    *samples = warp.apply(samples, image, bounds)?;
                }
            }
        }
        Ok(bounds)
    }
}

/// The opcodes a DNG leaves for the demosaic, and the ones it cannot apply.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct DngOpcodes {
    list3: Vec<u8>,
    /// Where list 3 starts, when earlier trims narrowed the image.
    list3_bounds: Option<Rect>,
    /// Non-optional opcodes Pictura does not know, by name, in list order.
    pub skipped: Vec<String>,
}

impl DngOpcodes {
    /// `OpcodeList3` as stored, for a writer to carry; empty without one.
    pub fn list3(&self) -> &[u8] {
        &self.list3
    }

    /// Whether trims in lists 1 or 2 moved where list 3 starts: a writer that
    /// carries `list3` alone would run it on the wrong bounds.
    pub fn list3_trimmed(&self) -> bool {
        !self.list3.is_empty() && self.list3_bounds.is_some()
    }

    /// Opcodes holding `list3` as read from a file.
    #[cfg(test)]
    pub(in crate::dng) fn with_list3(list3: Vec<u8>) -> DngOpcodes {
        DngOpcodes {
            list3,
            ..DngOpcodes::default()
        }
    }

    /// Whether applying list 3 makes a copy of the camera RGB.
    pub(super) fn list3_copies(&self) -> Result<bool, PsdError> {
        if self.list3.is_empty() {
            return Ok(false);
        }
        Ok(parse(&self.list3)?.copies())
    }

    /// Applies `OpcodeList3` to `width × height` camera RGB.
    pub(super) fn apply_list3(
        &self,
        rgb: &mut Vec<u16>,
        (width, height): (usize, usize),
        max_copy: u64,
    ) -> Result<(), PsdError> {
        if self.list3.is_empty() {
            return Ok(());
        }
        let bounds = self.list3_bounds.unwrap_or(Rect::full(width, height));
        if bounds.right > width || bounds.bottom > height {
            return Err(invalid("OpcodeList3 bounds outside the image"));
        }
        let image = Image {
            width,
            height,
            spp: 3,
        };
        parse(&self.list3)?.apply(rgb, image, bounds, max_copy)?;
        Ok(())
    }
}

/// A raw IFD's three opcode lists, parsed before any pixel is decoded.
pub(super) struct Lists {
    one: List,
    two: List,
    three: List,
    three_bytes: Vec<u8>,
}

impl Lists {
    pub(super) fn read(tags: &Tags) -> Result<Lists, PsdError> {
        let list = |tag: u16| list_bytes(tags, tag).map_or(Ok(List::default()), parse);
        Ok(Lists {
            one: list(OPCODE_LIST_1)?,
            two: list(OPCODE_LIST_2)?,
            three: list(OPCODE_LIST_3)?,
            three_bytes: list_bytes(tags, OPCODE_LIST_3).unwrap_or_default().to_vec(),
        })
    }

    /// Whether any list makes a copy of its buffer.
    pub(super) fn copies(&self) -> bool {
        self.one.copies() || self.two.copies() || self.three.copies()
    }

    /// Runs list 1 over the stored `width × height × spp` plane.
    pub(super) fn apply_one(
        &self,
        plane: &mut RawPlane,
        (width, height): (usize, usize),
        spp: usize,
        max_copy: u64,
    ) -> Result<Rect, PsdError> {
        let image = Image { width, height, spp };
        let full = Rect::full(width, height);
        match plane {
            RawPlane::Int(samples) => self.one.apply(samples, image, full, max_copy),
            RawPlane::Float(samples) => self.one.apply(samples, image, full, max_copy),
        }
    }

    /// Runs list 2 over the normalized active-area plane, from list 1's
    /// bounds moved to the active area.
    pub(super) fn apply_two(
        &self,
        samples: &mut Vec<u16>,
        area: Area,
        spp: usize,
        after_one: Rect,
        max_copy: u64,
    ) -> Result<Rect, PsdError> {
        let image = Image {
            width: area.width,
            height: area.height,
            spp,
        };
        let start = after_one
            .moved(area.left, area.top)
            .intersect(Rect::full(area.width, area.height));
        self.two.apply(samples, image, start, max_copy)
    }

    /// Keeps list 3 for the demosaic, and narrows `crop` by its trims.
    pub(super) fn keep_three(
        self,
        area: Area,
        after_two: Rect,
        crop: DngCrop,
    ) -> Result<(DngOpcodes, DngCrop), PsdError> {
        let full = Rect::full(area.width, area.height);
        let crop = trim_crop(crop, self.three.trimmed(after_two), full)?;
        let skipped = self.skipped();
        Ok((
            DngOpcodes {
                list3: self.three_bytes,
                list3_bounds: (after_two != full).then_some(after_two),
                skipped,
            },
            crop,
        ))
    }

    /// Runs list 3 over camera RGB that needs no demosaic, and narrows
    /// `crop` by the final bounds.
    pub(super) fn apply_three(
        self,
        rgb: &mut Vec<u16>,
        area: Area,
        after_two: Rect,
        crop: DngCrop,
        max_copy: u64,
    ) -> Result<(DngOpcodes, DngCrop), PsdError> {
        let image = Image {
            width: area.width,
            height: area.height,
            spp: 3,
        };
        let end = self.three.apply(rgb, image, after_two, max_copy)?;
        let crop = trim_crop(crop, end, Rect::full(area.width, area.height))?;
        Ok((
            DngOpcodes {
                skipped: self.skipped(),
                ..DngOpcodes::default()
            },
            crop,
        ))
    }

    fn skipped(&self) -> Vec<String> {
        let mut names: Vec<String> = Vec::new();
        for name in [&self.one, &self.two, &self.three]
            .into_iter()
            .flat_map(|list| &list.skipped)
        {
            if !names.contains(name) {
                names.push(name.clone());
            }
        }
        names
    }
}

fn list_bytes<'a>(tags: &Tags<'_, 'a>, tag: u16) -> Option<&'a [u8]> {
    tags.ifd.get(tag).map(|e| tags.tiff.raw(e))
}

/// `crop` within `bounds`; untouched when no trim narrowed the image.
fn trim_crop(crop: DngCrop, bounds: Rect, full: Rect) -> Result<DngCrop, PsdError> {
    if bounds == full {
        return Ok(crop);
    }
    let x = crop.x.max(bounds.left as f64);
    let y = crop.y.max(bounds.top as f64);
    let right = (crop.x + crop.width).min(bounds.right as f64);
    let bottom = (crop.y + crop.height).min(bounds.bottom as f64);
    if right <= x || bottom <= y {
        return Err(invalid("TrimBounds leave no image"));
    }
    Ok(DngCrop {
        x,
        y,
        width: right - x,
        height: bottom - y,
    })
}
