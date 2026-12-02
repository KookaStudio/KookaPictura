use pictura_core::job::JobProgress;
use std::sync::Arc;
use std::sync::{Condvar, Mutex, OnceLock, Weak};
use std::time::Duration;

#[derive(Default)]
struct State {
    reached: bool,
    released: bool,
    did_work: bool,
    completed: u64,
}

struct Entry {
    token: usize,
    stage: &'static str,
    state: Mutex<State>,
    wake: Condvar,
}

fn entries() -> &'static Mutex<Vec<Weak<Entry>>> {
    static ENTRIES: OnceLock<Mutex<Vec<Weak<Entry>>>> = OnceLock::new();
    ENTRIES.get_or_init(|| Mutex::new(Vec::new()))
}

pub(crate) struct Pause {
    entry: Arc<Entry>,
}

pub(crate) fn pause_once(job: &Arc<JobProgress>, stage: &'static str) -> Pause {
    let entry = Arc::new(Entry {
        token: Arc::as_ptr(job) as usize,
        stage,
        state: Mutex::new(State::default()),
        wake: Condvar::new(),
    });
    let mut list = entries().lock().unwrap_or_else(|e| e.into_inner());
    list.retain(|entry| entry.strong_count() > 0);
    list.push(Arc::downgrade(&entry));
    Pause { entry }
}

impl Pause {
    pub(crate) fn wait(&self) -> bool {
        let state = self.entry.state.lock().unwrap_or_else(|e| e.into_inner());
        let (state, _) = self
            .entry
            .wake
            .wait_timeout_while(state, Duration::from_secs(5), |s| !s.reached)
            .unwrap_or_else(|e| e.into_inner());
        state.reached
    }

    pub(crate) fn release(&self) {
        let mut state = self.entry.state.lock().unwrap_or_else(|e| e.into_inner());
        state.released = true;
        self.entry.wake.notify_all();
    }

    pub(crate) fn did_work(&self) -> bool {
        self.entry
            .state
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .did_work
    }

    pub(crate) fn completed_units(&self) -> u64 {
        self.entry
            .state
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .completed
    }
}

impl Drop for Pause {
    fn drop(&mut self) {
        self.release();
    }
}

pub(crate) struct Paused(Arc<Entry>);

impl Paused {
    pub(crate) fn record_work(self, did_work: bool) {
        self.0
            .state
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .did_work = did_work;
    }
}

pub(crate) fn hit(job: &Arc<JobProgress>, stage: &'static str, completed: u64) -> Option<Paused> {
    let entry = {
        let list = entries().lock().unwrap_or_else(|e| e.into_inner());
        list.iter().filter_map(Weak::upgrade).find(|entry| {
            entry.token == Arc::as_ptr(job) as usize
                && entry.stage == stage
                && !entry
                    .state
                    .lock()
                    .unwrap_or_else(|e| e.into_inner())
                    .reached
        })
    }?;
    let mut state = entry.state.lock().unwrap_or_else(|e| e.into_inner());
    if state.reached {
        return None;
    }
    state.reached = true;
    state.completed = completed;
    entry.wake.notify_all();
    while !state.released {
        state = entry.wake.wait(state).unwrap_or_else(|e| e.into_inner());
    }
    drop(state);
    Some(Paused(entry))
}

pub(crate) fn checkpoint(job: &Arc<JobProgress>, stage: &'static str, completed: u64) -> bool {
    let paused = hit(job, stage, completed);
    let stopped = job.cancelled();
    if let Some(paused) = paused {
        paused.record_work(!stopped);
    }
    stopped
}
