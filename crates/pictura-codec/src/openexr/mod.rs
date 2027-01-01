//! OpenEXR import and export (#1507) over the pure-Rust `exr` crate: 32-bit
//! RGB and Grayscale documents in scene-linear light. The channel layouts and
//! their document modes are in `openspec/specs/interop/openexr-file-io`.
//!
//! The module is not named `exr`, which would shadow the crate.

mod images;
mod luma_chroma;
mod read;
mod subsampled;
mod write;

pub use read::{decode, decode_document, ExrDocument};
pub(crate) use write::encode_stored;
pub use write::{save, supports_document, ExrOptions};

/// The largest finite half float, standing in for an infinite sample.
const HALF_MAX: f32 = 65504.0;

/// Whether `bytes` start with the OpenEXR magic number. Content decides, not
/// the file name.
pub fn is_exr(bytes: &[u8]) -> bool {
    bytes.starts_with(&[0x76, 0x2f, 0x31, 0x01])
}
