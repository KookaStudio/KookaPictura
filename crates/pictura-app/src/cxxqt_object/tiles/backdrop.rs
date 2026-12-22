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

/// The backdrop a tile job reads, and the root layer it resumes at.
pub(super) type JobBackdrop = (Arc<Mutex<StrokeBackdrop>>, usize);

/// The root index a stroke on the layer at `path` resumes at, or `None` for a
/// nested layer.
fn root_index(path: &str) -> Option<usize> {
    if path.contains('/') {
        return None;
    }
    path.parse().ok()
}

impl PictureViewRust {
    /// Serve refreshes from the backdrop for a stroke on the layer at `path`,
    /// or stop serving them with `None`.
    pub(in crate::cxxqt_object) fn arm_stroke_backdrop(&mut self, path: Option<&str>) {
        self.backdrop_resume = path.and_then(root_index);
        if self.backdrop_resume.is_some() {
            if let Ok(mut backdrop) = self.stroke_backdrop.try_lock() {
                let budget = pictura_core::memory::governor().render_cache_budget();
                backdrop.set_budget(usize::try_from(budget).unwrap_or(usize::MAX));
            }
        }
    }

    /// The backdrop a tile job started now should read, while one is armed.
    pub(super) fn job_backdrop(&self) -> Option<JobBackdrop> {
        Some((Arc::clone(&self.stroke_backdrop), self.backdrop_resume?))
    }

    /// The CPU region composite of `aligned` from the armed backdrop, written
    /// to an authoritative composite as `DocumentComposite::refresh` would, or
    /// `None` when the plain composite must run.
    pub(super) fn backdrop_refresh(&mut self, aligned: PsdRect) -> Option<Vec<Refreshed>> {
        let k = self.backdrop_resume?;
        let doc = self.session.doc.as_mut()?;
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        };
        let rect = aligned.intersect(whole)?;
        let buffer = self
            .stroke_backdrop
            .try_lock()
            .ok()?
            .composite_region(doc, k, rect)?;
        if doc.composite_is_authoritative() {
            DocumentComposite::new(doc).patch(&buffer, rect.left, rect.top);
        }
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
    if let Some((cache, k)) = backdrop.filter(|_| painting) {
        let raw = cache
            .lock()
            .unwrap_or_else(PoisonError::into_inner)
            .composite_region(doc, *k, rect);
        if let Some(raw) = raw {
            return into_rgba_frame(pictura_codec::display_to_srgb(doc, &raw).into_owned());
        }
    }
    display_region(doc, rect, painting)
}

#[cfg(test)]
#[path = "backdrop_tests.rs"]
mod tests;
