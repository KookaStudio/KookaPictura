use std::pin::Pin;

use cxx_qt::CxxQtType;
use cxx_qt_lib::QImage;
use pictura_codec::hdr_preview::{self, PreviewOptions};
use pictura_core::{Document, PixelBuffer, PsdRect};

use super::{edit::Edit, hit_testing::sample_box, qobject::PictureView, PictureViewRust};

impl PictureViewRust {
    pub(super) fn hdr_preview_options(&self) -> Option<PreviewOptions> {
        let doc = self.session.doc.as_ref()?;
        if !pictura_render::supports_hdr_scene(doc) {
            return None;
        }
        Some(
            self.native_pixels
                .draft()
                .filter(|(generation, _)| *generation == self.session.document_generation)
                .map_or_else(|| hdr_preview::get(doc), |(_, options)| options),
        )
    }
}

pub(super) fn hdr_display_region(
    doc: &Document,
    rect: PsdRect,
    options: PreviewOptions,
    offset: i16,
    use_merged: bool,
) -> PixelBuffer {
    let Some(samples) = pictura_render::hdr_scene_region(doc, rect, use_merged) else {
        return super::tiles::display_region(doc, rect, false);
    };
    let n = samples.len();
    let mut mapped: Vec<[f32; 3]> = samples
        .iter()
        .map(|&[r, g, b, _]| {
            options
                .map([r, g, b], f32::from(offset) / 16.0)
                .map(|v| v.clamp(0.0, 1.0))
        })
        .collect();
    // Converted before the one rounding to bytes: linear shadows would band.
    let converted = pictura_codec::float_to_srgb(doc, &mut mapped);
    let mut out = vec![0; n * 4];
    for (i, (mapped, [.., a])) in mapped.into_iter().zip(samples).enumerate() {
        for (c, value) in mapped.into_iter().chain([a]).enumerate() {
            out[c * n + i] = display_byte(value);
        }
    }
    let raw = PixelBuffer {
        width: rect.width() as u32,
        height: rect.height() as u32,
        channels: 4,
        data: out.into(),
    };
    pictura_render::planar::into_rgba_frame(if converted {
        raw
    } else {
        pictura_codec::display_to_srgb(doc, &raw).into_owned()
    })
}

fn display_byte(value: f32) -> u8 {
    (value.clamp(0.0, 1.0) * 255.0).round() as u8
}

pub fn hdr_preview_options(view: &PictureView) -> Vec<f64> {
    view.rust()
        .hdr_preview_options()
        .map_or_else(Vec::new, |o| {
            vec![
                f64::from(o.method),
                f64::from(o.exposure),
                f64::from(o.gamma),
            ]
        })
}

/// Mode 0 drafts the display, mode 1 commits a metadata edit, and mode 2
/// discards the draft. The display invalidation affects presentation only.
pub fn set_hdr_preview_options(
    mut view: Pin<&mut PictureView>,
    method: i32,
    exposure: f64,
    gamma: f64,
    mode: i32,
) -> bool {
    if !matches!(mode, 0..=2) || view.rust().session.read_only() {
        return false;
    }
    let Some(options) = PreviewOptions::new(method, exposure as f32, gamma as f32) else {
        return false;
    };
    if view.rust().hdr_preview_options().is_none() {
        return false;
    }
    {
        let mut rust = view.as_mut().rust_mut();
        let generation = rust.session.document_generation;
        rust.native_pixels
            .set_draft((mode == 0).then_some((generation, options)));
        rust.refresh_hdr_tiles();
    }
    if mode == 1 {
        view.as_mut().edit("32-Bit Preview Options", |rust| {
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            if hdr_preview::get(doc) == options {
                return Edit::None;
            }
            hdr_preview::set(doc, options);
            Edit::Meta
        });
    }
    view.as_mut().pyramid_settled();
    true
}

pub fn hdr_scene_pixel(view: &PictureView, x: i32, y: i32) -> Vec<f64> {
    hdr_scene_mean(view, x, y, 1)
}

pub fn hdr_scene_mean(view: &PictureView, x: i32, y: i32, size: i32) -> Vec<f64> {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return Vec::new();
    };
    let Some(rect) = sample_box(x, y, size, doc.width as i32, doc.height as i32) else {
        return Vec::new();
    };
    pictura_render::hdr_scene_region(
        doc,
        rect,
        view.rust().native_pixels.merged()
            && !view.rust().has_active_session()
            && !view.rust().display_preview_active(),
    )
    .map_or_else(Vec::new, |samples| mean_scene(&samples).to_vec())
}

