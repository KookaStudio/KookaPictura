use super::super::helpers_composite::rgba_image;
use super::ffi::ShapeSpec;
use cxx_qt_lib::{QImage, QString};
use pictura_codec::preset_library::{decode, Format, Kind, Payload, Shape, ShapeMetadata};
use pictura_core::path::Subpath;
use pictura_core::shape::{self, Arrowheads, ShapeKind, ShapeOptions, CUSTOM_SHAPE_NAMES};
use pictura_core::VectorFillRule;

pub(in crate::cxxqt_object) fn custom_shape_metadata(
    shape: &Shape,
    opaque: &[u8],
) -> Option<(VectorFillRule, Option<ShapeMetadata>)> {
    let standard_rule = shape.fill_rule()?;
    let metadata = ShapeMetadata::decode(opaque);
    if opaque.starts_with(b"KPSH") && metadata.is_none() {
        return None;
    }
    Some((metadata.map_or(standard_rule, |value| value.rule), metadata))
}

fn parsed_custom(bytes: &[u8]) -> Option<(Shape, VectorFillRule, Option<ShapeMetadata>)> {
    let row = decode(Kind::CustomShapes, Format::Native, bytes)
        .ok()?
        .library
        .entries
        .into_iter()
        .next()?;
    let Payload::Shape(shape) = row.payload else {
        return None;
    };
    let (rule, metadata) = custom_shape_metadata(&shape, &row.opaque)?;
    Some((shape, rule, metadata))
}

pub(super) fn shape_custom_size(preset: &[u8]) -> Vec<f64> {
    parsed_custom(preset)
        .and_then(|(_, _, metadata)| metadata)
        .map_or_else(Vec::new, |meta| vec![meta.width, meta.height])
}

pub(super) fn shape_custom_rule(spec: &ShapeSpec) -> i32 {
    if spec.kind != 5 {
        return 0;
    }
    if spec.custom_preset.is_empty() {
        return if spec.custom < 0 { -1 } else { 0 };
    }
    match parsed_custom(&spec.custom_preset) {
        Some((_, VectorFillRule::EvenOdd, _)) => 0,
        Some((_, VectorFillRule::NonZero, _)) => 1,
        None => -1,
    }
}

/// The tool's kind and the outline `spec` draws.
fn outline(spec: &ShapeSpec) -> Option<(ShapeKind, Subpath)> {
    let kind = ShapeKind::from_i32(spec.kind)?;
    let options = ShapeOptions {
        kind,
        radii: [spec.r_tl, spec.r_tr, spec.r_br, spec.r_bl],
        sides: spec.sides.max(0) as u32,
        star: spec.star.then_some(spec.indent),
        smooth_corners: spec.smooth_corners,
        smooth_indents: spec.smooth_indents,
        weight: spec.weight,
        arrows: Arrowheads {
            start: spec.arrow_start,
            end: spec.arrow_end,
            width: spec.arrow_width,
            length: spec.arrow_length,
            concavity: spec.arrow_concavity,
        },
        custom: spec.custom.max(0) as usize,
        proportion: (spec.proportion > 0.0).then_some(spec.proportion),
    };
    let snap =
        spec.snap_to_pixels && matches!(kind, ShapeKind::Rectangle | ShapeKind::RoundedRectangle);
    let subpath = if spec.boxed {
        let (mut x0, mut y0, mut x1, mut y1) = (spec.x0, spec.y0, spec.x1, spec.y1);
        if snap {
            x0 = x0.round();
            y0 = y0.round();
            x1 = x1.round();
            y1 = y1.round();
        }
        let (x, y) = (x0.min(x1), y0.min(y1));
        let rect = (x, y, (x1 - x0).abs(), (y1 - y0).abs());
        shape::outline_in_box(options, rect)?
    } else {
        let (x0, y0, x1, y1) = if snap {
            (
                spec.x0.round(),
                spec.y0.round(),
                spec.x1.round(),
                spec.y1.round(),
            )
        } else {
            (spec.x0, spec.y0, spec.x1, spec.y1)
        };
        shape::outline(options, (x0, y0), (x1, y1), spec.shift, spec.alt)?
    };
    let subpath = if spec.align_edges {
        shape::align_edges(&subpath)
    } else {
        subpath
    };
    Some((kind, subpath))
}

pub(super) fn drawn_outlines(
    spec: &ShapeSpec,
) -> Option<(ShapeKind, Vec<Subpath>, VectorFillRule)> {
    if spec.kind != 5 || spec.custom_preset.is_empty() {
        if spec.kind == 5 && spec.custom < 0 {
            return None;
        }
        return outline(spec).map(|(kind, path)| (kind, vec![path], VectorFillRule::EvenOdd));
    }
    let (preset, rule, metadata) = parsed_custom(&spec.custom_preset)?;
    let [top, left, bottom, right] = preset.bounds;
    let width = f64::from(right.checked_sub(left)?);
    let height = f64::from(bottom.checked_sub(top)?);
    let mut paths = preset.paths()?;
    let (x, y, w, h) = if spec.boxed {
        (
            spec.x0.min(spec.x1),
            spec.y0.min(spec.y1),
            (spec.x1 - spec.x0).abs(),
            (spec.y1 - spec.y0).abs(),
        )
    } else {
        shape::drag_rect(
            (spec.x0, spec.y0),
            (spec.x1, spec.y1),
            if spec.shift {
                Some(metadata.map_or(width / height, |meta| meta.width / meta.height))
            } else {
                (spec.proportion > 0.0).then_some(spec.proportion)
            },
            spec.alt,
        )
    };
    if w <= 0.0 || h <= 0.0 || paths.is_empty() {
        return None;
    }
    let map = |(u, v)| (x + u * w / width, y + v * h / height);
    for path in &mut paths {
        for point in &mut path.points {
            point.anchor = map(point.anchor);
            point.in_handle = point.in_handle.map(map);
            point.out_handle = point.out_handle.map(map);
        }
        if spec.align_edges {
            *path = shape::align_edges(path);
        }
    }
    Some((ShapeKind::CustomShape, paths, rule))
}

pub(super) fn shape_custom_count() -> i32 {
    CUSTOM_SHAPE_NAMES.len() as i32
}

pub(super) fn shape_custom_name(index: i32) -> QString {
    usize::try_from(index)
        .ok()
        .and_then(|i| CUSTOM_SHAPE_NAMES.get(i))
        .map_or_else(QString::default, |name| QString::from(*name))
}

pub(super) fn shape_custom_preview(index: i32, size: i32) -> QImage {
    let (Ok(index), Ok(side)) = (usize::try_from(index), u32::try_from(size)) else {
        return QImage::default();
    };
    let coverage = shape::custom_shape_preview(index, side);
    if coverage.is_empty() {
        return QImage::default();
    }
    let rgba = coverage.iter().flat_map(|&a| [0, 0, 0, a]).collect();
    rgba_image(rgba, size, size)
}
