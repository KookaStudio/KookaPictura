//! AV1 decode through rav1d's dav1d-compatible C ABI, and the YCbCr → RGB
//! conversion of the decoded planes (#1834).
//!
//! rav1d exposes only `extern "C"` entry points, so this module is the one
//! place that calls them; each call states why it is sound. The context and
//! picture are released by guards, so every return path unreferences them.

use std::mem::MaybeUninit;
use std::ptr::NonNull;

use rav1d::include::dav1d::data::Dav1dData;
use rav1d::include::dav1d::dav1d::{Dav1dContext, Dav1dSettings};
use rav1d::include::dav1d::headers::{
    DAV1D_PIXEL_LAYOUT_I400, DAV1D_PIXEL_LAYOUT_I420, DAV1D_PIXEL_LAYOUT_I422,
    DAV1D_PIXEL_LAYOUT_I444,
};
use rav1d::include::dav1d::picture::Dav1dPicture;
use rav1d::src::lib::{
    dav1d_close, dav1d_data_create, dav1d_data_unref, dav1d_default_settings, dav1d_get_picture,
    dav1d_open, dav1d_picture_unref, dav1d_send_data,
};

use super::container::Nclx;

/// `DAV1D_ERR(EAGAIN)`: rav1d negates the platform errno.
#[cfg(unix)]
const EAGAIN: i32 = -libc::EAGAIN;
#[cfg(not(unix))]
const EAGAIN: i32 = -11;

/// Chroma subsampling of a decoded picture.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) enum Layout {
    Mono,
    I420,
    I422,
    I444,
}

impl Layout {
    /// Horizontal and vertical chroma subsampling shifts.
    fn shifts(self) -> (u32, u32) {
        match self {
            Layout::I420 => (1, 1),
            Layout::I422 => (1, 0),
            Layout::Mono | Layout::I444 => (0, 0),
        }
    }
}

/// One decoded AV1 frame: full-size luma, subsampled chroma, samples widened
/// to `u16` at their coded bit depth.
pub(crate) struct Picture {
    pub width: u32,
    pub height: u32,
    pub bits: u8,
    pub layout: Layout,
    pub planes: [Vec<u16>; 3],
    /// The colour description from the sequence header.
    pub colour: Nclx,
}

struct Context(Option<Dav1dContext>);

impl Drop for Context {
    fn drop(&mut self) {
        if self.0.is_some() {
            // SAFETY: the context came from `dav1d_open` and is closed once;
            // `dav1d_close` resets the slot to `None`.
            unsafe { dav1d_close(NonNull::new(&mut self.0)) };
        }
    }
}

struct PictureRef(Dav1dPicture);

impl Drop for PictureRef {
    fn drop(&mut self) {
        // SAFETY: the picture is either default (no references) or was filled
        // by `dav1d_get_picture`; unref releases it and resets it to default.
        unsafe { dav1d_picture_unref(NonNull::new(&mut self.0)) };
    }
}

/// A rav1d decoder for still images, reused across the tiles of a grid.
pub(crate) struct Decoder(Context);

impl Decoder {
    /// A decoder that refuses frames over `max_pixels` before allocating them.
    pub(crate) fn new(max_pixels: u64) -> Option<Self> {
        let mut settings = MaybeUninit::<Dav1dSettings>::uninit();
        // SAFETY: `dav1d_default_settings` writes every field of the settings
        // it is given and reads none of them.
        let mut settings = unsafe {
            dav1d_default_settings(NonNull::new(settings.as_mut_ptr())?);
            settings.assume_init()
        };
        settings.max_frame_delay = 1;
        settings.all_layers = 0;
        settings.frame_size_limit = u32::try_from(max_pixels).unwrap_or(u32::MAX).max(1);
        let mut context = Context(None);
        // SAFETY: both pointers are to live, initialised locals; on failure
        // `dav1d_open` leaves the context `None`.
        let result =
            unsafe { dav1d_open(NonNull::new(&mut context.0), NonNull::new(&mut settings)) };
        (result.0 == 0 && context.0.is_some()).then_some(Self(context))
    }

