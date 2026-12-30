use super::{PictureView, Pin, QString};
use crate::cxxqt_object::{edit::Edit, helpers::safe_io, pdf_export::vector_geometry};
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QByteArray, QDate, QDateTime, QTimeZone, QUrl};
use pictura_codec::{convert_embedded_link, external_link_location, external_link_revision};
use pictura_core::{BitDepth, ColorMode, Document, SmartObjectKind};
use std::fs::{File, Metadata, OpenOptions};
use std::io::{self, Read, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};

static LINK_ACCESS_COUNT: AtomicU64 = AtomicU64::new(0);

pub fn linked_source_access_count_for_test() -> u64 {
    LINK_ACCESS_COUNT.load(Ordering::Relaxed)
}

const UNKNOWN: u8 = 0;
const CHANGED: u8 = 1;
const MISSING: u8 = 2;
const UNREADABLE: u8 = 3;

pub(super) fn local_path(recorded: &str) -> Option<PathBuf> {
    if !recorded.starts_with("file:///") {
        return None;
    }
    let url = QUrl::from_encoded(&QByteArray::from(recorded));
    if !url.is_valid() || url.query().is_some() || url.fragment().is_some() {
        return None;
    }
    let path = url.to_local_file()?.to_string();
    if path.contains('\0') || path.starts_with("//") || path.starts_with("\\\\") {
        return None;
    }
    let path = PathBuf::from(path);
    path.is_absolute().then_some(path)
}

fn timestamp(metadata: &Metadata) -> Option<[u8; 16]> {
    let millis = i64::try_from(
        metadata
            .modified()
            .ok()?
            .duration_since(std::time::UNIX_EPOCH)
            .ok()?
            .as_millis(),
    )
    .ok()?;
    let utc = QTimeZone::utc();
    let utc = QDateTime::from_msecs_since_epoch(millis, utc.as_ref()?);
    let date = utc.date();
    let time = utc.time();
    let mut result = [0; 16];
    result[..4].copy_from_slice(&u32::try_from(date.year()).ok()?.to_be_bytes());
    result[4..8].copy_from_slice(&[
        date.month() as u8,
        date.day() as u8,
        time.hour() as u8,
        time.minute() as u8,
    ]);
    let seconds = f64::from(time.second()) + f64::from(time.msec()) / 1000.0;
    result[8..].copy_from_slice(&seconds.to_be_bytes());
    Some(result)
}

fn valid_timestamp(bytes: [u8; 16]) -> Option<[u8; 16]> {
    let year = i32::try_from(u32::from_be_bytes(bytes[..4].try_into().ok()?)).ok()?;
    let seconds = f64::from_be_bytes(bytes[8..].try_into().ok()?);
    (year > 0
        && QDate::new(year, i32::from(bytes[4]), i32::from(bytes[5])).is_valid()
        && bytes[6] < 24
        && bytes[7] < 60
        && (0.0..60.0).contains(&seconds))
    .then_some(bytes)
}

fn source_file(path: &Path) -> io::Result<(File, Metadata)> {
    LINK_ACCESS_COUNT.fetch_add(1, Ordering::Relaxed);
    let mut opts = OpenOptions::new();
    opts.read(true);
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt;
        opts.custom_flags(libc::O_NONBLOCK);
    }
    if !std::fs::metadata(path)?.is_file() {
        return Err(io::Error::other("the source is not a regular file"));
    }
    let file = opts.open(path)?;
    let metadata = file.metadata()?;
    if !metadata.is_file() || metadata.len() > safe_io::import_file_limit() {
        return Err(io::Error::other(
            "the source is not a supported regular file",
        ));
    }
    Ok((file, metadata))
}

fn recorded_source(doc: &Document, id: &str, expected: &str) -> Option<PathBuf> {
    let stored = external_link_location(&doc.layer_section_extra, id, doc.is_psb)?;
    if stored != expected {
        return None;
    }
    local_path(expected)
}

/// Resolve a supported source from its record alone. No filesystem access.
pub fn linked_source_editor_path(view: &PictureView, layer: &QString) -> QString {
    let path = (|| {
        let rust = view.rust();
        let doc = rust.session.doc.as_ref()?;
        let id = super::relink::relink_source_id(view, layer).to_string();
        let location = external_link_location(&doc.layer_section_extra, &id, doc.is_psb)?;
        let path = local_path(&location)?;
        if path
            .components()
            .any(|part| part == std::path::Component::ParentDir)
        {
            return None;
        }
        let extension = path.extension()?.to_str()?.to_ascii_lowercase();
        if !super::relink::editable_source_extension(doc, &id, &extension) {
            return None;
        }
        Some(QString::from(path.to_str()?))
    })();
    path.unwrap_or_default()
}

