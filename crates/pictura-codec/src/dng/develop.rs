//! The raw open's develop (#400): decode a raw file once, then develop its
//! camera RGB to cropped, oriented 16-bit sRGB at any white balance.
//!
//! The app's working RGB is sRGB, so the develop ends there; Workflow Options
//! (another space or depth) are #633.

use pictura_color::{Intent, Profile};
use rayon::prelude::*;

use crate::error::PsdError;
use crate::probe::ImageBudget;

use super::camera_color::to_pro_photo_exposed;
use super::linear::{is_linear_raw, read_linear_raw};
use super::tiff::Tiff;
use super::{
    as_shot_transform, demosaic, read_raw, white_balance_transform, CameraRgb, DemosaicMethod,
    DngColor, DngCrop, WhiteBalance,
};

const XMP: u16 = 700;
/// Rows per lcms2 band, so the ProPhoto-to-sRGB conversion runs in parallel.
const CONVERT_BAND_ROWS: usize = 128;

/// What the develop needs besides the pixels and the white balance.
#[derive(Debug, Clone, PartialEq)]
pub struct RawLook {
    pub color: DngColor,
    /// Relative to the camera RGB the look is applied to.
    pub crop: DngCrop,
    /// TIFF `Orientation`, 1–8.
    pub orientation: u16,
}

impl RawLook {
    /// The look for a copy of the image scaled by `sx` × `sy` (the preview).
    pub fn scaled(&self, sx: f64, sy: f64) -> RawLook {
        RawLook {
            crop: self.scaled_crop(sx, sy),
            ..self.clone()
        }
    }

    fn scaled_crop(&self, sx: f64, sy: f64) -> DngCrop {
        DngCrop {
            x: self.crop.x * sx,
            y: self.crop.y * sy,
            width: self.crop.width * sx,
            height: self.crop.height * sy,
        }
    }
}

/// A decoded raw file: demosaiced camera RGB and what the develop needs.
#[derive(Debug, Clone)]
pub struct RawSource {
    /// Aligned normalized near-to-far samples on compatible rendered sources.
    pub depth_map: Option<std::sync::Arc<[u8]>>,
    pub camera: CameraRgb,
    pub look: RawLook,
    pub make: Option<String>,
    pub model: Option<String>,
    pub as_shot: WhiteBalance,
    /// Non-optional DNG opcodes the decode could not apply (#1814).
    pub skipped_opcodes: Vec<String>,
}

/// Interleaved 16-bit sRGB, `width × height × 3`.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DevelopedRgb {
    pub width: usize,
    pub height: usize,
    pub rgb: Vec<u16>,
}

/// Reads any supported raw container, maps its colour before the (costly)
/// demosaic so an unsupported camera fails early, then demosaics with AHD.
/// A linear DNG or a Canon sRAW is already camera RGB and skips the demosaic.
pub fn decode_raw_source(bytes: &[u8], budget: &ImageBudget) -> Result<RawSource, PsdError> {
    if is_linear_raw(bytes) {
        let linear = read_linear_raw(bytes, budget)?;
        let as_shot = as_shot_transform(&linear.color)
            .map_err(|error| colour_refusal(&linear.make, &linear.model, error))?
            .white_balance;
        return Ok(RawSource {
            depth_map: None,
            camera: linear.camera,
            look: RawLook {
                color: linear.color,
                crop: linear.default_crop,
                orientation: linear.orientation,
            },
            make: linear.make,
            model: linear.model,
            as_shot,
            skipped_opcodes: linear.opcodes.skipped,
        });
    }
    let image = read_raw(bytes, budget)?;
    let as_shot = as_shot_transform(&image.color)
        .map_err(|error| colour_refusal(&image.make, &image.model, error))?
        .white_balance;
    let camera = demosaic(&image, DemosaicMethod::Ahd, budget)?;
    Ok(RawSource {
        depth_map: None,
        camera,
        look: RawLook {
            color: image.color,
            crop: image.default_crop,
            orientation: image.orientation,
        },
        make: image.make,
        model: image.model,
        as_shot,
        skipped_opcodes: image.opcodes.skipped,
    })
}

fn colour_refusal(make: &Option<String>, model: &Option<String>, error: PsdError) -> PsdError {
    let reason = match error {
        PsdError::Unsupported(text) | PsdError::Invalid(text) => text,
        other => other.to_string(),
    };
    let make = make.as_deref().map(str::trim).unwrap_or("");
    let model = model.as_deref().map(str::trim).unwrap_or("");
    let camera = if model.starts_with(make) {
        model.to_string()
    } else {
        format!("{make} {model}").trim().to_string()
    };
    PsdError::Unsupported(if camera.is_empty() {
        format!("camera colour is not supported yet ({reason})")
    } else {
        format!("camera colour for {camera} is not supported yet ({reason})")
    })
}

