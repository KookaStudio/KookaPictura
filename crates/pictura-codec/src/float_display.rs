//! 32-bit samples to sRGB in float (#1507), for the canvas of a profiled
//! 32-bit document and for the 8-bit edges of an OpenEXR import.

use std::cell::RefCell;

use pictura_color::{FloatTransform, Profile};
use pictura_core::{ColorMode, Document};

struct Cached {
    icc: Vec<u8>,
    transform: Option<FloatTransform>,
}

thread_local! {
    static CACHE: RefCell<Option<Cached>> = const { RefCell::new(None) };
}

/// Convert `pixels` from `icc` to sRGB in place. False, leaving them as they
/// are, for an sRGB or unusable profile.
pub(crate) fn profile_to_srgb(icc: &[u8], pixels: &mut [[f32; 3]]) -> bool {
    CACHE.with(|cell| {
        let mut slot = cell.borrow_mut();
        if slot.as_ref().map(|c| c.icc.as_slice()) != Some(icc) {
            let transform = Profile::from_icc(icc)
                .ok()
                .filter(|p| !p.is_srgb())
                .and_then(|p| FloatTransform::new(&p, &Profile::srgb()).ok());
            *slot = Some(Cached {
                icc: icc.to_vec(),
                transform,
            });
        }
        let Some(transform) = slot.as_ref().and_then(|c| c.transform.as_ref()) else {
            return false;
        };
        transform.apply(pixels);
        true
    })
}

/// Convert a 32-bit RGB or Grayscale document's display samples from its own
/// profile to sRGB in place. False when the document has no profile of its own
/// mode that needs it; the caller then uses the 8-bit path.
pub fn float_to_srgb(doc: &Document, pixels: &mut [[f32; 3]]) -> bool {
    let Some(icc) = doc.source.working_profile().as_deref() else {
        return false;
    };
    let gray = doc.mode == ColorMode::Grayscale;
    if doc.source.mode().is_some() || gray != (icc.get(16..20) == Some(b"GRAY")) {
        return false;
    }
    profile_to_srgb(icc, pixels)
}
