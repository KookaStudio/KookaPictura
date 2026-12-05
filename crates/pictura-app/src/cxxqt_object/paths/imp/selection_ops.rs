use super::*;

pub(in crate::cxxqt_object::paths) fn path_arrange_components(
    mut view: Pin<&mut PictureView>,
    components: &[i32],
    mode: i32,
) -> bool {
    if !(0..=17).contains(&mode) || !super::picking::path_selection_target_editable(&view) {
        return false;
    }
    let Some(mut indices) = components
        .iter()
        .map(|&i| index(i))
        .collect::<Option<Vec<_>>>()
    else {
        return false;
    };
    indices.sort_unstable();
    indices.dedup();
    let Some(path) = path(&view) else {
        return false;
    };
    if (12..=15).contains(&mode) {
        return reorder_components(view, &indices, mode);
    }
    let spacing = mode >= 16;
    let horizontal = matches!(mode, 0..=2 | 6 | 8 | 9 | 16);
    let Some(mut bounds) = indices
        .into_iter()
        .map(|i| path.subpath_bounds(i).map(|bounds| (i, bounds)))
        .collect::<Option<Vec<_>>>()
    else {
        return false;
    };
    if bounds.len() < if mode >= 6 { 3 } else { 2 } {
        return false;
    }
    let value = |b: (f64, f64, f64, f64)| match mode {
        0 | 8 | 16 => b.0,
        1 | 6 => (b.0 + b.2) * 0.5,
        2 | 9 => b.2,
        3 | 10 | 17 => b.1,
        4 | 7 => (b.1 + b.3) * 0.5,
        _ => b.3,
    };
    bounds.sort_by(|a, b| value(a.1).total_cmp(&value(b.1)).then(a.0.cmp(&b.0)));
    let first = value(bounds.first().unwrap().1);
    let last = value(bounds.last().unwrap().1);
    let target = match mode {
        0 | 3 => first,
        2 | 5 => last,
        1 => {
            (bounds
                .iter()
                .map(|(_, b)| b.0)
                .fold(f64::INFINITY, f64::min)
                + bounds
                    .iter()
                    .map(|(_, b)| b.2)
                    .fold(f64::NEG_INFINITY, f64::max))
                * 0.5
        }
        4 => {
            (bounds
                .iter()
                .map(|(_, b)| b.1)
                .fold(f64::INFINITY, f64::min)
                + bounds
                    .iter()
                    .map(|(_, b)| b.3)
                    .fold(f64::NEG_INFINITY, f64::max))
                * 0.5
        }
        _ => first,
    };
    let count = bounds.len();
    let end = |b: (f64, f64, f64, f64)| if horizontal { b.2 } else { b.3 };
    let size = |b| end(b) - value(b);
    let mut next = first;
    let gap = if spacing {
        let span_end = bounds
            .iter()
            .map(|&(_, b)| end(b))
            .fold(f64::NEG_INFINITY, f64::max);
        (span_end - first - bounds.iter().map(|&(_, b)| size(b)).sum::<f64>()) / (count - 1) as f64
    } else {
        0.0
    };
    let moves: Vec<_> = bounds
        .iter()
        .enumerate()
        .map(|(n, &(i, b))| {
            let desired = if spacing {
                let desired = next;
                next += size(b) + gap;
                desired
            } else if mode >= 6 {
                first + (last - first) * n as f64 / (count - 1) as f64
            } else {
                target
            };
            (i, desired - value(b))
        })
        .collect();
    if moves.iter().all(|&(_, delta)| delta == 0.0) {
        return false;
    }
    let changed = edit(view.as_mut(), |path| {
        for (i, delta) in moves {
            let (dx, dy) = if horizontal {
                (delta, 0.0)
            } else {
                (0.0, delta)
            };
            path.move_subpath(i, dx, dy);
        }
    })
    .is_some();
    if changed {
        commit(
            view,
            if mode >= 6 {
                "Distribute Path Components"
            } else {
                "Align Path Components"
            },
        );
    }
    changed
}

fn reorder_components(mut view: Pin<&mut PictureView>, indices: &[usize], mode: i32) -> bool {
    let Some(path) = path(&view) else {
        return false;
    };
    if indices.is_empty()
        || indices
            .last()
            .is_some_and(|&index| index >= path.subpaths.len())
    {
        return false;
    }
    let mut groups = Vec::new();
    let mut head = 0;
    while let Some(range) = path.component_range(head) {
        head = range.end;
        groups.push(range);
    }
    let count = groups.len();
    let mut order: Vec<_> = (0..count).collect();
    let selected = |index: usize| {
        indices
            .iter()
            .any(|contour| groups[index].contains(contour))
    };
    match mode {
        12 => order.sort_by_key(|&index| selected(index)),
        13 => {
            for i in (0..count.saturating_sub(1)).rev() {
                if selected(order[i]) && !selected(order[i + 1]) {
                    order.swap(i, i + 1);
                }
            }
        }
        14 => {
            for i in 1..count {
                if selected(order[i]) && !selected(order[i - 1]) {
                    order.swap(i, i - 1);
                }
            }
        }
        15 => order.sort_by_key(|&index| !selected(index)),
        _ => return false,
    }
    if order.iter().copied().eq(0..count) {
        return false;
    }
    let paths = order
        .iter()
        .flat_map(|&i| path.subpaths[groups[i].clone()].iter().cloned())
        .collect();
    if edit(view.as_mut(), |path| path.subpaths = paths).is_none() {
        return false;
    }
    commit(view, "Reorder Path Components");
    true
}

