use pictura_codec::preset_library::{
    encode_native, Kind, Library, Payload, Preset, Shape, ShapeMetadata,
};
use pictura_core::path::VectorPath;

fn exact_bounds(path: &VectorPath) -> Option<(f64, f64, f64, f64)> {
    let mut bounds = (
        f64::INFINITY,
        f64::INFINITY,
        f64::NEG_INFINITY,
        f64::NEG_INFINITY,
    );
    let mut include = |x: f64, y: f64| -> Option<()> {
        if !x.is_finite() || !y.is_finite() {
            return None;
        }
        bounds = (
            bounds.0.min(x),
            bounds.1.min(y),
            bounds.2.max(x),
            bounds.3.max(y),
        );
        Some(())
    };
    for subpath in &path.subpaths {
        for point in &subpath.points {
            include(point.anchor.0, point.anchor.1)?;
        }
        for i in 0..subpath.segment_count() {
            let q = subpath.segment(i)?;
            if q.iter().any(|(x, y)| !x.is_finite() || !y.is_finite()) {
                return None;
            }
            for axis in 0..2 {
                let p = q.map(|v| if axis == 0 { v.0 } else { v.1 });
                let a = -p[0] + 3.0 * p[1] - 3.0 * p[2] + p[3];
                let b = 2.0 * (p[0] - 2.0 * p[1] + p[2]);
                let c = p[1] - p[0];
                let mut roots = [f64::NAN; 2];
                let tolerance = 16.0 * f64::EPSILON * a.abs().max(b.abs()).max(c.abs());
                if a.abs() <= tolerance {
                    if b.abs() > tolerance {
                        roots[0] = -c / b;
                    }
                } else {
                    let d = b * b - 4.0 * a * c;
                    if d >= 0.0 {
                        roots = [(-b - d.sqrt()) / (2.0 * a), (-b + d.sqrt()) / (2.0 * a)];
                    }
                }
                for t in roots {
                    if !(0.0..1.0).contains(&t) {
                        continue;
                    }
                    let u = 1.0 - t;
                    let value = |axis: usize| {
                        let v = q.map(|point| if axis == 0 { point.0 } else { point.1 });
                        u * u * u * v[0]
                            + 3.0 * u * u * t * v[1]
                            + 3.0 * u * t * t * v[2]
                            + t * t * t * v[3]
                    };
                    include(value(0), value(1))?;
                }
            }
        }
    }
    (bounds.0.is_finite() && bounds.1.is_finite()).then_some(bounds)
}

fn encode_custom_shape(path: &VectorPath, name: &str) -> Option<Vec<u8>> {
    if path.initial_fill == Some(true) || path.subpaths.is_empty() || name.trim().is_empty() {
        return None;
    }
    let (left, top, right, bottom) = exact_bounds(path)?;
    let (width, height) = (right - left, bottom - top);
    if !width.is_finite()
        || !height.is_finite()
        || width <= 0.0
        || height <= 0.0
        || width.ceil() > f64::from(i32::MAX)
        || height.ceil() > f64::from(i32::MAX)
    {
        return None;
    }
    let (w, h) = (width.ceil() as u32, height.ceil() as u32);
    let mut subpaths = path.subpaths.clone();
    for subpath in &mut subpaths {
        subpath.transform([
            f64::from(w) / width,
            0.0,
            0.0,
            f64::from(h) / height,
            -left * f64::from(w) / width,
            -top * f64::from(h) / height,
        ]);
    }
    let shape = Shape::from_paths(w, h, &subpaths)?;
    let opaque = ShapeMetadata {
        rule: path.fill_rule,
        width,
        height,
    }
    .encode()?;
    encode_native(&Library {
        kind: Kind::CustomShapes,
        entries: vec![Preset {
            name: name.trim().to_owned(),
            payload: Payload::Shape(shape),
            opaque,
        }],
    })
    .ok()
}

pub(super) fn custom_shape_can_define(view: &super::PictureView) -> bool {
    super::imp::path(view).is_some_and(|path| !path.is_empty())
}

