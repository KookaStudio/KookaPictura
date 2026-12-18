//! The Histogram panel's Source menu as a document to composite (#515).

use pictura_core::{BlendMode, Document, Layer, LayerStack};
use pictura_render::{content_route, resolve_path, ContentRoute};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(in crate::cxxqt_object) enum Source {
    EntireImage,
    SelectedLayer,
    AdjustmentComposite,
}

impl Source {
    pub(in crate::cxxqt_object) fn from_index(index: i32) -> Self {
        match index {
            1 => Self::SelectedLayer,
            2 => Self::AdjustmentComposite,
            _ => Self::EntireImage,
        }
    }
}

/// The document whose composite is `source`'s histogram. A source the active
/// layer does not support falls back to the entire image.
pub(in crate::cxxqt_object) fn scoped(
    doc: &Document,
    source: Source,
    path: Option<&str>,
) -> Document {
    let scope = match (source, path) {
        (Source::SelectedLayer, Some(path)) => selected_layer(doc, path),
        (Source::AdjustmentComposite, Some(path)) => resolve_path(doc, path)
            .filter(|layer| layer.has_adjustment_content())
            .and_then(|_| stack_through(doc, path, true)),
        _ => None,
    };
    scope.unwrap_or_else(|| doc.clone())
}

/// The layer alone: its pixels and mask, without its opacity, fill, blend
/// mode, or clipping.
fn selected_layer(doc: &Document, path: &str) -> Option<Document> {
    let mut layer: Layer = resolve_path(doc, path)?.clone();
    layer.visible = true;
    layer.opacity = 255;
    layer.fill = 255;
    layer.blend = BlendMode::Normal;
    layer.blend_key = None;
    layer.clipping = false;
    let mut source = doc.clone();
    source.layers = LayerStack::from_layers(vec![layer]);
    Some(source)
}

/// The layers below `path` (and `path` itself with `include_self`), inside the
/// nearest isolated group that holds it. Pass-through groups keep their lower
/// siblings, including the partial group.
pub(in crate::cxxqt_object) fn stack_through(
    doc: &Document,
    path: &str,
    include_self: bool,
) -> Option<Document> {
    let indexes: Vec<usize> = path
        .split('/')
        .map(str::parse)
        .collect::<Result<_, _>>()
        .ok()?;
    let (_, ancestors) = indexes.split_last()?;
    let mut scope = doc.layers.as_slice();
    let mut branch = scope;
    let mut first_index = 0;
    for (depth, &index) in ancestors.iter().enumerate() {
        let group = branch.get(index)?;
        branch = group.children();
        if matches!(content_route(group), ContentRoute::IsolatedGroup) {
            scope = branch;
            first_index = depth + 1;
        }
    }
    let layers = prefix(scope, &indexes[first_index..], include_self)?;
    if layers.is_empty() {
        return None;
    }
    let mut source = doc.clone();
    source.layers = layers;
    Some(source)
}

fn prefix(layers: &[Layer], indexes: &[usize], include_self: bool) -> Option<LayerStack> {
    let (&index, children) = indexes.split_first()?;
    let end = if children.is_empty() && include_self {
        index + 1
    } else {
        index
    };
    let mut lower = layers.get(..end)?.to_vec();
    if !children.is_empty() {
        let mut group = layers.get(index)?.clone();
        let below = prefix(group.children(), children, include_self)?;
        if !below.is_empty() {
            *group.children_mut()? = below;
            lower.push(group);
        }
    }
    Some(LayerStack::from_layers(lower))
}
