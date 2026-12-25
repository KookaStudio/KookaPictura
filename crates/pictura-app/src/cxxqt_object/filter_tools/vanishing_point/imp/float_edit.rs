use std::sync::Mutex;

use pictura_filters::{VpPasteError, VpTexture};

use super::super::super::super::clipboard::clipboard_snapshot;
use super::super::ffi::VpFloatEdit;
use super::{
    lifecycle, workspace_preview_checkpoint, workspace_preview_hold, PictureView, Poll, Session,
    SESSION,
};

struct Completed {
    session: Session,
    result: i32,
}

static EDIT: Mutex<lifecycle::Slot<Completed>> = Mutex::new(lifecycle::Slot::new());

pub(super) fn idle() -> bool {
    EDIT.lock()
        .unwrap_or_else(|e| e.into_inner())
        .ready_to_start()
}

pub(super) fn cancel() {
    EDIT.lock().unwrap_or_else(|e| e.into_inner()).cancel();
}

pub(in super::super) fn vp_float_edit_start(
    view: &PictureView,
    action: VpFloatEdit,
    x: f64,
    y: f64,
    alt: bool,
    ctrl: bool,
) -> bool {
    let clipboard = if action == VpFloatEdit::Paste {
        let Some(clip) = clipboard_snapshot() else {
            return false;
        };
        Some(clip)
    } else {
        None
    };
    let mut slot = EDIT.lock().unwrap_or_else(|e| e.into_inner());
    if !slot.ready_to_start() {
        return false;
    }
    let mut active = SESSION.lock().unwrap_or_else(|e| e.into_inner());
    if !active.as_ref().is_some_and(|session| {
        session.editor.has_float()
            && session
                .origin
                .as_ref()
                .is_some_and(|stamp| stamp.current(view))
    }) {
        return false;
    }
    let mut session = active.take().expect("checked VP session");
    drop(active);
    // A no-op Alt press may produce no dirty rect. The next dirty request
    // supersedes the current snapshot when the float actually changes.
    let hold = workspace_preview_hold(view);
    slot.start(Box::new(move |job| {
        let _profile = pictura_core::job::profile::worker("vp-float-edit", job);
        let _hold = hold.as_ref().map(|hold| hold.worker(job));
        let result = match action {
            VpFloatEdit::Drop => i32::from(session.editor.drop_float()),
            VpFloatEdit::Deselect => {
                session.editor.deselect();
                1
            }
            VpFloatEdit::Paste => {
                let clip = clipboard.as_ref()?;
                let rgba = clip.masked_rgba_cancellable(job)?;
                let texture = VpTexture::new(clip.width() as usize, clip.height() as usize, rgba)?;
                match session.editor.paste(texture) {
                    Ok(()) => 0,
                    Err(VpPasteError::NoPlane) => 1,
                    Err(VpPasteError::Empty) => 2,
                }
            }
            VpFloatEdit::MarqueePress => i32::from(session.editor.marquee_press((x, y), alt, ctrl)),
            _ => return None,
        };
        if job.cancelled() {
            return None;
        }
        workspace_preview_checkpoint(job, "preview-filtered");
        Some(Completed { session, result })
    }));
    true
}

pub(in super::super) fn vp_float_edit_poll(view: &PictureView) -> i32 {
    let mut slot = EDIT.lock().unwrap_or_else(|e| e.into_inner());
    let completed = match slot.poll() {
        Poll::Pending => return -2,
        Poll::Refused => return -1,
        Poll::Ready(completed) => completed,
    };
    let mut active = SESSION.lock().unwrap_or_else(|e| e.into_inner());
    if active.is_none()
        && completed
            .session
            .origin
            .as_ref()
            .is_some_and(|stamp| stamp.current(view))
    {
        *active = Some(completed.session);
        completed.result
    } else {
        drop(active);
        lifecycle::retire(move || drop(completed));
        -1
    }
}
