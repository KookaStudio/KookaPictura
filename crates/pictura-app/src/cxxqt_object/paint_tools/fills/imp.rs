use super::*;

/// The seam's typed reason, as the bridge enum the shell reads.
///
/// The seam's own reason wins, so a `ScratchFull` or `ScratchUnreadable` is
/// never downgraded. With no seam reason, a refusal the governor recorded past
/// the gate (`try_plane`'s failpoint, a save's own reservation) is still a
/// memory refusal — the same rule `edit_refused_for_memory` applies.
pub(super) fn last_refusal() -> ffi::Refusal {
    match budget::last_refusal() {
        Some(budget::Refusal::Memory) => ffi::Refusal::Memory,
        Some(budget::Refusal::ScratchUnreadable) => ffi::Refusal::ScratchUnreadable,
        Some(budget::Refusal::ScratchFull) => ffi::Refusal::ScratchFull,
        None if pictura_core::memory::last_refusal().is_some() => ffi::Refusal::Memory,
        None => ffi::Refusal::None,
    }
}

use super::super::super::hit_testing::active_mask_target;
use super::super::super::image_view::crop_selection;
use super::super::super::layer_codec::{
    active_layer_visible, active_pixel_layer, paint_mode_from, rgba_from_argb,
};
use super::super::super::PictureViewRust;
use crate::cxxqt_object::edit::Edit;
use crate::cxxqt_object::helpers::memory_gate as budget;
use crate::cxxqt_object::impl_core::{JobBar, Outcome};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::Coverage;
use pictura_core::{Document, Layer, PsdRect};
use pictura_paint::bucket::{self, BucketPaint, BucketSource};
use pictura_paint::gradient::{self, GradientOptions, GradientStyle, PRESET_NAMES};
use pictura_paint::pattern;
use pictura_paint::Alpha;
use std::borrow::Cow;

pub(super) fn gradient_preset_count() -> i32 {
    PRESET_NAMES.len() as i32
}

pub(super) fn gradient_preset_name(index: i32) -> QString {
    usize::try_from(index)
        .ok()
        .and_then(|i| PRESET_NAMES.get(i))
        .map_or_else(QString::default, |name| QString::from(*name))
}

pub(super) fn gradient_preset_strip(
    index: i32,
    foreground: u32,
    background: u32,
    width: i32,
    height: i32,
) -> Vec<u8> {
    let (fg, bg) = (rgba_from_argb(foreground), rgba_from_argb(background));
    usize::try_from(index)
        .ok()
        .and_then(|i| gradient::preset(i, fg, bg))
        .map_or_else(Vec::new, |ramp| {
            ramp.preview(width.clamp(1, 4096), height.clamp(1, 4096))
                .data
                .concat()
        })
}

/// The Gradient tool's full solid ramp:
/// `"at:RRGGBB[AA][:mid] …|at:opacity[:mid] …"`. The colour list is required;
/// the opacity list after `|` is optional. Locations are 0..=4096 and a
/// midpoint is a percent (50 is linear).
fn parse_gradient_spec(text: &str) -> Option<gradient::Gradient> {
    let (colors, opacity) = text.split_once('|').unwrap_or((text, ""));
    let stops = colors
        .split_whitespace()
        .map(|item| {
            let mut parts = item.split(':');
            let location = parts.next()?.parse::<u16>().ok().filter(|l| *l <= 4096)?;
            let hex = parts.next()?;
            let midpoint = parts.next().map_or(Some(0.5), |m| {
                m.parse::<f32>()
                    .ok()
                    .filter(|m| (0.0..=100.0).contains(m))
                    .map(|m| m / 100.0)
            })?;
            let value = u32::from_str_radix(hex, 16).ok()?;
            let [r, g, b, a] = match hex.len() {
                6 => (value << 8 | 0xff).to_be_bytes(),
                8 => value.to_be_bytes(),
                _ => return None,
            };
            Some(
                gradient::GradientStop::new(
                    f32::from(location) / 4096.0,
                    pictura_paint::Rgba { r, g, b, a },
                )
                .with_midpoint(midpoint),
            )
        })
        .collect::<Option<Vec<_>>>()?;
    if stops.is_empty() {
        return None;
    }
    let opacity = if opacity.trim().is_empty() {
        Vec::new()
    } else {
        opacity
            .split_whitespace()
            .map(|item| {
                let mut parts = item.split(':');
                let location = parts.next()?.parse::<u16>().ok().filter(|l| *l <= 4096)?;
                let value = parts.next()?.parse::<f32>().ok()?;
                let midpoint = parts.next().map_or(Some(0.5), |m| {
                    m.parse::<f32>()
                        .ok()
                        .filter(|m| (0.0..=100.0).contains(m))
                        .map(|m| m / 100.0)
                })?;
                Some(
                    gradient::GradientOpacityStop::new(
                        f32::from(location) / 4096.0,
                        (value / 100.0).clamp(0.0, 1.0),
                    )
                    .with_midpoint(midpoint),
                )
            })
            .collect::<Option<Vec<_>>>()?
    };
    Some(gradient::Gradient::new(stops).with_opacity(opacity))
}

