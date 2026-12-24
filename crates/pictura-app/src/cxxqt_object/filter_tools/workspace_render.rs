//! One cancellable viewport renderer, with only the latest request queued.

use pictura_core::job::{self, JobProgress};
use std::sync::Arc;
use std::thread::JoinHandle;

pub(super) struct Frame {
    pub width: i32,
    pub height: i32,
    pub rgba: Vec<u8>,
}

impl Frame {
    pub(super) fn allocate(width: i32, height: i32, job: &JobProgress) -> Option<Self> {
        let w = usize::try_from(width).ok()?;
        let h = usize::try_from(height).ok()?;
        let len = w.checked_mul(h)?.checked_mul(4)?;
        if len == 0 {
            return None;
        }
        let mut rgba = Vec::new();
        rgba.try_reserve_exact(len).ok()?;
        while rgba.len() < len {
            if job.cancelled() {
                return None;
            }
            rgba.resize(rgba.len().saturating_add(4096).min(len), 0);
        }
        Some(Self {
            width,
            height,
            rgba,
        })
    }
}

type Request<T> = Box<dyn FnOnce(&Arc<JobProgress>) -> Option<T> + Send>;

pub(super) struct Queue<T: Send + 'static = Frame> {
    running: Option<(JoinHandle<Option<T>>, Arc<JobProgress>)>,
    pending: Option<Request<T>>,
}

impl<T: Send + 'static> Default for Queue<T> {
    fn default() -> Self {
        Self {
            running: None,
            pending: None,
        }
    }
}

impl<T: Send + 'static> Queue<T> {
    pub(super) fn request(&mut self, work: Request<T>) -> bool {
        if let Some((_, job)) = &self.running {
            job.cancel();
            self.pending = Some(work);
            true
        } else {
            self.launch(work)
        }
    }

    fn launch(&mut self, work: Request<T>) -> bool {
        let job = JobProgress::new();
        let worker_job = job.clone();
        let worker = std::thread::Builder::new()
            .name("filter-workspace-preview".into())
            .spawn(move || {
                if worker_job.cancelled() {
                    return None;
                }
                job::scope(&worker_job, || work(&worker_job))
            });
        let Ok(worker) = worker else {
            return false;
        };
        self.running = Some((worker, job));
        true
    }

    pub(super) fn poll(&mut self) -> Option<T> {
        if self
            .running
            .as_ref()
            .is_some_and(|(handle, _)| !handle.is_finished())
        {
            return None;
        }
        let result = self.running.take().and_then(|(handle, job)| {
            let frame = handle.join().ok().flatten();
            if job.cancelled() {
                None
            } else {
                frame
            }
        });
        if let Some(work) = self.pending.take() {
            self.launch(work);
            return None;
        }
        result
    }

    pub(super) fn busy(&self) -> bool {
        self.running.is_some()
    }

    pub(super) fn cancel(&mut self) {
        self.pending = None;
        if let Some((_, job)) = &self.running {
            job.cancel();
        }
    }
}

impl<T: Send + 'static> Drop for Queue<T> {
    fn drop(&mut self) {
        self.cancel();
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::mpsc;
    use std::time::{Duration, Instant};

    #[test]
    fn workspace_queue_discards_cancelled_and_superseded_frames() {
        let mut queue = Queue::default();
        let (started, wait) = mpsc::channel();
        let (release, blocked) = mpsc::channel();
        assert!(queue.request(Box::new(move |job| {
            started.send(()).ok()?;
            blocked.recv_timeout(Duration::from_secs(5)).ok()?;
            assert!(job.cancelled());
            Some(Frame {
                width: 1,
                height: 1,
                rgba: vec![1; 4],
            })
        })));
        wait.recv_timeout(Duration::from_secs(5)).unwrap();
        assert!(queue.request(Box::new(|_| panic!("superseded request started"))));
        assert!(queue.request(Box::new(|_| Some(Frame {
            width: 1,
            height: 1,
            rgba: vec![3; 4]
        }))));
        assert!(queue.poll().is_none());
        release.send(()).unwrap();
        let deadline = Instant::now() + Duration::from_secs(5);
        let frame = loop {
            if let Some(frame) = queue.poll() {
                break frame;
            }
            assert!(Instant::now() < deadline);
            std::thread::yield_now();
        };
        assert_eq!(frame.rgba, vec![3; 4]);
        assert!(!queue.busy());
    }
}
