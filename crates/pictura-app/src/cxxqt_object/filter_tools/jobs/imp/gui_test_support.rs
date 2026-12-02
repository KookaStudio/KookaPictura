//! Synchronization used by the Qt filter-job tests.

use std::collections::HashMap;
use std::pin::Pin;

use super::PictureView;
use cxx_qt::CxxQtType;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Condvar, Mutex, OnceLock, Weak};
use std::time::Duration;

use pictura_core::job::JobProgress;

#[derive(Default)]
struct State {
    token: usize,
    reached: bool,
    released: bool,
    workers: usize,
    thumbnail_started: usize,
}

pub(in crate::cxxqt_object) struct Hold {
    id: u64,
    stage: &'static str,
    state: Mutex<State>,
    wake: Condvar,
}

fn holds() -> &'static Mutex<HashMap<u64, Weak<Hold>>> {
    static HOLDS: OnceLock<Mutex<HashMap<u64, Weak<Hold>>>> = OnceLock::new();
    HOLDS.get_or_init(|| Mutex::new(HashMap::new()))
}

pub(super) fn new_hold(stage: &'static str) -> Arc<Hold> {
    static NEXT: AtomicU64 = AtomicU64::new(1);
    let hold = Arc::new(Hold {
        id: NEXT.fetch_add(1, Ordering::Relaxed),
        stage,
        state: Mutex::new(State::default()),
        wake: Condvar::new(),
    });
    let mut list = holds().lock().unwrap_or_else(|e| e.into_inner());
    list.retain(|_, hold| hold.strong_count() > 0);
    list.insert(hold.id, Arc::downgrade(&hold));
    hold
}

impl Hold {
    pub(super) fn id(&self) -> u64 {
        self.id
    }

    pub(super) fn reached(&self) -> bool {
        self.state.lock().unwrap_or_else(|e| e.into_inner()).reached
    }

    pub(super) fn stopped(&self) -> bool {
        self.state.lock().unwrap_or_else(|e| e.into_inner()).workers == 0
    }

    pub(super) fn release(&self) {
        self.state
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .released = true;
        self.wake.notify_all();
    }

    pub(super) fn thumbnail_worker(self: &Arc<Self>, job: &Arc<JobProgress>) -> Worker {
        let worker = self.worker(job);
        self.state
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .thumbnail_started += 1;
        worker
    }

    pub(in crate::cxxqt_object) fn worker(self: &Arc<Self>, job: &Arc<JobProgress>) -> Worker {
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        state.token = Arc::as_ptr(job) as usize;
        state.workers += 1;
        Worker(self.clone())
    }
}

pub(in crate::cxxqt_object) struct Worker(Arc<Hold>);

impl Drop for Worker {
    fn drop(&mut self) {
        let mut state = self.0.state.lock().unwrap_or_else(|e| e.into_inner());
        state.workers -= 1;
        self.0.wake.notify_all();
    }
}

pub(super) fn release_id(id: u64) {
    let hold = holds()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&id)
        .and_then(Weak::upgrade);
    if let Some(hold) = hold {
        hold.release();
    }
}

pub(in crate::cxxqt_object) fn checkpoint(job: &Arc<JobProgress>, stage: &'static str) {
    let candidates: Vec<_> = holds()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .values()
        .filter_map(Weak::upgrade)
        .filter(|hold| hold.stage == stage)
        .collect();
    for hold in candidates {
        let mut state = hold.state.lock().unwrap_or_else(|e| e.into_inner());
        if state.token != Arc::as_ptr(job) as usize || state.released {
            continue;
        }
        state.reached = true;
        hold.wake.notify_all();
        while !state.released && !job.cancelled() {
            state = hold
                .wake
                .wait_timeout(state, Duration::from_millis(10))
                .unwrap_or_else(|e| e.into_inner())
                .0;
        }
    }
}

