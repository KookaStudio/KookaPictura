//! Puppet Warp target eligibility and source snapshots.

use super::surface::{
    dimensions, eight_source, linked_mask_source, mask_source, native_source, Pixels,
};
use crate::cxxqt_object::paths::ActivePath;
use crate::cxxqt_object::qobject::PictureView;
use crate::cxxqt_object::state::PictureViewRust;
use cxx_qt::CxxQtType;
use pictura_core::memory::{governor, Reservation};
use pictura_core::{
    BitDepth, ColorMode, Document, Layer, LayerKind, LockFlags, PixelBuffer, PsdRect, VectorMask,
};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum TargetKind {
    Color,
    RasterMask,
    VectorMask,
    SmartObject,
}

#[derive(PartialEq, Eq)]
pub(super) struct Binding {
    pub(super) path: String,
    pub(super) kind: TargetKind,
    pub(super) depth: BitDepth,
    pub(super) mask_default: Option<u8>,
    pub(super) linked_mask_default: Option<u8>,
    pub(super) rect: PsdRect,
    pub(super) document: u64,
    pub(super) revision: u64,
    pub(super) selection_revision: u64,
}

pub(super) struct Snapshot {
    pub(super) owner: usize,
    pub(super) binding: Binding,
    pub(super) pixels: Option<Pixels>,
    pub(super) vector: Option<VectorMask>,
    pub(super) linked_mask: Option<PixelBuffer<u8>>,
    pub(super) linked_mask_density: Option<u8>,
    pub(super) _memory: Reservation<'static>,
}

impl Snapshot {
    pub(super) fn size(&self) -> (u32, u32) {
        self.pixels.as_ref().map_or_else(
            || dimensions(self.binding.rect).unwrap_or((0, 0)),
            |pixels| (pixels.width(), pixels.height()),
        )
    }
}

fn has_real_mask(layer: &Layer) -> bool {
    layer.raw_channels().iter().any(|channel| channel.id == -3)
        || layer.channels().iter().any(|channel| channel.id == -3)
        || layer
            .source_channels
            .as_ref()
            .is_some_and(|store| store.planes.iter().any(|(id, _)| *id == -3))
}

fn valid_native_store(doc: &Document, layer: &Layer, depth: BitDepth) -> bool {
    let Some(store) = layer.source_channels.as_ref() else {
        return false;
    };
    if store.depth != depth || store.rect != layer.rect {
        return false;
    }
    let colors = if doc.mode == ColorMode::Rgb { 3 } else { 1 };
    let (w, h) = match dimensions(layer.rect) {
        Some(size) => size,
        None => return false,
    };
    let count = w as usize * h as usize;
    let allowed = |id: i16| id == -1 || id == -2 || (0..colors).contains(&id);
    if store.planes.iter().any(|(id, _)| !allowed(*id)) {
        return false;
    }
    if layer
        .raw_channels()
        .iter()
        .any(|channel| !allowed(channel.id))
    {
        return false;
    }
    if (0..colors).any(|id| {
        store
            .planes
            .iter()
            .filter(|(plane, _)| *plane == id)
            .count()
            != 1
    }) {
        return false;
    }
    store
        .planes
        .iter()
        .all(|(_, samples)| samples.len() == count)
}

fn linked_rect(layer: &Layer, rect: PsdRect) -> Option<(PsdRect, u8)> {
    let mask = layer.mask.as_ref()?;
    let (w, h) = dimensions(mask.rect)?;
    if mask.data.as_ref()?.len() != w as usize * h as usize {
        return None;
    }
    Some((
        PsdRect {
            left: rect.left.min(mask.rect.left),
            top: rect.top.min(mask.rect.top),
            right: rect.right.max(mask.rect.right),
            bottom: rect.bottom.max(mask.rect.bottom),
        },
        mask.default_color,
    ))
}

