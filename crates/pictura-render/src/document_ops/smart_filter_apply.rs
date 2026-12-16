//! Apply a Filter-menu filter, or a Filter Gallery stack, to a Smart Object as
//! a Smart Filter: the generic Pictura record is appended to the object's
//! chain and the compositor renders it live over the unfiltered source, so the
//! proxy pixels are never touched.

use pictura_codec::{FilterStep, FILTER_GALLERY_NAME, PICTURA_FILTER_ID};
use pictura_core::{Document, FilterMask, SmartFilter};

use crate::Adjustment;

use super::layer_ops::{resolve_path, resolve_path_mut};

/// The generic Smart Filter record for `steps`, named after the first step's
/// catalogue label (without its ellipsis), an adjustment step's menu title, or
/// "Filter Gallery" for a gallery stack. `None` when a step is not
/// smart-capable or its slots do not build.
pub fn smart_filter_record(steps: &[FilterStep], gallery: bool) -> Option<SmartFilter> {
    let first = steps.first()?;
    let name = if gallery {
        FILTER_GALLERY_NAME.to_string()
    } else if let Some(adjustment) = crate::adjustment_step(first) {
        match adjustment {
            Adjustment::Variations(_) => "Variations".to_string(),
            _ => crate::entry_of(adjustment.kind()?)?.title.to_string(),
        }
    } else {
        let spec = pictura_filters::catalogue::descriptor(&first.kind)?;
        spec.label.trim_end_matches('…').trim_end().to_string()
    };
    let filter = SmartFilter {
        filter_id: PICTURA_FILTER_ID,
        name,
        enabled: true,
        options: pictura_codec::encode_pictura_filter(steps, gallery).into(),
        ..Default::default()
    };
    crate::smart_filter::decode_smart_filter(&filter).map(|_| filter)
}

/// Append `filter` to the embedded Smart Object at `path`.
///
/// When the object has no filter mask and `selection` is given, the selection
/// becomes the mask and the mask is enabled; an existing mask is kept. Returns
/// `false` without mutating for a target that fails
/// [`crate::can_replace_smart_object_contents`] or a codec refusal (a legacy
/// placed layer).
pub fn apply_smart_filter(
    doc: &mut Document,
    path: &str,
    filter: SmartFilter,
    selection: Option<FilterMask>,
) -> bool {
    if !crate::can_replace_smart_object_contents(doc, path) {
        return false;
    }
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    if pictura_codec::append_smart_filter(layer, filter).is_err() {
        return false;
    }
    let Some(so) = layer.smart_object() else {
        return false;
    };
    if so.filter_mask.is_none() {
        if let Some(mask) = selection {
            pictura_codec::edit_layer(layer, |parts| {
                parts.smart_object.as_mut().expect("checked").filter_mask = Some(mask);
            });
            let _ = pictura_codec::set_filter_mask_enabled(layer, true);
        }
    }
    true
}

/// The pixels a filter inserted at `upto` in the chain of the embedded Smart
/// Object at `path` would see: the rendered source with the enabled filters
/// before `upto` applied (all of them when `upto` is past the end), as a
/// straight-alpha planar RGBA buffer. A dialog that renders its own preview
/// reads this, so it never filters the baked proxy. `None` for a target that
/// is not an embedded Smart Object or has no area.
pub fn smart_chain_input(
    doc: &Document,
    path: &str,
    upto: usize,
) -> Option<pictura_core::PixelBuffer> {
    let source = crate::smart_source_buffer(doc, path)?;
    let so = resolve_path(doc, path)?.smart_object()?;
    let below = &so.smart_filters[..upto.min(so.smart_filters.len())];
    Some(crate::apply_smart_filter_chain_in_mode(
        &source,
        below,
        so.smart_filters_enabled,
        doc.document_color_mode().into(),
    ))
}