/// The mean of scene-linear RGBA `samples`, colour weighted by alpha; zeros
/// when none is visible.
pub(super) fn mean_scene(samples: &[[f32; 4]]) -> [f64; 4] {
    let mut sum = [0.0; 3];
    let mut weight = 0.0;
    // Skipped, not weighted by 0: a hidden infinity would turn into NaN.
    for [rgb @ .., a] in samples.iter().filter(|sample| sample[3] > 0.0) {
        let a = f64::from(*a);
        for (total, value) in sum.iter_mut().zip(rgb) {
            *total += f64::from(*value) * a;
        }
        weight += a;
    }
    if weight == 0.0 {
        return [0.0; 4];
    }
    let [r, g, b] = sum.map(|total| total / weight);
    [r, g, b, weight / samples.len() as f64]
}

pub fn hdr_canvas_image(
    view: &PictureView,
    level: i32,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    offset: i32,
) -> QImage {
    view.canvas_hdr_display_crop(level, x, y, w, h, None, offset.clamp(-160, 160) as i16)
}

pub fn hdr_swatch_argb(method: i32, exposure: f64, gamma: f64, r: f64, g: f64, b: f64) -> u32 {
    let exposure = (exposure as f32).clamp(-20.0, 20.0);
    let options = PreviewOptions::new(method, exposure, gamma as f32).unwrap_or_default();
    let [r, g, b] = options
        .map([r as f32, g as f32, b as f32], 0.0)
        .map(display_byte);
    u32::from_be_bytes([255, r, g, b])
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{BitDepth, ColorMode, Samples, SourcePlanes};

    #[test]
    fn scene_mean_averages_unclamped_values() {
        let samples = [[4.0, 0.5, 0.0, 1.0], [0.0, 0.5, 0.25, 1.0]];
        assert_eq!(mean_scene(&samples), [2.0, 0.5, 0.125, 1.0]);
        assert_eq!(mean_scene(&samples[..1]), [4.0, 0.5, 0.0, 1.0]);
    }

    #[test]
    fn scene_mean_weights_color_by_alpha() {
        let opaque = [4.0, 0.5, 0.0, 1.0];
        let hidden = [f32::INFINITY, 8.0, 8.0, 0.0];
        assert_eq!(mean_scene(&[opaque, hidden]), [4.0, 0.5, 0.0, 0.5]);
        assert_eq!(
            mean_scene(&[[3.0, 0.0, 0.0, 0.75], [0.0, 2.0, 0.0, 0.25]]),
            [2.25, 0.5, 0.0, 0.5]
        );
        assert_eq!(mean_scene(&[hidden]), [0.0; 4]);
        assert_eq!(mean_scene(&[]), [0.0; 4]);
    }

    #[test]
    fn linear_shadows_do_not_band() {
        let width = 4096u32;
        // Linear light up to sRGB level 128.
        let top = ((128.0f32 / 255.0 + 0.055) / 1.055).powf(2.4);
        let ramp: Vec<f32> = (0..width)
            .map(|x| x as f32 / (width - 1) as f32 * top)
            .collect();
        let mut doc = Document::new(width, 1, ColorMode::Rgb, BitDepth::Eight);
        doc.composite
            .replace(PixelBuffer {
                width,
                height: 1,
                channels: 3,
                data: vec![0u8; width as usize * 3].into(),
            })
            .unwrap();
        doc.source
            .set_native(
                Some(BitDepth::ThirtyTwo),
                Some(SourcePlanes {
                    depth: BitDepth::ThirtyTwo,
                    width,
                    height: 1,
                    samples: Samples::F32(ramp.repeat(3).into()),
                }),
            )
            .unwrap();
        let linear = pictura_color::Profile::linear_rgb(&pictura_color::Chromaticities::REC709);
        doc.source
            .set_working_profile(Some(linear.unwrap().to_icc().into()));
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 1,
            right: width as i32,
        };
        let shown = hdr_display_region(&doc, rect, PreviewOptions::default(), 0, true);
        let mut seen = [false; 256];
        for pixel in shown.data.to_vec().as_chunks::<4>().0 {
            seen[usize::from(pixel[0])] = true;
        }
        let missing: Vec<usize> = (0..=127).filter(|&v| !seen[v]).collect();
        assert!(missing.is_empty(), "levels never shown: {missing:?}");
    }
}
