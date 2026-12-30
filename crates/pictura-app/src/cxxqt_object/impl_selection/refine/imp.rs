use super::*;

use super::super::super::impl_layers::coverage_at;
use super::super::super::layer_codec::active_pixel_layer;
use super::super::super::picture::{picture, preview_picture, sample_tiles, tile_source};
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::{LayerMask, PsdRect};
use pictura_select::{
    edge_band_from, refine_from, ImageSource, OutputTarget, RefineDab, RefineEdgeSettings,
    Selection,
};

/// What a refine starts from: the active selection (Refine Edge) or the mask
/// of the layer at a path (Refine Mask).
pub(super) enum Source<'a> {
    Selection,
    Mask(&'a str),
}

impl Source<'_> {
    /// The coverage to refine, document-sized, for the commit; `None` when it
    /// is absent.
    fn coverage(&self, view: &PictureView) -> Option<Selection> {
        let rust = view.rust();
        match self {
            Source::Selection => rust.session.selection.clone(),
            Source::Mask(path) => {
                let doc = rust.session.doc.as_ref()?;
                let mask = pictura_render::resolve_path(doc, path)?.mask.as_ref()?;
                let (w, h) = (doc.width, doc.height);
                Some(sample_mask(mask, w, h, w, h))
            }
        }
    }

    /// The coverage nearest-sampled at `w × h` for a preview, read in place:
    /// a preview update never materializes a document-sized plane.
    fn preview_coverage(&self, view: &PictureView, w: u32, h: u32) -> Option<Selection> {
        let rust = view.rust();
        match self {
            Source::Selection => Some(shrink_selection(rust.session.selection.as_ref()?, w, h)),
            Source::Mask(path) => {
                let doc = rust.session.doc.as_ref()?;
                let mask = pictura_render::resolve_path(doc, path)?.mask.as_ref()?;
                Some(sample_mask(mask, doc.width, doc.height, w, h))
            }
        }
    }

    /// The layer a Layer Mask or new-layer output writes to.
    fn layer(&self, view: &PictureView) -> Option<String> {
        match self {
            Source::Selection => view.rust().layer_target.anchor().map(str::to_string),
            Source::Mask(path) => Some(path.to_string()),
        }
    }

    fn label(&self) -> &'static str {
        match self {
            Source::Selection => "Refine Edge",
            Source::Mask(_) => "Refine Mask",
        }
    }
}

/// The engine settings the dialog passes. View-mode and view toggles are a view
/// concern and do not reach the engine.
#[derive(Clone, Copy)]
pub(super) struct EngineParams {
    smart_radius: bool,
    radius: u32,
    smooth: u32,
    feather: u32,
    contrast: u32,
    shift_edge: i32,
}

impl EngineParams {
    fn settings(self) -> RefineEdgeSettings {
        RefineEdgeSettings {
            smart_radius: self.smart_radius,
            radius: self.radius,
            smooth: self.smooth,
            feather: self.feather,
            contrast: self.contrast,
            shift_edge: self.shift_edge,
            ..Default::default()
        }
    }
}

#[allow(clippy::too_many_arguments)]
pub(super) fn params(
    smart_radius: bool,
    radius: i32,
    smooth: i32,
    feather: i32,
    contrast: i32,
    shift_edge: i32,
) -> EngineParams {
    EngineParams {
        smart_radius,
        radius: radius.max(0) as u32,
        smooth: smooth.max(0) as u32,
        feather: feather.max(0) as u32,
        contrast: contrast.max(0) as u32,
        shift_edge: shift_edge.clamp(-100, 100),
    }
}

pub(super) fn preview_scale(doc_w: u32, doc_h: u32, image_w: u32, image_h: u32) -> f64 {
    if doc_w == 0 || doc_h == 0 {
        return 1.0;
    }
    (image_w as f64 / doc_w as f64).max(image_h as f64 / doc_h as f64)
}

/// Radius, Smooth, and Feather are pixel distances; scale them to the proxy so
/// the preview shows the edge width the commit will apply.
pub(super) fn scale_preview_params(p: EngineParams, factor: f64) -> EngineParams {
    let scale = |v: u32| {
        if v == 0 {
            0
        } else {
            ((v as f64 * factor).round() as u32).max(1)
        }
    };
    EngineParams {
        radius: scale(p.radius),
        smooth: scale(p.smooth),
        feather: scale(p.feather),
        ..p
    }
}

