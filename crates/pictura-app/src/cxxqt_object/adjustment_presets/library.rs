use crate::cxxqt_object::shapes::custom_shape_metadata;
use cxx_qt_lib::{QImage, QString};
use pictura_codec::action_descriptor::{ActionClass, ActionDescriptor, ActionKey, ActionValue};
use pictura_codec::preset_library::{
    bristle_settings, decode, encode_asl, encode_grouped_ase, encode_native, encode_pat,
    encode_swatches, AseLayoutItem, BristleSettings, Color, Format, Kind, Library, Payload, Preset,
    Swatch, SwatchRole,
};
use pictura_paint::{BristleDab, BristleShape, BristleTip};
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};

pub(super) struct ReadPresetSet {
    library: Option<Library>,
    error: String,
    warnings: String,
    ase_layout: Vec<AseLayoutItem>,
}

#[derive(Serialize, Deserialize)]
#[serde(untagged, deny_unknown_fields)]
enum AseLayoutRecord<'a> {
    Begin {
        #[serde(borrow)]
        begin: std::borrow::Cow<'a, str>,
    },
    Row {
        row: usize,
    },
    End {
        end: bool,
    },
}

fn kind(code: i32) -> Option<Kind> {
    Kind::ALL.get(usize::try_from(code).ok()?).copied()
}

pub(super) fn preset_read_set(code: i32, extension: &QString, bytes: &[u8]) -> Box<ReadPresetSet> {
    let result = (|| {
        let kind = kind(code).ok_or_else(|| "Unknown preset type".to_string())?;
        let format = Format::from_extension(&extension.to_string())
            .ok_or_else(|| "Unknown preset extension".to_string())?;
        decode(kind, format, bytes).map_err(|e| e.to_string())
    })();
    Box::new(match result {
        Ok(result) => ReadPresetSet {
            library: Some(result.library),
            ase_layout: result.ase_layout,
            warnings: result
                .diagnostics
                .iter()
                .map(ToString::to_string)
                .collect::<Vec<_>>()
                .join("\n"),
            error: String::new(),
        },
        Err(error) => ReadPresetSet {
            library: None,
            ase_layout: Vec::new(),
            error,
            warnings: String::new(),
        },
    })
}

/// Record the section every brush of `set` is listed under in its opaque data,
/// which native sets keep.
pub(super) fn preset_set_brush_group(set: &mut ReadPresetSet, group: &QString) {
    let opaque = json!({ "group": group.to_string() }).to_string();
    for entry in set.library.iter_mut().flat_map(|l| &mut l.entries) {
        if matches!(
            entry.payload,
            Payload::Brush(_) | Payload::Bristle(_) | Payload::Procedural(_)
        ) {
            entry.opaque = opaque.clone().into_bytes();
        }
    }
}

pub(super) fn preset_brush_with_group(native: &[u8], group: &QString) -> Vec<u8> {
    let Ok(import) = decode(Kind::Brushes, Format::Native, native) else {
        return Vec::new();
    };
    let mut library = import.library;
    for entry in &mut library.entries {
        let mut data = serde_json::from_slice::<serde_json::Map<String, Value>>(&entry.opaque)
            .unwrap_or_default();
        if group.is_empty() {
            data.remove("group");
        } else {
            data.insert("group".into(), json!(group.to_string()));
        }
        entry.opaque = if data.is_empty() {
            Vec::new()
        } else {
            Value::Object(data).to_string().into_bytes()
        };
    }
    encode_native(&library).unwrap_or_default()
}

pub(super) fn preset_set_error(set: &ReadPresetSet) -> QString {
    QString::from(set.error.as_str())
}
pub(super) fn preset_set_warnings(set: &ReadPresetSet) -> QString {
    QString::from(set.warnings.as_str())
}
pub(super) fn preset_set_size(set: &ReadPresetSet) -> i32 {
    set.library
        .as_ref()
        .map_or(0, |set| set.entries.len() as i32)
}

pub(super) fn preset_set_ase_layout(set: &ReadPresetSet) -> QString {
    let records = set
        .ase_layout
        .iter()
        .map(|item| match item {
            AseLayoutItem::Begin(name) => AseLayoutRecord::Begin {
                begin: name.as_str().into(),
            },
            AseLayoutItem::Swatch(row) => AseLayoutRecord::Row { row: *row },
            AseLayoutItem::End => AseLayoutRecord::End { end: true },
        })
        .collect::<Vec<_>>();
    let layout = serde_json::to_string(&records).expect("ASE layout records are serializable");
    QString::from(layout.as_str())
}

