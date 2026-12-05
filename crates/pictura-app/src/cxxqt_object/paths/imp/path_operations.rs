use super::*;
use pictura_core::path::{promote_shared_operations, PathOperation};

pub(in crate::cxxqt_object::paths) fn path_set_drawing_operation(
    mut view: Pin<&mut PictureView>,
    operation: i32,
) {
    view.as_mut().rust_mut().path_drawing_operation = operation;
}

pub(super) fn set_drawn_component(path: &mut VectorPath, index: usize, operation: i32) {
    if operation != 0
        || path.subpaths[..index]
            .iter()
            .any(|sp| sp.operation != PathOperation::Shared)
    {
        promote_shared_operations(&mut path.subpaths[..index]);
        if let Some(new) = path.subpaths.get_mut(index) {
            new.operation = PathOperation::from_option(operation);
        }
    }
}

pub(in crate::cxxqt_object::paths) fn path_component_heads(view: &PictureView) -> Vec<i32> {
    let Some(path) = path(view) else {
        return Vec::new();
    };
    let mut head = 0;
    path.subpaths
        .iter()
        .enumerate()
        .map(|(index, path)| {
            if path.operation != PathOperation::Continue {
                head = index as i32;
            }
            head
        })
        .collect()
}

pub(in crate::cxxqt_object::paths) fn path_component_operation(
    view: &PictureView,
    index: i32,
) -> i32 {
    let Some(path) = path(view) else {
        return -1;
    };
    usize::try_from(index)
        .ok()
        .and_then(|index| path.component_range(index).map(|range| range.start))
        .map_or(-1, |head| path.subpaths[head].operation.option())
}

pub(in crate::cxxqt_object::paths) fn path_change_component_operation(
    mut view: Pin<&mut PictureView>,
    components: &[i32],
    operation: i32,
) -> bool {
    if components.is_empty()
        || !(1..=4).contains(&operation)
        || !path_selection_target_editable(&view)
        || path_target_is_type(&view)
    {
        return false;
    }
    let operation = PathOperation::from_option(operation);
    let changed = edit(view.as_mut(), |path| {
        let Some(mut heads) = components
            .iter()
            .map(|&index| {
                path.component_range(usize::try_from(index).ok()?)
                    .map(|range| range.start)
            })
            .collect::<Option<Vec<_>>>()
        else {
            return false;
        };
        heads.sort_unstable();
        heads.dedup();
        let mut changed = false;
        let multiple = path.subpaths.len() > 1;
        for head in heads {
            let item = &mut path.subpaths[head].operation;
            if *item != operation
                && (*item != PathOperation::Shared
                    || operation != PathOperation::Combine
                    || multiple)
            {
                *item = operation;
                changed = true;
            }
        }
        if changed {
            promote_shared_operations(&mut path.subpaths);
        }
        changed
    }) == Some(true);
    if changed {
        commit(view, "Path Operation");
    }
    changed
}
