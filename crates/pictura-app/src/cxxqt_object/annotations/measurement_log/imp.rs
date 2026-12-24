use std::collections::BTreeSet;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::thread::JoinHandle;

use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::measurement_export::{self, HistogramChannel, MeasurementCell};
use pictura_core::{BitDepth, ColorMode, Edition, MeasurementScale, PsdRect};

use super::selection::{Gray, Histogram, Region, SelectionScan};
use crate::cxxqt_object::qobject::PictureView;
use crate::cxxqt_object::{picture, state::PictureViewRust};

#[cfg(test)]
mod tests;

#[repr(u8)]
#[derive(Clone, Copy)]
enum Point {
    Label,
    Document,
    Source,
    Timestamp,
    Scale,
    Units,
    Factor,
    Count,
    Length,
    Angle,
    Area,
    Perimeter,
    Circularity,
    Width,
    Height,
    Gray,
    IntegratedDensity,
    Histogram,
}

const HEADERS: [&str; 18] = [
    "Label",
    "Document",
    "Source",
    "Date and Time",
    "Scale",
    "Scale Units",
    "Scale Factor",
    "Count",
    "Length",
    "Angle",
    "Area",
    "Perimeter",
    "Circularity",
    "Width",
    "Height",
    "Gray Value",
    "Integrated Density",
    "Histogram",
];

impl Point {
    const fn mask(self) -> u32 {
        1 << (self as u8)
    }
}

#[derive(Clone, Copy)]
enum Source {
    Selection,
    Ruler,
    Count,
}

impl Source {
    fn name(self) -> &'static str {
        match self {
            Self::Selection => "Selection",
            Self::Ruler => "Ruler Tool",
            Self::Count => "Count Tool",
        }
    }

    fn points(self) -> u32 {
        use Point::*;
        let count = Count.mask();
        match self {
            Self::Ruler => count | Length.mask() | Angle.mask(),
            Self::Count => count,
            Self::Selection => {
                count
                    | Area.mask()
                    | Perimeter.mask()
                    | Circularity.mask()
                    | Width.mask()
                    | Height.mask()
                    | Gray.mask()
                    | IntegratedDensity.mask()
                    | Histogram.mask()
            }
        }
    }
}

enum Input {
    Selection(PsdRect),
    Ruler { length: f64, angle: f64, arms: u64 },
    Count(u64),
}

fn input(rust: &PictureViewRust, source: Source) -> Option<Input> {
    let doc = rust.session.doc.as_ref()?;
    if rust.document_job_pending() || rust.modal_transform_blocks_edit() {
        return None;
    }
    match source {
        Source::Selection => rust.selection_mask_bounds().map(Input::Selection),
        Source::Ruler => {
            let ruler = rust.tools.ruler()?;
            let measured = ruler.measure();
            (measured.distance.is_finite() && measured.distance > 0.0).then_some(Input::Ruler {
                length: measured.distance,
                angle: measured.angle,
                arms: if ruler.protractor.is_some() { 2 } else { 1 },
            })
        }
        Source::Count => {
            let count = doc.annotations.active_count_total();
            (count > 0).then_some(Input::Count(count as u64))
        }
    }
}

fn source(code: u8) -> Option<Source> {
    match code {
        0 => Some(Source::Selection),
        1 => Some(Source::Ruler),
        2 => Some(Source::Count),
        _ => None,
    }
}

struct Metadata {
    document: String,
    timestamp: String,
    source: Source,
    scale: MeasurementScale,
    points: u32,
}

enum Value {
    Integer(u64),
    Number(f64),
    Gray(Gray),
    Histogram(Histogram),
}

struct Row {
    meta: Arc<Metadata>,
    label: String,
    values: [Option<Value>; HEADERS.len()],
}

