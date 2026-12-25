//! One cancellable worker for a workspace's solve, viewport and detail requests.

use pictura_core::job::JobProgress;
use pictura_filters::{AwaParams, AwaSource, AwaWarp};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::thread::JoinHandle;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub(super) enum Surface {
    Viewport,
    Detail,
}

pub(super) enum WorkspaceSource {
    Ready(Arc<AwaSource>),
    Smart {
        doc: Box<pictura_core::Document>,
        path: String,
        upto: usize,
        width: u32,
        height: u32,
    },
}

impl WorkspaceSource {
    fn load(&mut self, job: &JobProgress) -> Option<Arc<AwaSource>> {
        if job.cancelled() {
            return None;
        }
        match self {
            Self::Ready(source) => Some(source.clone()),
            Self::Smart {
                doc,
                path,
                upto,
                width,
                height,
            } => {
                let pixels = pictura_render::smart_chain_input(doc, path, *upto)?;
                if job.cancelled() || pixels.width != *width || pixels.height != *height {
                    return None;
                }
                let source = Arc::new(AwaSource::from_buffer(&pixels)?);
                let previous = job
                    .commit_if_active(|| std::mem::replace(self, Self::Ready(source.clone())))
                    .ok()?;
                drop(previous);
                Some(source)
            }
        }
    }
}

#[derive(Clone)]
pub(super) struct RenderRequest {
    pub generation: u64,
    pub id: u64,
    pub surface: Surface,
    pub source: Arc<Mutex<WorkspaceSource>>,
    pub warp: Option<Arc<AwaWarp>>,
    pub mesh_warp: Option<Arc<AwaWarp>>,
    pub mesh_preview: bool,
    pub geometry_warp: Arc<AwaWarp>,
    pub geometry_params: AwaParams,
    pub origin: [f64; 2],
    pub zoom: f64,
    pub width: usize,
    pub height: usize,
}

#[derive(Clone)]
pub(super) enum Task {
    Solve {
        generation: u64,
        params: AwaParams,
        width: u32,
        height: u32,
    },
    Render(RenderRequest),
    Hit {
        generation: u64,
        viewport_id: u64,
        id: u64,
        warp: Arc<AwaWarp>,
        point: [f64; 2],
    },
    Selection {
        generation: u64,
        viewport_id: u64,
        id: u64,
        warp: Arc<AwaWarp>,
        params: AwaParams,
        point: [f64; 2],
        preview: bool,
        selected: Option<usize>,
        show: bool,
        path_tolerance: f64,
        handle_tolerance: f64,
    },
}

pub(super) enum Output {
    Solved {
        generation: u64,
        warp: Arc<AwaWarp>,
        params: AwaParams,
    },
    Rendered {
        generation: u64,
        id: u64,
        surface: Surface,
        width: usize,
        height: usize,
        bytes: Vec<u8>,
        mesh: Vec<f64>,
        geometry: Vec<f64>,
    },
    Hit {
        generation: u64,
        viewport_id: u64,
        id: u64,
        point: Option<[f64; 2]>,
    },
    HitFailed {
        generation: u64,
        viewport_id: u64,
        id: u64,
    },
    Selection {
        generation: u64,
        viewport_id: u64,
        id: u64,
        selection: Option<(usize, i32)>,
    },
    SelectionFailed {
        generation: u64,
        viewport_id: u64,
        id: u64,
    },
}

struct Running {
    token: Arc<JobProgress>,
    handle: JoinHandle<Option<Output>>,
    surface: Option<Surface>,
    task: Task,
}

struct Retired {
    handle: Mutex<Option<JoinHandle<Option<Output>>>>,
    joined: AtomicBool,
}

fn retired() -> &'static Mutex<Vec<Arc<Retired>>> {
    static RETIRED: std::sync::OnceLock<Mutex<Vec<Arc<Retired>>>> = std::sync::OnceLock::new();
    RETIRED.get_or_init(|| Mutex::new(Vec::new()))
}

pub(super) fn reap() -> bool {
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
        .name("awa-reaper".into())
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
    solve: Option<Task>,
    viewport: Option<Task>,
    detail: Option<Task>,
    hit: Option<Task>,
    hold: Option<Arc<super::worker_hold::Hold>>,
    failed: bool,
}

impl Scheduler {
    pub fn solve(&mut self, generation: u64, params: AwaParams, width: u32, height: u32) {
        if let Some(worker) = &self.running {
            if !worker.token.cancelled()
                && matches!(&worker.task, Task::Hit { .. } | Task::Selection { .. })
                && self.hit.is_none()
            {
                self.hit = Some(worker.task.clone());
            }
            worker.token.cancel();
        }
        self.solve = Some(Task::Solve {
            generation,
            params,
            width,
            height,
        });
        self.viewport = None;
        self.detail = None;
        self.failed = false;
    }

