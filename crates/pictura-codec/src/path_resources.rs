//! The document's Work Path (image resource 1025) and saved paths (2000-2997).
//!
//! A path resource's data is the same 26-byte path records a `vmsk` block
//! carries, without the version/flags header; a saved path's name is the
//! resource's Pascal name. The read derives `work_path` / `saved_paths`; the
//! write re-emits the section byte-for-byte while those still decode from it,
//! and otherwise replaces every path resource with the document's current paths.
//! The clipping-path resource (2999) names the designated saved path; it reads
//! into `clipping_path` and is rewritten only when the designation changes.

use pictura_core::path::{ClippingPath, NamedPath, Subpath, VectorPath};
use pictura_core::Document;

use crate::image_resources::{
    decode_section, encode_image_resources, frame_image_resource, ImageResource,
};
use crate::vector_mask::{decode_path_records, encode_path_records};

const WORK_PATH: u16 = 1025;
const SAVED_FIRST: u16 = 2000;
const SAVED_LAST: u16 = 2997;
const CLIPPING_PATH: u16 = 2999;

fn is_path_resource(id: u16) -> bool {
    id == WORK_PATH || (SAVED_FIRST..=SAVED_LAST).contains(&id)
}

/// True for the Work Path, saved paths and the clipping designation.
pub(crate) fn is_path_or_clipping(id: u16) -> bool {
    is_path_resource(id) || id == CLIPPING_PATH
}

fn vector_path(subpaths: Vec<Subpath>) -> VectorPath {
    let mut path = VectorPath::default();
    for subpath in subpaths {
        path.add_subpath(subpath);
    }
    path
}

/// The Work Path and saved paths `section` decodes to at `width`×`height`. A
/// malformed path resource is skipped.
fn decode_paths(section: &[u8], width: u32, height: u32) -> (VectorPath, Vec<NamedPath>) {
    let mut work = VectorPath::default();
    let mut saved = Vec::new();
    for resource in decode_section(section).0 {
        if !is_path_resource(resource.id) {
            continue;
        }
        let Some(subpaths) = decode_path_records(&resource.data, width, height) else {
            continue;
        };
        if resource.id == WORK_PATH {
            work = vector_path(subpaths);
        } else {
            saved.push(NamedPath {
                name: resource.name,
                path: vector_path(subpaths),
            });
        }
    }
    (work, saved)
}

/// Derive the document's Work Path, saved paths and clipping path from its
/// preserved image-resource section.
pub fn resolve_paths(doc: &mut Document) {
    let (work, saved) = decode_paths(&doc.image_resources, doc.width, doc.height);
    doc.work_path = work;
    doc.saved_paths = saved;
    doc.clipping_path = stored_clipping(&doc.image_resources).flatten();
}

/// A 2999 payload: a Pascal name, then optionally the flatness as 16.16 fixed
/// point (signed integer part, unsigned fraction, big-endian) and a 2-byte
/// fill rule. The layout is GIMP's (Adobe's specification gives only the
/// name); a zero or missing flatness is the device default.
fn decode_clipping(data: &[u8]) -> Option<ClippingPath> {
    let len = usize::from(*data.first()?);
    let name = String::from_utf8_lossy(data.get(1..1 + len)?).into_owned();
    let flatness = data.get(1 + len..5 + len).and_then(|fixed| {
        let whole = i16::from_be_bytes([fixed[0], fixed[1]]);
        let fraction = u16::from_be_bytes([fixed[2], fixed[3]]);
        let value = f64::from(whole) + f64::from(fraction) / 65536.0;
        (value > 0.0).then_some(value)
    });
    Some(ClippingPath { name, flatness })
}

fn encode_clipping(clip: &ClippingPath) -> Vec<u8> {
    let mut name = clip.name.as_bytes();
    if name.len() > 255 {
        let mut end = 255;
        while !clip.name.is_char_boundary(end) {
            end -= 1;
        }
        name = &name[..end];
    }
    let mut out = Vec::with_capacity(name.len() + 7);
    out.push(name.len() as u8);
    out.extend_from_slice(name);
    let fixed = (clip.flatness.unwrap_or(0.0).clamp(0.0, 32767.0) * 65536.0).round() as u32;
    out.extend_from_slice(&fixed.to_be_bytes());
    out.extend_from_slice(&1u16.to_be_bytes());
    out
}

/// The 2999 designation `section` holds: `None` without the resource,
/// `Some(None)` when it is malformed.
fn stored_clipping(section: &[u8]) -> Option<Option<ClippingPath>> {
    decode_section(section)
        .0
        .into_iter()
        .find(|resource| resource.id == CLIPPING_PATH)
        .map(|resource| decode_clipping(&resource.data))
}

