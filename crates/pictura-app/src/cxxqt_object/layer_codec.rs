use cxx_qt_lib::{QString, QStringList};
use pictura_core::{BlendMode, ColorLabel, Document, Layer, LayerMask, LockFlags, PsdRect};
use pictura_paint::{PaintMode, Rgba};
use pictura_select::CombineMode;

/// Build an adjustment layer for `kind`, or `None` for a kind without one.
///
/// The block is the catalogue's declared new-layer default — most kinds carry a
/// visible change so a freshly added layer has an effect — and `mask` confines
/// the effect to a selection when one is active.
#[cfg(test)]
pub(super) fn adjustment_layer(kind: &str, mask: Option<LayerMask>) -> Option<Layer> {
    adjustment_layer_in_mode(kind, mask, false)
}

/// As [`adjustment_layer`], with the CMYK identity for a CMYK document.
pub(super) fn adjustment_layer_in_mode(
    kind: &str,
    mask: Option<LayerMask>,
    cmyk: bool,
) -> Option<Layer> {
    let kind = pictura_render::AdjustmentKind::from_name(kind)?;
    let data =
        pictura_render::layer_default(kind, pictura_render::Defaults::rgb().with_cmyk(cmyk))?;
    let name = pictura_render::entry_of(kind)?.title;

    Some(pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.into(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 0,
            right: 0,
        },
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        mask,
        adjustment: Some(data),
        channels: Vec::new(),
        children: pictura_core::LayerStack::default(),
        is_group: false,
        background: false,
        ..Default::default()
    }))
}
/// The adjustments-panel kind key for `layer`'s decoded adjustment block, or
/// empty when it has none. Fill blocks map to the three fill kinds.
///
/// One mapping with the preset store: both go through the block-to-kind
/// conversion, never a second hand-written match.
pub(super) fn adjustment_kind(layer: &Layer) -> String {
    if let Some(fill) = layer.fill_content() {
        return fill.kind().name().to_string();
    }
    layer
        .adjustment_parameters()
        .and_then(|adjustment| adjustment.kind())
        .map(|kind| kind.name().to_string())
        .unwrap_or_default()
}
/// Delegates to the shared M36 Background heuristic in `pictura-render`, so the
/// panel core and the bridge agree on one definition.
pub(super) fn is_background_layer(doc: &Document, i: i32) -> bool {
    pictura_render::is_background(doc, &i.to_string())
}
/// Whether `layer` is a placed smart object: a linked/external (`liFE`) or
/// alias (`liFA`) source, the rows the panel underlines.
pub(super) fn is_placed_smart_object(layer: &Layer) -> bool {
    matches!(
        layer.smart_object().map(|object| object.kind),
        Some(pictura_core::SmartObjectKind::External) | Some(pictura_core::SmartObjectKind::Alias)
    )
}
/// Map a lock-strip flag name to its [`LockFlags`] bit. `"all"` is the derived
/// four-bit set; anything else is `None`.
pub(super) fn lock_bit(flag: &str) -> Option<u8> {
    match flag {
        "transparency" => Some(LockFlags::TRANSPARENCY),
        "pixels" => Some(LockFlags::PIXELS),
        "position" => Some(LockFlags::POSITION),
        "nesting" => Some(LockFlags::NESTING),
        "all" => Some(LockFlags::all().bits()),
        _ => None,
    }
}
/// The shared row-kind label, so [`layer_kind`] and the tree projection agree.
pub(super) fn layer_kind_str(doc: &Document, path: &str, layer: &Layer) -> QString {
    use pictura_core::LayerKind;
    QString::from(match layer.kind() {
        LayerKind::Group => "group",
        LayerKind::Adjustment | LayerKind::Fill => "adjustment",
        LayerKind::Shape => {
            if layer.adjustment().is_some() {
                "adjustment"
            } else {
                "pixel"
            }
        }
        LayerKind::Text => "type",
        LayerKind::SmartObject => "pixel",
        LayerKind::Pixel => {
            if pictura_render::is_background(doc, path) {
                "background"
            } else {
                "pixel"
            }
        }
    })
}
/// Owned copy of a `QStringList`'s entries.
pub(super) fn list_of_strings(paths: &QStringList) -> Vec<String> {
    paths.iter().map(|path| path.to_string()).collect()
}
/// Borrow a `Vec<String>` as `&[&str]` for the path core.
pub(super) fn as_str_slice(owned: &[String]) -> Vec<&str> {
    owned.iter().map(String::as_str).collect()
}
/// Map a filter `kind` to its [`pictura_filters::Filter`] with the documented default parameters, or `None` for an unknown kind.
pub(super) fn filter_from_kind(kind: &str) -> Option<pictura_filters::Filter> {
    // A parameterless apply is a commit: build the descriptor's opening
    // values and run the commit normalization (Lens Blur's Faster path never
    // commits).
    let spec = super::filter_map::descriptor::descriptor(kind)?;
    if spec.path.is_empty() {
        return None;
    }
    let params = super::filter_map::commit_params(kind, &spec.defaults());
    super::filter_map::filter_from_kind_params(kind, &params)
}
/// Map an image-size resample `kind` to [`pictura_render::Resample`], or
/// `None` unknown.
pub(super) fn parse_resample(kind: &str) -> Option<pictura_render::Resample> {
    use pictura_render::Resample;

    Some(match kind {
        "nearest" => Resample::Nearest,
        "bilinear" => Resample::Bilinear,
        "bicubic" => Resample::Bicubic,
        "bicubic-smoother" => Resample::BicubicSmoother,
        "bicubic-sharper" => Resample::BicubicSharper,
        "automatic" => Resample::Automatic,
        _ => return None,
    })
}
/// Map a canvas-size `anchor` to [`pictura_render::Anchor`], or `None` unknown.
pub(super) fn parse_anchor(anchor: &str) -> Option<pictura_render::Anchor> {
    use pictura_render::Anchor;

    Some(match anchor {
        "top-left" => Anchor::TopLeft,
        "top-center" => Anchor::TopCenter,
        "top-right" => Anchor::TopRight,
        "center-left" => Anchor::MiddleLeft,
        "center" => Anchor::Center,
        "center-right" => Anchor::MiddleRight,
        "bottom-left" => Anchor::BottomLeft,
        "bottom-center" => Anchor::BottomCenter,
        "bottom-right" => Anchor::BottomRight,
        _ => return None,
    })
}
/// Map a selection `mode` string to [`CombineMode`]; unknown means `New`.
pub(super) fn combine_mode_from(mode: &str) -> CombineMode {
    match mode {
        "add" => CombineMode::Add,
        "subtract" => CombineMode::Subtract,
        "intersect" => CombineMode::Intersect,
        _ => CombineMode::New,
    }
}
/// Unpack a `0xAARRGGBB` colour.
pub(super) fn rgba_from_argb(argb: u32) -> Rgba {
    Rgba {
        r: (argb >> 16) as u8,
        g: (argb >> 8) as u8,
        b: argb as u8,
        a: (argb >> 24) as u8,
    }
}
/// Map a paint-mode string to [`PaintMode`]; unknown means `Normal`.
pub(super) fn paint_mode_from(mode: &str) -> PaintMode {
    match mode {
        "dissolve" => PaintMode::Dissolve,
        "behind" => PaintMode::Behind,
        "clear" => PaintMode::Clear,
        "multiply" => PaintMode::Multiply,
        _ => PaintMode::Normal,
    }
}
/// The survivor the delete transition selects: below the deleted run in the
/// topmost deleted layer's container, then above it, then the document top.
pub(super) fn survivor_after_delete(doc: &Document, deleted: &[String]) -> Option<String> {
    let top = topmost_path(deleted.iter().map(String::as_str))?;
    let parent = pictura_render::parent_path(top).unwrap_or("").to_string();
    let index = leaf_index(top)?;
    let mut indices: Vec<usize> = deleted
        .iter()
        .filter(|path| pictura_render::parent_path(path).unwrap_or("") == parent)
        .filter_map(|path| leaf_index(path))
        .collect();
    indices.sort_unstable();
    let deleted_set: std::collections::HashSet<&str> = deleted.iter().map(String::as_str).collect();
    let final_index = |original: usize| {
        original
            - indices
                .iter()
                .filter(|&&candidate| candidate < original)
                .count()
    };
    let mut below = index;
    while below > 0 {
        below -= 1;
        let candidate = join_path(&parent, below);
        if !deleted_set.contains(candidate.as_str()) {
            let at = final_index(below);
            let path = join_path(&parent, at);
            if pictura_render::resolve_path(doc, &path).is_some() {
                return Some(path);
            }
        }
    }
    let above = index + 1;
    let above_path = join_path(&parent, above);
    if !deleted_set.contains(above_path.as_str()) {
        let at = final_index(above);
        let path = join_path(&parent, at);
        if pictura_render::resolve_path(doc, &path).is_some() {
            return Some(path);
        }
    }
    doc.layers
        .len()
        .checked_sub(1)
        .map(|index| index.to_string())
}