/// Develops `camera` at `white_balance`: white balance and matrix to linear
/// ProPhoto with `BaselineExposure` in linear light, the DNG profile tone
/// curve when the file carries one, default crop, orientation, then 16-bit
/// sRGB.
pub fn develop_raw(
    camera: CameraRgb,
    look: &RawLook,
    white_balance: WhiteBalance,
) -> Result<DevelopedRgb, PsdError> {
    let job = pictura_core::job::current();
    let checkpoint = || {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            Err(PsdError::Cancelled)
        } else {
            Ok(())
        }
    };
    checkpoint()?;
    let transform = white_balance_transform(&look.color, white_balance)?;
    let mut linear = to_pro_photo_exposed(camera, &transform, look.color.baseline_exposure);
    checkpoint()?;
    if let Some(curve) = &look.color.profile_tone_curve {
        apply_profile_tone_curve(&mut linear.rgb, curve);
    }
    checkpoint()?;
    let cropped = crop(linear.width, linear.height, &linear.rgb, &look.crop);
    checkpoint()?;
    let oriented = orient(cropped, look.orientation);
    to_srgb16(oriented)
}

fn apply_profile_tone_curve(rgb: &mut [u16], curve: &[[f64; 2]]) {
    if curve.len() < 2 {
        return;
    }
    rgb.par_iter_mut().for_each(|v| {
        let x = f64::from(*v) / 65535.0;
        let y = if x <= curve[0][0] {
            curve[0][1]
        } else if x >= curve[curve.len() - 1][0] {
            curve[curve.len() - 1][1]
        } else {
            let mut y = curve[curve.len() - 1][1];
            for window in curve.windows(2) {
                let (lo, hi) = (window[0], window[1]);
                if x <= hi[0] {
                    let t = (x - lo[0]) / (hi[0] - lo[0]);
                    y = lo[1] + t * (hi[1] - lo[1]);
                    break;
                }
            }
            y
        };
        *v = (y.clamp(0.0, 1.0) * 65535.0).round() as u16;
    });
}

fn crop_bounds(width: usize, height: usize, crop: &DngCrop) -> (usize, usize, usize, usize) {
    let whole = |v: f64| {
        if v.is_finite() {
            v.round().max(0.0) as usize
        } else {
            0
        }
    };
    let x0 = whole(crop.x).min(width.saturating_sub(1));
    let y0 = whole(crop.y).min(height.saturating_sub(1));
    let w = whole(crop.width).clamp(1, width - x0);
    let h = whole(crop.height).clamp(1, height - y0);
    (x0, y0, w, h)
}

fn crop(width: usize, height: usize, rgb: &[u16], crop: &DngCrop) -> DevelopedRgb {
    let (x0, y0, w, h) = crop_bounds(width, height, crop);
    if (x0, y0, w, h) == (0, 0, width, height) {
        return DevelopedRgb {
            width,
            height,
            rgb: rgb.to_vec(),
        };
    }
    let mut out = Vec::with_capacity(w * h * 3);
    for y in y0..y0 + h {
        out.extend_from_slice(&rgb[(y * width + x0) * 3..(y * width + x0 + w) * 3]);
    }
    DevelopedRgb {
        width: w,
        height: h,
        rgb: out,
    }
}

/// The stored pixel shown at display `(x, y)` under TIFF `orientation`, for a
/// stored image `w × h`.
pub(super) fn stored_at(
    orientation: u16,
    x: usize,
    y: usize,
    w: usize,
    h: usize,
) -> (usize, usize) {
    match orientation {
        2 => (w - 1 - x, y),
        3 => (w - 1 - x, h - 1 - y),
        4 => (x, h - 1 - y),
        5 => (y, x),
        6 => (y, h - 1 - x),
        7 => (w - 1 - y, h - 1 - x),
        8 => (w - 1 - y, x),
        _ => (x, y),
    }
}

