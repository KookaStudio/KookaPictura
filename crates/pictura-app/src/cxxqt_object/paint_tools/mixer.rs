//! Mixer Brush stroke setup and sampled loads.

use super::super::helpers::{paint_mode_from, rgba_from_argb};
use super::super::helpers_composite::rgba_image;
use super::super::picture::picture_region;
use super::super::qobject::PictureView;
use super::ffi::PaintTip;
use super::imp::{begin_native, tip_config};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QString};
use pictura_core::PsdRect;
use pictura_paint::healing::RgbaImage;
use pictura_paint::mixer::MixerOptions;
use pictura_paint::stamp::surface_from_composite_rect;
use pictura_paint::tip::TipParams;
use pictura_paint::{BristleDab, Stroke, StrokeConfig};
use pictura_script::command::CommandParams;

pub(super) fn begin_mixer_brush(
    view: Pin<&mut PictureView>,
    reservoir: u32,
    sampled_load: &QImage,
    tip: &PaintTip,
    wet: i32,
    load: i32,
    mix: i32,
    flow: i32,
    sample_all: bool,
    opacity: i32,
    mode: &QString,
) -> bool {
    let unit = |v: i32| v.clamp(0, 100) as f32 / 100.0;
    let options = MixerOptions {
        wet: unit(wet),
        load: unit(load),
        mix: unit(mix),
        flow: unit(flow),
    };
    let reservoir_argb = reservoir;
    let reservoir = rgba_from_argb(reservoir_argb);
    let cfg = StrokeConfig {
        opacity: opacity.clamp(0, 100) as u8,
        mode: paint_mode_from(&mode.to_string()),
        ..tip_config(tip)
    };
    let load_image = sampled_load_image(sampled_load);
    let extra = CommandParams::new()
        .with("native_tool", "mixer_brush")
        .with("reservoir", reservoir_argb)
        .with("wet", wet)
        .with("load", load)
        .with("mix", mix)
        .with("flow", flow)
        .with("sample_all", sample_all);
    begin_native(view, "Mixer Brush Tool", cfg, extra, |doc, path, view| {
        let mut stroke = Stroke::begin_mixer(doc, path, cfg, options, reservoir, None).ok()?;
        if sample_all && options.wet > 0.0 {
            if super::super::picture::stored_is_current(doc, view) {
                let snapshot = doc.composite.buffer().clone();
                stroke.set_mixer_canvas_source(move |rect| {
                    surface_from_composite_rect(&snapshot, rect)
                });
            } else {
                let snapshot = doc.clone();
                stroke.set_mixer_canvas_source(move |rect| {
                    pictura_paint::stamp::surface_from_composite(&pictura_render::composite_region(
                        &snapshot, rect,
                    ))
                });
            }
        }
        if let Some(load) = load_image {
            stroke.set_mixer_sampled_load(load, false);
        }
        Some(stroke)
    })
}

pub(super) fn mixer_reservoir(view: &PictureView) -> u32 {
    view.rust()
        .session
        .live
        .stroke()
        .and_then(Stroke::mixer_reservoir)
        .map_or(0, |c| {
            (c.a as u32) << 24 | (c.r as u32) << 16 | (c.g as u32) << 8 | c.b as u32
        })
}

/// The sampled load as an RGBA surface, or `None` for an empty sample.
fn sampled_load_image(sampled_load: &QImage) -> Option<RgbaImage> {
    (sampled_load.width() > 0 && sampled_load.height() > 0).then(|| RgbaImage {
        width: sampled_load.width(),
        height: sampled_load.height(),
        data: (0..sampled_load.height())
            .flat_map(|y| {
                (0..sampled_load.width()).map(move |x| {
                    let c = sampled_load.pixel_color(x, y);
                    [
                        c.red() as u8,
                        c.green() as u8,
                        c.blue() as u8,
                        c.alpha() as u8,
                    ]
                })
            })
            .collect(),
    })
}

const MAX_LOAD_EDGE: usize = 64;
const BAND_ROWS: usize = 128;

#[derive(Clone, Copy, Default)]
struct LoadPixel {
    color: [f64; 3],
    alpha: f64,
    coverage: f64,
}

