//! Active-layer metadata for the Info panel: channel labels and the layer's
//! own pixel sample at document coordinates.

use super::PictureView;
use crate::cxxqt_object::helpers_composite::layer_pixel;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_core::{ColorMode, Document};

pub(super) fn layer_channel_names(view: &PictureView, path: &QString) -> QStringList {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QStringList::default();
    };
    layer_channel_labels(doc, &path.to_string())
        .into_iter()
        .map(QString::from)
        .collect()
}

pub(super) fn layer_channel_labels(doc: &Document, path: &str) -> Vec<String> {
    let Some(layer) = pictura_render::resolve_path(doc, path) else {
        return Vec::new();
    };
    let mut ids: Vec<i16> = layer.channels().iter().map(|c| c.id).collect();
    ids.sort_by_key(|&id| {
        if id >= 0 {
            (0, id)
        } else {
            match id {
                -1 => (1, -1),
                -2 => (2, -2),
                -3 => (3, -3),
                _ => (4, id),
            }
        }
    });
    ids.dedup();
    let mut labels: Vec<String> = Vec::new();
    let mut push = |label: String| {
        if !labels.contains(&label) {
            labels.push(label);
        }
    };
    for id in ids {
        let label = match id {
            0 if doc.mode == ColorMode::Grayscale => "Gray".to_string(),
            0 => "R".to_string(),
            1 => "G".to_string(),
            2 => "B".to_string(),
            -1 => "A".to_string(),
            -2 => "Mask".to_string(),
            -3 => "Real Mask".to_string(),
            other => format!("Channel {other}"),
        };
        push(label);
    }
    if layer.mask.is_some() {
        push("Mask".to_string());
    }
    if layer.vector_mask.is_some() {
        push("Vector Mask".to_string());
    }
    labels
}

pub(super) fn layer_pixel_at(view: &PictureView, path: &QString, x: i32, y: i32) -> Vec<i32> {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    match layer_pixel_rgba(doc, &path.to_string(), x, y) {
        Some(pixel) => pixel.into_iter().map(i32::from).collect(),
        None => Vec::new(),
    }
}

pub(super) fn layer_pixel_rgba(doc: &Document, path: &str, x: i32, y: i32) -> Option<[u8; 4]> {
    let layer = pictura_render::resolve_path(doc, path)?;
    let lx = i64::from(x) - i64::from(layer.rect.left);
    let ly = i64::from(y) - i64::from(layer.rect.top);
    if lx < 0 || ly < 0 {
        return None;
    }
    let lx = u32::try_from(lx).ok()?;
    let ly = u32::try_from(ly).ok()?;
    layer_pixel(layer, lx, ly)
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{BitDepth, Channel, LayerMask, Plane, PsdRect};

    fn doc_with_layer() -> Document {
        let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        let rect = PsdRect {
            top: 1,
            left: 2,
            bottom: 3,
            right: 4,
        };
        let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "Px".into(),
            rect,
            channels: vec![
                Channel {
                    id: 0,
                    data: vec![10; 4].into(),
                },
                Channel {
                    id: 1,
                    data: vec![20; 4].into(),
                },
                Channel {
                    id: 2,
                    data: vec![30; 4].into(),
                },
                Channel {
                    id: -1,
                    data: vec![40; 4].into(),
                },
            ],
            mask: Some(LayerMask {
                rect,
                default_color: 0,
                disabled: false,
                flags: 0,
                data: None,
                extra: Plane::default(),
                density: 255,
                feather_bits: 0,
            }),
            ..Default::default()
        });
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        doc
    }

    #[test]
    fn layer_channel_labels_cover_colour_alpha_and_masks() {
        let doc = doc_with_layer();
        assert_eq!(
            layer_channel_labels(&doc, "0"),
            vec!["R", "G", "B", "A", "Mask"]
        );
        assert!(layer_channel_labels(&doc, "missing").is_empty());
    }

    #[test]
    fn layer_pixel_at_reads_inside_and_rejects_outside() {
        let doc = doc_with_layer();
        assert_eq!(layer_pixel_rgba(&doc, "0", 2, 1), Some([10, 20, 30, 40]));
        assert_eq!(layer_pixel_rgba(&doc, "0", 1, 1), None);
        assert_eq!(layer_pixel_rgba(&doc, "0", 4, 1), None);
        assert_eq!(layer_pixel_rgba(&doc, "missing", 2, 1), None);
    }
}