fn orient(image: DevelopedRgb, orientation: u16) -> DevelopedRgb {
    if !(2..=8).contains(&orientation) {
        return image;
    }
    let (w, h) = (image.width, image.height);
    let (ow, oh) = if orientation >= 5 { (h, w) } else { (w, h) };
    let mut out = vec![0u16; ow * oh * 3];
    out.par_chunks_mut(ow * 3).enumerate().for_each(|(y, row)| {
        for (x, px) in row.as_chunks_mut::<3>().0.iter_mut().enumerate() {
            let (sx, sy) = stored_at(orientation, x, y, w, h);
            px.copy_from_slice(&image.rgb[(sy * w + sx) * 3..][..3]);
        }
    });
    DevelopedRgb {
        width: ow,
        height: oh,
        rgb: out,
    }
}

fn to_srgb16(image: DevelopedRgb) -> Result<DevelopedRgb, PsdError> {
    let (width, height) = (image.width, image.height);
    let job = pictura_core::job::current();
    let band = width * 3 * CONVERT_BAND_ROWS;
    let rgb: Vec<Vec<u16>> = image
        .rgb
        .par_chunks(band.max(1))
        .map(|chunk| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return Err(PsdError::Cancelled);
            }
            let rows = chunk.len() / (width * 3);
            let bytes: Vec<u8> = chunk.iter().flat_map(|v| v.to_ne_bytes()).collect();
            // lcms2 profiles are not `Sync`; each band builds its own.
            let out = pictura_color::convert(
                &Profile::linear_pro_photo(),
                &Profile::srgb(),
                &bytes,
                width as u32,
                rows as u32,
                3,
                16,
                Intent::RelativeColorimetric,
                true,
            )
            .map_err(|error| PsdError::Unsupported(format!("raw colour conversion: {error}")))?;
            Ok(out
                .as_chunks::<2>()
                .0
                .iter()
                .map(|b| u16::from_ne_bytes(*b))
                .collect())
        })
        .collect::<Result<_, PsdError>>()?;
    Ok(DevelopedRgb {
        width,
        height,
        rgb: rgb.concat(),
    })
}

/// A box-averaged copy whose long side is at most `max_dim`; an image already
/// within it comes back unchanged.
pub fn downscale_camera(image: &CameraRgb, max_dim: usize) -> CameraRgb {
    let (w, h) = (image.width, image.height);
    let long = w.max(h);
    if long <= max_dim || max_dim == 0 {
        return image.clone();
    }
    let size = image.preview_size(max_dim);
    camera_region(image, size, [0, 0], size, None)
}

impl CameraRgb {
    fn preview_size(&self, max_dim: usize) -> [usize; 2] {
        let long = self.width.max(self.height);
        if long <= max_dim || max_dim == 0 {
            return [self.width, self.height];
        }
        [
            (self.width * max_dim / long).max(1),
            (self.height * max_dim / long).max(1),
        ]
    }
}

impl RawSource {
    fn preview_crop(&self, max_dim: usize) -> Option<([usize; 2], [usize; 4])> {
        let (width, height) = (self.camera.width, self.camera.height);
        if width == 0
            || height == 0
            || width.checked_mul(height)?.checked_mul(3)? != self.camera.rgb.len()
        {
            return None;
        }
        let size = self.camera.preview_size(max_dim);
        // Level selection runs on the GUI thread. Avoid cloning profile tables here.
        let crop = self.look.scaled_crop(
            size[0] as f64 / width as f64,
            size[1] as f64 / height as f64,
        );
        let (x, y, w, h) = crop_bounds(size[0], size[1], &crop);
        Some((size, [x, y, w, h]))
    }

    /// Developed level dimensions after the camera crop and TIFF orientation.
    pub fn preview_size(&self, max_dim: usize) -> [usize; 2] {
        let Some((_, [_, _, w, h])) = self.preview_crop(max_dim) else {
            return [0, 0];
        };
        if (5..=8).contains(&self.look.orientation) {
            [h, w]
        } else {
            [w, h]
        }
    }

