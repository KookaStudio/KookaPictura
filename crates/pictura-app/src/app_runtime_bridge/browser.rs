use crate::cxxqt_object::helpers::browser::{metadata_rows, thumbnail};
use cxx_qt_lib::{QImage, QString, QStringList};

pub(super) fn browser_thumbnail(path: &QString, max_side: i32) -> QImage {
    thumbnail(&path.to_string(), max_side)
}

pub(super) fn browser_metadata(path: &QString) -> QStringList {
    metadata_rows(&path.to_string())
}
