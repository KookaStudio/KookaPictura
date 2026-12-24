//! The Pen's live mirror (#691), a Kooka Pictura extension. A subpath begun
//! while a mirror axis is on gains its reflection when it ends, inside the
//! history state that ends it. The canvas preview is the shell's.

use super::*;

use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_core::path::{MirrorAxis, VectorPath};

/// A subpath to mirror and how: `(subpath, axis, join tolerance)`.
pub(super) type MirrorTarget = (usize, MirrorAxis, f64);

pub(super) fn path_set_mirror(mut view: Pin<&mut PictureView>, axis: i32, at: f64, tolerance: f64) {
    let axis = match axis {
        1 => Some(MirrorAxis::Vertical(at)),
        2 => Some(MirrorAxis::Horizontal(at)),
        _ => None,
    };
    view.as_mut().rust_mut().paths.set_mirror(
        axis.filter(|_| at.is_finite())
            .map(|axis| (axis, tolerance.max(0.0))),
    );
}

/// Remember that a press started subpath `sp`, so ending it mirrors it when
/// the mirror is on now.
pub(super) fn note_started(mut view: Pin<&mut PictureView>, sp: usize) {
    let mut rust = view.as_mut().rust_mut();
    rust.paths.start_subpath(sp);
}

/// Forget the started subpath: a resumed subpath is never mirrored again.
pub(super) fn forget_started(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().paths.set_mirrored_subpath(None);
}

/// The mirror owed to the subpath being drawn: `None` unless that subpath was
/// begun with the mirror on and the mirror is on still. Read before the edit
/// that ends the subpath, which forgets which one is being drawn.
pub(super) fn owed_mirror(view: &PictureView) -> Option<MirrorTarget> {
    let editing = path(view).and_then(|p| p.editing_subpath())?;
    let rust = view.rust();
    let (axis, tolerance) = rust.paths.mirror()?;
    (rust.paths.mirrored_subpath() == Some(editing)).then_some((editing, axis, tolerance))
}

pub(super) fn path_mirror_owed(view: &PictureView) -> bool {
    owed_mirror(view).is_some()
}

/// Add `target`'s reflection, the subpath having ended. No history: the
/// caller records.
pub(super) fn apply_mirror(mut view: Pin<&mut PictureView>, target: Option<MirrorTarget>) -> bool {
    view.as_mut().rust_mut().paths.set_mirrored_subpath(None);
    let Some((sp, axis, tolerance)) = target else {
        return false;
    };
    edit(view, |p| p.mirror_subpath(sp, axis, tolerance)) == Some(true)
}

/// Mirror the newest subpath, a whole Freeform or Magnetic trace, when the
/// mirror is on. No history: the caller records.
pub(super) fn mirror_newest(view: Pin<&mut PictureView>) -> bool {
    let Some((axis, tolerance)) = view.rust().paths.mirror() else {
        return false;
    };
    edit(view, |p| {
        p.subpaths
            .len()
            .checked_sub(1)
            .is_some_and(|sp| p.mirror_subpath(sp, axis, tolerance))
    }) == Some(true)
}

pub(super) fn path_finish_live(mut view: Pin<&mut PictureView>) {
    let target = owed_mirror(&view);
    edit(view.as_mut(), VectorPath::finish_editing);
    apply_mirror(view, target);
}
