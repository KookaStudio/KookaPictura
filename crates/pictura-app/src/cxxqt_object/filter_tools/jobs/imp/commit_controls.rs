use super::*;

pub(in crate::cxxqt_object) fn filter_commit_running(view: &PictureView) -> bool {
    view.rust().filter_jobs.commit_running()
}

pub(in crate::cxxqt_object) fn filter_commit_cancel(mut view: Pin<&mut PictureView>) {
    let restored = {
        let mut rust = view.as_mut().rust_mut();
        let state = rust.filter_jobs.commit.as_ref().and_then(|job| {
            job.token.cancel();
            job.quick_state.clone()
        });
        quick_mask::restore_preview_if_unchanged(&mut rust, state.as_ref())
    };
    if restored {
        view.as_mut().changed();
    }
}

pub(in crate::cxxqt_object) fn filter_commit_progress(view: &PictureView) -> i32 {
    view.rust()
        .filter_jobs
        .commit
        .as_ref()
        .map_or(-1, |job| job.token.permille() as i32)
}
