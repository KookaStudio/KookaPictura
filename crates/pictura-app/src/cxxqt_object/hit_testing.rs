use super::layer_codec::numeric_path;
use pictura_core::{Document, Layer};
use pictura_paint::stamp::{layer_surface, sample_scope, surface_from_composite, CloneSampling};
use pictura_paint::Rgba;

/// The active layer's path when its raster mask is the mask edit target, so the
/// brush, fill, and filters write coverage instead of the layer's pixels.
pub(super) fn mask_editing(rust: &super::state::PictureViewRust) -> bool {
    rust.session.quick_mask.active || active_mask_target(rust).is_some()
}
pub(super) fn mask_target_base(path: &str) -> &str {
    match path.find("/@sf") {
        Some(index) => &path[..index],
        None => path,
    }
}
pub(super) fn active_mask_target(rust: &super::state::PictureViewRust) -> Option<String> {
    rust.layers
        .edit_target()
        .clone()
        .filter(|path| rust.layer_target.anchor() == Some(mask_target_base(path)))
}
/// The Rec.601 luma a mask paints for a colour; Adobe's mask conversion is
/// closed, so this is the approximation `pictura-adjust` uses.
pub(super) fn luma_u8(color: Rgba) -> u8 {
    pictura_core::rec601_luma(color.r, color.g, color.b)
}
/// The active selection as a document-space stroke clip, or `None`.
pub(super) fn stroke_selection_clip(
    rust: &super::state::PictureViewRust,
) -> Option<pictura_core::Coverage> {
    let selection = rust.session.selection.as_ref()?;
    Some(selection.coverage())
}
/// `cfg` for a stroke on a mask: the foreground and background paint their
/// luma, so black hides and white reveals.
pub(super) fn mask_stroke_config(cfg: pictura_paint::StrokeConfig) -> pictura_paint::StrokeConfig {
    let gray = |color: Rgba| {
        let v = luma_u8(color);
        Rgba {
            r: v,
            g: v,
            b: v,
            a: color.a,
        }
    };
    pictura_paint::StrokeConfig {
        color: gray(cfg.color),
        background: gray(cfg.background),
        ..cfg
    }
}
/// Sample a pixel layer's RGBA at layer-local `(x, y)`, or `None` when the
/// layer's channels are absent/misshaped or the coordinate is out of bounds.
pub(super) fn layer_pixel(layer: &Layer, x: u32, y: u32) -> Option<[u8; 4]> {
    let width = layer.rect.width();
    let height = layer.rect.height();
    if width <= 0 || height <= 0 {
        return None;
    }
    let (width, height) = (width as u32, height as u32);
    if x >= width || y >= height {
        return None;
    }
    let plane = (width * height) as usize;
    let at = (y * width + x) as usize;
    let channel = |id: i16| {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map(|c| &c.data)
    };
    let c0 = channel(0)?;
    if c0.len() != plane {
        return None;
    }
    let (r, g, b) = if channel(1).is_none() && channel(2).is_none() {
        let v = c0.sample(at)?;
        (v, v, v)
    } else {
        let (c1, c2) = (channel(1)?, channel(2)?);
        if c1.len() != plane || c2.len() != plane {
            return None;
        }
        (c0.sample(at)?, c1.sample(at)?, c2.sample(at)?)
    };
    let a = match channel(-1) {
        Some(a) if a.len() == plane => a.sample(at)?,
        Some(_) => return None,
        None => 255,
    };
    Some([r, g, b, a])
}

/// True when `path` is inside the isolation scope: the path equals a set
/// member or is a descendant of one. `None` means no isolation, so every path
/// is in.
fn in_isolation(isolation: Option<&[String]>, path: &str) -> bool {
    isolation.is_none_or(|set| {
        set.iter()
            .any(|m| path == m || path.strip_prefix(m).is_some_and(|r| r.starts_with('/')))
    })
}

/// Collect the panel paths of every Auto-Select hit at `(x, y)`, topmost
/// first. A hit is a visible, non-zero-opacity, non-adjustment pixel layer
/// whose rect covers the point and whose own channel alpha there is non-zero,
/// scoped to `isolation`. Stops after `limit` hits (`0` = all).
///
/// ponytail: layer masks, clipping, effects, and live type/shape rendering are
/// ignored; the layer's own channel alpha decides.
fn collect_hits(
    layers: &[Layer],
    prefix: &str,
    x: i32,
    y: i32,
    isolation: Option<&[String]>,
    limit: usize,
    out: &mut Vec<String>,
) {
    for (i, layer) in layers.iter().enumerate().rev() {
        if limit != 0 && out.len() >= limit {
            return;
        }
        if !layer.visible || layer.opacity == 0 {
            continue;
        }
        let path = if prefix.is_empty() {
            i.to_string()
        } else {
            format!("{prefix}/{i}")
        };
        if layer.is_group() {
            collect_hits(layer.children(), &path, x, y, isolation, limit, out);
            continue;
        }
        if layer.has_adjustment_content() {
            continue;
        }
        let lx = x - layer.rect.left;
        let ly = y - layer.rect.top;
        if lx < 0 || ly < 0 {
            continue;
        }
        if in_isolation(isolation, &path)
            && layer_pixel(layer, lx as u32, ly as u32).is_some_and(|px| px[3] > 0)
        {
            out.push(path);
        }
    }
}

