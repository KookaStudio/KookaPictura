//! Paste As Paths and Shape Layer from clipboard PDF artwork
//! (`interop/vector-paste-as`, #1789). The outlines are the painted paths of
//! the PDF's first page; approximate, as CS6 reads Illustrator's clipboard data.

use super::vector_pdf_import_limit;
use super::{PictureView, Pin, QString};
use crate::cxxqt_object::edit::{structural_after, Edit};
use crate::cxxqt_object::paths::ActivePath;
use cxx_qt::CxxQtType;
use pictura_codec::pdf::import::artwork_paths;
use pictura_core::path::{Subpath, VectorPath};

/// CS6 reads a document without ResolutionInfo as 72 ppi.
const DEFAULT_PPI: f64 = 72.0;

pub fn pdf_artwork_path_count(bytes: &[u8]) -> i32 {
    read(bytes).map_or(0, |paths| paths.len().min(i32::MAX as usize) as i32)
}

fn read(bytes: &[u8]) -> Option<Vec<Subpath>> {
    if (bytes.len() as u64) > vector_pdf_import_limit() {
        return None;
    }
    artwork_paths(bytes).filter(|paths| !paths.is_empty())
}

/// `subpaths` in points (y up) scaled to `ppi`, flipped to the canvas's
/// top-left origin, and centred on a `width` × `height` canvas.
pub(super) fn placed(
    mut subpaths: Vec<Subpath>,
    ppi: f64,
    width: u32,
    height: u32,
) -> Option<Vec<Subpath>> {
    let scale = if ppi.is_finite() && ppi > 0.0 {
        ppi / 72.0
    } else {
        1.0
    };
    for subpath in &mut subpaths {
        subpath.transform([scale, 0.0, 0.0, -scale, 0.0, 0.0]);
    }
    let mut path = VectorPath::default();
    path.subpaths = subpaths;
    let (left, top, right, bottom) = (0..path.subpaths.len())
        .filter_map(|index| path.subpath_bounds(index))
        .reduce(|(l, t, r, b), (l2, t2, r2, b2)| (l.min(l2), t.min(t2), r.max(r2), b.max(b2)))?;
    let dx = f64::from(width) / 2.0 - (left + right) / 2.0;
    let dy = f64::from(height) / 2.0 - (top + bottom) / 2.0;
    let mut subpaths = path.subpaths;
    for subpath in &mut subpaths {
        subpath.translate(dx, dy);
    }
    Some(subpaths)
}

/// The clipboard outlines placed for the view's document.
fn document_paths(view: &PictureView, bytes: &[u8]) -> Option<Vec<Subpath>> {
    // ponytail: parsed again here after the dialog's enablement count; one
    // more pure-Rust pass over a clipboard-sized PDF, on the GUI thread.
    let paths = read(bytes)?;
    let doc = view.rust().session.doc.as_ref()?;
    let ppi = pictura_codec::document_resolution(doc).map_or(DEFAULT_PPI, |r| r.ppi);
    placed(paths, ppi, doc.width, doc.height)
}

pub fn paste_pdf_work_path(mut view: Pin<&mut PictureView>, bytes: &[u8]) -> bool {
    if view.rust().session.read_only() {
        return false;
    }
    let Some(subpaths) = document_paths(&view, bytes) else {
        return false;
    };
    let mut pasted = false;
    view.as_mut().edit("Paste", |rust| {
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let mut work = VectorPath::default();
        for subpath in subpaths {
            work.add_subpath(subpath);
        }
        work.finish_editing();
        doc.work_path = work;
        rust.paths.set_active(ActivePath::Work);
        rust.paths.set_on_layer(false);
        rust.paths.set_editing(None);
        pasted = true;
        Edit::Meta
    });
    pasted
}

pub fn paste_pdf_shape_layer(
    mut view: Pin<&mut PictureView>,
    bytes: &[u8],
    foreground: u32,
) -> QString {
    if view.rust().session.read_only() {
        return QString::default();
    }
    let Some(subpaths) = document_paths(&view, bytes) else {
        return QString::default();
    };
    let [_, r, g, b] = foreground.to_be_bytes();
    let mut created = String::new();
    view.as_mut().edit("Paste", |rust| {
        let above = rust
            .layer_target
            .anchor()
            .map(str::to_string)
            .unwrap_or_default();
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let path = pictura_render::add_shape_layer(
            doc,
            &above,
            [r, g, b, 255],
            "Shape",
            &subpaths[0],
            None,
        );
        if path.is_empty() {
            return Edit::None;
        }
        let (width, height) = (doc.width, doc.height);
        if subpaths.len() > 1 {
            if let Some(layer) = pictura_render::resolve_path_mut(doc, &path) {
                pictura_render::set_layer_shape_paths(layer, &subpaths, width, height);
            }
        }
        let damage = pictura_render::damage::influence(doc, &path);
        rust.select_only_layer(&path);
        created = path;
        structural_after(damage.map(|rect| vec![rect]))
    });
    QString::from(created.as_str())
}

#[cfg(test)]
mod tests {
    use super::placed;
    use pictura_core::path::VectorPath;

    #[test]
    fn pdf_paths_follow_resolution_and_centre() {
        let mut square = VectorPath::default();
        for (x, y) in [(0.0, 0.0), (10.0, 0.0), (10.0, 10.0), (0.0, 10.0)] {
            square.append_corner(x, y);
        }
        square.close_active_subpath();
        square.finish_editing();
        let placed = placed(square.subpaths, 144.0, 100, 100).expect("bounds");
        let anchors: Vec<_> = placed[0].points.iter().map(|p| p.anchor).collect();
        assert_eq!(
            anchors,
            vec![(40.0, 60.0), (60.0, 60.0), (60.0, 40.0), (40.0, 40.0)],
            "two pixels per point, y flipped, centred at (50, 50)"
        );
        assert!(placed[0].closed);
        assert!(super::placed(Vec::new(), 72.0, 10, 10).is_none());
    }
}