    pub fn render(&mut self, request: RenderRequest) {
        let surface = request.surface;
        if let Some(worker) = &self.running {
            if surface == Surface::Viewport
                && worker.surface == Some(Surface::Detail)
                && self.detail.is_none()
            {
                self.detail = Some(worker.task.clone());
            }
            if worker.surface == Some(surface)
                || (surface == Surface::Viewport && worker.surface == Some(Surface::Detail))
            {
                worker.token.cancel();
            }
        }
        match surface {
            Surface::Viewport => self.viewport = Some(Task::Render(request)),
            Surface::Detail => self.detail = Some(Task::Render(request)),
        }
        if surface == Surface::Viewport {
            self.failed = false;
        }
    }

    pub fn hold_for_test(&mut self, stage: i32) -> u64 {
        let hold = super::worker_hold::new(stage);
        let id = hold.id();
        self.hold = Some(hold);
        id
    }

    pub fn hit(
        &mut self,
        generation: u64,
        viewport_id: u64,
        id: u64,
        warp: Arc<AwaWarp>,
        point: [f64; 2],
    ) {
        self.input(Task::Hit {
            generation,
            viewport_id,
            id,
            warp,
            point,
        });
    }

    pub fn selection(&mut self, task: Task) {
        self.input(task);
    }

    pub fn cancel_input(&mut self, id: u64) {
        let matches = |task: &Task| match task {
            Task::Hit { id: request, .. } | Task::Selection { id: request, .. } => *request == id,
            _ => false,
        };
        if self.hit.as_ref().is_some_and(matches) {
            self.hit = None;
        }
        if let Some(worker) = self.running.as_ref().filter(|worker| matches(&worker.task)) {
            worker.token.cancel();
        }
    }

    fn input(&mut self, task: Task) {
        if let Some(worker) = &self.running {
            match &worker.task {
                Task::Solve { .. } if self.solve.is_none() => {
                    self.solve = Some(worker.task.clone())
                }
                Task::Render(request)
                    if request.surface == Surface::Viewport && self.viewport.is_none() =>
                {
                    self.viewport = Some(worker.task.clone());
                }
                Task::Render(request)
                    if request.surface == Surface::Detail && self.detail.is_none() =>
                {
                    self.detail = Some(worker.task.clone());
                }
                _ => {}
            }
            worker.token.cancel();
        }
        self.hit = Some(task);
    }

    pub fn busy(&self) -> bool {
        self.running.is_some()
            || self.solve.is_some()
            || self.viewport.is_some()
            || self.detail.is_some()
            || self.hit.is_some()
    }

    pub fn failed(&self) -> bool {
        self.failed
    }

