//! Native JPEG 2000 and AVIF open, and their incoming-profile handling.
use super::*;

pub(super) fn open(
    bytes: &[u8],
    name: &str,
    options: &pictura_codec::OpenOptions,
) -> Option<Document> {
    let (budget, _) = open_budget();
    let doc = pictura_codec::decode_jpeg2000_document(bytes, name, budget)?;
    apply_policy(doc, options)
}

/// Open an AVIF (#1834): native depth and profile, as JPEG 2000.
pub(super) fn open_avif(
    bytes: &[u8],
    name: &str,
    options: &pictura_codec::OpenOptions,
) -> Option<Document> {
    let (budget, _) = open_budget();
    let doc = pictura_codec::decode_avif_document(bytes, name, budget)?;
    apply_policy(doc, options)
}

/// Apply the incoming profile policy of the document's model to a natively
/// decoded Gray or RGB document whose working profile is the file's own. A
/// Gray file stays Grayscale: Convert transforms it to the working Gray.
fn apply_policy(mut doc: Document, options: &pictura_codec::OpenOptions) -> Option<Document> {
    let gray = doc.document_color_mode() == ColorMode::Grayscale;
    let policy = match options.gray_policy {
        Some(policy) if gray => policy,
        _ => options.policy,
    };
    let profile = doc.source.working_profile().as_deref().map(|p| p.to_vec());
    match (policy, profile) {
        (Policy::Off, _) => {
            let retained = doc.source.jpeg2000_indexed().clone();
            doc.source.set_working_profile(None);
            doc.source.set_jpeg2000_indexed(retained);
        }
        (Policy::Convert, Some(icc)) if gray => {
            let working = options.working_gray.as_deref();
            let target = working.and_then(|w| pictura_codec::Profile::from_icc(w).ok());
            if let (Some(working), Some(dst)) = (working, target) {
                if !pictura_codec::same_icc(&icc, working) {
                    if !pictura_codec::convert_gray_document_with(
                        &mut doc,
                        &dst,
                        None,
                        options.conversion,
                    ) {
                        return None;
                    }
                    doc.source.set_original_profile(Some(icc.into()));
                }
            }
        }
        (Policy::Convert, Some(icc)) => {
            let src = pictura_codec::Profile::from_icc(&icc).ok()?;
            if !src.is_srgb()
                && !pictura_codec::convert_document_with(
                    &mut doc,
                    &pictura_codec::Profile::srgb(),
                    options.conversion,
                )
            {
                return None;
            }
            doc.source.set_original_profile(Some(icc.into()));
        }
        _ => {}
    }
    Some(doc)
}