enum Cell<'a> {
    Empty,
    Text(&'a str),
    Integer(u64),
    Number(f64),
    Scale(&'a MeasurementScale),
    Gray(&'a Gray),
    Histogram(&'a [[u64; 256]]),
}

fn scale_text(scale: &MeasurementScale) -> String {
    format!(
        "{} px = {} {}",
        scale.pixel_length(),
        scale.logical_length(),
        scale.units()
    )
}

fn gray_text(gray: &Gray) -> String {
    format!(
        "{:.3} / {:.3} / {:.3} / {:.3}",
        gray.mean, gray.median, gray.min, gray.max
    )
}

impl Row {
    fn new(meta: &Arc<Metadata>, label: String) -> Self {
        Self {
            meta: Arc::clone(meta),
            label,
            values: std::array::from_fn(|_| None),
        }
    }

    fn set(&mut self, point: Point, value: Value) {
        if self.meta.points & point.mask() != 0 {
            self.values[point as usize] = Some(value);
        }
    }

    fn number(&mut self, point: Point, number: f64) {
        if number.is_finite() {
            self.set(point, Value::Number(number));
        }
    }

    fn cell(&self, column: u8) -> Cell<'_> {
        use Cell::*;
        if usize::from(column) >= HEADERS.len() || self.meta.points & (1 << column) == 0 {
            return Empty;
        }
        match column {
            x if x == Point::Label as u8 => Text(&self.label),
            x if x == Point::Document as u8 => Text(&self.meta.document),
            x if x == Point::Source as u8 => Text(self.meta.source.name()),
            x if x == Point::Timestamp as u8 => Text(&self.meta.timestamp),
            x if x == Point::Scale as u8 => Scale(&self.meta.scale),
            x if x == Point::Units as u8 => Text(self.meta.scale.units()),
            x if x == Point::Factor as u8 => {
                let factor =
                    f64::from(self.meta.scale.pixel_length()) / self.meta.scale.logical_length();
                if factor.is_finite() {
                    Number(factor)
                } else {
                    Empty
                }
            }
            x => match &self.values[usize::from(x)] {
                None => Empty,
                Some(Value::Integer(value)) => Integer(*value),
                Some(Value::Number(value)) => Number(*value),
                Some(Value::Gray(gray)) => Gray(gray),
                Some(Value::Histogram(values)) => Histogram(values),
            },
        }
    }

    fn add_region(&mut self, region: Region, count: usize, gray_scale: f64) {
        use Point::*;
        let scale = &self.meta.scale;
        let area = scale.logical_area(region.area());
        let perimeter = scale.logical_distance(region.perimeter());
        let width = scale.logical_distance(region.width());
        let height = scale.logical_distance(region.height());
        self.set(Count, Value::Integer(count as u64));
        self.number(Area, area);
        self.number(Perimeter, perimeter);
        self.number(Width, width);
        self.number(Height, height);
        if let Some(value) = region.circularity() {
            self.number(Circularity, value);
        }
        if let Some(gray) = region.gray(gray_scale) {
            self.number(IntegratedDensity, area * gray.mean);
            self.set(Gray, Value::Gray(gray));
        }
        if let Some(histogram) = region.histogram {
            self.set(Histogram, Value::Histogram(histogram));
        }
    }
}

#[derive(Default)]
pub(in crate::cxxqt_object::annotations) struct MeasurementLog {
    rows: Vec<Arc<Row>>,
    last_id: u64,
    export: Option<JoinHandle<Result<(), String>>>,
}

pub(in crate::cxxqt_object::annotations) fn new_measurement_log() -> Box<MeasurementLog> {
    Box::default()
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_ready(
    view: &PictureView,
    code: u8,
) -> bool {
    Edition::from_env().is_extended() && source(code).and_then(|s| input(view.rust(), s)).is_some()
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_record(
    log: &mut MeasurementLog,
    view: &PictureView,
    code: u8,
    points: u32,
    document: &QString,
    timestamp: &QString,
) -> i32 {
    if !Edition::from_env().is_extended() {
        return 0;
    }
    let Some(source) = source(code) else { return 0 };
    record(
        log,
        view.rust(),
        source,
        points,
        document.to_string(),
        timestamp.to_string(),
    )
}

fn record(
    log: &mut MeasurementLog,
    rust: &PictureViewRust,
    source: Source,
    points: u32,
    document: String,
    timestamp: String,
) -> i32 {
    let Some(input) = input(rust, source) else {
        return 0;
    };
    if points & source.points() == 0 {
        return -1;
    }
    let scale = rust
        .session
        .doc
        .as_ref()
        .and_then(|doc| doc.measurement_scale.custom())
        .cloned()
        .unwrap_or_default();
    let meta = Arc::new(Metadata {
        document,
        timestamp,
        source,
        scale,
        points,
    });
    let id = log.last_id + 1;
    let label = format!("Measurement {id}");
    let mut row = Row::new(&meta, label.clone());
    let rows = match input {
        Input::Ruler {
            length,
            angle,
            arms,
        } => {
            row.number(Point::Length, meta.scale.logical_distance(length));
            row.number(Point::Angle, angle);
            row.set(Point::Count, Value::Integer(arms));
            vec![row]
        }
        Input::Count(count) => {
            row.set(Point::Count, Value::Integer(count));
            vec![row]
        }
        Input::Selection(bounds) => {
            let Some((scan, gray_scale)) = scan_selection(rust, bounds, points) else {
                return -3;
            };
            let Some(rows) = selection_rows(row, &label, scan, gray_scale) else {
                return -2;
            };
            rows
        }
    };
    let count = rows.len() as i32;
    if count > 0 {
        log.last_id = id;
        log.rows.extend(rows.into_iter().map(Arc::new));
    }
    count
}

fn selection_rows(row: Row, label: &str, scan: SelectionScan, gray_scale: f64) -> Option<Vec<Row>> {
    let (summary, components) = scan.finish()?;
    let count = components.len();
    if count == 0 {
        return Some(Vec::new());
    }
    let mut row = row;
    row.add_region(summary, count, gray_scale);
    let mut rows = vec![row];
    if count > 1 {
        for (index, region) in components.into_iter().enumerate() {
            let mut feature = Row::new(&rows[0].meta, format!("{label} Feature {}", index + 1));
            feature.add_region(region, 1, gray_scale);
            rows.push(feature);
        }
    }
    Some(rows)
}

fn scan_selection(
    rust: &PictureViewRust,
    bounds: PsdRect,
    points: u32,
) -> Option<(SelectionScan, f64)> {
    let doc = rust.session.doc.as_ref()?;
    let selection = rust.session.selection.as_ref()?.coverage();
    let gray = points & (Point::Gray.mask() | Point::IntegratedDensity.mask()) != 0;
    let histogram_channels = if points & Point::Histogram.mask() == 0 {
        0
    } else if matches!(doc.mode, ColorMode::Grayscale | ColorMode::Bitmap) {
        1
    } else {
        3
    };
    let mut scan = SelectionScan::new(gray, histogram_channels);
    let width = bounds.width() as usize;
    let rows = (262_144 / width).clamp(1, 64) as i32;
    let mut coverage = vec![0; width];
    let mut y = bounds.top;
    while y < bounds.bottom {
        let end = (y + rows).min(bounds.bottom);
        let rect = PsdRect {
            top: y,
            bottom: end,
            ..bounds
        };
        let pixels =
            (gray || histogram_channels > 0).then(|| picture::picture_region(doc, rust, rect));
        let managed = pixels
            .as_ref()
            .map(|pixels| pictura_codec::buffer_to_srgb(doc, pixels));
        for sy in y..end {
            let line = PsdRect {
                top: sy,
                bottom: sy + 1,
                ..bounds
            };
            selection.read_rect(line, &mut coverage);
            let samples = managed.as_ref().map(|pixels| {
                (
                    pixels.data.as_slice(),
                    pixels.pixel_count(),
                    (sy - y) as usize * width,
                )
            });
            scan.row((sy - bounds.top) as usize, &coverage, samples)?;
        }
        y = end;
    }
    let gray_scale = match doc.depth {
        BitDepth::Sixteen => 32768.0 / 255.0,
        BitDepth::ThirtyTwo => 10.0 / 255.0,
        BitDepth::One | BitDepth::Eight => 1.0,
    };
    Some((scan, gray_scale))
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_size(log: &MeasurementLog) -> u32 {
    log.rows.len() as u32
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_text(
    log: &MeasurementLog,
    row: u32,
    column: u8,
) -> QString {
    let Some(row) = log.rows.get(row as usize) else {
        return QString::default();
    };
    match row.cell(column) {
        Cell::Empty => QString::default(),
        Cell::Text(text) => QString::from(text),
        Cell::Scale(scale) => QString::from(scale_text(scale).as_str()),
        Cell::Integer(value) => QString::from(value.to_string().as_str()),
        Cell::Number(value) => QString::from(value.to_string().as_str()),
        Cell::Gray(gray) => QString::from(gray_text(gray).as_str()),
        Cell::Histogram(_) => QString::from("Histogram"),
    }
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_number(
    log: &MeasurementLog,
    row: u32,
    column: u8,
) -> f64 {
    let Some(row) = log.rows.get(row as usize) else {
        return f64::NAN;
    };
    match row.cell(column) {
        Cell::Integer(value) => value as f64,
        Cell::Number(value) => value,
        Cell::Gray(gray) => gray.mean,
        _ => f64::NAN,
    }
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_delete(
    log: &mut MeasurementLog,
    rows: &[u32],
) {
    let remove: BTreeSet<_> = rows.iter().copied().collect();
    let mut index = 0;
    log.rows.retain(|_| {
        let keep = !remove.contains(&index);
        index += 1;
        keep
    });
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_export_start(
    log: &mut MeasurementLog,
    path: &QString,
    rows: &[u32],
    columns: &[u8],
) -> bool {
    if log.export.is_some() || rows.is_empty() || columns.is_empty() || path.is_empty() {
        return false;
    }
    let Some(rows) = rows
        .iter()
        .map(|&row| log.rows.get(row as usize).map(Arc::clone))
        .collect::<Option<Vec<_>>>()
    else {
        return false;
    };
    if columns.iter().any(|&col| usize::from(col) >= HEADERS.len()) {
        return false;
    }
    let cols = columns.to_vec();
    let path = PathBuf::from(path.to_string());
    log.export = Some(std::thread::spawn(move || export(&path, &rows, &cols)));
    true
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_export_running(
    log: &MeasurementLog,
) -> bool {
    log.export.as_ref().is_some_and(|job| !job.is_finished())
}

pub(in crate::cxxqt_object::annotations) fn measurement_log_export_finish(
    log: &mut MeasurementLog,
) -> QString {
    let Some(job) = log.export.take() else {
        return QString::default();
    };
    match job.join() {
        Ok(Ok(())) => QString::default(),
        Ok(Err(error)) => QString::from(error.as_str()),
        Err(_) => QString::from("The measurement export ended unexpectedly."),
    }
}

fn export(path: &Path, rows: &[Arc<Row>], columns: &[u8]) -> Result<(), String> {
    enum ExportValue<'a> {
        Text(String),
        Cell(MeasurementCell<'a>),
        Histogram(Vec<HistogramChannel<'a>>),
    }
    let values: Vec<Vec<_>> = rows
        .iter()
        .map(|row| {
            columns
                .iter()
                .map(|&column| match row.cell(column) {
                    Cell::Empty => ExportValue::Cell(MeasurementCell::Empty),
                    Cell::Text(text) => ExportValue::Cell(MeasurementCell::Text(text)),
                    Cell::Integer(value) => ExportValue::Cell(MeasurementCell::Integer(value)),
                    Cell::Number(value) => ExportValue::Cell(MeasurementCell::Number(value)),
                    Cell::Scale(scale) => ExportValue::Text(scale_text(scale)),
                    Cell::Gray(gray) => ExportValue::Text(gray_text(gray)),
                    Cell::Histogram(data) => {
                        let names: &[&str] = if data.len() == 1 {
                            &["Gray"]
                        } else {
                            &["Red", "Green", "Blue"]
                        };
                        ExportValue::Histogram(
                            data.iter()
                                .zip(names)
                                .map(|(bins, &name)| HistogramChannel { name, bins })
                                .collect(),
                        )
                    }
                })
                .collect()
        })
        .collect();
    let cells: Vec<Vec<_>> = values
        .iter()
        .map(|row| {
            row.iter()
                .map(|value| match value {
                    ExportValue::Text(text) => MeasurementCell::Text(text),
                    ExportValue::Cell(MeasurementCell::Text(text)) => MeasurementCell::Text(text),
                    ExportValue::Cell(MeasurementCell::Integer(value)) => {
                        MeasurementCell::Integer(*value)
                    }
                    ExportValue::Cell(MeasurementCell::Number(value)) => {
                        MeasurementCell::Number(*value)
                    }
                    ExportValue::Cell(_) => MeasurementCell::Empty,
                    ExportValue::Histogram(channels) => MeasurementCell::Histogram(channels),
                })
                .collect()
        })
        .collect();
    let headers: Vec<_> = columns
        .iter()
        .map(|&column| HEADERS[usize::from(column)])
        .collect();
    let cells: Vec<_> = cells.iter().map(Vec::as_slice).collect();
    measurement_export::export_measurements(path, &headers, &cells)
        .map_err(|error| error.to_string())
}
