//! Map a visible output rectangle back through tool geometry before selecting
//! samples. All coordinates here are pixels of a single preview level.
use super::{
    cancelled, raw_preview_cancel, Pending, PreparedLevel, RawPreviewDetail, Request, Source,
    CROP_EDGE,
};
use cxx_qt_lib::QString;
use pictura_core::{PicturaRawSettings, PsdRect};
use pictura_render::raw_develop::{raw_tile_halo, with_raw_tile};

pub(super) struct Layout {
    edge: usize,
    input: [usize; 2],
    pub(super) size: [usize; 2],
    halo: Option<i32>,
}

impl Layout {
    fn clip(&self, rect: PsdRect) -> Option<PsdRect> {
        if rect.is_empty() || rect.width() > CROP_EDGE || rect.height() > CROP_EDGE {
            return None;
        }
        rect.clip_to(self.size[0] as u32, self.size[1] as u32)
    }

    pub(super) fn work(&self, rect: PsdRect, flags: i32) -> Option<PsdRect> {
        let rect = self.clip(rect)?;
        let halo = self.halo?;
        // Visualize Spots reads one additional pixel to the right and below.
        let extra = i32::from(flags & 8 != 0);
        PsdRect {
            left: rect.left - halo,
            top: rect.top - halo,
            right: rect.right.saturating_add(halo + extra),
            bottom: rect.bottom.saturating_add(halo + extra),
        }
        .clip_to(self.size[0] as u32, self.size[1] as u32)
    }

    fn source_rect(&self, rect: PsdRect, s: &PicturaRawSettings) -> PsdRect {
        let [w, h] = self.input;
        let tools = &s.tools;
        let turns = tools.rotation.unwrap_or(0).rem_euclid(4);
        let (rw, rh) = if turns % 2 == 0 { (w, h) } else { (h, w) };
        let (dx, dy) = tools.crop.as_ref().map_or((0, 0), |crop| {
            let offset =
                |f: f64, n: usize| ((f.clamp(0., 1.) * n as f64).round() as usize).min(n - 1);
            (offset(crop.x, rw), offset(crop.y, rh))
        });
        let unmap = |x: i32, y: i32| {
            let x = x as usize + dx;
            let y = y as usize + dy;
            let x = if tools.flip_x { rw - 1 - x } else { x };
            let y = if tools.flip_y { rh - 1 - y } else { y };
            match turns {
                1 => (y, h - 1 - x),
                2 => (w - 1 - x, h - 1 - y),
                3 => (w - 1 - y, x),
                _ => (x, y),
            }
        };
        let (x0, y0) = unmap(rect.left, rect.top);
        let (x1, y1) = unmap(rect.right - 1, rect.bottom - 1);
        PsdRect {
            left: x0.min(x1) as i32,
            top: y0.min(y1) as i32,
            right: x0.max(x1) as i32 + 1,
            bottom: y0.max(y1) as i32 + 1,
        }
    }
}

impl Source {
    pub(super) fn tile_layout(&self, settings: &PicturaRawSettings, level: u32) -> Option<Layout> {
        let divisor = 1usize << level.min(31);
        let (edge, input, eligible) = match self {
            Self::Camera { source, .. } => {
                let edge = source
                    .camera
                    .width
                    .max(source.camera.height)
                    .div_ceil(divisor);
                (edge, source.preview_size(edge), true)
            }
            Self::Layer(doc, path) => {
                let layer = pictura_render::resolve_path(doc, path)?;
                if layer.rect.is_empty() || layer.is_group() || layer.has_adjustment_content() {
                    return None;
                }
                let edge = (layer.rect.width().max(layer.rect.height()) as usize).div_ceil(divisor);
                let (w, h) = pictura_render::raw_layer_preview_size(
                    layer.rect.width() as u32,
                    layer.rect.height() as u32,
                    edge as u32,
                );
                (
                    edge,
                    [w as usize, h as usize],
                    !layer.smart_object().is_some_and(|o| {
                        o.payload_plane().is_some_and(|plane| plane.is_tiled())
                            || pictura_codec::is_raw_smart_object(o)
                    }),
                )
            }
        };
        if input.contains(&0) {
            return None;
        }
        let (w, h) = pictura_render::raw_geometry_size(input[0], input[1], &settings.tools);
        let straight = settings
            .tools
            .crop
            .as_ref()
            .is_none_or(|crop| crop.angle_deg.abs() <= 1e-6);
        let halo = if eligible && straight {
            raw_tile_halo(settings).and_then(|n| i32::try_from(n).ok())
        } else {
            None
        };
        Some(Layout {
            edge,
            input,
            size: [w, h],
            halo,
        })
    }