pub(super) fn draw_gradient(
    view: Pin<&mut PictureView>,
    preset: i32,
    stops: &QString,
    foreground: u32,
    background: u32,
    style: i32,
    mode: &QString,
    opacity: i32,
    reverse: bool,
    dither: bool,
    transparency: bool,
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
) -> bool {
    if view.rust().session.doc.as_ref().is_some_and(|doc| {
        matches!(
            doc.document_color_mode(),
            pictura_core::ColorMode::Bitmap | pictura_core::ColorMode::Indexed
        ) || (super::super::super::helpers::effective_document_depth(doc)
            == pictura_core::BitDepth::ThirtyTwo
            && matches!(mode.to_string().as_str(), "behind" | "clear"))
    }) {
        return false;
    }
    let text = stops.to_string();
    // A stored ramp is the user's edited gradient; otherwise the preset is
    // built per drag so "Foreground to Background" means the colours as they
    // are now.
    let ramp = if text.trim().is_empty() {
        usize::try_from(preset).ok().and_then(|i| {
            gradient::preset(i, rgba_from_argb(foreground), rgba_from_argb(background))
        })
    } else {
        parse_gradient_spec(&text)
    };
    let Some(ramp) = ramp else {
        return false;
    };
    let options = GradientOptions {
        style: GradientStyle::from_i32(style).unwrap_or_default(),
        mode: paint_mode_from(&mode.to_string()),
        opacity: opacity.clamp(0, 100) as f32 / 100.0,
        reverse,
        dither,
        transparency,
    };
    let (start, end) = ((x0 as f32, y0 as f32), (x1 as f32, y1 as f32));
    apply_job(
        view,
        "Gradient",
        |doc, path, t| spill_gate(doc, path, t.bounds, 0),
        move |doc, path, t, selection| {
            // The drag is in document space; a mask's document sits at its own
            // rectangle, so its points move by the target's origin.
            let (ox, oy) = (t.origin.0 as f32, t.origin.1 as f32);
            let start = (start.0 - ox, start.1 - oy);
            let end = (end.0 - ox, end.1 - oy);
            let within = selection.map(|_| t.bounds);
            gradient::draw(doc, path, &ramp, &options, start, end, selection, within)
        },
    )
}

/// The fills' memory gate (#1300): `resident` bytes of the fill's own buffers
/// and the refresh it composites densely must fit the room; the tiles it
/// forks may spill to scratch.
fn spill_gate(doc: &Document, path: &str, bounds: PsdRect, resident: u64) -> bool {
    let cost = budget::fill_cost(doc, path, bounds, resident);
    budget::admit_commit(&cost).admitted()
}

pub(super) fn bucket_fill_at(
    view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    foreground: u32,
    pattern: i32,
    mode: &QString,
    opacity: i32,
    tolerance: i32,
    antialias: bool,
    contiguous: bool,
    all_layers: bool,
) -> bool {
    let tile = match usize::try_from(pattern) {
        Ok(index) => match pattern::tile(index) {
            Some(tile) => Some(tile),
            None => return false,
        },
        Err(_) => None,
    };
    bucket_fill_with_tile(
        view, x, y, foreground, tile, mode, opacity, tolerance, antialias, contiguous, all_layers,
    )
}

