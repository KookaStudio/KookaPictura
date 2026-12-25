//! The approximate Gallery preview of a Smart Object too large to stage: the
//! pending stack on ready display pixels. The view captures the pixels; a
//! preview worker filters them.

use cxx_qt_lib::{QList, QString, QStringList};
use pictura_core::{
    BitDepth, BlendMode, ColorMode, Document, Knockout, PixelBuffer, PsdRect, SmartObjectKind,
};
use pictura_filters::{catalogue, Filter};

use super::super::state::PictureViewRust;
use super::imp::rgba_to_buffer;
use super::{resolve_stack, scaled_stack_params};

const MAX_EFFECTS: usize = 16;
const MAX_PIXEL_PASSES: usize = 2 * 1024 * 1024;

pub(super) struct ReadyPreview {
    input: PixelBuffer,
    filters: Vec<Filter>,
}

impl ReadyPreview {
    pub(super) fn capture(
        rust: &PictureViewRust,
        kinds: &QStringList,
        params: &QList<f64>,
    ) -> Option<Self> {
        let doc = rust.session.doc.as_ref()?;
        let path = rust.layer_target.single()?;
        let kinds_list = QList::<QString>::from(kinds);
        let count = usize::try_from(kinds_list.len()).ok()?;
        if count > MAX_EFFECTS
            || super::super::hit_testing::mask_editing(rust)
            || rust.modal_transform_blocks_edit()
        {
            return None;
        }
        let whole = gallery_proxy_target(doc, path, rust.session.selection.is_some())?;
        // The full mip keeps filters with position-dependent kernels anchored when
        // the viewport moves. A cache miss here cannot request more display tiles.
        let (crop, scale) = rust.ready_gallery_crop(whole)?;
        let pixels = crop.width() as usize * crop.height() as usize;
        if !gallery_proxy_work_allowed(pixels, count)
            || crop
                .data()
                .as_chunks::<4>()
                .0
                .iter()
                .any(|pixel| pixel[3] != 255)
            || kinds_list.iter().any(|kind| {
                let kind = kind.to_string();
                !catalogue::descriptor(&kind).is_some_and(|spec| spec.gallery.is_some())
                    || !catalogue::smart_capable(&kind)
            })
        {
            return None;
        }
        Some(Self {
            input: rgba_to_buffer(crop.data(), crop.width(), crop.height())?,
            filters: resolve_stack(kinds, &scaled_stack_params(kinds, params, scale))?,
        })
    }

    pub(super) fn render(self) -> Option<PixelBuffer> {
        if self.filters.is_empty() {
            return Some(self.input);
        }
        pictura_render::apply_smart_filter_steps(&self.input, &self.filters)
    }
}

fn gallery_proxy_work_allowed(pixels: usize, effects: usize) -> bool {
    effects <= MAX_EFFECTS
        && pixels
            .checked_mul(effects)
            .is_some_and(|passes| passes <= MAX_PIXEL_PASSES)
}

fn gallery_proxy_target(doc: &Document, path: &str, has_selection: bool) -> Option<PsdRect> {
    if has_selection || doc.mode != ColorMode::Rgb || doc.depth != BitDepth::Eight {
        return None;
    }
    let target = pictura_render::resolve_path(doc, path)?;
    let mut visible = doc.layers.iter().filter(|layer| layer.visible);
    let whole = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    if !std::ptr::eq(visible.next()?, target)
        || visible.next().is_some()
        || target.rect != whole
        || target.blend != BlendMode::Normal
        || target.opacity != 255
        || target.fill != 255
        || target.clipping
        || target.knockout != Knockout::None
        || target.mask.is_some()
        || target.vector_mask.is_some()
        || target.blend_if.is_some()
        || !target.blending_ranges.is_empty()
        || !target.restricted_channels.is_empty()
        || pictura_render::has_layer_style(target)
    {
        return None;
    }
    let object = target.smart_object()?;
    if object.kind != SmartObjectKind::Embedded
        || object
            .payload_plane()
            .is_none_or(|payload| payload.is_empty())
        || !object.smart_filters_enabled
        || object.stack_mode.is_some()
        || pictura_render::filter_mask_limits_coverage(object)
        || !pictura_codec::can_bake_smart_filter_blending(object)
        || object
            .smart_filters
            .iter()
            .any(|filter| filter.enabled && pictura_render::decode_smart_filter(filter).is_none())
    {
        return None;
    }
    Some(whole)
}

#[cfg(test)]
mod tests {
    use std::sync::Arc;

    use pictura_core::{FilterMask, Layer, LayerContent, LayerStack, SmartFilter, SmartObject};

    use super::*;

    #[test]
    fn gallery_proxy_refuses_unsafe_context() {
        let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
        let mut object = SmartObject::default().with_payload(vec![1]);
        object.kind = SmartObjectKind::Embedded;
        let mut layer = Layer::new(LayerContent::SmartObject(Arc::new(object)));
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        };
        layer.rect = whole;
        doc.layers = LayerStack::from_layers(vec![layer]);
        assert_eq!(gallery_proxy_target(&doc, "0", false), Some(whole));
        // The white mask every new Smart Filter gets hides nothing (#1000).
        pictura_codec::edit_layer(&mut doc.layers[0], |parts| {
            let object = parts.smart_object.as_mut().unwrap();
            object.filter_mask = Some(FilterMask {
                rect: PsdRect {
                    top: 0,
                    left: 0,
                    bottom: 1,
                    right: 1,
                },
                data: vec![255].into(),
            });
            object.filter_mask_enabled = true;
            object.filter_mask_extend_with_white = true;
        });
        assert_eq!(gallery_proxy_target(&doc, "0", false), Some(whole));
        assert_eq!(gallery_proxy_target(&doc, "0", true), None);

        doc.layers[0].blend = BlendMode::Multiply;
        assert_eq!(gallery_proxy_target(&doc, "0", false), None);
        doc.layers[0].blend = BlendMode::Normal;
        pictura_codec::edit_layer(&mut doc.layers[0], |parts| {
            let object = parts.smart_object.as_mut().unwrap();
            object.filter_mask = Some(FilterMask {
                rect: whole,
                data: vec![128; 64].into(),
            });
            object.filter_mask_enabled = true;
        });
        assert_eq!(gallery_proxy_target(&doc, "0", false), None);

        pictura_codec::edit_layer(&mut doc.layers[0], |parts| {
            let object = parts.smart_object.as_mut().unwrap();
            object.filter_mask_enabled = false;
            object.smart_filters.push(SmartFilter {
                filter_id: -1,
                enabled: true,
                ..Default::default()
            });
        });
        assert_eq!(gallery_proxy_target(&doc, "0", false), None);
    }

    #[test]
    fn gallery_proxy_caps_stack_work() {
        assert!(gallery_proxy_work_allowed(512 * 512, 8));
        assert!(!gallery_proxy_work_allowed(512 * 512, 9));
        assert!(!gallery_proxy_work_allowed(1, MAX_EFFECTS + 1));
    }
}
