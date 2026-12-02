//! Synchronization for VP preview worker lifecycle tests.

use pictura_core::job::JobProgress;
use std::collections::HashMap;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Condvar, Mutex, OnceLock, Weak};
use std::time::Duration;

#[derive(Default)]
struct State {
    reached: bool,
    released: bool,
    workers: usize,
}

pub(super) struct Hold {
    id: u64,
    stage: i32,
    state: Mutex<State>,
    wake: Condvar,
}

fn holds() -> &'static Mutex<HashMap<u64, Weak<Hold>>> {
    static HOLDS: OnceLock<Mutex<HashMap<u64, Weak<Hold>>>> = OnceLock::new();
    HOLDS.get_or_init(|| Mutex::new(HashMap::new()))
}

pub(super) fn new(stage: i32) -> Arc<Hold> {
    static NEXT: AtomicU64 = AtomicU64::new(1);
    let hold = Arc::new(Hold {
        id: NEXT.fetch_add(1, Ordering::Relaxed),
        stage,
        state: Mutex::new(State::default()),
        wake: Condvar::new(),
    });
    let mut list = holds().lock().unwrap_or_else(|e| e.into_inner());
    list.retain(|_, entry| entry.strong_count() > 0);
    list.insert(hold.id, Arc::downgrade(&hold));
    hold
}

fn lookup(id: u64) -> Option<Arc<Hold>> {
    holds()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&id)
        .and_then(Weak::upgrade)
}

impl Hold {
    pub(super) fn id(&self) -> u64 {
        self.id
    }

    pub(super) fn worker(self: &Arc<Self>) -> Worker {
        self.state.lock().unwrap_or_else(|e| e.into_inner()).workers += 1;
        Worker(self.clone())
    }

    pub(super) fn checkpoint(&self, stage: i32, job: &Arc<JobProgress>) {
        if self.stage != stage {
            return;
        }
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        if state.released || job.cancelled() {
            return;
        }
        state.reached = true;
        self.wake.notify_all();
        while !state.released && !job.cancelled() {
            state = self
                .wake
                .wait_timeout(state, Duration::from_millis(10))
                .unwrap_or_else(|e| e.into_inner())
                .0;
        }
    }
}

pub(super) struct Worker(Arc<Hold>);
impl Drop for Worker {
    fn drop(&mut self) {
        let mut state = self.0.state.lock().unwrap_or_else(|e| e.into_inner());
        state.workers -= 1;
        self.0.wake.notify_all();
    }
}

pub(super) fn reached(id: u64) -> bool {
    lookup(id).is_some_and(|hold| hold.state.lock().unwrap_or_else(|e| e.into_inner()).reached)
}

pub(super) fn stopped(id: u64) -> bool {
    lookup(id).is_none_or(|hold| hold.state.lock().unwrap_or_else(|e| e.into_inner()).workers == 0)
}

pub(super) fn release(id: u64) {
    if let Some(hold) = lookup(id) {
        hold.state
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .released = true;
        hold.wake.notify_all();
    }
}
