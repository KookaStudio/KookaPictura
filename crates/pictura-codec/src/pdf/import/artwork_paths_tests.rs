use std::io::Write as _;

use super::artwork_paths;
use crate::pdf::import::tests::pdf;

fn stream(dict: &str, data: &[u8]) -> Vec<u8> {
    let mut out = format!("<< {dict} /Length {} >>\nstream\n", data.len()).into_bytes();
    out.extend_from_slice(data);
    out.extend_from_slice(b"\nendstream");
    out
}

fn zlib(data: &[u8]) -> Vec<u8> {
    let mut enc = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::fast());
    enc.write_all(data).unwrap();
    enc.finish().unwrap()
}

/// A one-page PDF whose page draws `content` with `resources`; `extra`
/// objects are numbered from 5.
fn page(content: &[u8], resources: &str, extra: &[Vec<u8>]) -> Vec<u8> {
    let mut objects = vec![
        b"<< /Type /Catalog /Pages 2 0 R >>".to_vec(),
        b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>".to_vec(),
        format!(
            "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources {resources} /Contents 4 0 R >>"
        )
        .into_bytes(),
        stream("/Filter /FlateDecode", &zlib(content)),
    ];
    objects.extend_from_slice(extra);
    pdf(&objects)
}

fn anchors(subpath: &pictura_core::path::Subpath) -> Vec<(f64, f64)> {
    subpath.points.iter().map(|p| p.anchor).collect()
}

#[test]
fn reads_painted_paths_through_forms_and_ctm() {
    let form = stream(
        "/Type /XObject /Subtype /Form /BBox [0 0 10 10] /Matrix [2 0 0 2 0 0]",
        b"0 0 10 5 re f",
    );
    let image = stream(
        "/Type /XObject /Subtype /Image /Width 1 /Height 1 /ColorSpace /DeviceGray /BitsPerComponent 8",
        b"\x00",
    );
    let bytes = page(
        b"q 1 0 0 1 100 20 cm /Fm0 Do Q /Im0 Do",
        "<< /XObject << /Fm0 5 0 R /Im0 6 0 R >> >>",
        &[form, image],
    );
    let paths = artwork_paths(&bytes).expect("readable");
    assert_eq!(paths.len(), 1, "the image adds nothing");
    assert!(paths[0].closed);
    assert_eq!(
        anchors(&paths[0]),
        vec![(100.0, 20.0), (120.0, 20.0), (120.0, 30.0), (100.0, 30.0)],
        "form matrix, then the page CTM"
    );
}

#[test]
fn curve_operators_keep_their_handles() {
    let bytes = page(
        b"10 10 m 20 30 40 30 50 10 c 60 0 70 10 v 80 20 90 10 y S",
        "<< >>",
        &[],
    );
    let paths = artwork_paths(&bytes).expect("readable");
    assert_eq!(paths.len(), 1);
    let points = &paths[0].points;
    assert!(!paths[0].closed, "a stroke keeps an open subpath open");
    assert_eq!(points.len(), 4);
    assert_eq!(points[0].out_handle, Some((20.0, 30.0)));
    assert_eq!(points[1].in_handle, Some((40.0, 30.0)));
    assert_eq!(points[1].out_handle, None, "v starts on the current point");
    assert_eq!(points[2].in_handle, Some((60.0, 0.0)));
    assert_eq!(points[2].out_handle, Some((80.0, 20.0)));
    assert_eq!(points[3].in_handle, None, "y ends on the end point");
}

#[test]
fn closing_back_to_the_start_merges_the_last_anchor() {
    let bytes = page(b"0 0 m 10 0 l 10 10 l 0 0 l h f", "<< >>", &[]);
    let paths = artwork_paths(&bytes).expect("readable");
    assert_eq!(paths.len(), 1);
    assert!(paths[0].closed);
    assert_eq!(
        anchors(&paths[0]),
        vec![(0.0, 0.0), (10.0, 0.0), (10.0, 10.0)]
    );
}

#[test]
fn clips_and_images_are_not_outlines() {
    let image = stream(
        "/Type /XObject /Subtype /Image /Width 1 /Height 1 /ColorSpace /DeviceGray /BitsPerComponent 8",
        b"\x00",
    );
    let bytes = page(
        b"q 0 0 200 100 re W n 10 0 0 10 0 0 cm /Im0 Do Q BT /F1 12 Tf (re f) Tj ET",
        "<< /XObject << /Im0 5 0 R >> >>",
        &[image],
    );
    assert_eq!(artwork_paths(&bytes).map(|p| p.len()), Some(0));
}

#[test]
fn hostile_streams_are_bounded() {
    let many = b"0 0 m 1 1 l ".repeat(110_000);
    assert_eq!(
        artwork_paths(&page(&many, "<< >>", &[])),
        None,
        "anchor limit"
    );

    // A form drawing itself recurses only to the depth limit.
    let form = stream(
        "/Type /XObject /Subtype /Form /BBox [0 0 1 1] /Resources << /XObject << /Me 5 0 R >> >>",
        b"0 0 1 1 re f /Me Do",
    );
    let paths = artwork_paths(&page(b"/Me Do", "<< /XObject << /Me 5 0 R >> >>", &[form]))
        .expect("readable");
    assert_eq!(paths.len(), super::MAX_FORM_DEPTH as usize);

    assert_eq!(artwork_paths(b"not a pdf"), None);
    assert_eq!(
        artwork_paths(&page(b"0 0 m 5 5 l BI /W 1 ID", "<< >>", &[])).map(|p| p.len()),
        Some(0),
        "a malformed inline image ends the stream"
    );
}
