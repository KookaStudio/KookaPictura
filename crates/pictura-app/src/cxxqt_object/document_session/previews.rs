//! The filter dialog's live preview.

use pictura_core::{Layer, PsdRect};
use rayon::prelude::*;
use std::sync::OnceLock;

/// The pre-filter pixels backing a live filter preview.
pub(in crate::cxxqt_object) struct FilterPreview {
    /// Panel path of the layer being previewed.
    pub(in crate::cxxqt_object) layer_path: String,
    /// What the preview overwrote.
    pub(in crate::cxxqt_object) baseline: PreviewBaseline,
    /// The layer's rect before the preview grew it by the filter's apron (#1208).
    pub(in crate::cxxqt_object) rect: PsdRect,
    pub(in crate::cxxqt_object) source: PreviewSource,
}

/// What a live layer preview shows. Filters and Image > Adjustments share the
/// session, but only adjustments pair the Info panel's values.
pub(in crate::cxxqt_object) enum PreviewSource {
    Filter,
    /// An adjustment over the whole layer.
    Adjustment,
    /// An adjustment over `section` only; the pixels outside it are not
    /// adjusted yet.
    AdjustmentSection {
        adjustment: Box<pictura_core::Adjustment>,
        section: PsdRect,
        ignore_selection: bool,
    },
}

/// What a filter preview overwrote, so the next one starts from the original.
pub(in crate::cxxqt_object) enum PreviewBaseline {
    /// The whole layer, before a whole-layer preview (sharing its planes).
    Layer(Box<Layer>),
    /// The pixels of `rect` (inside the layer) in each layer-sized channel,
    /// before a section preview, which writes nothing outside it. A copy of
    /// the section alone, so the live planes are written in place and never
    /// copied whole.
    Section {
        layer_rect: PsdRect,
        rect: PsdRect,
        planes: Vec<(i16, Vec<u8>)>,
        /// The whole original, once [`Self::cached_original`] rebuilt it.
        whole: OnceLock<Box<Layer>>,
    },
}

impl PreviewBaseline {
    /// Keep what a preview over `section` (the whole layer for `None`) is
    /// about to overwrite.
    pub(in crate::cxxqt_object) fn save(
        layer: &Layer,
        section: Option<pictura_core::PsdRect>,
    ) -> Self {
        let Some(rect) = section else {
            return Self::Layer(Box::new(layer.clone()));
        };
        let lrect = layer.rect;
        let lw = lrect.width() as usize;
        let full = lw * lrect.height() as usize;
        let (ox, oy) = (
            (rect.left - lrect.left) as usize,
            (rect.top - lrect.top) as usize,
        );
        let (cw, ch) = (rect.width() as usize, rect.height() as usize);
        let planes = layer
            .channels()
            .iter()
            .filter(|c| c.data.len() == full)
            .map(|c| {
                let mut saved = vec![0u8; cw * ch];
                if cw > 0 {
                    saved.par_chunks_mut(cw).enumerate().for_each(|(row, out)| {
                        let from = (oy + row) * lw + ox;
                        out.copy_from_slice(&c.data[from..from + cw]);
                    });
                }
                (c.id, saved)
            })
            .collect();
        Self::Section {
            layer_rect: lrect,
            rect,
            planes,
            whole: OnceLock::new(),
        }
    }

    /// Put the saved pixels back into `layer`; returns the rect restored.
    pub(in crate::cxxqt_object) fn restore(&self, layer: &mut Layer) -> pictura_core::PsdRect {
        let (layer_rect, rect, planes) = match self {
            Self::Layer(original) => {
                *layer = (**original).clone();
                return layer.rect;
            }
            Self::Section {
                layer_rect,
                rect,
                planes,
                ..
            } => (*layer_rect, *rect, planes),
        };
        let (cw, ch) = (rect.width() as usize, rect.height() as usize);
        if layer.rect != layer_rect || cw == 0 || ch == 0 {
            return rect;
        }
        let lw = layer_rect.width() as usize;
        let (ox, oy) = (
            (rect.left - layer_rect.left) as usize,
            (rect.top - layer_rect.top) as usize,
        );
        for (id, saved) in planes {
            let Some(channel) = layer.channels_mut().iter_mut().find(|c| c.id == *id) else {
                continue;
            };
            let rows = oy * lw..(oy + ch) * lw;
            channel.data.as_mut_slice()[rows]
                .par_chunks_mut(lw)
                .zip(saved.par_chunks(cw))
                .for_each(|(out, src)| out[ox..ox + cw].copy_from_slice(src));
        }
        rect
    }

