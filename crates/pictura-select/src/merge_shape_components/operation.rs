//! Constructive overlap operations on contours and shape layers.

use super::*;

#[derive(Clone, Copy)]
pub enum PathAreaOperation {
    Combine,
    Subtract,
    Intersect,
    Exclude,
}

impl PathAreaOperation {
    fn overlay_rule(self) -> OverlayRule {
        match self {
            Self::Combine => OverlayRule::Union,
            Self::Subtract => OverlayRule::Difference,
            Self::Intersect => OverlayRule::Intersect,
            Self::Exclude => OverlayRule::Xor,
        }
    }
}

fn overlay_fill_rule(rule: VectorFillRule) -> FillRule {
    match rule {
        VectorFillRule::EvenOdd => FillRule::EvenOdd,
        VectorFillRule::NonZero => FillRule::NonZero,
    }
}

/// Apply each selected closed component in path order against the unselected area.
/// If all closed components are selected, the first is the back operand.
/// Preserve open contours, which contribute no fill.
pub fn apply_path_area_operation(
    subpaths: &[Subpath],
    selected: &[usize],
    operation: PathAreaOperation,
    rule: VectorFillRule,
    mask_contours: Option<&[VectorSubpath]>,
) -> Option<Vec<Subpath>> {
    if selected.is_empty()
        || !(2..=MAX_CONTOURS).contains(&subpaths.len())
        || mask_contours.is_some_and(|mask| mask.len() != subpaths.len())
    {
        return None;
    }
    let mut budget = ContourBudget::default();
    let mut contours = Vec::new();
    for (index, path) in subpaths.iter().enumerate() {
        let vertices = budget.vertices(path, mask_contours.map(|mask| &mask[index]))?;
        if !path.closed {
            continue;
        }
        if vertices.len() < 3 {
            return None;
        }
        contours.push((selected.contains(&index), vertices));
    }
    if contours.len() < 2 {
        return None;
    }
    if contours.iter().all(|(selected, _)| *selected) {
        contours[0].0 = false;
    }
    let mut base = Vec::new();
    let mut front = Vec::new();
    for (selected, vertices) in &contours {
        let operand = if *selected { &mut front } else { &mut base };
        operand.push(vertices.as_slice());
    }
    if front.is_empty() || base.is_empty() {
        return None;
    }

    let rule = overlay_fill_rule(rule);
    let operator = operation.overlay_rule();
    let mut rings: Vec<_> = FloatOverlay::<Vertex, i64>::from_subj(&base)
        .overlay(OverlayRule::Subject, rule)
        .into_iter()
        .flatten()
        .collect();
    for component in front {
        rings = FloatOverlay::<Vertex, i64>::from_subj_and_clip(&rings, component)
            .overlay(operator, rule)
            .into_iter()
            .flatten()
            .collect();
        if rings.iter().map(Vec::len).sum::<usize>() > MAX_VERTICES {
            return None;
        }
    }
    let original: Vec<_> = contours.into_iter().map(|(_, vertices)| vertices).collect();
    if compare::fills_match(&original, &rings, rule) {
        return None;
    }
    let mut result: Vec<_> = rings.into_iter().map(polygon_subpath).collect();
    result.extend(subpaths.iter().filter(|path| !path.closed).cloned());
    Some(result)
}

/// Combine complete shape-layer fills in bottom-to-top stack order. Each mask
/// is resolved under its own fill rule before the cross-layer boolean.
pub fn apply_shape_layer_area_operation(
    masks: &[&[VectorSubpath]],
    operation: PathAreaOperation,
) -> Option<Vec<Subpath>> {
    if !(2..=MAX_CONTOURS).contains(&masks.len())
        || masks.iter().map(|mask| mask.len()).sum::<usize>() > MAX_CONTOURS
    {
        return None;
    }
    let mut budget = MAX_VERTICES;
    let mut operands = masks.iter().map(|mask| {
        let Some(first) = mask.first() else {
            return Some(Vec::new());
        };
        let mut contours = Vec::with_capacity(mask.len());
        for path in *mask {
            if !path.closed || path.operation != 1 || path.fill_rule != first.fill_rule {
                return None;
            }
            budget = budget.checked_sub(path.points.len())?;
            let mut contour: Vec<_> = path
                .points
                .iter()
                .map(|&[x, y]| [f64::from(x) / 256.0, f64::from(y) / 256.0])
                .collect();
            contour.dedup();
            if contour.first() == contour.last() {
                contour.pop();
            }
            if contour.len() < 3 {
                return None;
            }
            contours.push(contour);
        }
        let rings: Vec<Vec<Vertex>> = FloatOverlay::<Vertex, i64>::from_subj(&contours)
            .overlay(OverlayRule::Subject, overlay_fill_rule(first.fill_rule))
            .into_iter()
            .flatten()
            .collect();
        (rings.iter().map(Vec::len).sum::<usize>() <= MAX_VERTICES).then_some(rings)
    });
    let mut result = operands.next()??;
    for operand in operands {
        let operand = operand?;
        result = match (result.is_empty(), operand.is_empty()) {
            (false, false) => FloatOverlay::<Vertex, i64>::from_subj_and_clip(&result, &operand)
                .overlay(operation.overlay_rule(), FillRule::NonZero)
                .into_iter()
                .flatten()
                .collect(),
            (true, false)
                if matches!(
                    operation,
                    PathAreaOperation::Combine | PathAreaOperation::Exclude
                ) =>
            {
                operand
            }
            _ if matches!(operation, PathAreaOperation::Intersect) => Vec::new(),
            _ => result,
        };
        if result.iter().map(Vec::len).sum::<usize>() > MAX_VERTICES {
            return None;
        }
    }
    Some(result.into_iter().map(polygon_subpath).collect())
}