    /// Invert the camera crop and orientation before reading only the source
    /// boxes needed for a rectangle in the developed level.
    pub fn preview_region(
        &self,
        max_dim: usize,
        rect: pictura_core::PsdRect,
    ) -> Option<(CameraRgb, RawLook)> {
        let (size, [x, y, w, h]) = self.preview_crop(max_dim)?;
        let look = &self.look;
        let (dw, dh) = if (5..=8).contains(&look.orientation) {
            (h, w)
        } else {
            (w, h)
        };
        if rect.is_empty()
            || rect.left < 0
            || rect.top < 0
            || rect.right as usize > dw
            || rect.bottom as usize > dh
        {
            return None;
        }
        let (a, b) = stored_at(
            look.orientation,
            rect.left as usize,
            rect.top as usize,
            w,
            h,
        );
        let (c, d) = stored_at(
            look.orientation,
            rect.right as usize - 1,
            rect.bottom as usize - 1,
            w,
            h,
        );
        let origin = [x + a.min(c), y + b.min(d)];
        let extent = [a.abs_diff(c) + 1, b.abs_diff(d) + 1];
        let job = pictura_core::job::current();
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        let tile = camera_region(&self.camera, size, origin, extent, job.as_deref());
        if job.is_some_and(|job| job.cancelled()) {
            return None;
        }
        let mut look = self.look.clone();
        look.crop = DngCrop {
            x: 0.,
            y: 0.,
            width: extent[0] as f64,
            height: extent[1] as f64,
        };
        Some((tile, look))
    }
}

fn camera_region(
    image: &CameraRgb,
    [ow, oh]: [usize; 2],
    [left, top]: [usize; 2],
    [width, height]: [usize; 2],
    job: Option<&pictura_core::job::JobProgress>,
) -> CameraRgb {
    let (w, h) = (image.width, image.height);
    let mut rgb = vec![0u16; width * height * 3];
    rgb.par_chunks_mut(width * 3)
        .enumerate()
        .for_each(|(oy, row)| {
            if job.is_some_and(|j| j.cancelled()) {
                return;
            }
            let oy = oy + top;
            if (ow, oh) == (w, h) {
                let start = (oy * w + left) * 3;
                row.copy_from_slice(&image.rgb[start..start + width * 3]);
                return;
            }
            let (y0, y1) = (oy * h / oh, ((oy + 1) * h / oh).max(oy * h / oh + 1));
            for (ox, px) in row.as_chunks_mut::<3>().0.iter_mut().enumerate() {
                let ox = ox + left;
                let (x0, x1) = (ox * w / ow, ((ox + 1) * w / ow).max(ox * w / ow + 1));
                let mut sum = [0u64; 3];
                for y in y0..y1 {
                    // A single output row may span the entire sensor height.
                    if y != y0 && y.is_multiple_of(32) && job.is_some_and(|j| j.cancelled()) {
                        return;
                    }
                    for x in x0..x1 {
                        let s = &image.rgb[(y * w + x) * 3..][..3];
                        sum.iter_mut().zip(s).for_each(|(a, &v)| *a += v as u64);
                    }
                }
                let n = ((y1 - y0) * (x1 - x0)) as u64;
                px.iter_mut()
                    .zip(sum)
                    .for_each(|(p, s)| *p = ((s + n / 2) / n) as u16);
            }
        });
    CameraRgb { width, height, rgb }
}

/// The XMP packet in a TIFF-based raw file's IFD0 (tag 700).
pub fn raw_xmp(bytes: &[u8]) -> Option<Vec<u8>> {
    let (tiff, first) = Tiff::parse(bytes).ok()?;
    let ifd0 = tiff.ifd(first).ok()?;
    let packet = tiff.raw(ifd0.get(XMP)?);
    (!packet.is_empty()).then(|| packet.to_vec())
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{job, PsdRect};

    #[test]
    fn raw_preview_region_guards() {
        let mut source = RawSource {
            camera: CameraRgb {
                width: 2,
                height: 128,
                rgb: vec![111; 2 * 128 * 3],
            },
            look: RawLook {
                color: DngColor::default(),
                crop: DngCrop {
                    x: 0.,
                    y: 0.,
                    width: 2.,
                    height: 128.,
                },
                orientation: 6,
            },
            make: None,
            model: None,
            depth_map: None,
            skipped_opcodes: Vec::new(),
            as_shot: WhiteBalance {
                temperature: 5500.,
                tint: 0.,
            },
        };
        let pixel = PsdRect {
            left: 0,
            top: 0,
            right: 1,
            bottom: 1,
        };
        assert_eq!(source.preview_size(32), [32, 1]);
        assert_eq!(source.preview_region(1, pixel).unwrap().0.rgb, [111; 3]);
        let token = job::JobProgress::new();
        token.cancel();
        assert!(job::scope(&token, || source.preview_region(1, pixel)).is_none());
        for (w, h) in [(0, 128), (2, 0), (2, 129), (usize::MAX, 2)] {
            source.camera.width = w;
            source.camera.height = h;
            assert_eq!(source.preview_size(32), [0, 0]);
            assert!(source.preview_region(1, pixel).is_none());
        }
    }
}
