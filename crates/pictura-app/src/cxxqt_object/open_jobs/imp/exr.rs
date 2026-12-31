//! OpenEXR open (#1507): scene-linear 32-bit documents tagged with the file's
//! own primaries. The incoming-profile policy does not apply, since the
//! format has no display encoding to convert from.
use super::*;

/// What a view remembers about the OpenEXR file at its path.
#[derive(Clone)]
pub(in crate::cxxqt_object) struct ExrSource {
    path: String,
    /// What the open left out, for the user.
    notice: Option<String>,
    /// What saving over the file would lose.
    overwrite_loses: Option<String>,
    /// The file's own pixel type and compression.
    options: pictura_codec::ExrOptions,
}

impl ExrSource {
    /// The state after the document was written to `path` with `options`.
    pub(in crate::cxxqt_object) fn saved(path: &str, options: pictura_codec::ExrOptions) -> Self {
        Self {
            path: path.to_string(),
            notice: None,
            overwrite_loses: None,
            options,
        }
    }

    /// The source when `path` is still the file it describes.
    pub(in crate::cxxqt_object) fn at<'a>(
        source: &'a Option<Self>,
        path: &str,
    ) -> Option<&'a Self> {
        source.as_ref().filter(|source| source.path == path)
    }

    pub(in crate::cxxqt_object) fn notice(&self) -> Option<&str> {
        self.notice.as_deref()
    }

    pub(in crate::cxxqt_object) fn overwrite_loses(&self) -> Option<&str> {
        self.overwrite_loses.as_deref()
    }

    pub(in crate::cxxqt_object) fn options(&self) -> pictura_codec::ExrOptions {
        self.options
    }
}

/// What an open learned besides its document.
#[derive(Default)]
pub(super) struct Report {
    /// Why the file was refused, when the decoder can say.
    pub(super) refusal: Option<String>,
    pub(super) source: Option<ExrSource>,
}

pub(super) fn open(bytes: &[u8], path: &str, name: &str, report: &mut Report) -> Option<Document> {
    let (budget, _) = open_budget();
    match pictura_codec::decode_exr_document(bytes, name, budget) {
        Ok(image) => {
            report.source = Some(ExrSource {
                path: path.to_string(),
                notice: image.omitted,
                overwrite_loses: image.overwrite_loses,
                options: image.options,
            });
            Some(image.doc)
        }
        Err(error) => {
            report.refusal = Some(error.to_string());
            None
        }
    }
}

/// Why the image at `path` cannot be imported, for a caller whose import only
/// failed; empty when its decoder gives no reason.
pub fn image_refusal(path: &QString) -> QString {
    use crate::cxxqt_object::helpers::safe_io;
    safe_io::read_capped(path.to_string(), safe_io::import_file_limit())
        .filter(|bytes| pictura_codec::is_exr(bytes))
        .and_then(|bytes| {
            let mut report = Report::default();
            open(&bytes, "", "", &mut report);
            report.refusal
        })
        .map(QString::from)
        .unwrap_or_default()
}