impl LoadPixel {
    fn add(&mut self, color: [u8; 3], alpha: u8, coverage: f32) {
        let coverage = f64::from(coverage);
        let alpha = f64::from(alpha) * coverage;
        for (sum, component) in self.color.iter_mut().zip(color) {
            *sum += f64::from(component) * alpha;
        }
        self.alpha += alpha;
        self.coverage += coverage;
    }

    fn rgba(self) -> [u8; 4] {
        if self.alpha == 0.0 {
            return [0; 4];
        }
        let [red, green, blue] = self.color.map(|sum| (sum / self.alpha).round() as u8);
        let alpha = (self.alpha / self.coverage).round().max(1.0) as u8;
        [red, green, blue, alpha]
    }
}

pub(super) fn sample_mixer_load(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    tip: &PaintTip,
    solid: bool,
    reservoir: &mut u32,
) -> QImage {
    let cfg = tip_config(tip);
    let size = cfg.diameter.clamp(1, 5000) as usize;
    let edge = if solid { 1 } else { size.min(MAX_LOAD_EDGE) };
    let mut bins = vec![LoadPixel::default(); edge * edge];
    let radius = size as f32 * 0.5;
    let params = TipParams::new(&cfg);
    // ponytail: sample large bristle dabs on a 128-pixel coverage grid so
    // sampling cannot multiply the full pixel count by the track count.
    let bristle_edge = size.min(128);
    let bristle_mask = cfg.bristle.map(|tip| {
        let dab = BristleDab::new(tip, size as f32, cfg.angle_deg as f32, 1.0, 0);
        let step = size as f32 / bristle_edge as f32;
        let mut coverage = Vec::with_capacity(bristle_edge * bristle_edge);
        for y in 0..bristle_edge {
            for x in 0..bristle_edge {
                coverage.push(dab.coverage(
                    (x as f32 + 0.5) * step - radius,
                    (y as f32 + 0.5) * step - radius,
                ));
            }
        }
        coverage
    });

    view.as_mut().settle_pending_composite();
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QImage::default();
    };
    let left = x - size as i32 / 2;
    let top = y - size as i32 / 2;
    for start in (0..size).step_by(BAND_ROWS) {
        let height = (size - start).min(BAND_ROWS);
        let pixels = picture_region(
            doc,
            rust,
            PsdRect {
                left,
                top: top + start as i32,
                right: left + size as i32,
                bottom: top + (start + height) as i32,
            },
        );
        for y in 0..height {
            let [Some(red), Some(green), Some(blue), Some(alpha)] =
                [0, 1, 2, 3].map(|channel| pixels.data.row(channel * height + y, size))
            else {
                return QImage::default();
            };
            let sample_y = start + y;
            let bins_row = (sample_y * edge / size) * edge;
            let bristle_row = (sample_y * bristle_edge / size) * bristle_edge;
            let dy = sample_y as f32 + 0.5 - radius;
            for x in 0..size {
                let dx = x as f32 + 0.5 - radius;
                let coverage = match &bristle_mask {
                    Some(mask) => mask[bristle_row + x * bristle_edge / size],
                    None => params.coverage(dx, dy),
                };
                if coverage > 0.0 {
                    bins[bins_row + x * edge / size].add(
                        [red[x], green[x], blue[x]],
                        alpha[x],
                        coverage,
                    );
                }
            }
        }
    }

    let mut total = LoadPixel::default();
    for bin in &bins {
        for (sum, component) in total.color.iter_mut().zip(bin.color) {
            *sum += component;
        }
        total.alpha += bin.alpha;
        total.coverage += bin.coverage;
    }
    if total.alpha == 0.0 {
        return QImage::default();
    }

    let [red, green, blue, alpha] = total.rgba();
    *reservoir = u32::from_be_bytes([alpha, red, green, blue]);
    if solid {
        QImage::default()
    } else {
        rgba_image(
            bins.into_iter().flat_map(LoadPixel::rgba).collect(),
            edge as i32,
            edge as i32,
        )
    }
}

pub(super) fn mixer_sampled_load(view: &PictureView) -> QImage {
    let load = view
        .rust()
        .session
        .live
        .stroke()
        .and_then(Stroke::mixer_sampled_load);
    load.map_or_else(QImage::default, |load| {
        let bytes = load.data.into_iter().flatten().collect();
        rgba_image(bytes, load.width, load.height)
    })
}
