//! Filter workers whose document has closed or been replaced.

use std::collections::VecDeque;
use std::sync::{Arc, Condvar, Mutex};
use std::time::Duration;

use pictura_core::job::JobProgress;

type Disposal = Box<dyn FnOnce() + Send>;

#[derive(Default)]
struct State {
    queued: VecDeque<Disposal>,
    disposing: bool,
    started: bool,
    closing: bool,
}

#[derive(Default)]
pub(super) struct Retirement {
    state: Mutex<State>,
    wake: Condvar,
    #[cfg(test)]
    fail_start: std::sync::atomic::AtomicBool,
}

struct Owner(Arc<Retirement>);

thread_local! {
    static RETIREMENT: Owner = Owner(Arc::new(Retirement::default()));
}

impl Drop for Owner {
    fn drop(&mut self) {
        let mut state = self.0.state.lock().unwrap_or_else(|e| e.into_inner());
        state.closing = true;
        self.0.wake.notify_all();
    }
}

pub(super) fn current() -> Arc<Retirement> {
    RETIREMENT.with(|owner| Arc::clone(&owner.0))
}

pub(super) fn enqueue(dispose: impl FnOnce() + Send + 'static) {
    let queue = current();
    let mut state = queue.state.lock().unwrap_or_else(|e| e.into_inner());
    debug_assert!(state.started, "filter workers require a running reaper");
    state.queued.push_back(Box::new(dispose));
    queue.wake.notify_all();
}

impl Retirement {
    /// Start the reaper before admitting filter work. Closing the last
    /// document never needs to create a thread to reclaim its workers.
    pub(super) fn ensure_ready(self: &Arc<Self>) -> bool {
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        if !state.started {
            #[cfg(test)]
            if self
                .fail_start
                .swap(false, std::sync::atomic::Ordering::AcqRel)
            {
                return false;
            }
            let queue = Arc::clone(self);
            state.started = std::thread::Builder::new()
                .name("filter-retirement".into())
                .spawn(move || queue.drain())
                .is_ok();
        }
        state.started
    }

    fn drain(&self) {
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        loop {
            let item = match state.queued.pop_front() {
                Some(item) => item,
                None if state.closing => return,
                None => {
                    state = self.wake.wait(state).unwrap_or_else(|e| e.into_inner());
                    continue;
                }
            };
            state.disposing = true;
            drop(state);
            if let Err(payload) = std::panic::catch_unwind(std::panic::AssertUnwindSafe(item)) {
                std::mem::forget(payload);
            }
            state = self.state.lock().unwrap_or_else(|e| e.into_inner());
            state.disposing = false;
            self.wake.notify_all();
        }
    }

    pub(super) fn pending(&self) -> bool {
        let state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        state.disposing || !state.queued.is_empty()
    }

    pub(super) fn wait(&self, job: &JobProgress) -> bool {
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        while !job.cancelled() {
            if !state.disposing && state.queued.is_empty() {
                return true;
            }
            (state, _) = self
                .wake
                .wait_timeout(state, Duration::from_millis(4))
                .unwrap_or_else(|e| e.into_inner());
        }
        false
    }

    #[cfg(test)]
    pub(super) fn fail_next_start_for_test(&self) {
        self.fail_start
            .store(true, std::sync::atomic::Ordering::Release);
    }
}