    pub fn poll(&mut self) -> Option<Output> {
        let output = if self
            .running
            .as_ref()
            .is_some_and(|worker| worker.handle.is_finished())
        {
            let worker = self.running.take().expect("finished worker");
            let result = worker.handle.join().ok().flatten();
            if worker.token.cancelled() {
                None
            } else {
                if result.is_none() {
                    match &worker.task {
                        Task::Hit {
                            generation,
                            viewport_id,
                            id,
                            ..
                        } => Some(Output::HitFailed {
                            generation: *generation,
                            viewport_id: *viewport_id,
                            id: *id,
                        }),
                        Task::Selection {
                            generation,
                            viewport_id,
                            id,
                            ..
                        } => Some(Output::SelectionFailed {
                            generation: *generation,
                            viewport_id: *viewport_id,
                            id: *id,
                        }),
                        _ => {
                            if worker.surface != Some(Surface::Detail) {
                                self.failed = true;
                            }
                            None
                        }
                    }
                } else {
                    result
                }
            }
        } else {
            None
        };
        if output.is_some() {
            return output;
        }
        if self.running.is_none() && reap() {
            let next = self
                .hit
                .take()
                .or_else(|| self.solve.take())
                .or_else(|| self.viewport.take())
                .or_else(|| self.detail.take());
            if let Some(task) = next {
                let surface = match &task {
                    Task::Solve { .. } | Task::Hit { .. } | Task::Selection { .. } => None,
                    Task::Render(request) => Some(request.surface),
                };
                let is_hit = matches!(&task, Task::Hit { .. } | Task::Selection { .. });
                let token = JobProgress::new();
                let running_task = task.clone();
                let worker_token = token.clone();
                let stage = match &task {
                    Task::Solve { .. } => 1,
                    Task::Hit { .. } => 2,
                    Task::Render(_) => 3,
                    Task::Selection { .. } => 4,
                };
                let profile_scope = match &task {
                    Task::Solve { .. } => "awa-solve",
                    Task::Hit { .. } => "awa-hit",
                    Task::Selection { .. } => "awa-selection",
                    Task::Render(request) if request.surface == Surface::Detail => "awa-detail",
                    Task::Render(_) => "awa-viewport",
                };
                let profile = pictura_core::job::profile::worker(profile_scope, &token);
                let hold = self.hold.clone();
                let guard = hold.as_ref().map(|hold| hold.worker());
                match std::thread::Builder::new()
                    .name("awa-workspace".into())
                    .spawn(move || {
                        let _profile = profile;
                        let _guard = guard;
                        let output =
                            pictura_core::job::scope(&worker_token, || run(task, &worker_token));
                        if output.is_some() {
                            if let Some(hold) = &hold {
                                hold.checkpoint(stage, &worker_token);
                            }
                        }
                        output
                    }) {
                    Ok(handle) => {
                        self.running = Some(Running {
                            token,
                            handle,
                            surface,
                            task: running_task,
                        })
                    }
                    Err(_) => {
                        token.cancel();
                        match running_task {
                            Task::Hit {
                                generation,
                                viewport_id,
                                id,
                                ..
                            } => {
                                return Some(Output::HitFailed {
                                    generation,
                                    viewport_id,
                                    id,
                                })
                            }
                            Task::Selection {
                                generation,
                                viewport_id,
                                id,
                                ..
                            } => {
                                return Some(Output::SelectionFailed {
                                    generation,
                                    viewport_id,
                                    id,
                                })
                            }
                            _ => {}
                        }
                        if surface != Some(Surface::Detail) && !is_hit {
                            self.failed = true;
                        }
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

fn run(task: Task, job: &Arc<JobProgress>) -> Option<Output> {
    match task {
        Task::Selection {
            generation,
            viewport_id,
            id,
            warp,
            params,
            point,
            preview,
            selected,
            show,
            path_tolerance,
            handle_tolerance,
        } => {
            let selection = warp.workspace_selection_cancellable(
                &params,
                point,
                preview,
                selected,
                show,
                path_tolerance,
                handle_tolerance,
            )?;
            if job.cancelled() {
                None
            } else {
                Some(Output::Selection {
                    generation,
                    viewport_id,
                    id,
                    selection,
                })
            }
        }
        Task::Hit {
            generation,
            viewport_id,
            id,
            warp,
            point,
        } => {
            let point = warp.inverse_cancellable(point)?;
            if job.cancelled() {
                None
            } else {
                Some(Output::Hit {
                    generation,
                    viewport_id,
                    id,
                    point,
                })
            }
        }
        Task::Solve {
            generation,
            params,
            width,
            height,
        } => {
            let warp = AwaWarp::solve_cancellable(&params, width, height)?;
            if job.cancelled() {
                None
            } else {
                Some(Output::Solved {
                    generation,
                    warp: Arc::new(warp),
                    params,
                })
            }
        }
        Task::Render(request) => {
            let source = request
                .source
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .load(job)?;
            let len = request.width.checked_mul(request.height)?.checked_mul(4)?;
            let mut bytes = Vec::with_capacity(len);
            while bytes.len() < len {
                if job.cancelled() {
                    return None;
                }
                bytes.resize(bytes.len().saturating_add(4096).min(len), 0);
            }
            if let Some(warp) = &request.warp {
                warp.render(
                    &source,
                    request.origin,
                    request.zoom,
                    (request.width, request.height),
                    &mut bytes,
                )?;
            } else {
                source.render(
                    request.origin,
                    request.zoom,
                    (request.width, request.height),
                    &mut bytes,
                )?;
            }
            if job.cancelled() {
                return None;
            }
            let mut mesh = Vec::new();
            if let Some(warp) = &request.mesh_warp {
                for line in warp.workspace_mesh_cancellable(request.mesh_preview)? {
                    for point in line {
                        if mesh.len().is_multiple_of(512) && job.cancelled() {
                            return None;
                        }
                        mesh.extend(point);
                    }
                    mesh.extend([f64::NAN, f64::NAN]);
                }
            }
            if job.cancelled() {
                return None;
            }
            let geometry = if request.surface == Surface::Viewport {
                request.geometry_warp.workspace_constraints_cancellable(
                    &request.geometry_params,
                    request.mesh_preview,
                )?
            } else {
                Vec::new()
            };
            if job.cancelled() {
                return None;
            }
            Some(Output::Rendered {
                generation: request.generation,
                id: request.id,
                surface: request.surface,
                width: request.width,
                height: request.height,
                bytes,
                mesh,
                geometry,
            })
        }
    }
}