#[allow(clippy::too_many_arguments)]
pub(super) fn bucket_fill_preset(
    view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    preset: &[u8],
    mode: &QString,
    opacity: i32,
    tolerance: i32,
    antialias: bool,
    contiguous: bool,
    all_layers: bool,
) -> bool {
    use pictura_codec::preset_library::{decode, Format, Kind, Payload};
    let Ok(set) = decode(Kind::Patterns, Format::Native, preset) else {
        return false;
    };
    let [entry] = set.library.entries.as_slice() else {
        return false;
    };
    let tile = match &entry.payload {
        Payload::Pattern(p) => Some(p.clone()),
        Payload::BuiltIn(index) => pictura_render::builtin_pattern(*index as usize),
        _ => None,
    };
    let Some(tile) = tile else {
        return false;
    };
    let Some(count) = (tile.width as usize).checked_mul(tile.height as usize) else {
        return false;
    };
    if count == 0
        || count > (1 << 24)
        || tile.rgba.len() != count * 4
        || tile.width > i32::MAX as u32
        || tile.height > i32::MAX as u32
    {
        return false;
    }
    let tile = pictura_paint::healing::RgbaImage {
        width: tile.width as i32,
        height: tile.height as i32,
        data: tile.rgba.as_chunks::<4>().0.to_vec(),
    };
    bucket_fill_with_tile(
        view,
        x,
        y,
        0,
        Some(tile),
        mode,
        opacity,
        tolerance,
        antialias,
        contiguous,
        all_layers,
    )
}

#[allow(clippy::too_many_arguments)]
fn bucket_fill_with_tile(
    view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    foreground: u32,
    tile: Option<pictura_paint::healing::RgbaImage>,
    mode: &QString,
    opacity: i32,
    tolerance: i32,
    antialias: bool,
    contiguous: bool,
    all_layers: bool,
) -> bool {
    if view.rust().session.doc.as_ref().is_some_and(|doc| {
        doc.document_color_mode() == pictura_core::ColorMode::Bitmap
            || super::super::super::helpers::effective_document_depth(doc)
                == pictura_core::BitDepth::ThirtyTwo
    }) {
        return false;
    }
    let foreground = rgba_from_argb(foreground);
    let mode = paint_mode_from(&mode.to_string());
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    let tolerance = tolerance.clamp(0, 255) as u8;
    // Read on the GUI thread: the engine may run on a worker (#1300).
    let stored = view
        .rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| super::super::super::picture::stored_is_current(doc, view.rust()));
    // The flood's visited bits and its mask, then the anti-aliased copy beside
    // the mask, then the mask beside the tiles the fill forks.
    let gate = |doc: &Document, path: &str, t: &FillTarget| {
        spill_gate(doc, path, t.bounds, 3 * budget::flood_bytes(t.bounds))
    };
    apply_job(
        view,
        "Paint Bucket",
        gate,
        move |doc, path, t, selection| {
            let paint = match &tile {
                Some(tile) => BucketPaint::PatternOffset(tile, t.origin),
                None => BucketPaint::Foreground(foreground),
            };
            let (ox, oy) = t.origin;
            let seed = (x - ox, y - oy);
            let flood = {
                // All Layers samples the composite of the layer's own document, a
                // tile at a time (#1216); a mask has no composite, so it always
                // floods its own coverage.
                let fetch = super::super::super::picture::sample_tiles_from(doc, stored);
                let source = if all_layers && !t.is_mask {
                    BucketSource::Tiles {
                        fetch: &fetch,
                        width: doc.width,
                        height: doc.height,
                    }
                } else {
                    BucketSource::layer(doc, path)?
                };
                let size = (doc.width, doc.height);
                bucket::flood(
                    source, size, t.bounds, selection, seed, tolerance, contiguous,
                )?
            };
            let mask = if antialias {
                bucket::antialias(flood, (doc.width, doc.height), t.bounds, selection)
            } else {
                flood
            };
            bucket::fill_tiled(
                doc,
                path,
                t.bounds,
                &mask,
                paint,
                mode,
                opacity,
                selection,
                Alpha::Blend,
            )
        },
    )
}

pub(super) fn edit_fill(
    view: Pin<&mut PictureView>,
    foreground: u32,
    pattern: i32,
    mode: &QString,
    opacity: i32,
    preserve_transparency: bool,
) -> bool {
    edit_fill_with_scope(
        view,
        foreground,
        pattern,
        mode,
        opacity,
        preserve_transparency,
        false,
    )
}

pub(super) fn edit_fill_whole_layer(
    view: Pin<&mut PictureView>,
    foreground: u32,
    pattern: i32,
    mode: &QString,
    opacity: i32,
    preserve_transparency: bool,
) -> bool {
    edit_fill_with_scope(
        view,
        foreground,
        pattern,
        mode,
        opacity,
        preserve_transparency,
        true,
    )
}