/// The panel path of the topmost visible pixel layer covering document
/// `(x, y)`, or `None`. `group` resolves a nested hit to its top-level
/// ancestor. When `isolation` is `Some`, only a layer in the set (or a
/// descendant of one) is a hit, so the Layers panel's Selected filter scopes
/// Auto-Select.
pub(super) fn auto_select_path(
    doc: &Document,
    x: i32,
    y: i32,
    group: bool,
    isolation: Option<&[String]>,
) -> Option<String> {
    let mut hits = Vec::new();
    collect_hits(&doc.layers, "", x, y, isolation, 1, &mut hits);
    let hit = hits.into_iter().next()?;
    if !group {
        return Some(hit);
    }
    // Group mode resolves to a group. With no isolation that is the top-level
    // ancestor; with isolation it is the shortest ancestor-or-self that is in
    // the set, so the pick never escapes the isolated set (a child-only set
    // keeps the child rather than its unisolated parent).
    if let Some(set) = isolation {
        for (i, _) in hit.match_indices('/') {
            let prefix = &hit[..i];
            if set.iter().any(|m| m == prefix) {
                return Some(prefix.to_string());
            }
        }
        return Some(hit);
    }
    Some(hit.split('/').next().unwrap_or(&hit).to_string())
}

/// Every layer path the Auto-Select hit test considers a hit at `(x, y)`,
/// topmost first. The same rules as [`auto_select_path`] without group
/// resolution; used by the Move tool's canvas context menu to list the layers
/// under the pointer.
pub(super) fn layers_under_point(
    doc: &Document,
    x: i32,
    y: i32,
    isolation: Option<&[String]>,
) -> Vec<String> {
    let mut out = Vec::new();
    collect_hits(&doc.layers, "", x, y, isolation, 0, &mut out);
    out
}

/// Average the `size`×`size` box centred on `(x, y)` from the eyedropper
/// `scope`: 0 Current Layer, 1 Current & Below, 2 All Layers, 3 All Layers No
/// Adjustments, 4 Current & Below No Adjustments. `0` when nothing is sampled.
pub(super) fn sample_argb_scoped(
    doc: &Document,
    path: &str,
    x: i32,
    y: i32,
    size: i32,
    scope: i32,
) -> u32 {
    let Some(image) = eyedropper_surface(doc, path, scope) else {
        return 0;
    };
    let radius = (size.clamp(1, 101) - 1) / 2;
    let (mut r, mut g, mut b, mut a, mut n) = (0u32, 0u32, 0u32, 0u32, 0u32);
    for sy in (y - radius).max(0)..=(y + radius).min(image.height - 1) {
        for sx in (x - radius).max(0)..=(x + radius).min(image.width - 1) {
            let p = image.data[(sy * image.width + sx) as usize];
            r += p[0] as u32;
            g += p[1] as u32;
            b += p[2] as u32;
            a += p[3] as u32;
            n += 1;
        }
    }
    if n == 0 {
        return 0;
    }
    ((a / n) << 24) | ((r / n) << 16) | ((g / n) << 8) | (b / n)
}

// The sampling surface for one scope; `None` when the scope cannot be read
// (no such layer, or a group/adjustment for Current Layer).
fn eyedropper_surface(
    doc: &Document,
    path: &str,
    scope: i32,
) -> Option<pictura_paint::healing::RgbaImage> {
    match scope {
        0 => layer_surface(doc, path),
        4 => {
            let mut scope_doc = doc.clone();
            truncate_above(&mut scope_doc.layers, &numeric_path(path)?);
            strip_adjustments(&mut scope_doc.layers);
            Some(surface_from_composite(&pictura_render::composite_rgba(
                &scope_doc,
            )))
        }
        _ => {
            let sampling = if scope == 1 {
                CloneSampling::CurrentAndBelow
            } else {
                CloneSampling::AllLayers
            };
            let scope_doc = sample_scope(doc, path, sampling, scope == 3)?;
            Some(surface_from_composite(&pictura_render::composite_rgba(
                &scope_doc,
            )))
        }
    }
}

fn truncate_above(layers: &mut pictura_core::LayerStack, path: &[usize]) {
    fn walk(layers: &mut pictura_core::LayerStack, parent: &mut Vec<usize>, path: &[usize]) {
        let Some((&index, rest)) = path.split_first() else {
            return;
        };
        layers.truncate(parent, index + 1);
        if rest.is_empty() {
            return;
        }
        parent.push(index);
        walk(layers, parent, rest);
        parent.pop();
    }
    walk(layers, &mut Vec::new(), path);
}

fn strip_adjustments(layers: &mut pictura_core::LayerStack) {
    layers.retain_tree(&[], &mut |layer| !layer.has_adjustment_content());
}