/// Parse the bridge's flat `(x, y, radius, erase)` quads. A malformed slice is
/// rejected rather than silently truncated.
pub(super) fn parse_dabs(values: &[f64]) -> Vec<RefineDab> {
    if !values.len().is_multiple_of(4) {
        return Vec::new();
    }
    values
        .as_chunks::<4>()
        .0
        .iter()
        .map(|d| RefineDab {
            x: d[0],
            y: d[1],
            radius: d[2],
            erase: d[3] != 0.0,
        })
        .collect()
}

/// Scale document-space dabs into the preview proxy's pixel space. The proxy
/// can round its two axes differently, so x and y scale independently; the
/// radius takes the larger ratio.
pub(super) fn scale_dabs(dabs: &[RefineDab], x_factor: f64, y_factor: f64) -> Vec<RefineDab> {
    let radius_factor = x_factor.max(y_factor);
    dabs.iter()
        .map(|d| RefineDab {
            x: d.x * x_factor,
            y: d.y * y_factor,
            radius: d.radius * radius_factor,
            erase: d.erase,
        })
        .collect()
}

pub(super) fn refine_edge_available(view: &PictureView) -> bool {
    let rust = view.rust();
    rust.session.doc.is_some()
        && rust
            .session
            .selection
            .as_ref()
            .is_some_and(|s| pictura_render::plane_has_coverage(&s.data, s.width, s.height))
}

/// Nearest-neighbour shrink of a planar buffer so its longer side is at most
/// `max_side`; the preview needs the look, not every pixel.
pub(super) fn shrink(
    buffer: &pictura_core::PixelBuffer,
    max_side: u32,
) -> pictura_core::PixelBuffer {
    let longer = buffer.width.max(buffer.height);
    if max_side == 0 || longer <= max_side {
        return buffer.clone();
    }
    let scale = max_side as f64 / longer as f64;
    let w = ((buffer.width as f64 * scale).round() as u32).max(1);
    let h = ((buffer.height as f64 * scale).round() as u32).max(1);
    let (sw, sh) = (buffer.width as usize, buffer.height as usize);
    let plane = sw * sh;
    let mut data = vec![0u8; w as usize * h as usize * buffer.channels as usize];
    for c in 0..buffer.channels as usize {
        for y in 0..h as usize {
            let sy = (y * sh / h as usize).min(sh - 1);
            for x in 0..w as usize {
                let sx = (x * sw / w as usize).min(sw - 1);
                data[c * w as usize * h as usize + y * w as usize + x] =
                    buffer.data[c * plane + sy * sw + sx];
            }
        }
    }
    pictura_core::PixelBuffer {
        width: w,
        height: h,
        channels: buffer.channels,
        data: data.into(),
    }
}

/// Shrink a selection mask to a proxy the same way [`shrink`] shrinks a buffer.
/// The stored coverage of `mask` over a `doc_w × doc_h` document,
/// nearest-sampled at `w × h` the way [`shrink_selection`] samples a selection.
/// A disabled mask reads its coverage too: Refine Mask edits what is stored,
/// unlike a mask loaded as a selection.
pub(super) fn sample_mask(mask: &LayerMask, doc_w: u32, doc_h: u32, w: u32, h: u32) -> Selection {
    let (sw, sh) = (doc_w as usize, doc_h as usize);
    let columns: Vec<i32> = (0..w as usize)
        .map(|x| (x * sw / w as usize).min(sw - 1) as i32)
        .collect();
    let mut data = Vec::with_capacity(w as usize * h as usize);
    for y in 0..h as usize {
        let sy = (y * sh / h as usize).min(sh - 1) as i32;
        data.extend(columns.iter().map(|&sx| coverage_at(mask, sx, sy)));
    }
    Selection {
        width: w,
        height: h,
        data: data.into(),
    }
}