fn edit_fill_with_scope(
    view: Pin<&mut PictureView>,
    foreground: u32,
    pattern: i32,
    mode: &QString,
    opacity: i32,
    preserve_transparency: bool,
    whole_layer: bool,
) -> bool {
    if view.rust().modal_transform_blocks_fill() {
        return false;
    }
    let mode_name = mode.to_string();
    if let Some(index) = view.rust().layers.channel() {
        let valid = view
            .rust()
            .session
            .doc
            .as_ref()
            .is_some_and(|doc| index < doc.channels.len());
        if valid {
            if pattern >= 0 {
                return false;
            }
            return edit_fill_channel(view, foreground, &mode_name, opacity, whole_layer);
        }
    }
    let tile = match usize::try_from(pattern) {
        Ok(index) => match pattern::tile(index) {
            Some(tile) => Some(tile),
            None => return false,
        },
        Err(_) => None,
    };
    let foreground = rgba_from_argb(foreground);
    let mode = paint_mode_from(&mode_name);
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    // Preserve Transparency is the engine's own policy: it keeps every filled
    // pixel's alpha and leaves the layer's empty pixels alone. A mask's
    // transparency lock already does that, so the policy is a no-op on a mask.
    let alpha = if preserve_transparency {
        Alpha::Keep
    } else {
        Alpha::Blend
    };
    let canvas = |doc: &Document| PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    apply_job(
        view,
        "Fill",
        move |doc, path, t| {
            let bounds = if whole_layer { canvas(doc) } else { t.bounds };
            spill_gate(doc, path, bounds, 0)
        },
        move |doc, path, t, selection| {
            let bounds = if whole_layer { canvas(doc) } else { t.bounds };
            let selection = if whole_layer { None } else { selection };
            let paint = match &tile {
                Some(tile) => BucketPaint::PatternOffset(tile, t.origin),
                None => BucketPaint::Foreground(foreground),
            };
            bucket::fill_within(
                doc, path, bounds, None, paint, mode, opacity, selection, alpha,
            )
        },
    )
}

fn edit_fill_channel(
    mut view: Pin<&mut PictureView>,
    foreground: u32,
    mode: &str,
    opacity: i32,
    whole_layer: bool,
) -> bool {
    if mode != "normal" {
        return false;
    }
    let Some(index) = view.rust().layers.channel() else {
        return false;
    };
    let rgba = rgba_from_argb(foreground);
    let paint = (0.299 * f32::from(rgba.r) + 0.587 * f32::from(rgba.g) + 0.114 * f32::from(rgba.b))
        .round()
        .clamp(0.0, 255.0) as u8;
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    let outcome = view.as_mut().edit("Fill", |rust| {
        let coverage = if whole_layer {
            None
        } else {
            rust.session
                .selection
                .as_ref()
                .map(|selection| selection.coverage_bytes())
        };
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let len = (doc.width as usize).saturating_mul(doc.height as usize);
        if len == 0
            || coverage
                .as_ref()
                .is_some_and(|coverage| coverage.len() != len)
        {
            return Edit::None;
        }
        let Some(channel) = doc.channels.get_mut(index) else {
            return Edit::None;
        };
        if channel.data.len() != len {
            return Edit::None;
        }
        let mut data = vec![0u8; len];
        channel.data.read_into(0, &mut data);
        let before = data.clone();
        for (at, value) in data.iter_mut().enumerate() {
            let selection = coverage.as_ref().map_or(255, |coverage| coverage[at]) as f32 / 255.0;
            let alpha = selection * opacity;
            if alpha <= 0.0 {
                continue;
            }
            let dst = f32::from(*value);
            let blended = f32::from(paint) * alpha + dst * (1.0 - alpha);
            *value = blended.round().clamp(0.0, 255.0) as u8;
        }
        if data == before {
            return Edit::None;
        }
        channel.data = pictura_core::Plane::from(data);
        Edit::Meta
    });
    !matches!(outcome, Edit::None)
}

pub(super) fn pattern_preset_snapshot(preset: &[u8]) -> Vec<u8> {
    use pictura_codec::preset_library::{decode, encode_native, Format, Kind, Payload};
    let Ok(mut set) = decode(Kind::Patterns, Format::Native, preset) else {
        return Vec::new();
    };
    let [entry] = set.library.entries.as_mut_slice() else {
        return Vec::new();
    };
    if let Payload::BuiltIn(index) = &entry.payload {
        let Some(tile) = pictura_render::builtin_pattern(*index as usize) else {
            return Vec::new();
        };
        entry.payload = Payload::Pattern(tile);
    }
    if !matches!(&entry.payload, Payload::Pattern(_)) {
        return Vec::new();
    }
    encode_native(&set.library).unwrap_or_default()
}

