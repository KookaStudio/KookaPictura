use std::sync::{Arc, Condvar, Mutex, OnceLock, Weak};
use std::time::Duration;

use pictura_core::job::JobProgress;

#[derive(Default)]
struct State {
    reached: bool,
    released: bool,
    did_work: bool,
}

struct Gate {
    stage: &'static str,
    state: Mutex<State>,
    wake: Condvar,
}

struct Group {
    token: usize,
    gates: Mutex<Vec<Weak<Gate>>>,
    workers: Mutex<usize>,
    wake: Condvar,
}

fn groups() -> &'static Mutex<Vec<Weak<Group>>> {
    static GROUPS: OnceLock<Mutex<Vec<Weak<Group>>>> = OnceLock::new();
    GROUPS.get_or_init(|| Mutex::new(Vec::new()))
}

fn group(job: &Arc<JobProgress>) -> Option<Arc<Group>> {
    let list = groups().lock().unwrap_or_else(|e| e.into_inner());
    list.iter()
        .filter_map(Weak::upgrade)
        .find(|group| group.token == Arc::as_ptr(job) as usize)
}

pub(in crate::cxxqt_object) struct Pause {
    group: Arc<Group>,
    gate: Arc<Gate>,
}

pub(in crate::cxxqt_object) fn pause_once(job: &Arc<JobProgress>, stage: &'static str) -> Pause {
    let mut list = groups().lock().unwrap_or_else(|e| e.into_inner());
    list.retain(|group| group.strong_count() > 0);
    let token = Arc::as_ptr(job) as usize;
    let existing = list
        .iter()
        .filter_map(Weak::upgrade)
        .find(|group| group.token == token);
    let group = existing.unwrap_or_else(|| {
        let group = Arc::new(Group {
            token,
            gates: Mutex::new(Vec::new()),
            workers: Mutex::new(0),
            wake: Condvar::new(),
        });
        list.push(Arc::downgrade(&group));
        group
    });
    let gate = Arc::new(Gate {
        stage,
        state: Mutex::new(State::default()),
        wake: Condvar::new(),
    });
    group
        .gates
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .push(Arc::downgrade(&gate));
    Pause { group, gate }
}

impl Pause {
    pub(in crate::cxxqt_object) fn wait(&self) -> bool {
        let state = self.gate.state.lock().unwrap_or_else(|e| e.into_inner());
        let (state, _) = self
            .gate
            .wake
            .wait_timeout_while(state, Duration::from_secs(5), |state| !state.reached)
            .unwrap_or_else(|e| e.into_inner());
        state.reached
    }

    pub(in crate::cxxqt_object) fn release(&self) {
        let mut state = self.gate.state.lock().unwrap_or_else(|e| e.into_inner());
        state.released = true;
        self.gate.wake.notify_all();
    }

    pub(in crate::cxxqt_object) fn did_work(&self) -> bool {
        self.gate
            .state
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .did_work
    }

    pub(super) fn wait_finished(&self) -> bool {
        wait_group(&self.group)
    }
}

impl Drop for Pause {
    fn drop(&mut self) {
        self.release();
    }
}

fn wait_group(group: &Group) -> bool {
    let workers = group.workers.lock().unwrap_or_else(|e| e.into_inner());
    let (workers, _) = group
        .wake
        .wait_timeout_while(workers, Duration::from_secs(5), |n| *n != 0)
        .unwrap_or_else(|e| e.into_inner());
    *workers == 0
}

pub(super) fn wait_jobs_stopped(job: &Arc<JobProgress>) -> bool {
    group(job).is_none_or(|group| wait_group(&group))
}

pub(super) struct Worker(Option<Arc<Group>>);

pub(super) fn worker(job: &Arc<JobProgress>) -> Worker {
    let group = group(job);
    if let Some(group) = &group {
        *group.workers.lock().unwrap_or_else(|e| e.into_inner()) += 1;
    }
    Worker(group)
}

impl Drop for Worker {
    fn drop(&mut self) {
        if let Some(group) = &self.0 {
            let mut workers = group.workers.lock().unwrap_or_else(|e| e.into_inner());
            *workers -= 1;
            group.wake.notify_all();
        }
    }
}

pub(super) fn checkpoint(job: &Arc<JobProgress>, stage: &'static str) -> bool {
    let gate = group(job).and_then(|group| {
        let gates = group.gates.lock().unwrap_or_else(|e| e.into_inner());
        gates.iter().filter_map(Weak::upgrade).find(|gate| {
            gate.stage == stage && !gate.state.lock().unwrap_or_else(|e| e.into_inner()).reached
        })
    });
    if let Some(gate) = gate {
        let mut state = gate.state.lock().unwrap_or_else(|e| e.into_inner());
        if !state.reached {
            state.reached = true;
            gate.wake.notify_all();
            while !state.released {
                state = gate.wake.wait(state).unwrap_or_else(|e| e.into_inner());
            }
            state.did_work = !job.cancelled();
        }
    }
    job.cancelled()
}