/// Index of the topmost pixel layer: the last layer (bottom-first order) that is
/// neither a group nor an adjustment.
pub(super) fn topmost_pixel_layer_index(doc: &Document) -> Option<usize> {
    doc.layers
        .iter()
        .rposition(|l| !l.has_adjustment_content() && !l.is_group())
}
/// The single active layer a tool edit may target, or `None` when no layer is
/// active or the path does not name a raster leaf layer.
///
/// `active` is the panel path of the selected layer (`"0/1"` = child 1 of node
/// 0); the panel pushes `None` (an empty path) for a zero- or multi-layer
/// selection, so neither can edit. A group or an adjustment resolves to `None`,
/// while a nested path resolves to its exact leaf.
pub(super) fn active_pixel_layer<'a>(doc: &'a Document, active: Option<&str>) -> Option<&'a Layer> {
    let layer = pictura_render::resolve_path(doc, active?)?;
    (!layer.is_group() && !layer.has_adjustment_content()).then_some(layer)
}
/// Mutable [`active_pixel_layer`].
pub(super) fn active_pixel_layer_mut<'a>(
    doc: &'a mut Document,
    active: Option<&str>,
) -> Option<&'a mut Layer> {
    let layer = pictura_render::resolve_path_mut(doc, active?)?;
    (!layer.is_group() && !layer.has_adjustment_content()).then_some(layer)
}
/// Whether the single active layer a tool edit may target is visible.
///
/// A path that does not resolve to one editable pixel layer (none, a group, an
/// adjustment, a nested/unknown path) is reported visible: paint and filters
/// already refuse it through [`active_pixel_layer`], and the cursor must not
/// show the invisible-layer refusal for it.
pub(super) fn active_layer_visible(doc: &Document, active: Option<&str>) -> bool {
    active_pixel_layer(doc, active).is_none_or(|layer| layer.visible)
}
/// Join a container path and a child index into a panel path.
pub(super) fn join_path(parent: &str, index: usize) -> String {
    if parent.is_empty() {
        index.to_string()
    } else {
        format!("{parent}/{index}")
    }
}