pub(super) fn target(rust: &PictureViewRust) -> Option<(Binding, &Layer)> {
    if rust.session.read_only()
        || rust.session.quick_mask.active
        || rust.session.selection.is_some()
        || rust.session.pending_previews.any()
        || rust.has_active_session()
    {
        return None;
    }
    let doc = rust.session.doc.as_ref()?;
    let depth = doc.source.depth().unwrap_or(doc.depth);
    if !matches!(
        depth,
        BitDepth::Eight | BitDepth::Sixteen | BitDepth::ThirtyTwo
    ) || !matches!(doc.mode, ColorMode::Rgb | ColorMode::Grayscale)
        || !matches!(
            doc.source.mode().unwrap_or(doc.mode),
            ColorMode::Rgb | ColorMode::Grayscale
        )
    {
        return None;
    }
    let path = rust.layer_target.single()?;
    let layer = pictura_render::resolve_path(doc, path)?;
    if layer.background
        || !pictura_render::is_visible_in_panel(doc, path)
        || layer.lock.contains(LockFlags::PIXELS | LockFlags::POSITION)
        || rust.session.link_sets.contains_key(path)
        || !matches!(layer.kind(), LayerKind::Pixel | LayerKind::SmartObject)
    {
        return None;
    }
    let mask_target = rust.layers.edit_target().as_deref() == Some(path);
    let vector_target = !mask_target
        && rust.paths.active() == ActivePath::VectorMask
        && layer.vector_mask.is_some();
    let mut binding = Binding {
        path: path.to_owned(),
        kind: TargetKind::Color,
        depth,
        mask_default: None,
        linked_mask_default: None,
        rect: layer.rect,
        document: rust.session.document_generation,
        revision: rust.session.content_revision,
        selection_revision: rust.session.selection_revision,
    };
    if mask_target {
        let mask = layer.mask.as_ref()?;
        if has_real_mask(layer) {
            return None;
        }
        let (w, h) = dimensions(mask.rect)?;
        if mask.data.as_ref()?.len() != w as usize * h as usize {
            return None;
        }
        binding.kind = TargetKind::RasterMask;
        binding.rect = mask.rect;
        binding.mask_default = Some(mask.default_color);
        return Some((binding, layer));
    }
    if vector_target {
        dimensions(layer.rect)?;
        binding.kind = TargetKind::VectorMask;
        return Some((binding, layer));
    }
    if layer.kind() == LayerKind::SmartObject {
        let object = layer.smart_object()?;
        if !object.smart_filters_enabled
            || !pictura_render::can_replace_smart_object_contents(doc, path)
        {
            return None;
        }
        dimensions(layer.rect)?;
        binding.kind = TargetKind::SmartObject;
        return Some((binding, layer));
    }
    if layer.kind() != LayerKind::Pixel
        || layer.pixel_data_irrelevant
        || layer.lock.contains(LockFlags::TRANSPARENCY)
        || layer.vector_mask.is_some()
    {
        return None;
    }
    if depth == BitDepth::Eight {
        let (w, h) = dimensions(layer.rect)?;
        let n = w as usize * h as usize;
        let colors = if doc.mode == ColorMode::Rgb { 3 } else { 1 };
        let valid_id = |id| id == -2 || (-1..colors).contains(&id);
        if layer.raw_channels().iter().any(|c| !valid_id(c.id))
            || layer.channels().iter().any(|c| !valid_id(c.id))
            || (0..colors).any(|id| {
                layer
                    .channels()
                    .iter()
                    .filter(|c| c.id == id && c.data.len() == n)
                    .count()
                    != 1
            })
            || layer.channels().iter().filter(|c| c.id == -1).count() > 1
            || layer
                .channels()
                .iter()
                .any(|c| c.id == -1 && c.data.len() != n)
        {
            return None;
        }
    } else if !valid_native_store(doc, layer, depth) {
        return None;
    }
    if pictura_render::layer_mask_linked(doc, path) {
        let (rect, default) = linked_rect(layer, layer.rect)?;
        dimensions(rect)?;
        binding.rect = rect;
        binding.linked_mask_default = Some(default);
    }
    Some((binding, layer))
}

fn linked_mask_density(binding: &Binding, layer: &Layer) -> Option<u8> {
    binding.linked_mask_default.and_then(|_| {
        layer
            .mask
            .as_ref()
            .filter(|mask| !mask.disabled)
            .map(|mask| mask.density)
    })
}

pub(super) type Source = (Option<Pixels>, Option<PixelBuffer<u8>>, Option<VectorMask>);

pub(super) fn source_pixels(binding: &Binding, layer: &Layer, doc: &Document) -> Option<Source> {
    match binding.kind {
        TargetKind::RasterMask => {
            let pixels = mask_source(layer.mask.as_ref()?, binding.rect)?;
            Some((Some(pixels), None, None))
        }
        TargetKind::VectorMask => Some((None, None, layer.vector_mask.clone())),
        TargetKind::SmartObject => {
            let count = layer.smart_object()?.smart_filters.len();
            let buffer = pictura_render::smart_chain_input(doc, &binding.path, count)?;
            let ids = (0..3i16).chain([-1]).collect();
            Some((Some(Pixels::Eight { buffer, ids }), None, None))
        }
        TargetKind::Color => {
            let pixels = if binding.depth == BitDepth::Eight {
                eight_source(layer, binding.rect)?
            } else {
                native_source(doc.mode, binding.depth, layer, binding.rect)?
            };
            let linked = match binding.linked_mask_default {
                Some(_) => Some(linked_mask_source(layer.mask.as_ref()?, binding.rect)?),
                None => None,
            };
            Some((Some(pixels), linked, None))
        }
    }
}

pub(super) fn snapshot(view: &PictureView) -> Option<Snapshot> {
    let rust = view.rust();
    let (binding, layer) = target(rust)?;
    let (width, height) = dimensions(binding.rect)?;
    let bytes = u64::from(width) * u64::from(height) * 20;
    let memory = governor().reserve(bytes, "Puppet Warp source").ok()?;
    let (pixels, linked_mask, vector) = source_pixels(&binding, layer, rust.session.doc.as_ref()?)?;
    let linked_mask_density = linked_mask_density(&binding, layer);
    Some(Snapshot {
        owner: std::ptr::from_ref(view).addr(),
        binding,
        pixels,
        vector,
        linked_mask,
        linked_mask_density,
        _memory: memory,
    })
}

pub(super) fn puppet_warp_available(view: &PictureView) -> bool {
    target(view.rust()).is_some()
}