pub(super) fn shrink_selection(sel: &Selection, w: u32, h: u32) -> Selection {
    let (sw, sh) = (sel.width as usize, sel.height as usize);
    let mut data = vec![0u8; w as usize * h as usize];
    for y in 0..h as usize {
        let sy = (y * sh / h as usize).min(sh - 1);
        let row = sel.data.row(sy, sw).unwrap_or_default();
        for x in 0..w as usize {
            let sx = (x * sw / w as usize).min(sw - 1);
            data[y * w as usize + x] = row[sx];
        }
    }
    Selection {
        width: w,
        height: h,
        data: data.into(),
    }
}

#[allow(clippy::too_many_arguments)]
pub(super) fn refine_edge_preview(
    view: &PictureView,
    smart_radius: bool,
    radius: i32,
    smooth: i32,
    feather: i32,
    contrast: i32,
    shift_edge: i32,
    dabs: &[f64],
    max_side: i32,
    width: &mut i32,
    height: &mut i32,
) -> Vec<u8> {
    *width = 0;
    *height = 0;
    if !refine_edge_available(view) {
        return Vec::new();
    }
    let p = params(smart_radius, radius, smooth, feather, contrast, shift_edge);
    preview(
        view,
        &Source::Selection,
        p,
        &parse_dabs(dabs),
        max_side,
        width,
        height,
    )
}

pub(super) fn refine_mask_available(view: &PictureView, path: &QString) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| pictura_render::has_layer_mask(doc, &path.to_string()))
}

#[allow(clippy::too_many_arguments)]
pub(super) fn refine_mask_preview(
    view: &PictureView,
    path: &QString,
    smart_radius: bool,
    radius: i32,
    smooth: i32,
    feather: i32,
    contrast: i32,
    shift_edge: i32,
    dabs: &[f64],
    max_side: i32,
    width: &mut i32,
    height: &mut i32,
) -> Vec<u8> {
    *width = 0;
    *height = 0;
    let path = path.to_string();
    let p = params(smart_radius, radius, smooth, feather, contrast, shift_edge);
    preview(
        view,
        &Source::Mask(&path),
        p,
        &parse_dabs(dabs),
        max_side,
        width,
        height,
    )
}

/// The refined coverage of `source`, scaled to fit `max_side`, with its size
/// in `width` / `height`; empty when the source is absent or the refine fails.
pub(super) fn preview(
    view: &PictureView,
    source: &Source,
    p: EngineParams,
    dabs: &[RefineDab],
    max_side: i32,
    width: &mut i32,
    height: &mut i32,
) -> Vec<u8> {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    // A preview reads the level it shows (#1274).
    let side = max_side.max(0) as u32;
    let image = shrink(&preview_picture(doc, rust, side), side);
    let Some(mask) = source.preview_coverage(view, image.width, image.height) else {
        return Vec::new();
    };
    let fx = image.width as f64 / doc.width as f64;
    let fy = image.height as f64 / doc.height as f64;
    let factor = preview_scale(doc.width, doc.height, image.width, image.height);
    let p = scale_preview_params(p, factor);
    let dabs = scale_dabs(dabs, fx, fy);
    match refine_from(&mask, ImageSource::Buffer(&image), &p.settings(), &dabs) {
        Ok(refined) => {
            *width = refined.width as i32;
            *height = refined.height as i32;
            refined.coverage_bytes()
        }
        Err(_) => Vec::new(),
    }
}

/// The Show Edge band of `source`, at proxy size.
pub(super) fn band_preview(
    view: &PictureView,
    source: &Source,
    p: EngineParams,
    dabs: &[RefineDab],
    max_side: i32,
    width: &mut i32,
    height: &mut i32,
) -> Vec<u8> {
    *width = 0;
    *height = 0;
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    let side = max_side.max(0) as u32;
    let image = shrink(&preview_picture(doc, rust, side), side);
    let Some(mask) = source.preview_coverage(view, image.width, image.height) else {
        return Vec::new();
    };
    let fx = image.width as f64 / doc.width as f64;
    let fy = image.height as f64 / doc.height as f64;
    let factor = preview_scale(doc.width, doc.height, image.width, image.height);
    let p = scale_preview_params(p, factor);
    let dabs = scale_dabs(dabs, fx, fy);
    match edge_band_from(&mask, ImageSource::Buffer(&image), &p.settings(), &dabs) {
        Ok(band) => {
            *width = band.width as i32;
            *height = band.height as i32;
            band.coverage_bytes()
        }
        Err(_) => Vec::new(),
    }
}