fn row(set: &ReadPresetSet, index: i32) -> Option<&Preset> {
    set.library
        .as_ref()?
        .entries
        .get(usize::try_from(index).ok()?)
}

pub(super) fn preset_row_name(set: &ReadPresetSet, index: i32) -> QString {
    row(set, index).map_or_else(QString::default, |row| QString::from(row.name.as_str()))
}

pub(super) fn preset_row_rgba(set: &ReadPresetSet, index: i32) -> u32 {
    let Some(Payload::Swatch(swatch)) = row(set, index).map(|row| &row.payload) else {
        return 0;
    };
    let byte = |v: f32| (v.clamp(0.0, 1.0) * 255.0).round() as u8;
    let rgb = match swatch.color {
        Color::Rgb(rgb) => rgb.map(byte),
        Color::Gray(gray) => [byte(gray); 3],
        Color::Cmyk([c, m, y, k]) => [c, m, y].map(|v| byte((1.0 - v) * (1.0 - k))),
        Color::Lab([l, a, b]) => {
            let rgb = pictura_codec::lab_to_rgb(&[
                byte(l / 100.0),
                byte((a + 128.0) / 255.0),
                byte((b + 128.0) / 255.0),
            ]);
            [rgb[0], rgb[1], rgb[2]]
        }
    };
    u32::from_be_bytes([byte(swatch.alpha), rgb[0], rgb[1], rgb[2]])
}