/// The one pattern a native pattern preset holds, as a fill tile; `None` for
/// a malformed preset or a tile over 2^24 pixels.
pub(crate) fn preset_tile(preset: &[u8]) -> Option<pictura_paint::healing::RgbaImage> {
    use pictura_codec::preset_library::{decode, Format, Kind, Payload};
    let set = decode(Kind::Patterns, Format::Native, preset).ok()?;
    let [entry] = set.library.entries.as_slice() else {
        return None;
    };
    let tile = match &entry.payload {
        Payload::Pattern(p) => Some(p.clone()),
        Payload::BuiltIn(index) => pictura_render::builtin_pattern(*index as usize),
        _ => None,
    }?;
    let expected = (tile.width as usize).checked_mul(tile.height as usize)?;
    if expected == 0
        || expected > (1 << 24)
        || tile.rgba.len() != expected * 4
        || tile.width > i32::MAX as u32
        || tile.height > i32::MAX as u32
    {
        return None;
    }
    Some(pictura_paint::healing::RgbaImage {
        width: tile.width as i32,
        height: tile.height as i32,
        data: tile.rgba.as_chunks::<4>().0.to_vec(),
    })
}

/// The History Brush source's pixels for the active pixel layer, placed in
/// document space; `None` for a mask or Quick Mask target, or when the source
/// state does not hold the layer.
pub(crate) fn history_source(
    rust: &PictureViewRust,
) -> Option<std::sync::Arc<pictura_paint::healing::RgbaImage>> {
    if rust.session.quick_mask.active || active_mask_target(rust).is_some() {
        return None;
    }
    let path = rust.layer_target.single()?;
    rust.session.history.brush_source_surface(path)
}

/// Edit > Fill with History: the active layer filled from the History Brush's
/// source state through `mode` and `opacity`.
// ponytail: a transparent source pixel lays no paint, where CS6 restores it.
pub(super) fn edit_fill_history(
    view: Pin<&mut PictureView>,
    mode: &QString,
    opacity: i32,
    preserve_transparency: bool,
) -> bool {
    if view.rust().modal_transform_blocks_fill() {
        return false;
    }
    let Some(source) = history_source(view.rust()) else {
        return false;
    };
    let mode = paint_mode_from(&mode.to_string());
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    let alpha = if preserve_transparency {
        Alpha::Keep
    } else {
        Alpha::Blend
    };
    apply_job(
        view,
        "Fill",
        |doc, path, t| spill_gate(doc, path, t.bounds, 0),
        move |doc, path, t, selection| {
            let paint = BucketPaint::PatternOffset(&source, t.origin);
            bucket::fill_within(
                doc, path, t.bounds, None, paint, mode, opacity, selection, alpha,
            )
        },
    )
}

pub(super) fn edit_fill_preset(
    view: Pin<&mut PictureView>,
    preset: &[u8],
    script: i32,
    mode: &QString,
    opacity: i32,
    preserve_transparency: bool,
) -> bool {
    if view.rust().modal_transform_blocks_fill() || !(0..=5).contains(&script) {
        return false;
    }
    let Some(tile) = preset_tile(preset) else {
        return false;
    };
    let mode = paint_mode_from(&mode.to_string());
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    let alpha = if preserve_transparency {
        Alpha::Keep
    } else {
        Alpha::Blend
    };
    apply_job(
        view,
        "Fill",
        move |doc, path, t| {
            (script == 0
                || bucket::scripted_pattern_work_admitted(t.bounds.width(), t.bounds.height()))
                && spill_gate(doc, path, t.bounds, 0)
        },
        move |doc, path, t, selection| {
            let center = (
                t.origin.0 as f32 + t.bounds.left as f32 + t.bounds.width() as f32 / 2.0,
                t.origin.1 as f32 + t.bounds.top as f32 + t.bounds.height() as f32 / 2.0,
            );
            let paint = if script == 0 {
                BucketPaint::PatternOffset(&tile, t.origin)
            } else {
                BucketPaint::Scripted(&tile, script, t.origin, center)
            };
            bucket::fill_within(
                doc, path, t.bounds, None, paint, mode, opacity, selection, alpha,
            )
        },
    )
}

