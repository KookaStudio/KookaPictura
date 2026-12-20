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
use crate::vector_mask::{decode_path_records, encode_standard_path_records};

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

fn initial_fill(data: &[u8]) -> Option<Option<bool>> {
    let (records, remainder) = data.as_chunks::<26>();
    if !remainder.is_empty() {
        return None;
    }
    let mut records = records.iter();
    let mut initial = None;
    while let Some(record) = records.next() {
        match u16::from_be_bytes([record[0], record[1]]) {
            0 | 3 => {
                let count = u16::from_be_bytes([record[2], record[3]]) as usize;
                for _ in 0..count {
                    records.next()?;
                }
            }
            8 => match u16::from_be_bytes([record[2], record[3]]) {
                0 => initial = Some(false),
                1 => initial = Some(true),
                _ => return None,
            },
            6 | 7 => {}
            _ => return None,
        }
    }
    Some(initial)
}

/// The Work Path and saved paths `section` decodes to at `width`×`height`. A
/// malformed path resource is skipped.
fn decode_paths(section: &[u8], width: u32, height: u32) -> (VectorPath, Vec<NamedPath>) {
    let mut work = VectorPath::default();
    let mut saved = Vec::new();
    let resources = decode_section(section).0;
    let rules = crate::path_rules::rules(&resources);
    for resource in &resources {
        if !is_path_resource(resource.id) {
            continue;
        }
        let Some(subpaths) = decode_path_records(&resource.data, width, height) else {
            continue;
        };
        let Some(initial) = initial_fill(&resource.data) else {
            continue;
        };
        let mut path = vector_path(subpaths);
        path.initial_fill = initial;
        path.fill_rule = if crate::path_rules::applies(&rules, &resources, resource) {
            pictura_core::VectorFillRule::NonZero
        } else {
            pictura_core::VectorFillRule::EvenOdd
        };
        if resource.id == WORK_PATH {
            work = path;
        } else {
            saved.push(NamedPath {
                name: resource.name.clone(),
                path,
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

fn matches_document(doc: &Document, section: &[u8]) -> bool {
    let (work, saved) = decode_paths(section, doc.width, doc.height);
    let same_path = |a: &VectorPath, b: &VectorPath| {
        a.subpaths == b.subpaths && a.fill_rule == b.fill_rule && a.initial_fill == b.initial_fill
    };
    same_path(&work, &doc.work_path)
        && saved.len() == doc.saved_paths.len()
        && saved
            .iter()
            .zip(&doc.saved_paths)
            .all(|(a, b)| a.name == b.name && same_path(&a.path, &b.path))
}

/// Refuse path rewrites that standard PSD records cannot faithfully represent.
pub(crate) fn validate_for_write(doc: &Document) -> Result<(), crate::PsdError> {
    if matches_document(doc, &doc.image_resources) {
        return Ok(());
    }
    let valid = |v: f64, extent: u32| {
        let n = (v / f64::from(extent) * 16_777_216.0).round();
        extent != 0
            && v.is_finite()
            && (-16.0..16.0).contains(&(v / f64::from(extent)))
            && (-268_435_456.0..268_435_456.0).contains(&n)
    };
    for path in
        std::iter::once(&doc.work_path).chain(doc.saved_paths.iter().map(|named| &named.path))
    {
        for subpath in &path.subpaths {
            if subpath.points.len() > u16::MAX as usize {
                return Err(crate::PsdError::Invalid("too many path knots".into()));
            }
            for point in &subpath.points {
                for (x, y) in [Some(point.anchor), point.in_handle, point.out_handle]
                    .into_iter()
                    .flatten()
                {
                    if !valid(x, doc.width) || !valid(y, doc.height) {
                        return Err(crate::PsdError::Invalid(
                            "path coordinate outside the PSD range".into(),
                        ));
                    }
                }
            }
        }
    }
    Ok(())
}

/// `section` with its path resources standing for the document's current
/// Work Path and saved paths, and its 2999 for the clipping designation. Each
/// is rewritten only when it no longer matches, so an unedited file keeps its
/// original bytes.
pub(crate) fn with_document_paths(doc: &Document, section: Vec<u8>) -> Vec<u8> {
    let same_paths = matches_document(doc, &section);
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
            !(is_path_resource(r.id) && !same_paths)
                && !(crate::path_rules::is_owned(r) && !same_paths)
                && !(r.id == CLIPPING_PATH && !same_clip)
        })
        .collect();
    let records = |path: &VectorPath| {
        let mut out = Vec::new();
        encode_standard_path_records(&path.subpaths, doc.width, doc.height, &mut out);
        if let Some(initial) = path.initial_fill {
            out.splice(
                26..26,
                [0, 8, 0, u8::from(initial)].into_iter().chain([0; 22]),
            );
        }
        out
    };
    if !same_paths {
        let mut marked = Vec::new();
        if !doc.work_path.is_empty() || doc.work_path.initial_fill.is_some() {
            let data = records(&doc.work_path);
            if doc.work_path.fill_rule == pictura_core::VectorFillRule::NonZero {
                marked.push((WORK_PATH, crate::path_rules::digest(&data)));
            }
            kept.push(frame_image_resource(WORK_PATH, "", &data));
        }
        // ponytail: past the 998 saved-path ids the rest are dropped on save.
        for (id, named) in (SAVED_FIRST..=SAVED_LAST).zip(&doc.saved_paths) {
            let data = records(&named.path);
            if named.path.fill_rule == pictura_core::VectorFillRule::NonZero {
                marked.push((id, crate::path_rules::digest(&data)));
            }
            kept.push(frame_image_resource(id, &named.name, &data));
        }
        if let Some(marker) = crate::path_rules::marker(&marked) {
            kept.push(marker);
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

    fn nested_path() -> VectorPath {
        let rect = |left, top, right, bottom| Subpath {
            points: vec![
                corner(left, top),
                corner(right, top),
                corner(right, bottom),
                corner(left, bottom),
            ],
            closed: true,
        };
        let mut path = vector_path(vec![rect(1.0, 1.0, 9.0, 9.0), rect(3.0, 3.0, 7.0, 7.0)]);
        path.fill_rule = pictura_core::VectorFillRule::EvenOdd;
        path
    }

    #[test]
    fn standard_path_even_odd_reopen() {
        let mut doc = Document::new(10, 10, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = nested_path();
        // Old Pictura reused vector-mask-style length-record padding.
        for marker in [
            pictura_core::VectorFillRule::EvenOdd,
            pictura_core::VectorFillRule::NonZero,
        ] {
            let mut old = Vec::new();
            crate::vector_mask::encode_path_records(
                &doc.work_path.subpaths,
                10,
                10,
                marker,
                &mut old,
            );
            doc.image_resources =
                encode_image_resources(&[frame_image_resource(WORK_PATH, "", &old)]).into();
            resolve_paths(&mut doc);
            assert_eq!(
                pictura_core::shape::path_coverage(&doc.work_path, 10, 10)[55],
                0
            );
        }
        let saved = crate::write_psd(&doc).unwrap();
        let back = crate::read_psd(&saved).unwrap();
        let coverage = pictura_core::shape::path_coverage(&back.work_path, 10, 10);
        assert_eq!(coverage[5 * 10 + 5], 0);
        assert_eq!(coverage[2 * 10 + 2], 255);
        let reopened = crate::read_psd(&crate::write_psd(&back).unwrap()).unwrap();
        assert_eq!(
            pictura_core::shape::path_coverage(&reopened.work_path, 10, 10),
            coverage
        );
        let mut edited = back;
        edited.work_path.subpaths[0].points[0].anchor.0 += 0.1;
        let section = with_document_paths(&edited, edited.image_resources.to_vec());
        let resources = decode_section(&section).0;
        let data = &resources.iter().find(|r| r.id == WORK_PATH).unwrap().data;
        assert_eq!(&data[30..52], &[0; 22]);
    }

    #[test]
    fn clipping_fill_does_not_change_path_rule() {
        let mut doc = Document::new(10, 10, ColorMode::Rgb, BitDepth::Eight);
        doc.saved_paths.push(NamedPath {
            name: "Nested".into(),
            path: nested_path(),
        });
        let section = with_document_paths(&doc, Vec::new());
        let coverage = |fill: u16| {
            let mut resource = vec![6, b'N', b'e', b's', b't', b'e', b'd'];
            resource.extend_from_slice(&0u32.to_be_bytes());
            resource.extend_from_slice(&fill.to_be_bytes());
            let mut bytes = section.clone();
            bytes.extend_from_slice(&frame_image_resource(CLIPPING_PATH, "", &resource).raw);
            let (_, paths) = decode_paths(&bytes, 10, 10);
            pictura_core::shape::path_coverage(&paths[0].path, 10, 10)
        };
        assert_eq!(coverage(1), coverage(2));
        assert_eq!(coverage(2)[55], 0);
    }

    #[test]
    fn initial_fill_record_preserved() {
        for initial in [false, true] {
            let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
            doc.work_path = triangle();
            doc.work_path.initial_fill = Some(initial);
            let bytes = crate::write_psd(&doc).unwrap();
            let mut read = crate::read_psd(&bytes).unwrap();
            assert_eq!(read.work_path.initial_fill, Some(initial));
            read.work_path.subpaths[0].points[0].anchor.0 += 1.0;
            let section = with_document_paths(&read, read.image_resources.to_vec());
            let resources = decode_section(&section).0;
            let data = &resources.iter().find(|r| r.id == WORK_PATH).unwrap().data;
            assert_eq!(&data[26..30], &[0, 8, 0, u8::from(initial)]);
            let reopened = crate::read_psd(&crate::write_psd(&read).unwrap()).unwrap();
            assert_eq!(reopened.work_path.initial_fill, Some(initial));
            let image = pictura_core::shape::path_coverage(&reopened.work_path, 100, 100);
            assert_eq!(image[0], if initial { 255 } else { 0 });
            assert_eq!(image[30 * 100 + 50], if initial { 0 } else { 255 });
        }
    }

    #[test]
    fn native_path_rule_marker_roundtrip() {
        let mut doc = Document::new(10, 10, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = nested_path();
        doc.work_path.fill_rule = pictura_core::VectorFillRule::NonZero;
        let back = crate::read_psd(&crate::write_psd(&doc).unwrap()).unwrap();
        assert_eq!(
            back.work_path.fill_rule,
            pictura_core::VectorFillRule::NonZero
        );
        assert_eq!(
            pictura_core::shape::path_coverage(&back.work_path, 10, 10)[55],
            255
        );
        let resources = decode_section(&back.image_resources).0;
        let path = resources.iter().find(|r| r.id == WORK_PATH).unwrap();
        assert_eq!(&path.data[2..26], &[0; 24]);
        assert_eq!(&path.data[30..52], &[0; 22]);
        assert!(resources.iter().any(crate::path_rules::is_owned));
    }

    #[test]
    fn native_path_rule_marker_stale() {
        let mut doc = Document::new(10, 10, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = nested_path();
        doc.work_path.fill_rule = pictura_core::VectorFillRule::NonZero;
        let back = crate::read_psd(&crate::write_psd(&doc).unwrap()).unwrap();
        let resources = decode_section(&back.image_resources).0;
        let marker = resources
            .iter()
            .find(|r| crate::path_rules::is_owned(r))
            .unwrap()
            .clone();
        let without = resources
            .iter()
            .filter(|r| !crate::path_rules::is_owned(r))
            .cloned()
            .collect::<Vec<_>>();
        let mut changed = without.clone();
        let index = changed.iter().position(|r| r.id == WORK_PATH).unwrap();
        let mut data = changed[index].data.clone();
        let last = data.len() - 1;
        data[last] ^= 1;
        changed[index] = frame_image_resource(WORK_PATH, "", &data);
        changed.push(marker.clone());
        let (stale, _) = decode_paths(&encode_image_resources(&changed), 10, 10);
        assert_eq!(stale.fill_rule, pictura_core::VectorFillRule::EvenOdd);
        let (stripped, _) = decode_paths(&encode_image_resources(&without), 10, 10);
        assert_eq!(stripped.fill_rule, pictura_core::VectorFillRule::EvenOdd);
        assert_eq!(pictura_core::shape::path_coverage(&stripped, 10, 10)[55], 0);
        let mut duplicate = resources.clone();
        duplicate.push(marker.clone());
        let (ambiguous, _) = decode_paths(&encode_image_resources(&duplicate), 10, 10);
        assert_eq!(ambiguous.fill_rule, pictura_core::VectorFillRule::EvenOdd);
        let mut duplicate_path = resources.clone();
        duplicate_path.push(
            resources
                .iter()
                .find(|r| r.id == WORK_PATH)
                .unwrap()
                .clone(),
        );
        let (ambiguous, _) = decode_paths(&encode_image_resources(&duplicate_path), 10, 10);
        assert_eq!(ambiguous.fill_rule, pictura_core::VectorFillRule::EvenOdd);
        let mut duplicate_entry = resources.clone();
        let at = duplicate_entry
            .iter()
            .position(crate::path_rules::is_owned)
            .unwrap();
        let mut data = marker.data.clone();
        data[6..8].copy_from_slice(&2u16.to_be_bytes());
        data.extend_from_within(8..42);
        duplicate_entry[at] = frame_image_resource(marker.id, &marker.name, &data);
        let (ambiguous, _) = decode_paths(&encode_image_resources(&duplicate_entry), 10, 10);
        assert_eq!(ambiguous.fill_rule, pictura_core::VectorFillRule::EvenOdd);
    }

    #[test]
    fn native_path_rule_marker_lifecycle() {
        let mut doc = Document::new(10, 10, ColorMode::Rgb, BitDepth::Eight);
        let mut nonzero = nested_path();
        nonzero.fill_rule = pictura_core::VectorFillRule::NonZero;
        let mut evenodd = nonzero.clone();
        evenodd.fill_rule = pictura_core::VectorFillRule::EvenOdd;
        doc.saved_paths = vec![NamedPath {
            name: "B".into(),
            path: evenodd,
        }];
        let mut imported = crate::read_psd(&crate::write_psd(&doc).unwrap()).unwrap();
        let stamped = crate::write_versioned(&imported, false, None, "test", false).unwrap();
        imported = crate::read_psd(&stamped.bytes).unwrap();
        assert!(crate::document_version(&imported).stamp.is_some());
        assert_eq!(
            imported.saved_paths[0].path.fill_rule,
            pictura_core::VectorFillRule::EvenOdd
        );
        imported.saved_paths.insert(
            0,
            NamedPath {
                name: "A".into(),
                path: nonzero,
            },
        );
        let stamped = crate::write_versioned(&imported, false, None, "test", false).unwrap();
        let mut read = crate::read_psd(&stamped.bytes).unwrap();
        assert_eq!(
            read.saved_paths[0].path.fill_rule,
            pictura_core::VectorFillRule::NonZero
        );
        assert_eq!(
            read.saved_paths[1].path.fill_rule,
            pictura_core::VectorFillRule::EvenOdd
        );
        read.saved_paths.swap(0, 1);
        read.saved_paths[1].name = "Renamed".into();
        let mut read = crate::read_psd(&crate::write_psd(&read).unwrap()).unwrap();
        assert_eq!(
            read.saved_paths[0].path.fill_rule,
            pictura_core::VectorFillRule::EvenOdd
        );
        assert_eq!(
            read.saved_paths[1].path.fill_rule,
            pictura_core::VectorFillRule::NonZero
        );
        read.saved_paths[1].path.subpaths[0].points[0].anchor.0 += 0.25;
        let mut copy = read.saved_paths[1].clone();
        copy.name = "Copy".into();
        read.saved_paths.push(copy);
        let mut read = crate::read_psd(&crate::write_psd(&read).unwrap()).unwrap();
        assert_eq!(read.saved_paths.len(), 3);
        assert_eq!(
            read.saved_paths[1].path.fill_rule,
            pictura_core::VectorFillRule::NonZero
        );
        assert_eq!(
            read.saved_paths[2].path.fill_rule,
            pictura_core::VectorFillRule::NonZero
        );
        read.saved_paths.truncate(1);
        let read = crate::read_psd(&crate::write_psd(&read).unwrap()).unwrap();
        assert_eq!(read.saved_paths.len(), 1);
        assert_eq!(
            read.saved_paths[0].path.fill_rule,
            pictura_core::VectorFillRule::EvenOdd
        );
        assert!(decode_section(&read.image_resources)
            .0
            .iter()
            .any(|r| r.id == 1057));
        assert!(!decode_section(&read.image_resources)
            .0
            .iter()
            .any(crate::path_rules::is_owned));
    }

    #[test]
    fn initial_fill_zero_survives_other_path_edits() {
        let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path.initial_fill = Some(false);
        doc.saved_paths.push(NamedPath {
            name: "One".into(),
            path: triangle(),
        });
        let bytes = crate::write_psd(&doc).unwrap();
        let mut read = crate::read_psd(&bytes).unwrap();
        assert_eq!(read.work_path.initial_fill, Some(false));
        read.saved_paths[0].path.subpaths[0].points[0].anchor.0 += 1.0;
        let reopened = crate::read_psd(&crate::write_psd(&read).unwrap()).unwrap();
        assert_eq!(reopened.work_path.initial_fill, Some(false));
    }

    #[test]
    fn standard_path_encoding_refuses_unrepresentable() {
        let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = triangle();
        doc.work_path.fill_rule = pictura_core::VectorFillRule::EvenOdd;
        doc.work_path.subpaths[0].points[0].out_handle = Some((1600.0, 0.0));
        assert!(crate::write_psd(&doc).is_err());
        doc.work_path.subpaths[0].points[0].out_handle = Some((-1600.0 - 1e-10, 0.0));
        assert!(crate::write_psd(&doc).is_err());
    }

    #[test]
    fn standard_path_reserved_bytes_are_zero() {
        let mut doc = Document::new(100, 100, ColorMode::Rgb, BitDepth::Eight);
        doc.work_path = triangle();
        let section = with_document_paths(&doc, Vec::new());
        let rows = decode_section(&section).0;
        let data = &rows.iter().find(|r| r.id == WORK_PATH).unwrap().data;
        assert_eq!(&data[2..26], &[0; 24]);
        assert_eq!(&data[30..52], &[0; 22]);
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
        let saved_resources: Vec<_> = resources
            .into_iter()
            .filter(|resource| resource.id != CLIPPING_PATH)
            .collect();
        assert_eq!(
            with_document_paths(&doc, section),
            encode_image_resources(&saved_resources),
            "clearing clipping preserves the saved path and its fill-rule marker"
        );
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