/// Children of the container named by `parent` (empty = document).
pub(super) fn container_slice<'a>(doc: &'a Document, parent: &str) -> Option<&'a [Layer]> {
    if parent.is_empty() {
        Some(doc.layers.as_slice())
    } else {
        Some(
            pictura_render::resolve_path(doc, parent)?
                .children()
                .as_slice(),
        )
    }
}

/// Select the topmost top-level layer, or clear when the document is empty.
pub(super) fn select_top_layer(rust: &mut super::state::PictureViewRust) {
    let path = rust
        .session
        .doc
        .as_ref()
        .and_then(|doc| doc.layers.len().checked_sub(1))
        .map(|index| index.to_string());
    match path {
        Some(path) => rust.select_only_layer(&path),
        None => rust.layer_target.clear(),
    }
}

/// The topmost path in a selection. Panel order is depth-first, top-first:
/// the first differing child index decides (higher wins), and a group row sits
/// above its children.
pub(super) fn topmost_path<'a>(paths: impl IntoIterator<Item = &'a str>) -> Option<&'a str> {
    fn above(a: &[usize], b: &[usize]) -> bool {
        for (left, right) in a.iter().zip(b) {
            if left != right {
                return left > right;
            }
        }
        a.len() < b.len()
    }
    let mut best: Option<(Vec<usize>, &str)> = None;
    for path in paths {
        let Some(segments) = numeric_path(path) else {
            continue;
        };
        if best.as_ref().is_none_or(|(kept, _)| above(&segments, kept)) {
            best = Some((segments, path));
        }
    }
    best.map(|(_, path)| path)
}

/// The 4-byte PSD blend key as a `String` (e.g. `"mul "`).
pub(super) fn blend_key(mode: BlendMode) -> String {
    String::from_utf8_lossy(&mode.to_psd_key()).into_owned()
}

// Selection ordering and historical tool inputs accept padded and signed-positive indices.
pub(super) fn numeric_path(path: &str) -> Option<Vec<usize>> {
    path.split('/').map(|s| s.parse().ok()).collect()
}

// A sibling edit only needs the final segment, regardless of how its parent was spelled.
pub(super) fn leaf_index(path: &str) -> Option<usize> {
    path.rsplit('/').next()?.parse().ok()
}

#[test]
fn numeric_layer_paths_keep_legacy_ordering() {
    assert_eq!(pictura_render::parse_path("1/2"), Some(vec![1, 2]));
    assert_eq!(pictura_render::parse_path("1/02"), None);
    assert_eq!(pictura_render::parse_path("1/+2"), None);
    assert_eq!(numeric_path("1/+2"), Some(vec![1, 2]));
    assert_eq!(numeric_path("1/02"), Some(vec![1, 2]));
    assert_eq!(numeric_path("1//3"), None);
    assert_eq!(topmost_path(["1/1", "1/02", "1//3"]), Some("1/02"));
}
