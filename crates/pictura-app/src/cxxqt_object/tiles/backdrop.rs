//! Region refreshes and worker tiles served from the stroke backdrop (#1944):
//! while a layer stroke is live, the composite below the painted root layer
//! comes from cached blocks and only the painted layer and those above it
//! composite.
//!
//! The tile worker holds the backdrop's lock while it composites; the GUI
//! thread only ever tries it, and composites plainly when the worker has it.

use std::sync::{Arc, Mutex, PoisonError};

use pictura_core::{Document, PixelBuffer, PsdRect};
use pictura_render::{Backend, DocumentComposite, Refreshed, StrokeBackdrop};

use super::{display_region, into_rgba_frame, PictureViewRust};

/// The backdrop a tile job reads, the root layer it resumes at, and the byte
/// budget to hold it to.
pub(super) type JobBackdrop = (Arc<Mutex<StrokeBackdrop>>, usize, usize);

/// The root index a stroke on the layer at `path` resumes at, or `None` for a
/// nested layer.
fn root_index(path: &str) -> Option<usize> {
    if path.contains('/') {
        return None;
    }
    path.parse().ok()
}

/// Hold a locked backdrop to `budget`. The budget is applied on every lock
/// rather than once when a stroke arms, so a tile job holding the lock at that
/// moment cannot make the stroke miss a Memory Usage change.
fn hold_to(backdrop: &mut StrokeBackdrop, budget: usize) {
    if backdrop.budget() != budget {
        backdrop.set_budget(budget);
    }
}

impl PictureViewRust {
    /// Serve refreshes from the backdrop for a stroke on the layer at `path`,
    /// or stop serving them with `None`.
    pub(in crate::cxxqt_object) fn arm_stroke_backdrop(&mut self, path: Option<&str>) {
        self.backdrop_resume = path.and_then(root_index);
        if self.backdrop_resume.is_some() {
            let budget = pictura_core::memory::governor().render_cache_budget();
            self.backdrop_budget = usize::try_from(budget).unwrap_or(usize::MAX);
        }
    }

    /// The backdrop a tile job started now should read, while one is armed.
    pub(super) fn job_backdrop(&self) -> Option<JobBackdrop> {
        Some((
            Arc::clone(&self.stroke_backdrop),
            self.backdrop_resume?,
            self.backdrop_budget,
        ))
    }

    /// The CPU region composite of `aligned` from the armed backdrop, written
    /// to the document composite as `DocumentComposite::refresh` would, or
    /// `None` when the plain composite must run.
    pub(super) fn backdrop_refresh(&mut self, aligned: PsdRect) -> Option<Vec<Refreshed>> {
        let k = self.backdrop_resume?;
        let budget = self.backdrop_budget;
        let doc = self.session.doc.as_mut()?;
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        };
        let rect = aligned.intersect(whole)?;
        let buffer = {
            let mut backdrop = self.stroke_backdrop.try_lock().ok()?;
            hold_to(&mut backdrop, budget);
            backdrop.composite_region(doc, k, rect)?
        };
        // `patch` also drops a stored composite the document no longer keeps.
        DocumentComposite::new(doc).patch(&buffer, rect.left, rect.top);
        Some(vec![Refreshed {
            buffer,
            rect,
            backend: Backend::Cpu,
            blend_ns: None,
        }])
    }
}

/// [`display_region`] for a tile job: a painting job with a backdrop reads the
/// composite below the painted layer from it.
pub(super) fn job_display_region(
    backdrop: Option<&JobBackdrop>,
    doc: &Document,
    rect: PsdRect,
    painting: bool,
) -> PixelBuffer {
    if let Some((cache, k, budget)) = backdrop.filter(|_| painting) {
        let raw = {
            let mut backdrop = cache.lock().unwrap_or_else(PoisonError::into_inner);
            hold_to(&mut backdrop, *budget);
            backdrop.composite_region(doc, *k, rect)
        };
        if let Some(raw) = raw {
            return into_rgba_frame(pictura_codec::display_to_srgb(doc, &raw).into_owned());
        }
    }
    display_region(doc, rect, painting)
}

#[cfg(test)]
#[path = "backdrop_tests.rs"]
mod tests;