#[allow(clippy::too_many_arguments)]
pub(super) fn refine_edge_band_preview(
    view: &PictureView,
    smart_radius: bool,
    radius: i32,
    dabs: &[f64],
    max_side: i32,
    width: &mut i32,
    height: &mut i32,
) -> Vec<u8> {
    let p = params(smart_radius, radius, 0, 0, 0, 0);
    band_preview(
        view,
        &Source::Selection,
        p,
        &parse_dabs(dabs),
        max_side,
        width,
        height,
    )
}

#[allow(clippy::too_many_arguments)]
pub(super) fn refine_mask_band_preview(
    view: &PictureView,
    path: &QString,
    smart_radius: bool,
    radius: i32,
    dabs: &[f64],
    max_side: i32,
    width: &mut i32,
    height: &mut i32,
) -> Vec<u8> {
    let path = path.to_string();
    let p = params(smart_radius, radius, 0, 0, 0, 0);
    band_preview(
        view,
        &Source::Mask(&path),
        p,
        &parse_dabs(dabs),
        max_side,
        width,
        height,
    )
}

/// Write `data` into the layer at `path` as a document-sized raster mask. An
/// existing mask keeps its flags, density and feather; only its pixels change.
pub(super) fn set_layer_mask(
    doc: &mut pictura_core::Document,
    path: &str,
    data: pictura_core::Plane<u8>,
) {
    let (w, h) = (doc.width as i32, doc.height as i32);
    if let Some(layer) = pictura_render::resolve_path_mut(doc, path) {
        let mask = layer.mask.get_or_insert_with(LayerMask::default);
        mask.rect = PsdRect {
            top: 0,
            left: 0,
            bottom: h,
            right: w,
        };
        mask.default_color = 0;
        mask.data = Some(data);
    }
}

/// Overwrite the RGB of the document-sized layer at `path` with `decon` where
/// the refined coverage is partly selected. Alpha is left as the copy set it.
pub(super) fn write_decontaminated(
    doc: &mut pictura_core::Document,
    path: &str,
    coverage: &Selection,
    decon: &pictura_core::PixelBuffer,
) {
    let (w, h) = (doc.width as usize, doc.height as usize);
    let n = w * h;
    let Some(layer) = pictura_render::resolve_path_mut(doc, path) else {
        return;
    };
    let rect = layer.rect;
    for c in 0..3usize {
        let Some(channel) = layer.channels_mut().iter_mut().find(|ch| ch.id == c as i16) else {
            continue;
        };
        for y in 0..h {
            let Some(row) = coverage.data.row(y, w) else {
                continue;
            };
            for x in 0..w {
                let i = y * w + x;
                if row[x] == 0 {
                    continue;
                }
                let sx = x as i32 - rect.left;
                let sy = y as i32 - rect.top;
                if sx < 0 || sy < 0 || sx >= rect.width() || sy >= rect.height() {
                    continue;
                }
                let si = sy as usize * rect.width() as usize + sx as usize;
                if si < channel.data.len() {
                    let decon_i = c * n + i;
                    if decon_i < decon.data.len() {
                        channel.data[si] = decon.data[decon_i];
                    }
                }
            }
        }
    }
}

#[allow(clippy::too_many_arguments)]
pub(super) fn refine_edge_apply(
    view: Pin<&mut PictureView>,
    smart_radius: bool,
    radius: i32,
    smooth: i32,
    feather: i32,
    contrast: i32,
    shift_edge: i32,
    dabs: &[f64],
    decontaminate: bool,
    amount: i32,
    output: i32,
) -> bool {
    if !refine_edge_available(&view) {
        return false;
    }
    let p = params(smart_radius, radius, smooth, feather, contrast, shift_edge);
    apply(
        view,
        &Source::Selection,
        p,
        &parse_dabs(dabs),
        decontaminate,
        amount,
        output,
    )
}

