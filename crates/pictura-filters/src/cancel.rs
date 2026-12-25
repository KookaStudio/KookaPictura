//! Cooperative cancellation for filter jobs.

use std::sync::Arc;

use pictura_core::job::JobProgress;

/// Capture on the initiating thread before sending work to Rayon.
pub(crate) fn current() -> Option<Arc<JobProgress>> {
    pictura_core::job::current()
}

/// Return whether a job has been cancelled at a work boundary.
pub(crate) fn cancelled(job: Option<&Arc<JobProgress>>) -> bool {
    job.is_some_and(|job| job.cancelled())
}

pub(crate) fn clone_bytes(src: &[u8], job: Option<&Arc<JobProgress>>) -> Option<Vec<u8>> {
    if job.is_none() {
        return Some(src.to_vec());
    }
    let _active = profiling::enter(job, "filter-copy");
    let mut copy = Vec::with_capacity(src.len());
    for (i, chunk) in src.chunks(4096).enumerate() {
        if (i > 0 && checkpoint(job, "filter-copy", i as u64)) || cancelled(job) {
            return None;
        }
        copy.extend_from_slice(chunk);
    }
    Some(copy)
}

pub(crate) fn checkpoint(
    job: Option<&Arc<JobProgress>>,
    stage: &'static str,
    completed: u64,
) -> bool {
    #[cfg(test)]
    let paused = job.and_then(|job| test_support::hit(job, stage, completed));
    if let Some(job) = job {
        pictura_core::job::profile::checkpoint(job, stage, completed);
    }
    let stopped = cancelled(job);
    #[cfg(test)]
    if let Some(paused) = paused {
        paused.record_work(!stopped);
    }
    stopped
}

#[cfg(test)]
pub(crate) mod test_support {
    use super::*;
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

        pub(crate) fn reached(&self) -> bool {
            self.entry
                .state
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .reached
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

    pub(super) struct Paused(Arc<Entry>);

    impl Paused {
        pub(super) fn record_work(self, did_work: bool) {
            self.0
                .state
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .did_work = did_work;
        }
    }

    pub(super) fn hit(
        job: &Arc<JobProgress>,
        stage: &'static str,
        completed: u64,
    ) -> Option<Paused> {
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
}

pub(crate) fn filled<T: Clone>(
    len: usize,
    value: T,
    job: Option<&Arc<JobProgress>>,
    stage: &'static str,
) -> Option<Vec<T>> {
    if job.is_none() {
        return Some(vec![value; len]);
    }
    let mut buffer = Vec::with_capacity(len);
    while buffer.len() < len {
        if (!buffer.is_empty() && checkpoint(job, stage, buffer.len() as u64)) || cancelled(job) {
            return None;
        }
        buffer.resize(buffer.len().saturating_add(4096).min(len), value.clone());
    }
    (!cancelled(job)).then_some(buffer)
}

pub(crate) fn collect_indexed<T: Send>(
    length: usize,
    stage: &'static str,
    sample: impl Fn(usize) -> T + Sync,
) -> Option<Vec<T>> {
    use rayon::prelude::*;

    let job = current();
    if job.is_none() {
        return Some((0..length).into_par_iter().map(&sample).collect());
    }
    let mut field = Vec::with_capacity(length);
    for start in (0..length).step_by(1024) {
        if cancelled(job.as_ref()) || (start > 0 && checkpoint(job.as_ref(), stage, start as u64)) {
            return None;
        }
        field.extend((start..(start + 1024).min(length)).map(&sample));
    }
    Some(field)
}

pub(crate) fn stable_sort<T: Copy>(
    mut values: Vec<T>,
    job: &Arc<JobProgress>,
    sort_stage: &'static str,
    merge_stage: &'static str,
    compare: impl Fn(&T, &T) -> std::cmp::Ordering,
) -> Option<Vec<T>> {
    const RUN: usize = 1024;
    for (i, chunk) in values.chunks_mut(RUN).enumerate() {
        if cancelled(Some(job)) || (i > 0 && checkpoint(Some(job), sort_stage, i as u64)) {
            return None;
        }
        chunk.sort_by(&compare);
    }
    if values.len() <= RUN {
        return Some(values);
    }
    let mut width = RUN;
    let mut merged = Vec::with_capacity(values.len());
    while width < values.len() {
        for pair in values.chunks(width * 2) {
            let (left, right) = pair.split_at(width.min(pair.len()));
            let (mut l, mut r) = (0, 0);
            while l < left.len() || r < right.len() {
                if merged.len() % RUN == 0
                    && (cancelled(Some(job))
                        || (!merged.is_empty()
                            && checkpoint(Some(job), merge_stage, merged.len() as u64)))
                {
                    return None;
                }
                // Equal heights keep their original order.
                if r == right.len() || (l < left.len() && !compare(&left[l], &right[r]).is_gt()) {
                    merged.push(left[l]);
                    l += 1;
                } else {
                    merged.push(right[r]);
                    r += 1;
                }
            }
        }
        std::mem::swap(&mut values, &mut merged);
        merged.clear();
        width *= 2;
    }
    Some(values)
}

pub(crate) struct Completed<'a>(pub Option<&'a std::sync::atomic::AtomicU64>);

impl Drop for Completed<'_> {
    fn drop(&mut self) {
        if let Some(count) = self.0 {
            count.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        }
    }
}

