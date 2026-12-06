use super::*;
use crate::cxxqt_object::{
    annotations::measurement_log::selection::{COMPONENT_BUDGET, WORKING_COMPONENT_BUDGET},
    document_session::DocumentSession,
};
use pictura_core::Document;
use pictura_select::Selection;

fn metadata() -> Arc<Metadata> {
    Arc::new(Metadata {
        document: "fixture".into(),
        timestamp: "2026-12-02".into(),
        source: Source::Selection,
        scale: MeasurementScale::default(),
        points: (1 << HEADERS.len()) - 1,
    })
}

fn near(value: f64, expected: f64) {
    assert!((value - expected).abs() < 1e-10, "{value} != {expected}");
}

fn numeric(row: &Row, point: Point) -> f64 {
    match row.cell(point as u8) {
        Cell::Number(value) => value,
        Cell::Integer(value) => value as f64,
        _ => panic!("missing numeric data point"),
    }
}

#[test]
fn selection_measurement_separates_regions() {
    let mut scan = SelectionScan::new(false, 0);
    scan.row(0, &[255, 255, 0, 128], None).unwrap();
    scan.row(1, &[255, 0, 0, 0], None).unwrap();
    let rows = selection_rows(
        Row::new(&metadata(), "Measurement 1".into()),
        "Measurement 1",
        scan,
        1.0,
    )
    .unwrap();
    assert_eq!(rows.len(), 3);
    assert_eq!(rows[1].label, "Measurement 1 Feature 1");
    assert_eq!(rows[2].label, "Measurement 1 Feature 2");
    near(numeric(&rows[0], Point::Count), 2.0);
    near(numeric(&rows[0], Point::Area), 3.0 + 128.0 / 255.0);
    near(numeric(&rows[0], Point::Perimeter), 12.0);
    near(numeric(&rows[0], Point::Width), 4.0);
    near(numeric(&rows[0], Point::Height), 2.0);
    near(numeric(&rows[1], Point::Area), 3.0);
    near(numeric(&rows[1], Point::Perimeter), 8.0);
    near(
        numeric(&rows[1], Point::Circularity),
        12.0 * std::f64::consts::PI / 64.0,
    );
    near(numeric(&rows[2], Point::Area), 128.0 / 255.0);
    assert!(matches!(
        rows[2].cell(Point::Circularity as u8),
        Cell::Empty
    ));

    let mut joined = SelectionScan::new(false, 0);
    joined.row(0, &[255, 0, 255], None).unwrap();
    joined.row(1, &[255, 255, 255], None).unwrap();
    let (summary, components) = joined.finish().unwrap();
    assert_eq!(components.len(), 1);
    near(summary.area(), 5.0);
    near(summary.perimeter(), 12.0);

    let width = 2 * COMPONENT_BUDGET + 1;
    let teeth: Vec<_> = (0..width)
        .map(|x| if x % 2 == 0 { 255 } else { 0 })
        .collect();
    let mut comb = SelectionScan::new(false, 0);
    comb.row(0, &teeth, None).unwrap();
    comb.row(1, &vec![255; width], None).unwrap();
    let (summary, components) = comb.finish().unwrap();
    assert_eq!(components.len(), 1);
    near(summary.area(), (width + COMPONENT_BUDGET + 1) as f64);
}

#[test]
fn selection_measurement_records_statistics() {
    let mut scan = SelectionScan::new(true, 3);
    let pixels = [100, 200, 100, 200, 100, 200];
    scan.row(0, &[255, 128], Some((&pixels, 2, 0))).unwrap();
    let row = Row::new(&metadata(), "Measurement 1".into());
    let rows = selection_rows(row, "Measurement 1", scan, 1.0).unwrap();
    let [row] = rows.as_slice() else {
        panic!("one connected region")
    };
    near(numeric(row, Point::Area), 383.0 / 255.0);
    near(numeric(row, Point::IntegratedDensity), 51100.0 / 255.0);
    let Cell::Gray(gray) = row.cell(Point::Gray as u8) else {
        panic!("Gray Value")
    };
    near(gray.mean, 51100.0 / 383.0);
    near(gray.median, 100.0);
    near(gray.min, 100.0);
    near(gray.max, 200.0);
    let Cell::Histogram(hist) = row.cell(Point::Histogram as u8) else {
        panic!("Histogram")
    };
    assert_eq!(hist.len(), 3);
    for channel in hist {
        assert_eq!(channel[100], 1);
        assert_eq!(channel[200], 1);
        assert_eq!(channel.iter().sum::<u64>(), 2);
    }
}

#[test]
fn measurement_component_limit_is_atomic() {
    let width = (2 * COMPONENT_BUDGET + 1) as u32;
    let doc = Document::new(width, 1, ColorMode::Rgb, BitDepth::Eight);
    let mut rust = PictureViewRust {
        session: DocumentSession::with_document(doc),
        ..Default::default()
    };
    rust.session.set_selection(Some(Selection {
        width,
        height: 1,
        data: (0..width)
            .map(|x| if x % 2 == 0 { 255u8 } else { 0 })
            .collect(),
    }));
    let mut log = MeasurementLog::default();
    log.rows
        .push(Arc::new(Row::new(&metadata(), "Existing".into())));
    log.last_id = 1;
    assert_eq!(
        record(
            &mut log,
            &rust,
            Source::Selection,
            Point::Count.mask(),
            "fixture".into(),
            String::new()
        ),
        -2
    );
    assert_eq!(log.rows.len(), 1);
    assert_eq!(log.rows[0].label, "Existing");
    assert_eq!(log.last_id, 1);

    let width = 2 * WORKING_COMPONENT_BUDGET + 1;
    let coverage: Vec<_> = (0..width)
        .map(|x| if x % 2 == 0 { 255 } else { 0 })
        .collect();
    let mut scan = SelectionScan::new(false, 0);
    assert!(scan.row(0, &coverage, None).is_none());
}