pub(super) fn edit_stroke(
    view: Pin<&mut PictureView>,
    color: u32,
    width: i32,
    position: i32,
    mode: &QString,
    opacity: i32,
) -> bool {
    if view.rust().modal_transform_blocks_fill() {
        return false;
    }
    if view.rust().session.selection.is_none() {
        return false;
    }
    let align = match position {
        0 => bucket::StrokeAlign::Inside,
        2 => bucket::StrokeAlign::Outside,
        _ => bucket::StrokeAlign::Center,
    };
    let width = width.clamp(0, 250) as u32;
    let color = rgba_from_argb(color);
    let mode = paint_mode_from(&mode.to_string());
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    // The dilation, erosion and band of the window's edge tiles, beside the
    // tiles the band's fill forks.
    let gate = move |doc: &Document, path: &str, t: &FillTarget| {
        let canvas = (doc.width as i32, doc.height as i32);
        bucket::stroke_window(t.bounds, width as i32 + 1, canvas)
            .is_some_and(|window| spill_gate(doc, path, window, 3 * budget::flood_bytes(window)))
    };
    apply_job(view, "Stroke", gate, move |doc, path, t, selection| {
        bucket::stroke_selection(
            doc, path, selection?, t.bounds, color, width, align, mode, opacity,
        )
    })
}

/// Where a shared-path fill lands: the active pixel layer inside the document,
/// or the active mask as a mask-sized document of its own. A mask's document
/// holds the coverage in one grayscale channel and sits at the mask's
/// rectangle, so a document-space point maps to `point - origin` and a
/// document-space coverage is confined with [`Self::coverage`].
pub(crate) struct FillTarget {
    /// The target's top-left corner in the document's coordinates.
    pub origin: (i32, i32),
    /// The document's size, for a fill that builds a document-space coverage.
    pub document_size: (u32, u32),
    /// The target's rectangle in the document's coordinates.
    pub rect: PsdRect,
    /// Whether the target is a mask, so geometry is translated and a
    /// document-space coverage is confined to the mask's rectangle.
    pub is_mask: bool,
    /// What the edit can change, in the edited document's coordinates: the
    /// selection's box, or the whole target without a selection (#1207).
    pub bounds: PsdRect,
}

impl FillTarget {
    /// A document-space coverage as a coverage of the edited document:
    /// unchanged for a layer, cropped to the mask's rectangle for a mask.
    pub(crate) fn coverage<'a>(&self, doc_space: &'a [u8]) -> Cow<'a, [u8]> {
        if self.is_mask {
            Cow::Owned(crop_selection(
                doc_space,
                self.document_size.0,
                self.document_size.1,
                self.rect,
            ))
        } else {
            Cow::Borrowed(doc_space)
        }
    }
}

/// Run `edit` on a copy of the document and its visible lone active pixel
/// layer, or — with a mask edit target — on the mask's coverage; when it
/// changed something, adopt the result and record it as `label`. `selection` is
/// the selection cropped to the target. False (no state) mid-stroke, without
/// such a target, or when nothing changed.
pub(crate) fn apply(
    mut view: Pin<&mut PictureView>,
    label: &str,
    edit: impl FnOnce(&mut Document, &str, &FillTarget, Option<&Coverage>) -> Option<PsdRect>,
) -> bool {
    budget::clear();
    if blocked(view.rust()) {
        return false;
    }
    if view.rust().session.quick_mask.active {
        if view.rust().layer_target.is_empty() || view.rust().session.live.kind().is_some() {
            return false;
        }
        let Some(mut document) = view.rust().quick_mask_document(true) else {
            return false;
        };
        let rect = document.layers[0].rect;
        let clip = view.rust().session.selection.as_ref();
        let bounds = match clip {
            Some(selection) => match selection.bounds().and_then(|b| b.intersect(rect)) {
                Some(bounds) => bounds,
                None => return false,
            },
            None => rect,
        };
        let target = FillTarget {
            origin: (0, 0),
            document_size: (document.width, document.height),
            rect,
            is_mask: true,
            bounds,
        };
        let coverage = clip.map(pictura_select::Selection::coverage);
        if edit(&mut document, "0", &target, coverage.as_ref()).is_none() {
            return false;
        }
        let changed = view
            .as_mut()
            .rust_mut()
            .adopt_quick_mask_document(document, true);
        if changed {
            view.as_mut().edit(label, |_| Edit::Meta);
        }
        return changed;
    }
    if let Some(path) = active_mask_target(view.rust()) {
        return apply_mask(view, label, &path, edit);
    }
    let edited = {
        let rust = view.rust();
        let (Some(doc), Some((path, target))) = (rust.session.doc.as_ref(), layer_fill(rust))
        else {
            return false;
        };
        let selection = rust
            .session
            .selection
            .as_ref()
            .map(pictura_select::Selection::coverage);
        let mut edited = doc.clone();
        edit(&mut edited, &path, &target, selection.as_ref()).map(|rect| (edited, rect))
    };
    let Some((doc, rect)) = edited else {
        return false;
    };
    view.as_mut().rust_mut().session.doc.set(Some(doc));
    refresh_edit(view.as_mut(), Some(rect), "");
    view.as_mut().record(label);
    true
}