pub fn inspect_linked_source(
    view: &PictureView,
    id: &QString,
    recorded: &QString,
    generation: u64,
) -> u8 {
    let id = id.to_string();
    let rust = view.rust();
    if rust.session.read_only() || view.document_generation() != generation {
        return UNREADABLE;
    }
    let Some(doc) = rust.session.doc.as_ref() else {
        return UNREADABLE;
    };
    let Some(path) = recorded_source(doc, &id, &recorded.to_string()) else {
        return UNREADABLE;
    };
    let metadata = match source_file(&path) {
        Ok((_, metadata)) => metadata,
        Err(error) if error.kind() == io::ErrorKind::NotFound => return MISSING,
        Err(_) => return UNREADABLE,
    };
    let saved = external_link_revision(&doc.layer_section_extra, &id, doc.is_psb)
        .and_then(|(size, time)| Some((size, valid_timestamp(time)?)));
    match saved.zip(timestamp(&metadata)) {
        Some(((size, saved_time), time)) if size != metadata.len() || saved_time != time => CHANGED,
        _ => UNKNOWN,
    }
}

pub fn refresh_linked_source(
    view: Pin<&mut PictureView>,
    id: &QString,
    recorded: &QString,
    generation: u64,
) -> bool {
    if view.rust().session.read_only() || view.document_generation() != generation {
        return false;
    }
    let id = id.to_string();
    let recorded = recorded.to_string();
    if view
        .rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| recorded_source(doc, &id, &recorded))
        .is_none()
    {
        return false;
    }
    view.start_source_job("Update Linked Source", move |doc| {
        let path = recorded_source(doc, &id, &recorded)?;
        let filename = path.file_name()?.to_str()?;
        let (file, metadata) = source_file(&path).ok()?;
        let modified = metadata.modified().ok()?;
        let time = timestamp(&metadata);
        let mut bytes = Vec::new();
        let limit = safe_io::import_file_limit();
        (&file)
            .take(limit.saturating_add(1))
            .read_to_end(&mut bytes)
            .ok()?;
        let after = file.metadata().ok()?;
        if bytes.len() as u64 > limit
            || bytes.len() as u64 != metadata.len()
            || after.len() != metadata.len()
            || after.modified().ok()? != modified
        {
            return None;
        }
        super::relink::apply_relink(doc, &id, &recorded, "", filename, time, &bytes, true)
    })
}

pub fn can_inspect_linked_source(view: &PictureView, path: &QString) -> bool {
    let rust = view.rust();
    if rust.session.read_only() {
        return false;
    }
    let id = super::relink::relink_source_id(view, path).to_string();
    rust.session.doc.as_ref().is_some_and(|doc| {
        !id.is_empty()
            && external_link_location(&doc.layer_section_extra, &id, doc.is_psb)
                .and_then(|location| local_path(&location))
                .is_some()
    })
}

pub(crate) fn has_inspectable_links(view: &PictureView) -> bool {
    let rust = view.rust();
    if rust.session.read_only() {
        return false;
    }
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    fn visit(doc: &Document, layers: &[pictura_core::Layer]) -> bool {
        layers.iter().any(|layer| {
            layer.smart_object().is_some_and(|object| {
                object.kind == SmartObjectKind::External
                    && super::relink::supports_source(doc, &object.uuid)
                    && external_link_location(&doc.layer_section_extra, &object.uuid, doc.is_psb)
                        .and_then(|location| local_path(&location))
                        .is_some()
            }) || visit(doc, layer.children())
        })
    }
    visit(doc, &doc.layers)
}

fn supported_psd_info(payload: &[u8]) -> Option<(f64, f64, &'static str)> {
    let header = payload.get(..26)?;
    if &header[..4] != b"8BPS"
        || !matches!(&header[4..6], [0, 1] | [0, 2])
        || header[22..26] != [0, 8, 0, 3]
    {
        return None;
    }
    let height = u32::from_be_bytes(header[14..18].try_into().ok()?);
    let width = u32::from_be_bytes(header[18..22].try_into().ok()?);
    let suffix = if header[5] == 2 { "psb" } else { "psd" };
    (width != 0 && height != 0).then_some((f64::from(width), f64::from(height), suffix))
}

fn conversion_source<'a>(doc: &'a Document, path: &str) -> Option<(&'a str, &'static str)> {
    if doc.mode != ColorMode::Rgb || doc.depth != BitDepth::Eight {
        return None;
    }
    let layer = pictura_render::resolve_path(doc, path)?;
    let object = layer.smart_object()?;
    if object.uuid.is_empty() || object.payload()?.is_empty() {
        return None;
    }
    let id = object.uuid.as_str();
    let payload = object.payload()?;
    let (source_width, source_height, suffix) = supported_psd_info(payload)?;
    if !pictura_codec::can_convert_embedded_link(&doc.layer_section_extra, id, doc.is_psb, payload)
    {
        return None;
    }
    let instances = vector_geometry::source_instances(&doc.layers, id);
    if instances.iter().any(|instance| {
        let Some(candidate) = instance.smart_object() else {
            return true;
        };
        let Some((width, height)) = vector_geometry::size(instance.rect) else {
            return true;
        };
        let required = u64::from(width) * u64::from(height);
        let Some(placed) = pictura_codec::read_placed_source(&candidate.config_descriptor) else {
            return true;
        };
        if (placed.width, placed.height) != (source_width, source_height)
            || placed.page != 1
            || placed.transform.as_ref().is_some_and(|step| {
                step.warp.is_some() || step.quad != vector_geometry::corners(instance.rect)
            })
            || !matches!(
                pictura_render::content_route(instance),
                pictura_render::ContentRoute::Pixels
            )
        {
            return true;
        }
        candidate.kind != SmartObjectKind::Embedded
            || candidate.stack_mode.is_some()
            || candidate.crs.is_some()
            || candidate.filter_mask.is_some()
            || !candidate.smart_filters.is_empty()
            || !candidate.vector_transforms.is_empty()
            || candidate.payload() != object.payload()
            || !matches!(&candidate.filetype, b"8BPS" | b"8BPB")
            || !instance.raw_channels().is_empty()
            || instance.source_channels.is_some()
            || ![0, 1, 2].iter().all(|id| {
                instance
                    .channels()
                    .iter()
                    .any(|ch| ch.id == *id && ch.data.len() as u64 == required)
            })
    }) {
        return None;
    }
    Some((id, suffix))
}