pub(super) fn preset_row_values(set: &ReadPresetSet, index: i32) -> QString {
    use pictura_codec::preset_library::{item, key_bytes, list, number, object};
    let Some(row) = row(set, index) else {
        return QString::default();
    };
    let mut values = match &row.payload {
        Payload::BuiltIn(index) => json!({ "index": index }),
        Payload::Contour(values) => {
            let pairs = values
                .points
                .iter()
                .map(|p| format!("{},{}", p.input, p.output))
                .collect::<Vec<_>>()
                .join(" ");
            json!({ "points": pairs })
        }
        Payload::Tool(values) => {
            let class = String::from_utf8_lossy(key_bytes(&values.class.id)).to_string();
            let mut result = json!({
                "tool": class,
                "toolId": pictura_tool_id(&class),
                "opacity": number(values, b"Opct"),
                "flow": number(values, b"Flw ").or_else(|| number(values, b"flow")),
                "size": item(values, b"Brsh").and_then(object).and_then(|tip| number(tip, b"Dmtr")),
            });
            if let Ok(Value::Object(options)) = serde_json::from_slice::<Value>(&row.opaque) {
                result["options"] = Value::Object(options);
            }
            result
        }
        Payload::Pattern(pattern) => {
            json!({"patternId": pictura_codec::preset_library::document_pattern_id(pattern)})
        }
        Payload::Brush(brush) => {
            let tip = item(&brush.settings, b"Brsh")
                .and_then(object)
                .unwrap_or(&brush.settings);
            let mut values = json!({
                "size": number(tip, b"Dmtr").unwrap_or(f64::from(brush.width.max(brush.height))),
                "sampleSize": brush.width.max(brush.height),
                "spacing": number(tip, b"Spcn").unwrap_or(25.0),
                "angle": number(tip, b"Angl").unwrap_or(0.0),
                "roundness": number(tip, b"Rndn").unwrap_or(100.0),
            });
            add_brush_options(&brush.settings, &mut values);
            values
        }
        Payload::Procedural(brush) => {
            let tip = item(brush, b"Brsh").and_then(object).unwrap_or(brush);
            let kind = match key_bytes(&tip.class.id) {
                b"dTips" | b"erodibleBrush" => 1,
                b"airbrushTip" => 2,
                _ => 0,
            };
            let mut values = json!({
                "media": kind,
                "shape": number(tip, b"shape").or_else(|| number(tip, b"Shp ")),
                "softness": number(tip, b"softness").or_else(|| number(tip, b"Sftn")),
                "distortion": number(tip, b"distortion"),
                "granularity": number(tip, b"granularity"),
                "spatterSize": number(tip, b"spatterSize"),
                "spatterAmount": number(tip, b"spatterAmount"),
                "size": number(tip, b"Dmtr").unwrap_or(25.0),
                "spacing": number(tip, b"Spcn").unwrap_or(25.0),
                "angle": number(tip, b"Angl").unwrap_or(0.0),
                "roundness": number(tip, b"Rndn").unwrap_or(100.0),
                "hardness": number(tip, b"Hrdn").unwrap_or(100.0),
            });
            add_brush_options(brush, &mut values);
            values
        }
        Payload::Bristle(brush) => bristle_tip(brush).map_or(Value::Null, |(bristle, values)| {
            let tip = item(brush, b"Brsh").and_then(object).unwrap_or(brush);
            let mut values = json!({
                "size": number(tip, b"Dmtr").unwrap_or(25.0),
                "spacing": number(tip, b"Spcn").unwrap_or(25.0),
                "angle": number(tip, b"Angl").unwrap_or(0.0),
                "roundness": 100,
                "bristle": {
                    "shape": bristle.shape.to_index(),
                    "density": values.density.round(),
                    "length": values.length.round(),
                    "thickness": values.thickness.round(),
                    "stiffness": values.stiffness.round(),
                },
            });
            add_brush_options(brush, &mut values);
            values
        }),
        Payload::Gradient(values) => {
            let colors = list(values, b"Clrs").into_iter().flatten().filter_map(|stop| {
                let stop = object(stop)?;
                let color = match item(stop, b"Type")? {
                    ActionValue::Enumerated { value, .. } if key_bytes(value) == b"FrgC" => json!("foreground"),
                    ActionValue::Enumerated { value, .. } if key_bytes(value) == b"BckC" => json!("background"),
                    _ => {
                        let color = item(stop, b"Clr ").and_then(object)?;
                        json!([number(color, b"Rd  ")?, number(color, b"Grn ")?, number(color, b"Bl  ")?])
                    }
                };
                Some(json!({"at": number(stop, b"Lctn")?, "mid": number(stop, b"Mdpn").unwrap_or(50.0), "color": color}))
            }).collect::<Vec<_>>();
            let opacity = list(values, b"Trns").into_iter().flatten().filter_map(|stop| {
                let stop = object(stop)?;
                Some(json!({"at": number(stop, b"Lctn")?, "mid": number(stop, b"Mdpn").unwrap_or(50.0), "value": number(stop, b"Opct")?}))
            }).collect::<Vec<_>>();
            json!({"stops": colors, "opacity": opacity, "smoothness": number(values, b"Intr").map(|v| v * 100.0 / 4096.0)})
        }
        _ => Value::Null,
    };
    if set
        .library
        .as_ref()
        .is_some_and(|l| l.kind == Kind::Brushes)
        && values.is_object()
    {
        if let Ok(Value::Object(mut opaque)) = serde_json::from_slice::<Value>(&row.opaque) {
            if let Some(group @ Value::String(_)) = opaque.remove("group") {
                values["group"] = group;
            }
        }
    }
    QString::from(values.to_string().as_str())
}