pub(in crate::cxxqt_object::paths) fn path_align_edges(
    mut view: Pin<&mut PictureView>,
    components: &[i32],
) -> bool {
    if !super::picking::path_selection_target_editable(&view) {
        return false;
    }
    let Some(target) = layer_target(view.rust()) else {
        return false;
    };
    let is_shape = view
        .rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| pictura_render::resolve_path(doc, &target))
        .is_some_and(pictura_render::is_shape_layer);
    if !is_shape {
        return false;
    }
    let Some(mut indices) = components
        .iter()
        .map(|&i| index(i))
        .collect::<Option<Vec<_>>>()
    else {
        return false;
    };
    indices.sort_unstable();
    indices.dedup();
    let Some(current) = path(&view) else {
        return false;
    };
    let mut candidate = current.clone();
    if indices.is_empty()
        || indices
            .last()
            .is_some_and(|&i| i >= candidate.subpaths.len())
    {
        return false;
    }
    let mut changed = false;
    for i in indices {
        changed |= snap_subpath_edges(&mut candidate.subpaths[i]);
    }
    if !changed {
        return false;
    }
    // The mask stores normalized fixed-point coordinates; snapping a decoded
    // coordinate may round back to exactly the same stored geometry.
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return false;
    };
    let Some(mut encoded) = pictura_render::resolve_path(doc, &target).cloned() else {
        return false;
    };
    pictura_render::set_layer_shape_paths(&mut encoded, &candidate.subpaths, doc.width, doc.height);
    if pictura_render::vector_mask_paths(&encoded, doc.width, doc.height).as_ref()
        == Some(&current.subpaths)
    {
        return false;
    }
    let changed = edit(view.as_mut(), |path| *path = candidate).is_some();
    if changed {
        commit(view, "Align Path Edges");
    }
    changed
}

/// Snap straight edges while translating both handles at each moved anchor.
pub(in crate::cxxqt_object) fn snap_subpath_edges(
    subpath: &mut pictura_core::path::Subpath,
) -> bool {
    let mut changed = false;
    let mut snap_x = vec![false; subpath.points.len()];
    let mut snap_y = vec![false; subpath.points.len()];
    for segment in 0..subpath.segment_count() {
        let next = (segment + 1) % subpath.points.len();
        let a = &subpath.points[segment];
        let b = &subpath.points[next];
        if a.out_handle.unwrap_or(a.anchor) != a.anchor
            || b.in_handle.unwrap_or(b.anchor) != b.anchor
        {
            continue;
        }
        if a.anchor.0 == b.anchor.0 {
            snap_x[segment] = true;
            snap_x[next] = true;
        }
        if a.anchor.1 == b.anchor.1 {
            snap_y[segment] = true;
            snap_y[next] = true;
        }
    }
    for (n, point) in subpath.points.iter_mut().enumerate() {
        let (x, y) = point.anchor;
        let dx = if snap_x[n] { x.round() - x } else { 0.0 };
        let dy = if snap_y[n] { y.round() - y } else { 0.0 };
        if dx != 0.0 || dy != 0.0 {
            translate_point(point, dx, dy);
            changed = true;
        }
    }
    changed
}

pub(in crate::cxxqt_object::paths) fn path_drag_segment(
    view: Pin<&mut PictureView>,
    subpath: i32,
    segment: i32,
    dx: f64,
    dy: f64,
    constrained: bool,
) -> bool {
    if !dx.is_finite()
        || !dy.is_finite()
        || (dx == 0.0 && dy == 0.0)
        || !super::picking::path_selection_target_editable(&view)
    {
        return false;
    }
    let Some((subpath, segment)) = index(subpath).zip(index(segment)) else {
        return false;
    };
    drag_target(view, None, |path| {
        let Some(sp) = path.subpaths.get_mut(subpath) else {
            return false;
        };
        if segment >= sp.segment_count() {
            return false;
        }
        let next = (segment + 1) % sp.points.len();
        if constrained {
            let a = &mut sp.points[segment];
            let h = a.out_handle.get_or_insert(a.anchor);
            h.0 += dx;
            h.1 += dy;
            let b = &mut sp.points[next];
            let h = b.in_handle.get_or_insert(b.anchor);
            h.0 += dx;
            h.1 += dy;
        } else {
            translate_point(&mut sp.points[segment], dx, dy);
            translate_point(&mut sp.points[next], dx, dy);
        }
        true
    }) == Some(true)
}

fn translate_point(point: &mut PathPoint, dx: f64, dy: f64) {
    for position in [
        Some(&mut point.anchor),
        point.in_handle.as_mut(),
        point.out_handle.as_mut(),
    ]
    .into_iter()
    .flatten()
    {
        position.0 += dx;
        position.1 += dy;
    }
}