pub fn can_convert_linked_source(view: &PictureView, path: &QString) -> bool {
    !linked_conversion_suffix(view, path).is_empty()
}

pub fn linked_conversion_suffix(view: &PictureView, path: &QString) -> QString {
    let rust = view.rust();
    if rust.session.read_only() {
        return QString::default();
    }
    let suffix = rust
        .session
        .doc
        .as_ref()
        .and_then(|doc| conversion_source(doc, &path.to_string()))
        .map_or("", |(_, suffix)| suffix);
    QString::from(suffix)
}

fn stage_conversion(
    mut doc: Document,
    path: &str,
    destination: &Path,
    full_path: &str,
    relative_path: &str,
) -> Option<Document> {
    let (id, suffix) = conversion_source(&doc, path)?;
    let id = id.to_owned();
    let payload = pictura_render::resolve_path(&doc, path)?
        .smart_object()?
        .payload()?
        .to_vec();
    let embedded = pictura_codec::read_psd(&payload).ok()?;
    if embedded.mode != ColorMode::Rgb || embedded.depth != BitDepth::Eight {
        return None;
    }
    let filetype = if embedded.is_psb { *b"8BPB" } else { *b"8BPS" };
    if !destination
        .extension()?
        .to_str()?
        .eq_ignore_ascii_case(suffix)
    {
        return None;
    }
    let filename = destination.file_name()?.to_str()?;
    let expected_size = (f64::from(embedded.width), f64::from(embedded.height));
    vector_geometry::update_source_instances(&mut doc.layers, &id, &mut |layer| {
        let object = layer.smart_object()?;
        let placed = pictura_codec::read_placed_source(&object.config_descriptor)?;
        if (placed.width, placed.height) != expected_size
            || placed.page != 1
            || placed.transform.as_ref().is_some_and(|step| {
                step.warp.is_some() || step.quad != vector_geometry::corners(layer.rect)
            })
        {
            return None;
        }
        pictura_codec::edit_layer(layer, |parts| {
            let object = parts.smart_object.as_mut().expect("validated source");
            object.kind = SmartObjectKind::External;
            object.filename = filename.to_owned();
            object.filetype = filetype;
            *object.payload_mut() = None;
        });
        Some(())
    })?;
    safe_io::write_new_atomically_with(destination, |writer| {
        writer.write_all(&payload)?;
        writer.flush()?;
        let time = timestamp(&writer.get_ref().metadata()?)
            .ok_or_else(|| io::Error::other("could not read export modification time"))?;
        let extra = convert_embedded_link(
            &doc.layer_section_extra,
            &id,
            doc.is_psb,
            &pictura_codec::ExternalLinkReplacement {
                full_path,
                relative_path,
                filename,
                filetype,
                bytes: &payload,
                timestamp: Some(time),
            },
        )
        .ok_or_else(|| io::Error::other("unsupported embedded source record"))?;
        doc.layer_section_extra = extra.into();
        if pictura_codec::unsupported_document_feature(&doc).is_some() {
            return Err(io::Error::other(
                "the converted document would be read-only",
            ));
        }
        Ok(())
    })
    .ok()?;
    Some(doc)
}

pub fn convert_linked_source(
    view: Pin<&mut PictureView>,
    path: &QString,
    destination: &QString,
    full_path: &QString,
    relative_path: &QString,
) -> bool {
    if view.rust().document_job_pending() || view.rust().session.live.transform().is_some() {
        return false;
    }
    let full_path = full_path.to_string();
    let destination = PathBuf::from(destination.to_string());
    if local_path(&full_path).as_ref() != Some(&destination) {
        return false;
    }
    !matches!(
        view.edit("Convert to Linked", |rust| {
            let staged = rust.session.doc.snapshot().and_then(|doc| {
                stage_conversion(
                    doc,
                    &path.to_string(),
                    &destination,
                    &full_path,
                    &relative_path.to_string(),
                )
            });
            if let Some(doc) = staged {
                rust.session.doc.set(Some(doc));
                Edit::layer(&path.to_string(), true)
            } else {
                Edit::None
            }
        }),
        Edit::None
    )
}