/// The choices the New Brush dialog stored with a brush.
fn add_brush_options(settings: &ActionDescriptor, values: &mut Value) {
    use pictura_codec::preset_library::{item, number, object};
    if let Some(tip) = item(settings, b"Brsh").and_then(object) {
        for key in ["flipX", "flipY"] {
            if let Some(ActionValue::Boolean(flag)) = item(tip, key.as_bytes()) {
                values[key] = json!(flag);
            }
        }
    }
    if let Some(ActionValue::Boolean(flag)) = item(settings, b"airbrush") {
        values["airbrush"] = json!(flag);
    }
    let mut dynamics = json!({});
    if let Some(ActionValue::Text(text)) = item(settings, b"PDyn") {
        if let Ok(Value::Object(fields)) = serde_json::from_str(text) {
            dynamics = Value::Object(fields);
        }
    }
    for (key, dest) in [
        ("useTipDynamics", "shapeEnabled"),
        ("useScatter", "scatterEnabled"),
        ("useScatterDynamics", "scatterEnabled"),
        ("useColorDynamics", "colorEnabled"),
        ("usePaintDynamics", "transferEnabled"),
        ("useTexture", "textureEnabled"),
        ("useDualBrush", "dualEnabled"),
        ("useBrushPose", "poseEnabled"),
        ("bothAxes", "bothAxes"),
    ] {
        if let Some(ActionValue::Boolean(flag)) = item(settings, key.as_bytes()) {
            dynamics[dest] = json!(flag);
        }
    }
    for (key, dest) in [
        ("minimumDiameter", "minDiameter"),
        ("minimumRoundness", "minRoundness"),
        ("tiltScale", "tiltScale"),
    ] {
        if let Some(value) = number(settings, key.as_bytes()) {
            dynamics[dest] = json!(value.round());
        }
    }
    for (code, dest) in [
        (b"Wtdg", "wetEdges"),
        (b"Nose", "noise"),
        (b"Rpt ", "smoothing"),
    ] {
        if let Some(ActionValue::Boolean(flag)) = item(settings, code) {
            values[dest] = json!(flag);
        }
    }
    for key in [
        "sizeJitter",
        "angleJitter",
        "roundnessJitter",
        "scatter",
        "count",
        "countJitter",
        "hueJitter",
        "saturationJitter",
        "brightnessJitter",
        "purity",
        "opacityJitter",
        "flowJitter",
        "minDiameter",
        "minRoundness",
    ] {
        if let Some(value) = number(settings, key.as_bytes()) {
            dynamics[key] = json!(value.round());
        }
    }
    for (key, prefix) in [
        ("sizeDynamics", "size"),
        ("szVr", "size"),
        ("angleDynamics", "angle"),
        ("roundnessDynamics", "roundness"),
        ("scatterDynamics", "scatter"),
        ("countDynamics", "count"),
        ("opacityDynamics", "opacity"),
        ("flowDynamics", "flow"),
    ] {
        if let Some(d) = item(settings, key.as_bytes()).and_then(object) {
            for (field, suffix) in [
                ("jitter", "Jitter"),
                ("Jtr ", "Jitter"),
                ("control", "Control"),
                ("bVTy", "Control"),
                ("fadeStep", "Fade"),
            ] {
                if let Some(value) = number(d, field.as_bytes()) {
                    let name = if prefix == "scatter" && suffix == "Jitter" {
                        prefix.to_owned()
                    } else {
                        format!("{prefix}{suffix}")
                    };
                    dynamics[name] = json!(value.round());
                }
            }
        }
    }
    if item(settings, b"picturaTextureRecord").is_some() {
        // The paint engine can only select generated texture tiles by index.
        dynamics["textureEnabled"] = json!(false);
    }
    values["dynamics"] = dynamics;
    if matches!(item(settings, b"PszK"), Some(ActionValue::Boolean(true))) {
        values["keepSize"] = json!(true);
    }
    if let Some(options) = item(settings, b"POpt").and_then(object) {
        let mode = match item(options, b"Md  ") {
            Some(ActionValue::Text(mode)) => Some(mode),
            _ => None,
        };
        values["toolSettings"] = json!({
            "opacity": number(options, b"Opct"),
            "flow": number(options, b"Flw "),
            "mode": mode,
        });
    }
    if let Some(ActionValue::Text(color)) = item(settings, b"Clr ") {
        values["fgColor"] = json!(color);
    }
}

/// A Bristle row's tip as the paint engine takes it, with the decoded values.
fn bristle_tip(brush: &ActionDescriptor) -> Option<(BristleTip, BristleSettings)> {
    let values = bristle_settings(brush)?;
    let tip = BristleTip {
        shape: BristleShape::from_abr_code(i32::from(values.shape))?,
        bristles: values.density.round() as u8,
        length: values.length.round() as u16,
        thickness: values.thickness.round() as u16,
        stiffness: values.stiffness.round() as u8,
    };
    Some((tip, values))
}

/// One dab of `tip`, scaled so its longest track fits the thumbnail.
fn bristle_thumbnail(tip: BristleTip, edge: u32) -> QImage {
    let centre = edge as f32 / 2.0;
    let diameter = 2.0 * centre / (tip.reach(2.0));
    let dab = BristleDab::new(tip, diameter.max(1.0), -90.0, 1.0, 0);
    let rgba = (0..edge * edge)
        .flat_map(|i| {
            let (x, y) = ((i % edge) as f32 + 0.5, (i / edge) as f32 + 0.5);
            let coverage = dab.coverage(x - centre, y - centre);
            [110, 110, 110, (coverage * 255.0).round() as u8]
        })
        .collect();
    super::super::image_view::rgba_image(rgba, edge as i32, edge as i32)
}

