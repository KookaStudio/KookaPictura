//! One cancellable Vanishing Point preview worker per workspace.

use pictura_core::job::{self, JobProgress};
use pictura_filters::{VpPreviewSnapshot, VpRect, VpSnapshotStamp};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex, OnceLock};
use std::thread::JoinHandle;

pub(super) struct Frame {
    pub stamp: VpSnapshotStamp,
    pub rect: VpRect,
    pub rgba: Vec<u8>,
}

struct Running {
    token: Arc<JobProgress>,
    handle: JoinHandle<Option<Frame>>,
}

struct Retired {
    handle: Mutex<Option<JoinHandle<Option<Frame>>>>,
    joined: AtomicBool,
}

fn retired() -> &'static Mutex<Vec<Arc<Retired>>> {
    static RETIRED: OnceLock<Mutex<Vec<Arc<Retired>>>> = OnceLock::new();
    RETIRED.get_or_init(|| Mutex::new(Vec::new()))
}

fn reap_workers() -> bool {
    let mut list = retired().lock().unwrap_or_else(|e| e.into_inner());
    list.retain(|entry| {
        if entry.joined.load(Ordering::Acquire) {
            return false;
        }
        let mut slot = entry.handle.lock().unwrap_or_else(|e| e.into_inner());
        if slot.as_ref().is_some_and(JoinHandle::is_finished) {
            if let Some(handle) = slot.take() {
                let _ = handle.join();
            }
            entry.joined.store(true, Ordering::Release);
            false
        } else {
            true
        }
    });
    list.is_empty()
}

/// Drain bounded snapshot chunks and retain workers until their threads join.
pub(super) fn reap() -> bool {
    let workers_done = reap_workers();
    let chunks_done = pictura_filters::vp_reap_canvas_snapshots(32);
    workers_done && chunks_done
}

fn retire(worker: Running) {
    worker.token.cancel();
    let entry = Arc::new(Retired {
        handle: Mutex::new(Some(worker.handle)),
        joined: AtomicBool::new(false),
    });
    retired()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .push(entry.clone());
    let reaper = entry.clone();
    let _ = std::thread::Builder::new()
        .name("vp-preview-reaper".into())
        .spawn(move || {
            let handle = reaper
                .handle
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .take();
            if let Some(handle) = handle {
                let _ = handle.join();
            }
            reaper.joined.store(true, Ordering::Release);
        });
}

#[derive(Default)]
pub(super) struct Scheduler {
    running: Option<Running>,
    pending: Option<VpPreviewSnapshot>,
    hold: Option<Arc<super::worker_hold::Hold>>,
    failed: bool,
}

impl Scheduler {
    pub fn hold_for_test(&mut self, stage: i32) -> u64 {
        let hold = super::worker_hold::new(stage);
        let id = hold.id();
        self.hold = Some(hold);
        id
    }

    pub fn request(&mut self, snapshot: VpPreviewSnapshot) {
        if let Some(worker) = &self.running {
            worker.token.cancel();
        }
        self.pending = Some(snapshot);
        self.failed = false;
    }

    pub fn cancel(&mut self) {
        if let Some(worker) = &self.running {
            worker.token.cancel();
        }
        self.pending = None;
    }

    pub fn busy(&self) -> bool {
        self.running.is_some() || self.pending.is_some()
    }
    pub fn failed(&self) -> bool {
        self.failed
    }

    pub fn poll(&mut self) -> Option<Frame> {
        let output = if self
            .running
            .as_ref()
            .is_some_and(|worker| worker.handle.is_finished())
        {
            let worker = self.running.take().expect("finished preview worker");
            let result = worker.handle.join().ok().flatten();
            if worker.token.cancelled() {
                None
            } else {
                if result.is_none() {
                    self.failed = true;
                }
                result
            }
        } else {
            None
        };
        if output.is_some() {
            return output;
        }
        let _ = pictura_filters::vp_reap_canvas_snapshots(32);
        if self.running.is_none() && reap_workers() {
            if let Some(snapshot) = self.pending.take() {
                let token = JobProgress::new();
                let worker_token = token.clone();
                let profile = job::profile::worker("vp-preview", &token);
                let hold = self.hold.clone();
                let guard = hold.as_ref().map(|hold| hold.worker());
                match std::thread::Builder::new()
                    .name("vp-preview".into())
                    .spawn(move || {
                        let _profile = profile;
                        let _guard = guard;
                        let frame = job::scope(&worker_token, || {
                            let stamp = snapshot.stamp();
                            let (editor, rect) = snapshot.into_editor_cancellable()?;
                            let (rect, rgba) = editor.compose_cancellable(rect)?;
                            if worker_token.cancelled() {
                                None
                            } else {
                                Some(Frame { stamp, rect, rgba })
                            }
                        });
                        if frame.is_some() {
                            if let Some(hold) = &hold {
                                hold.checkpoint(1, &worker_token);
                            }
                        }
                        frame
                    }) {
                    Ok(handle) => self.running = Some(Running { token, handle }),
                    Err(_) => {
                        token.cancel();
                        self.failed = true;
                    }
                }
            }
        }
        output
    }
}

impl Drop for Scheduler {
    fn drop(&mut self) {
        if let Some(worker) = self.running.take() {
            retire(worker);
        }
    }
}