#[allow(clippy::too_many_arguments)]
pub(super) fn refine_mask_apply(
    view: Pin<&mut PictureView>,
    path: &QString,
    smart_radius: bool,
    radius: i32,
    smooth: i32,
    feather: i32,
    contrast: i32,
    shift_edge: i32,
    dabs: &[f64],
    decontaminate: bool,
    amount: i32,
    output: i32,
) -> bool {
    let path = path.to_string();
    let p = params(smart_radius, radius, smooth, feather, contrast, shift_edge);
    apply(
        view,
        &Source::Mask(&path),
        p,
        &parse_dabs(dabs),
        decontaminate,
        amount,
        output,
    )
}

/// Refine `source` once and write the result to the `output` target; one undo
/// state under the source's label. False when the source is absent or the
/// target is refused.
pub(super) fn apply(
    mut view: Pin<&mut PictureView>,
    source: &Source,
    p: EngineParams,
    dabs: &[RefineDab],
    decontaminate: bool,
    amount: i32,
    output: i32,
) -> bool {
    let Some(target) = OutputTarget::from_index(output) else {
        return false;
    };
    let settings = p.settings();
    // Decontamination writes colour, so it only combines with a colour target.
    if decontaminate && !target.is_color_output() {
        return false;
    }
    let Some(coverage) = source.coverage(&view) else {
        return false;
    };

    // Compute the refined mask (and, for a colour target, the decontaminated
    // pixels) against the composite before mutating anything.
    let prepared = {
        let rust = view.rust();
        let Some(doc) = rust.session.doc.as_ref() else {
            return false;
        };
        // The edge band reads tiles; decontaminating rewrites the picture in
        // place, so it is the one whole buffer (#1274).
        let fetch = sample_tiles(doc, rust);
        let refined = match refine_from(&coverage, tile_source(doc, &fetch), &settings, dabs) {
            Ok(refined) => refined,
            Err(_) => return false,
        };
        let decon = if decontaminate {
            let image = picture(doc, rust).into_owned();
            match pictura_select::decontaminate_into(image, &refined, amount.clamp(0, 100) as u32) {
                Ok(buffer) => Some(buffer),
                Err(_) => return false,
            }
        } else {
            None
        };
        (refined, decon)
    };
    let (refined, decon) = prepared;

    let layer = source.layer(&view);
    let source_is_pixel = view
        .rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| active_pixel_layer(doc, layer.as_deref()).is_some());
    let mut new_layer_path: Option<String> = None;
    let mut damage = Edit::Meta;

    let applied = {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        match target {
            OutputTarget::Selection => true,
            OutputTarget::LayerMask => {
                let Some(path) = layer.clone() else {
                    return false;
                };
                // Refine Mask replaces the mask the layer already carries,
                // whatever the layer renders from; Refine Edge adds one only to
                // a pixel layer.
                let eligible = match source {
                    Source::Mask(_) => pictura_render::resolve_path(doc, &path).is_some(),
                    Source::Selection => active_pixel_layer(doc, Some(&path)).is_some(),
                };
                if !eligible {
                    return false;
                }
                damage = Edit::mask_change(doc, &path);
                set_layer_mask(doc, &path, refined.data.clone());
                true
            }
            OutputTarget::NewLayer | OutputTarget::NewLayerWithMask => {
                if !source_is_pixel {
                    return false;
                }
                let Some(path) = layer.clone() else {
                    return false;
                };
                let mask = refined.coverage();
                let new_path = pictura_render::layer_via_copy(doc, &path, &mask);
                if new_path.is_empty() {
                    return false;
                }
                if let Some(decon) = decon.as_ref() {
                    write_decontaminated(doc, &new_path, &refined, decon);
                }
                if target == OutputTarget::NewLayerWithMask {
                    set_layer_mask(doc, &new_path, refined.data.clone());
                }
                damage = Edit::layer(&new_path, true);
                new_layer_path = Some(new_path);
                true
            }
        }
    };
    if !applied {
        return false;
    }

    {
        let mut rust = view.as_mut().rust_mut();
        if target == OutputTarget::Selection {
            rust.session.set_selection_in_place(Some(refined));
        }
        if let Some(path) = new_layer_path {
            rust.select_only_layer(&path);
        }
    }
    view.as_mut().edit(source.label(), |_| damage);
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn shrink_selection_keeps_size_and_samples_nearest() {
        let mut sel = Selection::none(8, 4);
        for x in 0..8u32 {
            sel.data[x as usize] = (x * 10) as u8;
        }
        let small = shrink_selection(&sel, 4, 2);
        assert_eq!((small.width, small.height), (4, 2));
        assert_eq!(&small.data[..4], &[0, 20, 40, 60]);
    }

    #[test]
    fn the_mask_preview_samples_like_the_materialized_mask() {
        // A 12×6 mask in a 16×10 document, with a gradient and the default
        // colour around it.
        let mask = LayerMask {
            rect: PsdRect {
                top: 2,
                left: 3,
                bottom: 8,
                right: 15,
            },
            default_color: 200,
            data: Some((0..72u8).map(|i| i * 3).collect::<Vec<_>>().into()),
            ..Default::default()
        };
        let full = sample_mask(&mask, 16, 10, 16, 10);
        assert_eq!(full.data[0], 200, "the default colour outside the rect");
        assert_eq!(full.data[2 * 16 + 3], 0, "the rect's first pixel");
        assert_eq!(full.data[7 * 16 + 14], 213, "the rect's last pixel");
        for (w, h) in [(5, 3), (7, 9)] {
            assert_eq!(
                sample_mask(&mask, 16, 10, w, h).data,
                shrink_selection(&full, w, h).data,
                "{w}×{h}"
            );
        }
        let disabled = LayerMask {
            disabled: true,
            ..mask
        };
        assert_eq!(
            sample_mask(&disabled, 16, 10, 16, 10).data,
            full.data,
            "a disabled mask refines its stored coverage"
        );
    }

    #[test]
    fn output_index_mapping() {
        assert!(matches!(
            OutputTarget::from_index(0),
            Some(OutputTarget::Selection)
        ));
        assert!(matches!(
            OutputTarget::from_index(3),
            Some(OutputTarget::NewLayerWithMask)
        ));
        assert!(OutputTarget::from_index(9).is_none());
    }

    #[test]
    fn engine_params_clamp() {
        let p = params(true, -5, 200, 3, 101, -300);
        assert_eq!(p.radius, 0);
        assert_eq!(p.smooth, 200);
        assert_eq!(p.shift_edge, -100);
        assert!(p.smart_radius);
    }

    #[test]
    fn brush_dabs_scale_with_the_preview() {
        let dabs = [RefineDab {
            x: 100.0,
            y: 50.0,
            radius: 10.0,
            erase: true,
        }];
        let scaled = scale_dabs(&dabs, 0.5, 0.5);
        assert_eq!(scaled[0].x, 50.0);
        assert_eq!(scaled[0].y, 25.0);
        assert_eq!(scaled[0].radius, 5.0);
        assert!(scaled[0].erase);
        let thin = scale_dabs(&dabs, 0.05, 1.0);
        assert_eq!(thin[0].x, 5.0);
        assert_eq!(thin[0].y, 50.0);
        assert_eq!(thin[0].radius, 10.0, "the wider axis sets the radius");
        assert!(parse_dabs(&[1.0, 2.0, 3.0, 1.0]).len() == 1);
        assert!(parse_dabs(&[1.0, 2.0, 3.0]).is_empty());
        assert!(parse_dabs(&[1.0, 2.0, 3.0, 4.0, 5.0]).is_empty());
    }

    #[test]
    fn preview_params_scale_with_the_proxy() {
        let p = EngineParams {
            smart_radius: false,
            radius: 10,
            smooth: 8,
            feather: 6,
            contrast: 40,
            shift_edge: -20,
        };
        let half = scale_preview_params(p, 0.5);
        assert_eq!(half.radius, 5);
        assert_eq!(half.smooth, 4);
        assert_eq!(half.feather, 3);
        assert_eq!(half.contrast, 40);
        assert_eq!(half.shift_edge, -20);

        let tiny = scale_preview_params(p, 0.055);
        assert_eq!(tiny.radius, 1);
        assert_eq!(tiny.smooth, 1);
        assert_eq!(tiny.feather, 1);

        assert!((preview_scale(4000, 3000, 220, 165) - 0.055).abs() < 1e-12);
        assert_eq!(preview_scale(0, 0, 10, 10), 1.0);
    }
}