pub(in crate::cxxqt_object) fn mask_supports_shape(layer: &pictura_core::Layer) -> bool {
    let Some(mask) = &layer.vector_mask else {
        return false;
    };
    let raw = layer
        .extra_block(b"vmsk")
        .or_else(|| layer.extra_block(b"vsms"));
    if raw.and_then(|block| pictura_codec::vector_mask_initial_fill(&block.data)) != Some(false) {
        return false;
    }
    !mask.invert
        && mask.subpaths.iter().all(|sp| sp.operation == 1)
        && mask.subpaths.first().is_none_or(|first| {
            mask.subpaths
                .iter()
                .all(|sp| sp.fill_rule == first.fill_rule)
        })
}

pub(super) fn custom_shape_preset(
    view: &super::PictureView,
    name: &cxx_qt_lib::QString,
) -> Vec<u8> {
    use cxx_qt::CxxQtType;
    let rust = view.rust();
    if let Some(target) = super::imp::layer_target(rust) {
        let Some(doc) = rust.session.doc.as_ref() else {
            return Vec::new();
        };
        let Some(layer) = pictura_render::resolve_path(doc, &target) else {
            return Vec::new();
        };
        if layer.vector_mask.is_some() && !mask_supports_shape(layer) {
            return Vec::new();
        }
    }
    super::imp::path(view)
        .and_then(|path| encode_custom_shape(&path, &name.to_string()))
        .unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_codec::preset_library::{decode, Format};
    use pictura_core::path::{PathPoint, Subpath};
    use pictura_core::VectorFillRule;

    #[test]
    fn custom_shape_curved_bounds() {
        let mut path = VectorPath::default();
        path.add_subpath(Subpath {
            closed: false,
            points: vec![
                PathPoint {
                    anchor: (0.25, 0.5),
                    in_handle: None,
                    out_handle: Some((0.25, 100.5)),
                    smooth: false,
                },
                PathPoint {
                    anchor: (100.25, 0.5),
                    in_handle: Some((100.25, 100.5)),
                    out_handle: None,
                    smooth: false,
                },
            ],
        });
        let bytes = encode_custom_shape(&path, "Curve").unwrap();
        let set = decode(Kind::CustomShapes, Format::Native, &bytes)
            .unwrap()
            .library;
        let meta = ShapeMetadata::decode(&set.entries[0].opaque).unwrap();
        assert!((meta.width - 100.0).abs() < 1e-9);
        assert!((meta.height - 75.0).abs() < 1e-9);
        let Payload::Shape(shape) = &set.entries[0].payload else {
            panic!("expected shape")
        };
        let paths = shape.paths().unwrap();
        let handle = paths[0].points[1].in_handle.unwrap();
        assert!((handle.0 - 100.0).abs() < 1e-5);
        assert!((handle.1 - 100.0).abs() < 1e-5);
    }

    #[test]
    fn mask_rule_capture_safety() {
        use pictura_core::shape::{outline_in_box, ShapeKind, ShapeOptions};
        use pictura_core::{BitDepth, ColorMode, Document};
        let mut doc = Document::new(20, 20, ColorMode::Rgb, BitDepth::Eight);
        let outer = outline_in_box(
            ShapeOptions::new(ShapeKind::Rectangle, 0.0, 3),
            (1.0, 1.0, 18.0, 18.0),
        )
        .unwrap();
        let inner = outline_in_box(
            ShapeOptions::new(ShapeKind::Rectangle, 0.0, 3),
            (5.0, 5.0, 8.0, 8.0),
        )
        .unwrap();
        let name =
            pictura_render::add_shape_layer(&mut doc, "", [0, 0, 0, 255], "Shape", &outer, None);
        let mut layer = pictura_render::resolve_path(&doc, &name).unwrap().clone();
        let set_raw = |layer: &mut pictura_core::Layer, data: Vec<u8>| {
            layer.vector_mask = pictura_codec::decode_vector_mask(&data, 20, 20);
            pictura_codec::edit_layer(layer, |parts| {
                parts
                    .extra_blocks
                    .iter_mut()
                    .find(|block| &block.key == b"vmsk")
                    .unwrap()
                    .data = data.into();
            });
        };
        for rule in [VectorFillRule::EvenOdd, VectorFillRule::NonZero] {
            pictura_render::set_layer_shape_paths_with_rule(
                &mut layer,
                &[outer.clone(), inner.clone()],
                20,
                20,
                rule,
            );
            assert!(mask_supports_shape(&layer));
            let original = layer.extra_block(b"vmsk").unwrap().data.to_vec();
            let mut initial = original.clone();
            initial.splice(34..34, [0, 8, 0, 1].into_iter().chain([0; 22]));
            set_raw(&mut layer, initial);
            assert!(!mask_supports_shape(&layer));
            let mut mixed = original.clone();
            let second_rule = 8 + 26 + 5 * 26 + 6;
            mixed[second_rule..second_rule + 2].copy_from_slice(
                &(if rule == VectorFillRule::EvenOdd {
                    2u16
                } else {
                    0u16
                })
                .to_be_bytes(),
            );
            set_raw(&mut layer, mixed);
            assert!(!mask_supports_shape(&layer));
            let mut operation = original;
            operation[38..40].copy_from_slice(&0i16.to_be_bytes());
            set_raw(&mut layer, operation);
            assert!(!mask_supports_shape(&layer));
        }
    }

    #[test]
    fn custom_shape_tiny_curve_bounds() {
        let mut path = VectorPath::default();
        path.add_subpath(Subpath {
            closed: false,
            points: vec![
                PathPoint {
                    anchor: (0.0, 0.0),
                    in_handle: None,
                    out_handle: Some((0.0, 1e-10)),
                    smooth: false,
                },
                PathPoint {
                    anchor: (1e-10, 0.0),
                    in_handle: Some((1e-10, 1e-10)),
                    out_handle: None,
                    smooth: false,
                },
            ],
        });
        let bounds = exact_bounds(&path).unwrap();
        assert!((bounds.2 - 1e-10).abs() < 1e-20);
        assert!((bounds.3 - 7.5e-11).abs() < 1e-20);
    }

    #[test]
    fn custom_shape_capture() {
        let point = |x, y, handle| PathPoint {
            anchor: (x, y),
            in_handle: None,
            out_handle: handle,
            smooth: false,
        };
        let mut path = VectorPath::default();
        path.fill_rule = VectorFillRule::NonZero;
        path.add_subpath(Subpath {
            closed: true,
            points: vec![
                point(10.0, 20.0, Some((15.0, 20.0))),
                point(40.0, 20.0, None),
                point(40.0, 40.0, None),
                point(10.0, 40.0, None),
            ],
        });
        path.add_subpath(Subpath {
            closed: true,
            points: vec![
                point(15.0, 25.0, None),
                point(35.0, 25.0, None),
                point(35.0, 35.0, None),
                point(15.0, 35.0, None),
            ],
        });
        let bytes = encode_custom_shape(&path, "Compound").unwrap();
        let set = decode(Kind::CustomShapes, Format::Native, &bytes)
            .unwrap()
            .library;
        assert_eq!(set.entries[0].name, "Compound");
        let meta = ShapeMetadata::decode(&set.entries[0].opaque).unwrap();
        assert_eq!(meta.rule, VectorFillRule::NonZero);
        assert!((meta.width - 30.0).abs() < 1e-6);
        assert!((meta.height - 20.0).abs() < 1e-6);
        let Payload::Shape(shape) = &set.entries[0].payload else {
            panic!("expected shape")
        };
        let paths = shape.paths().unwrap();
        assert_eq!(paths.len(), 2);
        assert!(paths[0].points[0].out_handle.is_some());
        path.initial_fill = Some(true);
        assert!(encode_custom_shape(&path, "Invalid").is_none());
        assert!(encode_custom_shape(&VectorPath::default(), "Invalid").is_none());
        let mut degenerate = VectorPath::default();
        degenerate.add_subpath(Subpath {
            closed: false,
            points: vec![point(1.0, 2.0, None), point(5.0, 2.0, None)],
        });
        assert!(encode_custom_shape(&degenerate, "Invalid").is_none());
    }
}