/// Whether no fill may run now: mid-stroke, or under a modal transform.
fn blocked(rust: &PictureViewRust) -> bool {
    rust.session.live.stroke().is_some() || rust.modal_transform_blocks_edit()
}

/// The visible lone active pixel layer a fill writes, and its target: the
/// whole canvas, or the selection's box on it. `None` without such a layer or
/// for a selection that covers nothing.
fn layer_fill(rust: &PictureViewRust) -> Option<(String, FillTarget)> {
    let doc = rust.session.doc.as_ref()?;
    let path = rust.layer_target.single()?;
    if active_pixel_layer(doc, Some(path)).is_none() || !active_layer_visible(doc, Some(path)) {
        return None;
    }
    let canvas = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    let bounds = match rust.session.selection {
        Some(_) => rust
            .selection_mask_bounds()
            .and_then(|b| b.intersect(canvas))?,
        None => canvas,
    };
    let target = FillTarget {
        origin: (0, 0),
        document_size: (doc.width, doc.height),
        rect: canvas,
        is_mask: false,
        bounds,
    };
    Some((path.to_string(), target))
}

/// [`apply`] for a fill the shell can run as a job (#1300). `gate` runs on the
/// GUI thread before anything changes, where the memory gate records its
/// refusal. On an armed view and a large document, a pixel-layer fill then
/// runs `edit` on a worker as a document job that lands as one `label` state;
/// a mask or Quick Mask target, and any other call, runs at once through
/// [`apply`]. Either way the outcome is noted for the shell's job window.
pub(super) fn apply_job(
    mut view: Pin<&mut PictureView>,
    label: &str,
    gate: impl FnOnce(&Document, &str, &FillTarget) -> bool,
    edit: impl FnOnce(&mut Document, &str, &FillTarget, Option<&Coverage>) -> Option<PsdRect>
        + Send
        + 'static,
) -> bool {
    let job = {
        let rust = view.rust();
        rust.document_job_wanted()
            && !blocked(rust)
            && !rust.session.quick_mask.active
            && active_mask_target(rust).is_none()
    };
    if !job {
        let applied = apply(view.as_mut(), label, |doc, path, t, selection| {
            if !gate(doc, path, t) {
                return None;
            }
            edit(doc, path, t, selection)
        });
        let outcome = applied.then(Outcome::default);
        return view.as_mut().rust_mut().note_document_op(outcome);
    }
    budget::clear();
    let prepared = {
        let rust = view.rust();
        layer_fill(rust).filter(|(path, target)| {
            rust.session
                .doc
                .as_ref()
                .is_some_and(|doc| gate(doc, path, target))
        })
    };
    let Some((path, target)) = prepared else {
        return view.as_mut().rust_mut().note_document_op(None);
    };
    // A plane clone shares its tiles: the worker reads the selection as it is.
    let selection = view
        .rust()
        .session
        .selection
        .as_ref()
        .map(pictura_select::Selection::coverage);
    view.document_op(
        label,
        JobBar::Busy,
        move |doc| {
            Ok(
                edit(doc, &path, &target, selection.as_ref()).map(|rect| Outcome {
                    rect: Some(rect),
                    ..Outcome::default()
                }),
            )
        },
        |rust, outcome| fill_edit(rust, outcome.rect),
    )
}

/// The edit a landed fill job records: its rect, or the whole document when a
/// layer style could carry the change past it, as [`refresh_edit`] decides.
pub(crate) fn fill_edit(rust: &mut PictureViewRust, rect: Option<PsdRect>) -> Edit {
    let styled = rust
        .session
        .doc
        .as_ref()
        .is_none_or(|doc| styled_except(&doc.layers, "", ""));
    match rect {
        Some(rect) if !styled => Edit::regions(vec![rect], true),
        _ => Edit::Full,
    }
}