pub(in crate::cxxqt_object) fn filter_commit_hold_for_test(
    mut view: Pin<&mut PictureView>,
    hold: bool,
) {
    let mut rust = view.as_mut().rust_mut();
    if hold {
        rust.filter_jobs.commit_hold = Some(new_hold("filter-applied"));
    } else if let Some(hold) = &rust.filter_jobs.commit_hold {
        hold.release();
    }
}

pub(in crate::cxxqt_object) fn filter_commit_hold_id_for_test(view: &PictureView) -> u64 {
    view.rust()
        .filter_jobs
        .commit_hold
        .as_ref()
        .map_or(0, |hold| hold.id())
}

pub(in crate::cxxqt_object) fn filter_commit_workers_stopped_for_test(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .commit_hold
        .as_ref()
        .is_none_or(|hold| hold.stopped())
}

pub(in crate::cxxqt_object) fn filter_commit_checkpoint_reached_by_id_for_test(id: u64) -> bool {
    holds()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&id)
        .and_then(Weak::upgrade)
        .is_some_and(|hold| hold.reached())
}

pub(in crate::cxxqt_object) fn filter_commit_workers_stopped_by_id_for_test(id: u64) -> bool {
    holds()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&id)
        .and_then(Weak::upgrade)
        .is_none_or(|hold| hold.stopped())
}

pub(in crate::cxxqt_object) fn filter_commit_release_from_any_thread_for_test(id: u64) {
    release_id(id);
}

pub(in crate::cxxqt_object) fn workspace_preview_hold(view: &PictureView) -> Option<Arc<Hold>> {
    view.rust().filter_jobs.preview_hold.clone()
}

pub(in crate::cxxqt_object) fn filter_preview_hold_for_test(
    mut view: Pin<&mut PictureView>,
    hold: bool,
) {
    let mut rust = view.as_mut().rust_mut();
    if hold {
        rust.filter_jobs.preview_hold = Some(new_hold("preview-filtered"));
    } else if let Some(hold) = &rust.filter_jobs.preview_hold {
        hold.release();
    }
}

pub(in crate::cxxqt_object) fn filter_preview_hold_id_for_test(view: &PictureView) -> u64 {
    view.rust()
        .filter_jobs
        .preview_hold
        .as_ref()
        .map_or(0, |hold| hold.id())
}

pub(in crate::cxxqt_object) fn filter_preview_checkpoint_reached(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .preview_hold
        .as_ref()
        .is_some_and(|hold| hold.reached())
}

pub(in crate::cxxqt_object) fn filter_gallery_thumbnail_started_for_test(
    view: &PictureView,
) -> bool {
    view.rust()
        .filter_jobs
        .preview_hold
        .as_ref()
        .is_some_and(|hold| {
            hold.state
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .thumbnail_started
                > 0
        })
}

pub(in crate::cxxqt_object) fn filter_preview_workers_stopped(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .preview_hold
        .as_ref()
        .is_none_or(|hold| hold.stopped())
}

pub(in crate::cxxqt_object) fn filter_preview_release_from_any_thread_for_test(id: u64) {
    release_id(id);
}

pub(in crate::cxxqt_object) fn filter_mask_bytes_for_test(
    view: &PictureView,
    path: &cxx_qt_lib::QString,
) -> cxx_qt_lib::QByteArray {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return cxx_qt_lib::QByteArray::default();
    };
    let Some(coverage) = pictura_render::resolve_path(doc, &path.to_string())
        .and_then(|layer| layer.mask.as_ref())
        .and_then(|mask| mask.edit_coverage())
    else {
        return cxx_qt_lib::QByteArray::default();
    };
    let mut bytes = Vec::with_capacity(doc.width as usize * doc.height as usize);
    for y in 0..doc.height {
        for x in 0..doc.width {
            bytes.push(coverage.sample(x as i32, y as i32));
        }
    }
    cxx_qt_lib::QByteArray::from(bytes.as_slice())
}