    /// Decode the one frame of an AVIF item's AV1 payload.
    pub(crate) fn decode(&mut self, payload: &[u8]) -> Option<Picture> {
        if payload.is_empty() {
            return None;
        }
        let context = self.0 .0;
        let mut data = Dav1dData::default();
        // SAFETY: `data` is a live default value; on success the returned
        // pointer addresses an owned buffer of exactly `payload.len()` bytes.
        let buffer = unsafe { dav1d_data_create(NonNull::new(&mut data), payload.len()) };
        if buffer.is_null() {
            return None;
        }
        // SAFETY: `buffer` is valid for `payload.len()` bytes and does not
        // overlap `payload`, a borrowed Rust slice.
        unsafe { std::ptr::copy_nonoverlapping(payload.as_ptr(), buffer, payload.len()) };
        // SAFETY: `context` is open and `data` holds the buffer created above.
        let sent = unsafe { dav1d_send_data(context, NonNull::new(&mut data)) };
        // SAFETY: `data` is either consumed (now empty) or still owns its
        // buffer; unref is valid for both.
        unsafe { dav1d_data_unref(NonNull::new(&mut data)) };
        if sent.0 != 0 && sent.0 != EAGAIN {
            return None;
        }
        let mut picture = PictureRef(Dav1dPicture::default());
        let mut got = EAGAIN;
        // With frame threading the first call may report EAGAIN while the
        // decoder drains; a still image yields its frame within a few calls.
        for _ in 0..64 {
            // SAFETY: `context` is open and `picture` is a live default.
            got = unsafe { dav1d_get_picture(context, NonNull::new(&mut picture.0)) }.0;
            if got != EAGAIN {
                break;
            }
        }
        if got != 0 {
            return None;
        }
        copy_planes(&picture.0)
    }
}

fn copy_planes(picture: &Dav1dPicture) -> Option<Picture> {
    let p = &picture.p;
    let (width, height) = (u32::try_from(p.w).ok()?, u32::try_from(p.h).ok()?);
    let bits = u8::try_from(p.bpc).ok()?;
    if width == 0 || height == 0 || !matches!(bits, 8 | 10 | 12) {
        return None;
    }
    let layout = match p.layout {
        DAV1D_PIXEL_LAYOUT_I400 => Layout::Mono,
        DAV1D_PIXEL_LAYOUT_I420 => Layout::I420,
        DAV1D_PIXEL_LAYOUT_I422 => Layout::I422,
        DAV1D_PIXEL_LAYOUT_I444 => Layout::I444,
        _ => return None,
    };
    let seq = picture.seq_hdr?;
    // SAFETY: a picture returned by `dav1d_get_picture` holds a reference to
    // its sequence header for as long as the picture lives.
    let seq = unsafe { seq.as_ref() };
    let colour = Nclx {
        primaries: seq.pri as u16,
        transfer: seq.trc as u16,
        matrix: seq.mtrx as u16,
        full_range: seq.color_range != 0,
    };
    let (sx, sy) = layout.shifts();
    let chroma = (
        (width + (1 << sx) - 1) >> sx,
        (height + (1 << sy) - 1) >> sy,
    );
    let wide = bits > 8;
    let read = |index: usize, stride: isize, (w, h): (u32, u32)| -> Option<Vec<u16>> {
        let base = picture.data[index]?.as_ptr() as *const u8;
        let row_bytes = w as usize * if wide { 2 } else { 1 };
        if stride.unsigned_abs() < row_bytes {
            return None;
        }
        let mut out = Vec::with_capacity(w as usize * h as usize);
        for y in 0..h as isize {
            // SAFETY: rav1d allocates each plane as `h` rows of `stride`
            // bytes holding at least `w` samples; the picture is referenced
            // for the duration of this copy.
            let row = unsafe { std::slice::from_raw_parts(base.offset(y * stride), row_bytes) };
            if wide {
                out.extend(
                    row.as_chunks::<2>()
                        .0
                        .iter()
                        .map(|&b| u16::from_ne_bytes(b)),
                );
            } else {
                out.extend(row.iter().map(|&b| u16::from(b)));
            }
        }
        Some(out)
    };
    let luma = read(0, picture.stride[0], (width, height))?;
    let (u, v) = if layout == Layout::Mono {
        (Vec::new(), Vec::new())
    } else {
        (
            read(1, picture.stride[1], chroma)?,
            read(2, picture.stride[1], chroma)?,
        )
    };
    Some(Picture {
        width,
        height,
        bits,
        layout,
        planes: [luma, u, v],
        colour,
    })
}

/// `(Kr, Kb)` for a CICP matrix; `None` for identity (GBR) coding.
fn coefficients(matrix: u16) -> Option<(f64, f64)> {
    match matrix {
        0 => None,
        1 => Some((0.2126, 0.0722)),
        4 => Some((0.30, 0.11)),
        9 | 10 => Some((0.2627, 0.0593)),
        // 5, 6, unspecified (2) and anything else: BT.601, as libavif does.
        _ => {
            let [kr, _, kb] = pictura_color::rec601::LUMA;
            Some((kr, kb))
        }
    }
}

