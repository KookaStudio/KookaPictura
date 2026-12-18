use std::sync::mpsc::{sync_channel, Receiver};
use std::sync::Arc;
use std::thread::{Builder, JoinHandle};

use pictura_render::{ColdSmartSource, PreparedSmartSource};

use super::super::document_session::PreviewBaseline;
use super::super::state::PictureViewRust;

type Prepared = PreparedSmartSource<'static>;

#[derive(Debug, PartialEq, Eq)]
pub(super) struct Target {
    generation: u64,
    revision: u64,
    path: String,
    payload: u64,
}

impl Target {
    pub(super) fn current(rust: &PictureViewRust) -> Option<Self> {
        let path = rust.layer_target.single()?;
        let baseline = rust
            .session
            .live
            .filter_preview()
            .filter(|preview| preview.layer_path == path)
            .map(|preview| &preview.baseline);
        let layer = match baseline {
            Some(PreviewBaseline::Layer(original)) => original.as_ref(),
            _ => pictura_render::resolve_path(rust.session.doc.as_ref()?, path)?,
        };
        // Stamp the retained baseline before pre_preview_sources clones it.
        Some(Self {
            generation: rust.session.document_generation,
            revision: rust.session.content_revision,
            path: path.to_owned(),
            payload: layer.smart_object()?.payload_plane()?.ident(),
        })
    }
}

struct Running {
    thread: JoinHandle<()>,
    receiver: Option<Receiver<Option<Prepared>>>,
}

#[derive(Default)]
pub(super) struct SmartSourceJob {
    target: Option<Target>,
    running: Option<Running>,
    prepared: Option<Arc<Prepared>>,
    settled: bool,
    pub(super) force_cold: bool,
}

impl SmartSourceJob {
    pub(super) fn source(&mut self, target: &Target) -> Option<Arc<Prepared>> {
        if self.target.as_ref().is_some_and(|old| old != target) {
            self.discard();
        }
        self.reap();
        self.prepared.clone()
    }

    pub(super) fn prepared_for(&self, target: &Target) -> Option<&Prepared> {
        self.prepared
            .as_deref()
            .filter(|_| self.target.as_ref() == Some(target))
    }

    pub(super) fn request(&mut self, target: Target, job: ColdSmartSource) {
        self.start(target, move || job.decode());
    }

    fn start(&mut self, target: Target, build: impl FnOnce() -> Option<Prepared> + Send + 'static) {
        if self.target.as_ref().is_some_and(|old| old != &target) {
            self.discard();
        }
        self.reap();
        self.target = Some(target);
        if self.running.is_some() || self.settled {
            return;
        }

        let (sender, receiver) = sync_channel(1);
        match Builder::new()
            .name("smart-preview-source".into())
            .spawn(move || {
                let _ = sender.send(build());
            }) {
            Ok(thread) => {
                self.running = Some(Running {
                    thread,
                    receiver: Some(receiver),
                })
            }
            Err(_) => self.settled = true,
        }
    }

    pub(super) fn pending(&self) -> bool {
        self.target.is_some() && self.running.is_some() && !self.settled
    }

    pub(super) fn discard(&mut self) {
        self.target = None;
        self.prepared = None;
        self.settled = false;
        if let Some(running) = self.running.as_mut() {
            running.receiver = None;
        }
        self.reap();
    }

    fn reap(&mut self) {
        if !self
            .running
            .as_ref()
            .is_some_and(|running| running.thread.is_finished())
        {
            return;
        }
        let Some(Running { thread, receiver }) = self.running.take() else {
            return;
        };
        let _ = thread.join();
        if let Some(receiver) = receiver {
            self.prepared = receiver.try_recv().ok().flatten().map(Arc::new);
            self.settled = true;
        }
    }
}

#[cfg(test)]
mod tests;