/// The designated clipping path, if it still names a saved path.
pub(crate) fn clipping_path(doc: &Document) -> Option<(&NamedPath, Option<f64>)> {
    let clip = doc.clipping_path.as_ref()?;
    doc.saved_paths
        .iter()
        .find(|path| path.name == clip.name)
        .map(|path| (path, clip.flatness))
}

/// The image-resource section a save of `doc` under header mode `mode_code`
/// emits: the ICC-filtered section with the document's current paths.
pub(crate) fn output_resources(doc: &Document, mode_code: u16) -> Vec<u8> {
    with_document_paths(doc, crate::icc::resources_for_output(doc, mode_code))
}

/// The document's current path resources (Work Path, saved paths and clipping
/// designation) for a raster container's Photoshop block. Stored bytes are kept
/// while the document still decodes from them; otherwise they are re-encoded.
pub(crate) fn raster_resources(doc: &Document) -> Vec<ImageResource> {
    let section = with_document_paths(doc, doc.image_resources.to_vec());
    decode_section(&section)
        .0
        .into_iter()
        .filter(|resource| is_path_or_clipping(resource.id))
        .collect()
}

/// `section` with its path resources standing for the document's current
/// Work Path and saved paths, and its 2999 for the clipping designation. Each
/// is rewritten only when it no longer matches, so an unedited file keeps its
/// original bytes.
pub(crate) fn with_document_paths(doc: &Document, section: Vec<u8>) -> Vec<u8> {
    let (work, saved) = decode_paths(&section, doc.width, doc.height);
    let same_saved = saved.len() == doc.saved_paths.len()
        && saved
            .iter()
            .zip(&doc.saved_paths)
            .all(|(a, b)| a.name == b.name && a.path.subpaths == b.path.subpaths);
    let same_paths = work.subpaths == doc.work_path.subpaths && same_saved;
    let same_clip = match stored_clipping(&section) {
        None => doc.clipping_path.is_none(),
        Some(stored) => stored.is_some() && stored == doc.clipping_path,
    };
    if same_paths && same_clip {
        return section;
    }
    let (resources, consumed) = decode_section(&section);
    let mut kept: Vec<_> = resources
        .into_iter()
        .filter(|r| {
            !(is_path_resource(r.id) && !same_paths) && !(r.id == CLIPPING_PATH && !same_clip)
        })
        .collect();
    let records = |path: &VectorPath| {
        let mut out = Vec::new();
        encode_path_records(
            &path.subpaths,
            doc.width,
            doc.height,
            pictura_core::VectorFillRule::EvenOdd,
            &mut out,
        );
        out
    };
    if !same_paths {
        if !doc.work_path.is_empty() {
            kept.push(frame_image_resource(
                WORK_PATH,
                "",
                &records(&doc.work_path),
            ));
        }
        // ponytail: past the 998 saved-path ids the rest are dropped on save.
        for (id, named) in (SAVED_FIRST..=SAVED_LAST).zip(&doc.saved_paths) {
            kept.push(frame_image_resource(id, &named.name, &records(&named.path)));
        }
    }
    if !same_clip {
        if let Some(clip) = &doc.clipping_path {
            kept.push(frame_image_resource(
                CLIPPING_PATH,
                "",
                &encode_clipping(clip),
            ));
        }
    }
    let mut out = encode_image_resources(&kept);
    out.extend_from_slice(&section[consumed..]);
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::path::PathPoint;
    use pictura_core::{BitDepth, ColorMode};

    fn corner(x: f64, y: f64) -> PathPoint {
        PathPoint {
            anchor: (x, y),
            in_handle: None,
            out_handle: None,
            smooth: false,
        }
    }

    fn triangle() -> VectorPath {
        vector_path(vec![Subpath {
            points: vec![corner(10.0, 10.0), corner(90.0, 20.0), corner(50.0, 70.0)],
            closed: true,
        }])
    }

    fn curve() -> VectorPath {
        vector_path(vec![Subpath {
            points: vec![
                PathPoint {
                    anchor: (20.0, 50.0),
                    in_handle: None,
                    out_handle: Some((30.0, 25.0)),
                    smooth: false,
                },
                PathPoint {
                    anchor: (80.0, 50.0),
                    in_handle: Some((70.0, 25.0)),
                    out_handle: Some((90.0, 75.0)),
                    smooth: true,
                },
            ],
            closed: false,
        }])
    }

    #[test]
    fn work_and_saved_paths_survive_a_psd_round_trip() {
        let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = triangle();
        doc.saved_paths = vec![
            NamedPath {
                name: "Outline".into(),
                path: curve(),
            },
            NamedPath {
                name: "Path 2".into(),
                path: triangle(),
            },
        ];
        let bytes = crate::write_psd(&doc).expect("write");
        let back = crate::read_psd(&bytes).expect("read");
        assert_close(&back.work_path, &doc.work_path);
        let names: Vec<_> = back.saved_paths.iter().map(|p| p.name.as_str()).collect();
        assert_eq!(names, ["Outline", "Path 2"]);
        assert_close(&back.saved_paths[0].path, &curve());
        assert_close(&back.saved_paths[1].path, &triangle());
    }

    /// Equal up to the 8.24 fixed-point quantization of the path records.
    fn assert_close(a: &VectorPath, b: &VectorPath) {
        let near =
            |p: (f64, f64), q: (f64, f64)| (p.0 - q.0).abs() < 1e-3 && (p.1 - q.1).abs() < 1e-3;
        assert_eq!(a.subpaths.len(), b.subpaths.len());
        for (x, y) in a.subpaths.iter().zip(&b.subpaths) {
            assert_eq!(x.closed, y.closed);
            assert_eq!(x.points.len(), y.points.len());
            for (p, q) in x.points.iter().zip(&y.points) {
                assert!(near(p.anchor, q.anchor), "{p:?} vs {q:?}");
                assert_eq!(p.smooth, q.smooth);
                assert_eq!(p.in_handle.is_some(), q.in_handle.is_some());
                assert_eq!(p.out_handle.is_some(), q.out_handle.is_some());
                for (h, k) in [(p.in_handle, q.in_handle), (p.out_handle, q.out_handle)] {
                    if let (Some(h), Some(k)) = (h, k) {
                        assert!(near(h, k), "{p:?} vs {q:?}");
                    }
                }
            }
        }
    }

    #[test]
    fn unchanged_paths_keep_the_section_bytes() {
        let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = curve();
        let section = with_document_paths(&doc, Vec::new());
        doc.image_resources = section.clone().into();
        resolve_paths(&mut doc);
        assert_eq!(with_document_paths(&doc, section.clone()), section);
    }

    fn clip(name: &str, flatness: Option<f64>) -> Option<ClippingPath> {
        Some(ClippingPath {
            name: name.into(),
            flatness,
        })
    }

    #[test]
    fn clipping_designation_round_trips() {
        for flatness in [Some(2.5), None] {
            let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
            doc.saved_paths = vec![NamedPath {
                name: "Outline".into(),
                path: triangle(),
            }];
            doc.clipping_path = clip("Outline", flatness);
            let bytes = crate::write_psd(&doc).expect("write");
            let back = crate::read_psd(&bytes).expect("read");
            assert_eq!(back.clipping_path, doc.clipping_path);
        }
    }

    #[test]
    fn clipping_resource_bytes() {
        let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
        doc.saved_paths = vec![NamedPath {
            name: "Cut".into(),
            path: triangle(),
        }];
        doc.clipping_path = clip("Cut", Some(1.5));
        let section = with_document_paths(&doc, Vec::new());
        let resources = decode_section(&section).0;
        let data = &resources
            .iter()
            .find(|r| r.id == CLIPPING_PATH)
            .unwrap()
            .data;
        assert_eq!(data, &[3, b'C', b'u', b't', 0, 1, 0x80, 0, 0, 1]);
        doc.image_resources = section.clone().into();
        resolve_paths(&mut doc);
        assert_eq!(doc.clipping_path, clip("Cut", Some(1.5)));
        assert_eq!(
            with_document_paths(&doc, section.clone()),
            section,
            "unchanged bytes"
        );
        doc.clipping_path = None;
        let ids: Vec<_> = decode_section(&with_document_paths(&doc, section))
            .0
            .iter()
            .map(|r| r.id)
            .collect();
        assert_eq!(ids, [SAVED_FIRST], "only the saved path remains");
    }

    #[test]
    fn a_bare_name_reads_as_a_blank_flatness() {
        assert_eq!(decode_clipping(&[2, b'O', b'K']), clip("OK", None));
        assert_eq!(decode_clipping(&[]), None);
    }

    #[test]
    fn deleting_every_path_drops_the_resources_but_keeps_others() {
        let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = triangle();
        let other = frame_image_resource(1005, "", &[0u8; 16]);
        let section = with_document_paths(&doc, encode_image_resources(&[other]));
        doc.work_path = VectorPath::default();
        let ids: Vec<_> = decode_section(&with_document_paths(&doc, section))
            .0
            .iter()
            .map(|r| r.id)
            .collect();
        assert_eq!(ids, [1005]);
    }
}
