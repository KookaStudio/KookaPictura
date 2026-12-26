//! Vanishing Point open/accept jobs and off-thread disposal.

use std::collections::VecDeque;
use std::sync::{Arc, LazyLock, Mutex};
use std::thread::JoinHandle;

use cxx_qt::CxxQtType;
use pictura_core::job::{self, JobProgress};
use pictura_core::PsdRect;
use pictura_filters::{VpEdit, VpEditor, VpPlanes};

use super::super::super::hit_testing::mask_editing;
use super::super::jobs::{commit_source_state, SourceState};
use super::PictureView;

#[derive(Clone, PartialEq, Eq)]
pub(super) struct Stamp {
    view: usize,
    source: SourceState,
    pub metadata_revision: u64,
    pub path: String,
}

impl Stamp {
    pub(super) fn capture(view: &PictureView) -> Option<Self> {
        let rust = view.rust();
        if mask_editing(rust) {
            return None;
        }
        Some(Self {
            view: std::ptr::from_ref(view) as usize,
            source: commit_source_state(rust),
            metadata_revision: rust.session.persisted_metadata_revision,
            path: rust.layer_target.single()?.to_owned(),
        })
    }

    pub(super) fn current(&self, view: &PictureView) -> bool {
        Self::capture(view).as_ref() == Some(self)
    }
}

pub(super) struct Open {
    pub stamp: Stamp,
    pub editor: VpEditor,
    pub frame: PsdRect,
}

pub(super) struct Finish {
    pub stamp: Stamp,
    pub edit: VpEdit,
    pub planes: Arc<VpPlanes>,
    pub planes_changed: bool,
}

type Task<T> = Box<dyn FnOnce(&Arc<JobProgress>) -> Option<T> + Send>;

struct Running<T> {
    token: Arc<JobProgress>,
    handle: JoinHandle<Option<T>>,
}

pub(super) enum Poll<T> {
    Pending,
    Refused,
    Ready(T),
}

pub(super) struct Slot<T> {
    pending: Option<Task<T>>,
    running: Option<Running<T>>,
}

impl<T: Send + 'static> Slot<T> {
    pub(super) const fn new() -> Self {
        Self {
            pending: None,
            running: None,
        }
    }

    pub(super) fn ready_to_start(&self) -> bool {
        self.pending.is_none() && self.running.is_none()
    }

    pub(super) fn start(&mut self, work: Task<T>) {
        debug_assert!(self.ready_to_start());
        self.pending = Some(work);
    }

    pub(super) fn poll(&mut self) -> Poll<T> {
        if let Some(worker) = &self.running {
            if !worker.handle.is_finished() {
                return Poll::Pending;
            }
            let worker = self.running.take().expect("finished VP worker");
            let result = worker.handle.join().ok().flatten();
            return result.map_or(Poll::Refused, Poll::Ready);
        }
        if self.pending.is_none() {
            return Poll::Refused;
        }
        if !reap() {
            return Poll::Pending;
        }
        let work = self.pending.take().expect("queued VP job");
        let token = JobProgress::new();
        let worker_token = token.clone();
        let handle = std::thread::Builder::new()
            .name("vp-workspace".into())
            .spawn(move || {
                job::scope(&worker_token, || {
                    let staged = work(&worker_token)?;
                    (!worker_token.cancelled()).then_some(staged)
                })
            });
        let Ok(handle) = handle else {
            return Poll::Refused;
        };
        self.running = Some(Running { token, handle });
        Poll::Pending
    }

    pub(super) fn cancel(&mut self) {
        if let Some(queued) = self.pending.take() {
            retire(move || drop(queued));
        }
        if let Some(worker) = self.running.take() {
            worker.token.cancel();
            retire(move || drop(worker.handle.join()));
        }
    }
}

pub(super) static OPEN: Mutex<Slot<Open>> = Mutex::new(Slot::new());
pub(super) static FINISH: Mutex<Slot<Finish>> = Mutex::new(Slot::new());

type Disposal = Box<dyn FnOnce() + Send>;

static DISPOSALS: LazyLock<Mutex<VecDeque<Disposal>>> =
    LazyLock::new(|| Mutex::new(VecDeque::new()));
static REAPER: Mutex<Option<JoinHandle<()>>> = Mutex::new(None);

pub(super) fn retire(dispose: impl FnOnce() + Send + 'static) {
    DISPOSALS
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .push_back(Box::new(dispose));
    reap();
}

pub(super) fn reap() -> bool {
    let mut worker = REAPER.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(current) = worker.as_ref() {
        if !current.is_finished() {
            return false;
        }
        if let Some(done) = worker.take() {
            let _ = done.join();
        }
    }
    if DISPOSALS
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .is_empty()
    {
        return true;
    }
    *worker = std::thread::Builder::new()
        .name("vp-dispose".into())
        .spawn(|| loop {
            let pending = DISPOSALS
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .pop_front();
            let Some(pending) = pending else {
                break;
            };
            pending();
        })
        .ok();
    false
}
