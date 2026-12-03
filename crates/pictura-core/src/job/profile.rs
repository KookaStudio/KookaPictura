//! Opt-in cancellation probe for a named worker and a positive-work checkpoint.

use super::JobProgress;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Weak};
use std::time::{Duration, Instant};

static ACTIVE: AtomicBool = AtomicBool::new(false);
static NEXT: AtomicU64 = AtomicU64::new(1);
static PROBE: Mutex<Option<Probe>> = Mutex::new(None);

struct Probe {
    id: u64,
    scope: String,
    stage: String,
    token: Option<Weak<JobProgress>>,
    requested: Option<Instant>,
    body_return: Option<Duration>,
    completed: u64,
}

impl Probe {
    fn matches(&self, job: &Arc<JobProgress>, stage: &str) -> bool {
        self.stage == stage
            && self.requested.is_none()
            && self
                .token
                .as_ref()
                .is_some_and(|token| token.as_ptr() == Arc::as_ptr(job))
    }
}

pub fn arm(scope: String, stage: String) -> bool {
    let mut slot = PROBE.lock().unwrap_or_else(|e| e.into_inner());
    if slot.is_some() || scope.is_empty() || stage.is_empty() {
        return false;
    }
    *slot = Some(Probe {
        id: NEXT.fetch_add(1, Ordering::Relaxed),
        scope,
        stage,
        token: None,
        requested: None,
        body_return: None,
        completed: 0,
    });
    ACTIVE.store(true, Ordering::Release);
    true
}

pub fn clear() {
    let mut slot = PROBE.lock().unwrap_or_else(|e| e.into_inner());
    *slot = None;
    ACTIVE.store(false, Ordering::Release);
}

pub struct Worker(u64);

pub fn worker(scope: &str, job: &Arc<JobProgress>) -> Option<Worker> {
    if !ACTIVE.load(Ordering::Acquire) {
        return None;
    }
    let mut entry = PROBE.lock().unwrap_or_else(|e| e.into_inner());
    let probe = entry
        .as_mut()
        .filter(|probe| probe.scope == scope && probe.token.is_none())?;
    probe.token = Some(Arc::downgrade(job));
    Some(Worker(probe.id))
}

pub fn observing(job: &Arc<JobProgress>, stage: &str) -> bool {
    ACTIVE.load(Ordering::Acquire)
        && PROBE
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .as_ref()
            .is_some_and(|probe| probe.matches(job, stage))
}

pub fn checkpoint(job: &Arc<JobProgress>, stage: &str, completed: u64) {
    if completed == 0 || !ACTIVE.load(Ordering::Acquire) {
        return;
    }
    let mut slot = PROBE.lock().unwrap_or_else(|e| e.into_inner());
    let Some(probe) = slot.as_mut().filter(|probe| probe.matches(job, stage)) else {
        return;
    };
    if !job.cancelled() {
        probe.completed = completed;
        probe.requested = Some(Instant::now());
        job.cancel();
    }
}

impl Drop for Worker {
    fn drop(&mut self) {
        let mut slot = PROBE.lock().unwrap_or_else(|e| e.into_inner());
        if let Some(probe) = slot.as_mut().filter(|probe| probe.id == self.0) {
            probe.body_return = probe.requested.map(|at| at.elapsed());
        }
    }
}

pub fn sample() -> Vec<i64> {
    let slot = PROBE.lock().unwrap_or_else(|e| e.into_inner());
    let Some(probe) = slot.as_ref() else {
        return Vec::new();
    };
    let Some(at) = probe.requested else {
        return Vec::new();
    };
    let nanos = |elapsed: Duration| i64::try_from(elapsed.as_nanos()).unwrap_or(i64::MAX);
    vec![
        i64::try_from(probe.completed).unwrap_or(i64::MAX),
        nanos(at.elapsed()),
        probe.body_return.map_or(-1, nanos),
    ]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cancellation_probe_uses_the_named_worker_after_positive_work() {
        let token = JobProgress::new();
        let other = JobProgress::new();
        assert!(arm("workspace".into(), "rows".into()));
        let probe_worker = worker("workspace", &token).unwrap();
        assert!(worker("workspace", &other).is_none());
        checkpoint(&other, "rows", 3);
        checkpoint(&token, "other rows", 3);
        checkpoint(&token, "rows", 0);
        assert!(sample().is_empty());
        assert!(!other.cancelled());
        assert!(!token.cancelled());
        checkpoint(&token, "rows", 3);
        assert!(token.cancelled());
        assert_eq!(sample()[0], 3);
        drop(probe_worker);
        assert!(sample()[2] >= 0);
        clear();
    }
}