    pub(super) fn render_tile(
        &self,
        settings: &PicturaRawSettings,
        level: u32,
        rect: PsdRect,
        flags: i32,
    ) -> Option<PreparedLevel> {
        let layout = self.tile_layout(settings, level)?;
        let rect = layout.clip(rect)?;
        let work = layout.work(rect, flags)?;
        let input = layout.source_rect(work, settings);
        let mut settings = settings.clone();
        // Crop offsets have been applied to the source selection. Rotations
        // and reflections still run on the selected block in their usual order.
        settings.tools.crop = None;
        let origin = [work.left as usize, work.top as usize];
        if cancelled() {
            return None;
        }
        let frame = with_raw_tile(origin, layout.size, || match self {
            Self::Camera {
                source, rendered, ..
            } => {
                let (camera, look) = source.preview_region(layout.edge, input)?;
                let image = super::super::rendered::develop(
                    *rendered,
                    camera,
                    &look,
                    source.as_shot,
                    &settings,
                    None,
                )
                .ok()?;
                PreparedLevel::camera(image)
            }
            Self::Layer(doc, path) => {
                let size = (layout.input[0] as u32, layout.input[1] as u32);
                let layer =
                    pictura_render::preview_raw_layer_region(doc, path, &settings, size, input)?;
                if cancelled() {
                    return None;
                }
                let display = pictura_codec::buffer_to_srgb(doc, &layer);
                let mut rgba = vec![0; display.pixel_count() * 4];
                pictura_render::planar::write_job_rgba_bytes(&display, &mut rgba)?;
                Some(PreparedLevel::new(
                    display.width as usize,
                    display.height as usize,
                    rgba,
                ))
            }
        })?;
        if (frame.width, frame.height) != (work.width() as usize, work.height() as usize) {
            return None;
        }
        let mut frame = frame.finish_at(false, flags, origin)?;
        if rect != work {
            let client = PsdRect {
                left: rect.left - work.left,
                top: rect.top - work.top,
                right: rect.right - work.left,
                bottom: rect.bottom - work.top,
            };
            let (rgba, width, height) = frame.crop(client, false)?;
            let mut trimmed = PreparedLevel::new(width as usize, height as usize, rgba);
            if frame.display.is_some() {
                trimmed.display = Some(frame.crop(client, true)?.0);
            }
            #[cfg(test)]
            {
                trimmed.developed_pixels = frame.developed_pixels;
            }
            frame = trimmed;
        }
        frame.tile = true;
        Some(frame)
    }
}

/// Width and height of this exact mip level, followed by tile eligibility.
pub fn raw_preview_tile_size(
    detail: &RawPreviewDetail,
    settings: &QString,
    level: u32,
) -> Vec<i32> {
    let settings = pictura_codec::pictura_raw_from_text(&settings.to_string());
    let Some(layout) = detail
        .source
        .as_ref()
        .and_then(|s| s.tile_layout(&settings, level))
    else {
        return Vec::new();
    };
    vec![
        layout.size[0] as i32,
        layout.size[1] as i32,
        i32::from(layout.halo.is_some()),
    ]
}

#[allow(clippy::too_many_arguments)]
pub fn raw_preview_tile_submit(
    detail: &mut RawPreviewDetail,
    settings: &QString,
    generation: u64,
    level: u32,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    flags: i32,
) {
    raw_preview_cancel(detail);
    let request = Request { generation, level };
    detail.expected = Some(request);
    detail.queued = Some(Pending {
        request,
        text: settings.to_string(),
        max_dim: 0,
        flags,
        tile: Some(PsdRect {
            left: x,
            top: y,
            right: x.saturating_add(width),
            bottom: y.saturating_add(height),
        }),
    });
    detail.dispatch();
}
