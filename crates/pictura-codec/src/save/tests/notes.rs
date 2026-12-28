use super::*;

#[test]
fn tiff_notes_round_trip() {
    let mut doc = tiff_doc();
    let i = doc
        .annotations
        .add(pictura_core::MarkerKind::Note, 1, 0)
        .unwrap();
    doc.annotations.set_note_text(i, "文");
    doc.annotations.set_note_options(i, "Ada".into(), [1, 2, 3]);
    for mode in [0, 2] {
        let mut o = opts();
        o.tiff_layer_compression = mode;
        let bytes = tiff::write(&doc, &raster(&doc), &o, None).unwrap();
        assert_eq!(
            crate::tiff_notes(&bytes),
            doc.annotations.markers(pictura_core::MarkerKind::Note)
        );
        assert_eq!(bytes.windows(8).any(|s| s == b"8BIMLayr"), mode == 0);
    }
}