/// [`apply`] against the mask at `path`: the fill runs on the mask's coverage
/// and is written back to the real mask, recorded as one `label` state. A fill
/// colour and a ramp are reduced to their luma by the grayscale document.
pub(super) fn apply_mask(
    mut view: Pin<&mut PictureView>,
    label: &str,
    path: &str,
    edit: impl FnOnce(&mut Document, &str, &FillTarget, Option<&Coverage>) -> Option<PsdRect>,
) -> bool {
    let outcome = view.as_mut().edit(label, |rust| {
        let Some(doc) = rust.session.doc.as_ref() else {
            return Edit::None;
        };
        let Some(mask) = pictura_render::mask_document_coverage(doc, path) else {
            return Edit::None;
        };
        let (ox, oy) = (mask.rect.left, mask.rect.top);
        let doc_bounds = match rust.session.selection {
            Some(_) => match rust
                .selection_mask_bounds()
                .and_then(|b| b.intersect(mask.rect))
            {
                Some(bounds) => bounds,
                None => return Edit::None,
            },
            None => mask.rect,
        };
        let target = FillTarget {
            origin: (ox, oy),
            document_size: (doc.width, doc.height),
            rect: mask.rect,
            is_mask: true,
            bounds: PsdRect {
                top: doc_bounds.top - oy,
                left: doc_bounds.left - ox,
                bottom: doc_bounds.bottom - oy,
                right: doc_bounds.right - ox,
            },
        };
        let selection = match rust.session.selection.as_ref() {
            Some(s) => match s.coverage().rebased(mask.rect.left, mask.rect.top) {
                Some(coverage) => Some(coverage),
                None => return Edit::None,
            },
            None => None,
        };
        let mut document = mask.document;
        let Some(dirty) = edit(&mut document, "0", &target, selection.as_ref()) else {
            return Edit::None;
        };
        let Some(real) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        if !pictura_render::write_mask_back(real, path, &document, Some(dirty)) {
            return Edit::None;
        }
        let rect = PsdRect {
            top: dirty.top + mask.rect.top,
            left: dirty.left + mask.rect.left,
            bottom: dirty.bottom + mask.rect.top,
            right: dirty.right + mask.rect.left,
        };
        Edit::regions(vec![rect], false)
    });
    !matches!(outcome, Edit::None)
}

/// Present an edit that changed only `rect` of the document: composite that
/// region, not the document, then emit `changed` for the panels. A layer style
/// could carry the change past `rect` (a shadow, a glow), so with one anywhere
/// but on `own` (a layer whose style `rect` already covers), or with no `rect`,
/// the whole document is recomposited.
pub(crate) fn refresh_edit(mut view: Pin<&mut PictureView>, rect: Option<PsdRect>, own: &str) {
    {
        // As in the edit transaction: the file's merged image no longer shows
        // the layers, so neither the canvas nor a save may use it.
        let mut rust = view.as_mut().rust_mut();
        rust.native_pixels.set_merged(false);
        rust.native_pixels.set_jpeg2000(false);
    }
    let styled = view
        .rust()
        .session
        .doc
        .as_ref()
        .is_none_or(|doc| styled_except(&doc.layers, "", own));
    match rect {
        Some(rect) if !styled => {
            view.as_mut().refresh_regions(&[rect]);
            view.as_mut().changed();
        }
        _ => view.as_mut().recomposite(),
    }
}

/// Whether a layer under `prefix` other than the one at path `own` carries a
/// layer style.
pub(super) fn styled_except(layers: &[Layer], prefix: &str, own: &str) -> bool {
    layers.iter().enumerate().any(|(i, l)| {
        let path = if prefix.is_empty() {
            i.to_string()
        } else {
            format!("{prefix}/{i}")
        };
        (path != own && pictura_render::has_layer_style(l))
            || styled_except(l.children(), &path, own)
    })
}

#[cfg(test)]
mod tests {
    use super::super::super::super::tests::pixel_layer;
    use super::styled_except;
    use pictura_core::{Layer, LayerBlock};

    fn styled() -> Layer {
        let mut layer = pixel_layer("styled", 1, 1, (0, 0, 0));
        pictura_codec::edit_layer(layer.as_mut(), |parts| {
            parts.extra_blocks.push(LayerBlock {
                key: *b"lfx2",
                data: Vec::new().into(),
            })
        });
        layer
    }

    #[test]
    fn a_style_anywhere_but_the_exempt_layer_counts() {
        let plain = pixel_layer("plain", 1, 1, (0, 0, 0));
        let mut group = pixel_layer("group", 1, 1, (0, 0, 0));
        group.set_group_children(pictura_core::LayerStack::default());
        group.set_group_children(pictura_core::LayerStack::from_layers(vec![
            plain.clone(),
            styled(),
        ]));
        let layers = vec![plain.clone(), group];
        assert!(styled_except(&layers, "", ""), "a nested style is found");
        assert!(
            !styled_except(&layers, "", "1/1"),
            "the exempt layer's own style"
        );
        assert!(
            styled_except(&layers, "", "1"),
            "exempting the group spares not its child"
        );
        assert!(!styled_except(&[plain], "", ""));
    }
}