pub(crate) fn row_start(
    job: Option<&Arc<JobProgress>>,
    completed: &std::sync::atomic::AtomicU64,
    stage: &'static str,
) -> bool {
    let done = completed.load(std::sync::atomic::Ordering::Relaxed);
    (done > 0 && (checkpoint(job, "filter-work", done) || checkpoint(job, stage, done)))
        || cancelled(job)
}

/// Opt-in instrumentation for the ignored cancellation latency profile.
#[doc(hidden)]
pub mod profiling {
    use super::*;
    use std::sync::atomic::{AtomicUsize, Ordering};
    use std::sync::{Condvar, Mutex, OnceLock, Weak};
    use std::time::{Duration, Instant};

    struct Entry {
        token: usize,
        stage: &'static str,
        active: Mutex<usize>,
        wake: Condvar,
    }

    fn entries() -> &'static Mutex<Vec<Weak<Entry>>> {
        static ENTRIES: OnceLock<Mutex<Vec<Weak<Entry>>>> = OnceLock::new();
        ENTRIES.get_or_init(|| Mutex::new(Vec::new()))
    }

    static PROBES: AtomicUsize = AtomicUsize::new(0);

    pub struct Probe {
        entry: Arc<Entry>,
    }

    pub fn observe_stage(job: &Arc<JobProgress>, stage: &'static str) -> Probe {
        let entry = Arc::new(Entry {
            token: Arc::as_ptr(job) as usize,
            stage,
            active: Mutex::new(0),
            wake: Condvar::new(),
        });
        let mut list = entries().lock().unwrap_or_else(|e| e.into_inner());
        list.retain(|entry| entry.strong_count() > 0);
        list.push(Arc::downgrade(&entry));
        PROBES.fetch_add(1, Ordering::Release);
        Probe { entry }
    }

    impl Probe {
        pub fn cancel_while_active(
            &self,
            job: &Arc<JobProgress>,
            timeout: Duration,
        ) -> Option<Instant> {
            if self.entry.token != Arc::as_ptr(job) as usize {
                return None;
            }
            let active = self.entry.active.lock().unwrap_or_else(|e| e.into_inner());
            let (active, _) = self
                .entry
                .wake
                .wait_timeout_while(active, timeout, |n| *n == 0)
                .unwrap_or_else(|e| e.into_inner());
            if *active == 0 {
                return None;
            }
            let now = Instant::now();
            job.cancel();
            Some(now)
        }
    }

    impl Drop for Probe {
        fn drop(&mut self) {
            let mut list = entries().lock().unwrap_or_else(|e| e.into_inner());
            list.retain(|entry| {
                entry
                    .upgrade()
                    .is_some_and(|entry| !Arc::ptr_eq(&entry, &self.entry))
            });
            PROBES.fetch_sub(1, Ordering::Release);
        }
    }

    pub(crate) struct Active(Option<Arc<Entry>>);

    pub(crate) fn enter(job: Option<&Arc<JobProgress>>, stage: &'static str) -> Active {
        if PROBES.load(Ordering::Acquire) == 0 {
            return Active(None);
        }
        let Some(job) = job else {
            return Active(None);
        };
        let entry = {
            let list = entries().lock().unwrap_or_else(|e| e.into_inner());
            list.iter()
                .filter_map(Weak::upgrade)
                .find(|entry| entry.token == Arc::as_ptr(job) as usize && entry.stage == stage)
        };
        if let Some(entry) = &entry {
            let mut active = entry.active.lock().unwrap_or_else(|e| e.into_inner());
            *active += 1;
            entry.wake.notify_all();
        }
        Active(entry)
    }

    impl Drop for Active {
        fn drop(&mut self) {
            if let Some(entry) = &self.0 {
                let mut active = entry.active.lock().unwrap_or_else(|e| e.into_inner());
                *active -= 1;
            }
        }
    }
}
