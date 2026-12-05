use super::*;
use pictura_core::path::PathOperation;

/// Resolve editable boolean components to a set of filled boundaries. An empty
/// result is valid here. Callers that cannot represent it must keep the original
/// operands. Open contours are ignored for vector masks and implicitly closed
/// by the path fill command.
pub fn resolve_ordered_components(
    subpaths: &[Subpath],
    rule: VectorFillRule,
    mask_contours: Option<&[VectorSubpath]>,
) -> Option<Vec<Subpath>> {
    if subpaths.len() > MAX_CONTOURS
        || mask_contours.is_some_and(|mask| mask.len() != subpaths.len())
    {
        return None;
    }
    let mut groups: Vec<(PathOperation, Vec<Vec<Vertex>>)> = Vec::new();
    let mut previous = None;
    let mut vertices_left = MAX_VERTICES;
    for (index, subpath) in subpaths.iter().enumerate() {
        let operation = subpath.operation;
        if operation.starts_component(previous) {
            groups.push((operation, Vec::new()));
        }
        previous = Some(operation);
        let mut vertices: Vec<Vertex> = if let Some(mask) = mask_contours {
            let contour = &mask[index];
            if !contour.closed {
                continue;
            }
            if contour.points.len() > vertices_left {
                return None;
            }
            contour
                .points
                .iter()
                .map(|&[x, y]| [f64::from(x) / 256.0, f64::from(y) / 256.0])
                .collect()
        } else {
            if subpath.points.len() > vertices_left
                || subpath.points.iter().any(|point| {
                    [Some(point.anchor), point.in_handle, point.out_handle]
                        .into_iter()
                        .flatten()
                        .any(|(x, y)| !(x.abs() <= MAX_COORDINATE && y.abs() <= MAX_COORDINATE))
                })
            {
                return None;
            }
            subpath
                .flatten(CURVE_TOLERANCE)
                .into_iter()
                .map(|(x, y)| [x, y])
                .collect()
        };
        vertices_left = vertices_left.checked_sub(vertices.len())?;
        vertices.dedup();
        if vertices.first() == vertices.last() {
            vertices.pop();
        }
        if vertices.len() >= 3 {
            groups.last_mut()?.1.push(vertices);
        }
    }

    let rule = match rule {
        VectorFillRule::EvenOdd => FillRule::EvenOdd,
        VectorFillRule::NonZero => FillRule::NonZero,
    };
    let mut result: Vec<Vec<Vertex>> = Vec::new();
    for (operation, paths) in groups {
        if paths.is_empty() {
            continue;
        }
        let overlay = match operation {
            PathOperation::Shared | PathOperation::Continue | PathOperation::Combine => {
                OverlayRule::Union
            }
            PathOperation::Subtract => OverlayRule::Difference,
            PathOperation::Intersect => OverlayRule::Intersect,
            PathOperation::Exclude => OverlayRule::Xor,
        };
        if result.is_empty() && matches!(overlay, OverlayRule::Difference | OverlayRule::Intersect)
        {
            continue;
        }
        result = FloatOverlay::<Vertex, i64>::from_subj_and_clip(&result, &paths)
            .overlay(overlay, rule)
            .into_iter()
            .flatten()
            .collect();
        if result.iter().map(Vec::len).sum::<usize>() > MAX_VERTICES {
            return None;
        }
    }

    Some(
        result
            .into_iter()
            .map(|ring| Subpath {
                operation: PathOperation::Shared,
                closed: true,
                points: ring
                    .into_iter()
                    .map(|[x, y]| PathPoint {
                        anchor: (x, y),
                        in_handle: None,
                        out_handle: None,
                        smooth: false,
                    })
                    .collect(),
            })
            .collect(),
    )
}