pub(super) fn preset_row_preview(set: &ReadPresetSet, index: i32) -> QImage {
    const EDGE: u32 = 24;
    let Some(row) = row(set, index) else {
        return QImage::default();
    };
    if let Payload::Shape(shape) = &row.payload {
        let Some((rule, _)) = custom_shape_metadata(shape, &row.opaque) else {
            return QImage::default();
        };
        let Some(mut paths) = shape.paths() else {
            return QImage::default();
        };
        let [top, left, bottom, right] = shape.bounds;
        let scale = f64::from(EDGE - 4) / f64::from((bottom - top).max(right - left));
        let map = |(x, y)| (2.0 + x * scale, 2.0 + y * scale);
        for path in &mut paths {
            for point in &mut path.points {
                point.anchor = map(point.anchor);
                point.in_handle = point.in_handle.map(map);
                point.out_handle = point.out_handle.map(map);
            }
        }
        let rgba = pictura_core::shape::paths_coverage_with_rule(&paths, EDGE, EDGE, rule)
            .into_iter()
            .flat_map(|alpha| [0, 0, 0, alpha])
            .collect();
        return super::super::image_view::rgba_image(rgba, EDGE as i32, EDGE as i32);
    }
    if let Payload::Bristle(brush) = &row.payload {
        let Some((tip, _)) = bristle_tip(brush) else {
            return QImage::default();
        };
        return bristle_thumbnail(tip, EDGE);
    }
    let (width, height) = match &row.payload {
        Payload::Brush(brush) => (brush.width, brush.height),
        Payload::Pattern(pattern) => (pattern.width, pattern.height),
        _ => return QImage::default(),
    };
    let max = width.max(height);
    let w = (u64::from(width) * u64::from(EDGE) / u64::from(max)).max(1) as u32;
    let h = (u64::from(height) * u64::from(EDGE) / u64::from(max)).max(1) as u32;
    let mut rgba = Vec::with_capacity((w * h * 4) as usize);
    for y in 0..h {
        for x in 0..w {
            let sx = u64::from(x) * u64::from(width) / u64::from(w);
            let sy = u64::from(y) * u64::from(height) / u64::from(h);
            let at = (sy * u64::from(width) + sx) as usize;
            match &row.payload {
                Payload::Brush(brush) => {
                    rgba.extend_from_slice(&[110, 110, 110, brush.coverage[at]])
                }
                Payload::Pattern(pattern) => {
                    rgba.extend_from_slice(&pattern.rgba[4 * at..4 * at + 4])
                }
                _ => unreachable!(),
            }
        }
    }
    super::super::image_view::rgba_image(rgba, w as i32, h as i32)
}

pub(super) fn preset_row_bytes(set: &ReadPresetSet, index: i32) -> Vec<u8> {
    let Some(set) = &set.library else {
        return Vec::new();
    };
    let Some(row) = set.entries.get(index as usize) else {
        return Vec::new();
    };
    encode_native(&Library {
        kind: set.kind,
        entries: vec![row.clone()],
    })
    .unwrap_or_default()
}

pub(super) fn preset_encode_set(
    code: i32,
    extension: &QString,
    rows: &[u8],
    output: &mut Vec<u8>,
) -> QString {
    let result = (|| {
        let kind = kind(code).ok_or_else(|| "Unknown preset type".to_string())?;
        let format = Format::from_extension(&extension.to_string())
            .ok_or_else(|| "Unknown preset extension".to_string())?;
        let library = decode_export_rows(kind, format, rows)?;
        let encoded = match format {
            Format::Native => encode_native(&library),
            Format::Aco | Format::Ase => encode_swatches(format, &library),
            Format::Abr => pictura_codec::preset_library::encode_abr(&library),
            Format::Pat => encode_pat(&library),
            Format::Asl => encode_asl(&library),
            _ => return Err(format!("{extension} export is not supported")),
        };
        encoded.map_err(|e| e.to_string())
    })();
    write_export_result(result, output)
}