/// Convert a decoded picture to planar colour samples at its own bit depth:
/// one plane for monochrome, three (R, G, B) otherwise. `colour` is the
/// container's `nclx`, which takes precedence over the sequence header.
pub(crate) fn to_planes(picture: &Picture, colour: Nclx) -> Vec<Vec<u16>> {
    let max = (1u32 << picture.bits) - 1;
    let maxf = f64::from(max);
    let shift = f64::from(1u32 << (picture.bits - 8));
    let full = colour.full_range;
    let luma = |y: u16| -> f64 {
        if full {
            f64::from(y) / maxf
        } else {
            (f64::from(y) - 16.0 * shift) / (219.0 * shift)
        }
    };
    let chroma = |c: f64| -> f64 {
        if full {
            (c - f64::from(1u32 << (picture.bits - 1))) / maxf
        } else {
            (c - 128.0 * shift) / (224.0 * shift)
        }
    };
    let quantize = |v: f64| -> u16 { (v * maxf).round().clamp(0.0, maxf) as u16 };
    let (w, h) = (picture.width as usize, picture.height as usize);
    if picture.layout == Layout::Mono {
        return vec![picture.planes[0]
            .iter()
            .map(|&y| quantize(luma(y)))
            .collect()];
    }
    let (sx, sy) = picture.layout.shifts();
    let cw = (w + (1 << sx) - 1) >> sx;
    let ch = (h + (1 << sy) - 1) >> sy;
    let sample =
        |plane: &[u16], x: usize, y: usize| f64::from(plane[y.min(ch - 1) * cw + x.min(cw - 1)]);
    // Bilinear chroma at the luma position, each chroma sample centred on
    // the luma pair it covers, as libavif upsamples and as the encoder's box
    // filter averages. ponytail: the sequence header's chroma_sample_position
    // is ignored, so co-sited chroma (positions 1 and 2) lands a quarter
    // chroma sample off.
    let centred = |v: usize, shift: u32| {
        if shift == 1 {
            (v as f64 - 0.5) / 2.0
        } else {
            v as f64
        }
    };
    let upsample = |plane: &[u16], x: usize, y: usize| -> f64 {
        if (sx, sy) == (0, 0) {
            return sample(plane, x, y);
        }
        let (fx, fy) = (centred(x, sx), centred(y, sy));
        let (fx, fy) = (fx.max(0.0), fy.max(0.0));
        let (x0, y0) = (fx.floor() as usize, fy.floor() as usize);
        let (tx, ty) = (fx - x0 as f64, fy - y0 as f64);
        let top = sample(plane, x0, y0) * (1.0 - tx) + sample(plane, x0 + 1, y0) * tx;
        let bottom = sample(plane, x0, y0 + 1) * (1.0 - tx) + sample(plane, x0 + 1, y0 + 1) * tx;
        top * (1.0 - ty) + bottom * ty
    };
    let mut out: Vec<Vec<u16>> = (0..3).map(|_| Vec::with_capacity(w * h)).collect();
    let identity = coefficients(colour.matrix).is_none();
    let (kr, kb) = coefficients(colour.matrix).unwrap_or((0.0, 0.0));
    let kg = 1.0 - kr - kb;
    for y in 0..h {
        for x in 0..w {
            let yv = picture.planes[0][y * w + x];
            let cb = upsample(&picture.planes[1], x, y);
            let cr = upsample(&picture.planes[2], x, y);
            let rgb = if identity {
                // GBR: Y is green, U is blue, V is red, all full samples.
                [luma(cr.round() as u16), luma(yv), luma(cb.round() as u16)]
            } else {
                let (l, cb, cr) = (luma(yv), chroma(cb), chroma(cr));
                let r = l + 2.0 * (1.0 - kr) * cr;
                let b = l + 2.0 * (1.0 - kb) * cb;
                let g = (l - kr * r - kb * b) / kg;
                [r, g, b]
            };
            for (plane, v) in out.iter_mut().zip(rgb) {
                plane.push(quantize(v));
            }
        }
    }
    out
}

/// The alpha plane of a decoded auxiliary picture, at its own bit depth.
pub(crate) fn alpha_plane(picture: &Picture) -> Vec<u16> {
    let full = picture.colour.full_range;
    let max = f64::from((1u32 << picture.bits) - 1);
    let shift = f64::from(1u32 << (picture.bits - 8));
    picture.planes[0]
        .iter()
        .map(|&a| {
            if full {
                a
            } else {
                ((f64::from(a) - 16.0 * shift) / (219.0 * shift) * max)
                    .round()
                    .clamp(0.0, max) as u16
            }
        })
        .collect()
}