    /// A layer that reads as the original at the document pixel `(x, y)`, given
    /// the live one. Restoring a section copies whole planes, so inside the
    /// layer it is reduced to that one pixel; valid for a layer of 8-bit planes
    /// whose appearance there depends on no neighbour.
    pub(in crate::cxxqt_object) fn original_pixel(
        &self,
        live: &Layer,
        x: i32,
        y: i32,
    ) -> Option<Layer> {
        let (layer_rect, section, planes) = match self {
            Self::Layer(original) => return Some((**original).clone()),
            Self::Section {
                layer_rect,
                rect,
                planes,
                ..
            } => (*layer_rect, *rect, planes),
        };
        let at = PsdRect {
            top: y,
            left: x,
            bottom: y + 1,
            right: x + 1,
        };
        if live.rect != layer_rect {
            return None;
        }
        if at.intersect(layer_rect).is_none() {
            return Some(live.clone());
        }
        let index = |r: PsdRect| (y - r.top) as usize * r.width() as usize + (x - r.left) as usize;
        let full = layer_rect.width() as usize * layer_rect.height() as usize;
        let in_section = at.intersect(section).is_some();
        let channels = live
            .channels()
            .iter()
            .map(|channel| {
                if channel.data.len() != full {
                    return Some(channel.clone());
                }
                let saved = planes
                    .iter()
                    .find(|(id, _)| in_section && *id == channel.id);
                let value = match saved {
                    Some((_, plane)) => plane.get(index(section)).copied(),
                    None => channel.data.sample(index(layer_rect)),
                }?;
                Some(pictura_core::Channel {
                    id: channel.id,
                    data: vec![value].into(),
                })
            })
            .collect::<Option<Vec<_>>>()?;
        let mut pixel = live.clone();
        pixel.rect = at;
        pixel.set_channels(channels);
        Some(pixel)
    }

    /// [`Self::original`], rebuilt once per baseline: the Info panel reads it
    /// for every readout and pointer move. `live` must be the layer the preview
    /// left, which holds for as long as its session does.
    pub(in crate::cxxqt_object) fn cached_original(&self, live: &Layer) -> &Layer {
        match self {
            Self::Layer(original) => original,
            Self::Section { whole, .. } => {
                whole.get_or_init(|| Box::new(self.original(live).into_owned()))
            }
        }
    }

    /// The layer as it was before the preview, given the live one.
    pub(in crate::cxxqt_object) fn original<'a>(
        &'a self,
        live: &'a Layer,
    ) -> std::borrow::Cow<'a, Layer> {
        match self {
            Self::Layer(original) => std::borrow::Cow::Borrowed(original.as_ref()),
            Self::Section { .. } => {
                let mut original = live.clone();
                self.restore(&mut original);
                std::borrow::Cow::Owned(original)
            }
        }
    }
}

/// A filter dialog's live preview: either on a layer's pixels or on a layer
/// mask's coverage.
///
/// The two are the same kind of session, so the slot holds one of them, never
/// both.
pub(in crate::cxxqt_object) enum FilterPreviewSession {
    QuickMask {
        original: Option<pictura_select::Selection>,
    },
    /// A preview on a layer's pixels, with the baseline it overwrote.
    Layer(FilterPreview),
    /// A preview on a mask's coverage, with the coverage it overwrote.
    Mask {
        /// The panel path of the layer whose mask is previewed.
        path: String,
        /// The owning layer before the preview, including retained native channels.
        original: Box<pictura_core::Layer>,
        /// Whether an Image > Adjustments command previews, not a filter.
        adjustment: bool,
    },
}