pub(super) fn preset_encode_grouped_swatches(
    rows: &[u8],
    layout: &QString,
    output: &mut Vec<u8>,
) -> QString {
    let result = (|| {
        let layout = layout.to_string();
        if layout.len() > 128 * 1024 * 1024 {
            return Err("ASE layout exceeds the byte limit".to_string());
        }
        let records =
            serde_json::from_str::<Vec<AseLayoutRecord<'_>>>(&layout).map_err(|e| e.to_string())?;
        let layout = records
            .into_iter()
            .map(|record| match record {
                AseLayoutRecord::Begin { begin } => Ok(AseLayoutItem::Begin(begin.into_owned())),
                AseLayoutRecord::Row { row } => Ok(AseLayoutItem::Swatch(row)),
                AseLayoutRecord::End { end: true } => Ok(AseLayoutItem::End),
                AseLayoutRecord::End { end: false } => Err("Invalid ASE group end".to_string()),
            })
            .collect::<Result<Vec<_>, _>>()?;
        let library = decode_export_rows(Kind::Swatches, Format::Ase, rows)?;
        encode_grouped_ase(&library, &layout).map_err(|e| e.to_string())
    })();
    write_export_result(result, output)
}

fn decode_export_rows(kind: Kind, format: Format, mut rows: &[u8]) -> Result<Library, String> {
    let mut entries = Vec::new();
    if rows.len() > 128 * 1024 * 1024 {
        return Err("Preset set exceeds the byte limit".to_string());
    }
    while !rows.is_empty() {
        let name = std::str::from_utf8(take(&mut rows)?).map_err(|e| e.to_string())?;
        let bytes = take(&mut rows)?;
        let result = decode(kind, Format::Native, bytes).map_err(|e| e.to_string())?;
        let mut decoded = result.library.entries.into_iter();
        let Some(mut entry) = decoded.next() else {
            return Err("Missing preset row".to_string());
        };
        if decoded.next().is_some() {
            return Err("Multiple records in preset row".to_string());
        }
        entry.name = name.to_owned();
        if format == Format::Pat {
            if let Payload::BuiltIn(index) = &entry.payload {
                let pattern = pictura_render::builtin_pattern(*index as usize)
                    .ok_or_else(|| format!("Cannot resolve built-in pattern {}", entry.name))?;
                entry.payload = Payload::Pattern(pattern);
            }
        }
        entries.push(entry);
    }
    Ok(Library { kind, entries })
}

fn write_export_result(result: Result<Vec<u8>, String>, output: &mut Vec<u8>) -> QString {
    match result {
        Ok(bytes) => {
            *output = bytes;
            QString::default()
        }
        Err(error) => QString::from(error.as_str()),
    }
}

fn take<'a>(rows: &mut &'a [u8]) -> Result<&'a [u8], String> {
    let (length, rest) = rows
        .split_at_checked(4)
        .ok_or_else(|| "Truncated preset row".to_string())?;
    let length = u32::from_be_bytes(length.try_into().unwrap()) as usize;
    let (record, rest) = rest
        .split_at_checked(length)
        .ok_or_else(|| "Truncated preset row".to_string())?;
    *rows = rest;
    Ok(record)
}

fn encode_one(kind: Kind, name: &QString, payload: Payload) -> Vec<u8> {
    let entries = vec![Preset {
        name: name.to_string(),
        payload,
        opaque: Vec::new(),
    }];
    encode_native(&Library { kind, entries }).unwrap_or_default()
}

fn pictura_tool_id(class: &str) -> &str {
    match class {
        "paintbrushTool" => "brush",
        "pencilTool" => "pencil",
        other => other,
    }
}

pub(super) fn preset_make_tool(name: &QString, tool: &QString, options: &QString) -> Vec<u8> {
    let tool = tool.to_string();
    let descriptor = ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: tool.clone(),
            id: ActionKey::String(tool.into_bytes()),
        },
        items: Vec::new(),
    };
    let entries = vec![Preset {
        name: name.to_string(),
        payload: Payload::Tool(descriptor),
        opaque: options.to_string().into_bytes(),
    }];
    encode_native(&Library {
        kind: Kind::Tools,
        entries,
    })
    .unwrap_or_default()
}

pub(super) fn preset_make_swatch(name: &QString, argb: u32) -> Vec<u8> {
    let [a, r, g, b] = argb.to_be_bytes().map(|x| f32::from(x) / 255.0);
    encode_one(
        Kind::Swatches,
        name,
        Payload::Swatch(Swatch {
            color: Color::Rgb([r, g, b]),
            alpha: a,
            role: SwatchRole::Normal,
        }),
    )
}

pub(super) fn preset_make_builtin(code: i32, name: &QString, index: i32) -> Vec<u8> {
    let (Some(kind), Ok(index)) = (kind(code), u16::try_from(index)) else {
        return Vec::new();
    };
    encode_one(kind, name, Payload::BuiltIn(index))
}