/// Replace the Smart Filter at `index` on the embedded Smart Object at `path`
/// with `filter`, keeping its position and enable flag (an edit of an applied
/// filter). The filter mask is left alone. `false` without mutating for an
/// ineligible target or an out-of-range index.
pub fn replace_smart_filter_at(
    doc: &mut Document,
    path: &str,
    index: usize,
    filter: SmartFilter,
) -> bool {
    if !crate::can_replace_smart_object_contents(doc, path) {
        return false;
    }
    resolve_path_mut(doc, path)
        .is_some_and(|layer| pictura_codec::replace_smart_filter(layer, index, filter).is_ok())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::document_ops::layer_ops::resolve_path;
    use pictura_core::{BitDepth, Channel, ColorMode, Layer, LayerBlock, PsdRect, SmartObjectKind};

    fn gradient_layer() -> Layer {
        let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "Layer".into(),
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 8,
                right: 8,
            },
            ..Default::default()
        });
        for id in 0..3i16 {
            let data: Vec<u8> = (0..64)
                .map(|i| ((i % 8) * 30 + (i / 8) * (id as usize + 1) * 3) as u8)
                .collect();
            layer.channels_mut().push(Channel {
                id,
                data: data.into(),
            });
        }
        layer
    }

    fn smart_doc() -> Document {
        let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![gradient_layer()]);
        assert!(crate::convert_to_smart_object(&mut doc, "0"));
        doc
    }

    fn blur(radius: f64) -> SmartFilter {
        smart_filter_record(
            &[FilterStep {
                kind: "gaussian-blur".into(),
                slots: vec![radius],
                ..Default::default()
            }],
            false,
        )
        .expect("record")
    }

    fn left_half() -> FilterMask {
        let data: Vec<u8> = (0..64).map(|i| if i % 8 < 4 { 255 } else { 0 }).collect();
        FilterMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 8,
                right: 8,
            },
            data: data.into(),
        }
    }

    fn channels(doc: &Document) -> Vec<Vec<u8>> {
        doc.layers[0]
            .channels()
            .iter()
            .map(|c| c.data.to_vec())
            .collect()
    }

    fn so(doc: &Document) -> &pictura_core::SmartObject {
        resolve_path(doc, "0")
            .and_then(|l| l.smart_object())
            .expect("smart object")
    }

    #[test]
    fn apply_appends_and_keeps_proxy() {
        let mut doc = smart_doc();
        let before = channels(&doc);
        let plain = crate::composite_rgba(&doc);
        assert_eq!(blur(2.0).name, "Gaussian Blur");
        assert!(apply_smart_filter(&mut doc, "0", blur(2.0), None));
        assert!(apply_smart_filter(&mut doc, "0", blur(2.0), None));
        assert_eq!(so(&doc).smart_filters.len(), 2, "appended, not replaced");
        assert_eq!(channels(&doc), before, "the proxy is untouched");
        assert_ne!(
            crate::composite_rgba(&doc).data,
            plain.data,
            "the blur shows"
        );
    }

    #[test]
    fn selection_becomes_mask() {
        let mut doc = smart_doc();
        assert!(apply_smart_filter(
            &mut doc,
            "0",
            blur(2.0),
            Some(left_half())
        ));
        let so = so(&doc);
        assert!(so.filter_mask_enabled);
        assert_eq!(
            so.filter_mask.as_ref().unwrap().data.to_vec(),
            left_half().data.to_vec()
        );
    }

    #[test]
    fn existing_mask_kept() {
        let mut doc = smart_doc();
        assert!(apply_smart_filter(
            &mut doc,
            "0",
            blur(1.0),
            Some(left_half())
        ));
        let mut other = left_half();
        other.data = vec![7u8; 64].into();
        assert!(apply_smart_filter(&mut doc, "0", blur(2.0), Some(other)));
        assert_eq!(
            so(&doc).filter_mask.as_ref().unwrap().data.to_vec(),
            left_half().data.to_vec()
        );
    }

    #[test]
    fn no_selection_no_mask() {
        let mut doc = smart_doc();
        assert!(apply_smart_filter(&mut doc, "0", blur(2.0), None));
        assert!(so(&doc).filter_mask.is_none());
    }

    #[test]
    fn refuses_ineligible() {
        let mut missing = smart_doc();
        assert!(!apply_smart_filter(&mut missing, "9", blur(2.0), None));

        let mut raster = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
        raster.layers = pictura_core::LayerStack::from_layers(vec![gradient_layer()]);
        assert!(!apply_smart_filter(&mut raster, "0", blur(2.0), None));

        let mut linked = smart_doc();
        pictura_codec::edit_layer(linked.layers[0].as_mut(), |parts| {
            parts.smart_object.as_mut().unwrap().kind = SmartObjectKind::External
        });
        assert!(!apply_smart_filter(&mut linked, "0", blur(2.0), None));
        assert!(so(&linked).smart_filters.is_empty());

        let mut legacy = smart_doc();
        pictura_codec::edit_layer(legacy.layers[0].as_mut(), |parts| {
            parts
                .extra_blocks
                .retain(|b| &b.key != b"SoLd" && &b.key != b"SoLE")
        });
        pictura_codec::edit_layer(legacy.layers[0].as_mut(), |parts| {
            parts.extra_blocks.push(LayerBlock {
                key: *b"PlLd",
                data: vec![0; 8].into(),
            })
        });
        assert!(!apply_smart_filter(&mut legacy, "0", blur(2.0), None));
        assert!(so(&legacy).smart_filters.is_empty());

        assert!(
            smart_filter_record(
                &[FilterStep {
                    kind: "liquify".into(),
                    slots: Vec::new(),
                    ..Default::default()
                }],
                false,
            )
            .is_none(),
            "an excluded kind makes no record"
        );
    }

    #[test]
    fn save_reopen_keeps_filters_and_mask() {
        let mut doc = smart_doc();
        assert!(apply_smart_filter(
            &mut doc,
            "0",
            blur(2.0),
            Some(left_half())
        ));
        let emboss = smart_filter_record(
            &[FilterStep {
                kind: "emboss".into(),
                slots: pictura_filters::catalogue::descriptor("emboss")
                    .unwrap()
                    .defaults(),
                ..Default::default()
            }],
            false,
        )
        .expect("record");
        assert!(apply_smart_filter(&mut doc, "0", emboss, None));
        let before = crate::composite_rgba(&doc);

        let back = pictura_codec::read_psd(&pictura_codec::write_psd(&doc).expect("writes"))
            .expect("reads");
        let (a, b) = (so(&doc), so(&back));
        assert_eq!(b.smart_filters.len(), 2);
        for (x, y) in a.smart_filters.iter().zip(&b.smart_filters) {
            assert_eq!(
                (x.filter_id, &x.name, &x.options),
                (y.filter_id, &y.name, &y.options)
            );
        }
        assert!(b.filter_mask_enabled);
        assert_eq!(
            b.filter_mask.as_ref().map(|m| m.data.to_vec()),
            a.filter_mask.as_ref().map(|m| m.data.to_vec())
        );
        assert_eq!(crate::composite_rgba(&back).data, before.data);
    }

    #[test]
    fn replace_at_index_keeps_order() {
        let mut doc = smart_doc();
        assert!(apply_smart_filter(&mut doc, "0", blur(1.0), None));
        assert!(apply_smart_filter(&mut doc, "0", blur(2.0), None));
        let emboss = smart_filter_record(
            &[FilterStep {
                kind: "emboss".into(),
                slots: pictura_filters::catalogue::descriptor("emboss")
                    .unwrap()
                    .defaults(),
                ..Default::default()
            }],
            false,
        )
        .expect("record");
        assert!(!replace_smart_filter_at(&mut doc, "0", 9, emboss.clone()));
        assert!(replace_smart_filter_at(&mut doc, "0", 0, emboss.clone()));
        let filters = &so(&doc).smart_filters;
        assert_eq!(filters.len(), 2);
        assert_eq!(filters[0].options, emboss.options);
        assert_eq!(filters[1].options, blur(2.0).options);
    }

    #[test]
    fn smart_chain_input_applies_filters_below() {
        let mut doc = smart_doc();
        let source = crate::smart_source_buffer(&doc, "0").expect("source");
        assert!(apply_smart_filter(&mut doc, "0", blur(2.0), None));
        let below = smart_chain_input(&doc, "0", 0).expect("input");
        assert_eq!(below.data, source.data, "nothing below index 0");
        let above = smart_chain_input(&doc, "0", 1).expect("input");
        assert_ne!(above.data, source.data, "the blur below the end applies");
        assert_eq!(smart_chain_input(&doc, "0", 9).unwrap().data, above.data);
        assert!(smart_chain_input(&doc, "9", 0).is_none());
    }

    #[test]
    fn awa_smart_record_carries_its_constraints() {
        use pictura_filters::{AwaConstraint, AwaOrientation, Filter};
        let constraint = AwaConstraint {
            points: vec![[0.1, 0.2], [0.9, 0.3]],
            polygon: false,
            orientation: AwaOrientation::Vertical,
        };
        let mut slots = pictura_filters::catalogue::descriptor("adaptive-wide-angle")
            .unwrap()
            .defaults();
        // Perspective at a short focal length bends the frame enough for a
        // constraint to move pixels.
        slots[0] = 1.0;
        slots[2] = 12.0;
        slots[3] = 1.0;
        let record = |resources: Vec<Vec<f64>>| {
            smart_filter_record(
                &[FilterStep {
                    kind: "adaptive-wide-angle".into(),
                    slots: slots.clone(),
                    resources,
                }],
                false,
            )
            .expect("record")
        };
        let with = record(vec![constraint.to_record()]);
        assert_eq!(with.name, "Adaptive Wide Angle");
        let Some(crate::SmartFilterOp::Filters(filters)) = crate::decode_smart_filter(&with) else {
            panic!("the record decodes to a generic op");
        };
        let [Filter::AdaptiveWideAngle { params }] = filters.as_slice() else {
            panic!("one Adaptive Wide Angle filter");
        };
        assert_eq!(
            params.constraints.as_slice(),
            std::slice::from_ref(&constraint)
        );

        let mut base = pictura_core::PixelBuffer::new(96, 64, 4);
        let n = base.pixel_count();
        for i in 0..n {
            let (x, y) = (i % 96, i / 96);
            base.data[i] = (x * 255 / 96) as u8;
            base.data[n + i] = (y * 255 / 64) as u8;
            base.data[2 * n + i] = if (x + y) / 6 % 2 == 0 { 30 } else { 220 };
            base.data[3 * n + i] = 255;
        }
        let constrained = crate::apply_smart_filter_chain(&base, &[with], true);
        let plain = crate::apply_smart_filter_chain(&base, &[record(Vec::new())], true);
        assert_ne!(
            constrained.data, plain.data,
            "the stored constraint renders"
        );
    }
}
