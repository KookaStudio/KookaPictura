//! The decoded source a dialog's Smart Object previews share while the render
//! cache does not hold it. Preview workers fill it; the view only swaps it out.

use std::sync::{Arc, Mutex};

use pictura_render::PreparedSmartSource;

use super::super::document_session::PreviewBaseline;
use super::super::state::PictureViewRust;

type Prepared = PreparedSmartSource<'static>;

#[derive(Clone, Debug, PartialEq, Eq)]
pub(super) struct Target {
    generation: u64,
    revision: u64,
    path: String,
    payload: u64,
}

impl Target {
    /// Stamps the payload identity on the pre-preview layer, so call it before
    /// `pre_preview_sources` clones that layer for a worker.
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
        Some(Self {
            generation: rust.session.document_generation,
            revision: rust.session.content_revision,
            path: path.to_owned(),
            payload: layer.smart_object()?.payload_identity()?,
        })
    }
}

/// The last decode's target and outcome; `None` records a refusal.
#[derive(Default)]
struct Slot(Option<(Target, Option<Arc<Prepared>>)>);

/// Handles share one slot. A worker keeps the handle it started with, so
/// replacing the view's handle strands late results instead of waiting.
#[derive(Clone, Default)]
pub(super) struct SmartSourceCache(Arc<Mutex<Slot>>);

impl SmartSourceCache {
    /// The source for `target`, decoding on the calling worker at most once.
    /// The lock is held for the bounded decode, so a second preview worker
    /// reuses the first one's result. Never call this on the UI thread.
    pub(super) fn get_or_decode(
        &self,
        target: &Target,
        decode: impl FnOnce() -> Option<Prepared>,
    ) -> Option<Arc<Prepared>> {
        let mut slot = self.0.lock().unwrap_or_else(|e| e.into_inner());
        if let Some((held, source)) = &slot.0 {
            if held == target {
                return source.clone();
            }
        }
        // Release the old reservation before asking for the next one.
        slot.0 = None;
        let cancelled = || pictura_core::job::current().is_some_and(|job| job.cancelled());
        if cancelled() {
            return None;
        }
        let source = decode().map(Arc::new);
        if source.is_none() && cancelled() {
            return None;
        }
        slot.0 = Some((target.clone(), source.clone()));
        source
    }
}

#[cfg(test)]
mod tests;
