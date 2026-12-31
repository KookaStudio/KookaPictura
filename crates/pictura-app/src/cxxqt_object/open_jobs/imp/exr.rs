//! OpenEXR open (#1507): scene-linear 32-bit documents tagged with the file's
//! own primaries. The incoming-profile policy does not apply, since the
//! format has no display encoding to convert from.
use super::*;

/// What an open tells the user besides its result.
#[derive(Default)]
pub(super) struct Report {
    /// Why the file was refused, when the decoder can say.
    pub(super) refusal: Option<String>,
    pub(super) warnings: Vec<String>,
}

pub(super) fn open(bytes: &[u8], name: &str, report: &mut Report) -> Option<Document> {
    let (budget, _) = open_budget();
    match pictura_codec::decode_exr_document(bytes, name, budget) {
        Ok(image) => {
            report.warnings.extend(image.omitted);
            Some(image.doc)
        }
        Err(error) => {
            report.refusal = Some(error.to_string());
            None
        }
    }
}
