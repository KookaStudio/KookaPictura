//! Smart-object resolution: link a layer's config descriptor to its
//! document-level linked-layer record by `uuid`.
//!
//! The preserved bytes (`Layer.extra_blocks()`, `Document.layer_section_extra`)
//! remain the source of truth for re-emission; everything here derives a typed
//! view and degrades to [`SmartObjectKind::Unresolved`] rather than failing a
//! file whose smart-object data is malformed but preserved.

use pictura_core::{
    BlendMode, Layer, LayerBlock, LayerStack, SmartFilter, SmartObject, SmartObjectKind,
};

use crate::common::{is_psb_big_key, Reader};
use crate::descriptor::DescValue;
use crate::descriptor::{self, get_object_item, read_unicode_string, skip_descriptor_block};
use crate::error::PsdError;

mod external_link;
pub(crate) use external_link::validate_external_link_records;
mod placed_source;
pub use external_link::{
    can_convert_embedded_link, convert_embedded_link, external_link_location,
    external_link_revision, refresh_external_link, repair_external_link, repairable_external_link,
    ExternalLinkReplacement,
};
pub use placed_source::{read_placed_source, PlacedSource};

/// One record from a document-level `lnkD`/`lnk2`/`lnk3`/`lnkE` list.
#[derive(Debug, Clone, PartialEq, Eq)]
struct LinkedRecord {
    kind: [u8; 4],
    version: u32,
    uuid: String,
    filename: String,
    filetype: [u8; 4],
    creator: [u8; 4],
    payload: Option<pictura_core::Plane<u8>>,
    payload_digest: u64,
}

/// Resolve smart objects for `layers` (and their children) from the preserved
/// document-level linked-layer bytes. Never fails: an unparseable list or
/// descriptor leaves the layer unresolved.
#[cfg(test)]
pub(crate) fn resolve_smart_objects(layers: &mut LayerStack, extra: &[u8], is_psb: bool) {
    resolve_smart_objects_within(
        layers,
        extra,
        is_psb,
        &mut crate::budget::DecodeBudget::default(),
    )
    .expect("smart object views fit the default budget");
}

pub(crate) fn resolve_smart_objects_within(
    layers: &mut LayerStack,
    layer_section_extra: &[u8],
    is_psb: bool,
    budget: &mut crate::budget::DecodeBudget,
) -> Result<(), PsdError> {
    let records = collect_linked_records(layer_section_extra, is_psb)?;
    let masks = crate::filter_effects::collect_filter_masks(layer_section_extra, is_psb);
    crate::read::cancel::check()?;
    for layer in layers.iter_mut() {
        resolve_layer(layer, &records, &masks, budget)?;
    }
    Ok(())
}

fn resolve_layer(
    layer: &mut Layer,
    records: &[LinkedRecord],
    masks: &[crate::filter_effects::FilterMaskRecord],
    budget: &mut crate::budget::DecodeBudget,
) -> Result<(), PsdError> {
    crate::read::cancel::check()?;
    crate::stage_content::edit_layer_staged(layer, budget, |parts| {
        parts.smart_object = build_smart_object(parts, records, masks);
        let stack_mode = crate::stack_marker::stack_marker_from_parts(parts);
        if let (Some(smart_object), Some(mode)) = (parts.smart_object.as_mut(), stack_mode) {
            smart_object.stack_mode = Some(mode);
        }
        Ok(())
    })?;
    for child in layer.children_iter_mut() {
        resolve_layer(child, records, masks, budget)?;
    }
    Ok(())
}

fn build_smart_object(
    layer: &pictura_core::LayerParts,
    records: &[LinkedRecord],
    masks: &[crate::filter_effects::FilterMaskRecord],
) -> Option<SmartObject> {
    let block = find_config_block(layer.extra_blocks())?;
    let raw = block.data.clone();
    // `uuid` links the layer to its linked-source record (`Idnt`); `placed` is
    // the second SoLd uuid, which the document-level filter effect (`FEid`) is
    // keyed by. Photoshop writes them differently; we author them equal.
    let (uuid, placed, smart_filters, flags) = match &block.key {
        b"SoLd" | b"SoLE" => {
            let DescValue::Object { items, .. } = read_layer_data_descriptor(&raw).ok()? else {
                return None;
            };
            let text = |key: &[u8]| match get_object_item(&items, key) {
                Some(DescValue::Text(id)) => Some(id.trim_end_matches('\0').to_string()),
                _ => None,
            };
            let uuid = text(b"Idnt")?;
            let placed = text(b"placed").unwrap_or_else(|| uuid.clone());
            let (filters, flags) = parse_filter_fx(&items);
            (uuid, placed, filters, flags)
        }
        b"plLd" | b"PlLd" => {
            let uuid = read_placed_layer_uuid(&raw).ok()?;
            (uuid.clone(), uuid, Vec::new(), FilterFxFlags::default())
        }
        _ => return None,
    };

    let mut so = {
        let mut so = SmartObject::default();
        so.uuid = uuid.clone();
        so.placed_uuid = placed.clone();
        so.config_descriptor = raw;
        so.smart_filters = smart_filters;
        so.filter_mask_enabled = flags.mask_enabled;
        so.filter_mask_linked = flags.mask_linked;
        so.filter_mask_extend_with_white = flags.extend_with_white;
        so.smart_filters_enabled = flags.enabled;
        so
    };
    if let Some(mask) = masks.iter().find(|m| m.uuid == placed || m.uuid == uuid) {
        so.filter_mask = Some(pictura_core::FilterMask {
            rect: mask.rect,
            data: mask.coverage.clone().into(),
        });
    }
    let Some(record) = records.iter().find(|r| r.uuid == uuid) else {
        return Some(so);
    };

    so.filename = record.filename.trim_end_matches('\0').to_string();
    so.filetype = record.filetype;
    so.creator = record.creator;
    match &record.kind {
        b"liFD" => {
            so.kind = SmartObjectKind::Embedded;
            so.crs_xmp = record
                .payload
                .as_deref()
                .and_then(extract_crs)
                .map(Into::into);
            so.crs = so.crs_xmp.as_deref().map(crate::crs_xmp::parse_crs);
            if let Some(payload) = record.payload.clone() {
                if crate::sniff_vector(&payload) == Some(crate::VectorKind::Pdf) {
                    if let Some(source) = read_placed_source(&so.config_descriptor) {
                        if let Some(crop) = source.crop {
                            so.vector_placement = Some(pictura_core::VectorPlacement {
                                page: source.page,
                                page_count: source.page_count,
                                crop,
                                width_points: source.width,
                                height_points: source.height,
                            });
                            so.vector_transforms.extend(source.transform);
                        }
                    }
                }
                *so.payload_mut() = Some(payload);
                so.payload_digest = record.payload_digest;
            }
        }
        b"liFE" => so.kind = SmartObjectKind::External,
        b"liFA" => so.kind = SmartObjectKind::Alias,
        _ => so.kind = SmartObjectKind::Unresolved,
    }
    Some(so)
}

/// The group-level flags carried by a smart object's `filterFXStyle`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) struct FilterFxFlags {
    enabled: bool,
    mask_enabled: bool,
    mask_linked: bool,
    extend_with_white: bool,
}

impl Default for FilterFxFlags {
    fn default() -> Self {
        // Match the writer's defaults for a missing `filterFXStyle`.
        Self {
            enabled: true,
            mask_enabled: true,
            mask_linked: false,
            extend_with_white: true,
        }
    }
}

/// Build the typed `SmartFilter` list from a parsed `SoLd`/`SoLE` descriptor:
/// `filterFX` (Object) -> `filterFXList` (List of Objects) -> one entry each,
/// plus the group-level `filterMask*` flags on the `filterFX` object.
pub(crate) fn parse_filter_fx(items: &[(Vec<u8>, DescValue)]) -> (Vec<SmartFilter>, FilterFxFlags) {
    let Some(DescValue::Object {
        items: filter_fx, ..
    }) = get_object_item(items, b"filterFX")
    else {
        return (Vec::new(), FilterFxFlags::default());
    };
    let flags = FilterFxFlags {
        enabled: bool_item(filter_fx, b"enab", true),
        mask_enabled: bool_item(filter_fx, b"filterMaskEnable", true),
        mask_linked: bool_item(filter_fx, b"filterMaskLinked", false),
        extend_with_white: bool_item(filter_fx, b"filterMaskExtendWithWhite", true),
    };
    let Some(DescValue::List(list)) = get_object_item(filter_fx, b"filterFXList") else {
        return (Vec::new(), flags);
    };
    let filters = list
        .iter()
        .filter_map(|value| {
            let DescValue::Object { items: item, .. } = value else {
                return None;
            };
            let filter_id = match get_object_item(item, b"filterID") {
                Some(DescValue::Long(id)) => *id,
                _ => 0,
            };
            let name =
                match get_object_item(item, b"Nm  ").or_else(|| get_object_item(item, b"name")) {
                    Some(DescValue::Text(name)) => name.trim_end_matches('\0').to_string(),
                    _ => String::new(),
                };
            let enabled = match get_object_item(item, b"enab") {
                Some(DescValue::Bool(enabled)) => *enabled,
                _ => true,
            };
            let options = match get_object_item(item, b"Fltr") {
                Some(value) => descriptor::write_descriptor(value),
                None => Vec::new(),
            };
            let (blend_mode, opacity) = parse_blend_options(item);
            Some(SmartFilter {
                filter_id,
                name,
                enabled,
                options: options.into(),
                blend_mode,
                opacity,
            })
        })
        .collect();
    (filters, flags)
}

/// Read a filter entry's `blendOptions` into the typed blend mode and opacity,
/// defaulting to Normal/100 when missing or malformed.
pub(crate) fn parse_blend_options(items: &[(Vec<u8>, DescValue)]) -> (BlendMode, u8) {
    let Some(DescValue::Object { items: blend, .. }) = get_object_item(items, b"blendOptions")
    else {
        return (BlendMode::Normal, 100);
    };
    let mode = match get_object_item(blend, b"Md  ") {
        Some(DescValue::Enum { value, .. }) => {
            blend_mode_from_descriptor(value).unwrap_or(BlendMode::Normal)
        }
        _ => BlendMode::Normal,
    };
    let opacity = match get_object_item(blend, b"Opct") {
        Some(DescValue::UnitFloat { unit, value }) if unit == b"#Prc" && value.is_finite() => {
            value.round().clamp(0.0, 100.0) as u8
        }
        _ => 100,
    };
    (mode, opacity)
}

/// Map a `BlnM` descriptor enum value, or a 4-byte layer key, to a blend mode.
pub(crate) fn blend_mode_from_descriptor(value: &[u8]) -> Option<BlendMode> {
    let mode = match value {
        b"Nrml" => BlendMode::Normal,
        b"Dslv" => BlendMode::Dissolve,
        b"Drkn" => BlendMode::Darken,
        b"Mltp" => BlendMode::Multiply,
        b"CBrn" => BlendMode::ColorBurn,
        b"lbrn" | b"linearBurn" => BlendMode::LinearBurn,
        b"dkCl" | b"darkerColor" => BlendMode::DarkerColor,
        b"Lghn" => BlendMode::Lighten,
        b"Scrn" => BlendMode::Screen,
        b"CDdg" => BlendMode::ColorDodge,
        b"lddg" | b"linearDodge" => BlendMode::LinearDodge,
        b"lgCl" | b"lighterColor" => BlendMode::LighterColor,
        b"Ovrl" => BlendMode::Overlay,
        b"SftL" => BlendMode::SoftLight,
        b"HrdL" => BlendMode::HardLight,
        b"vLit" | b"vividLight" => BlendMode::VividLight,
        b"lLit" | b"linearLight" => BlendMode::LinearLight,
        b"pLit" | b"pinLight" => BlendMode::PinLight,
        b"hMix" | b"hardMix" => BlendMode::HardMix,
        b"Dfrn" => BlendMode::Difference,
        b"Xclu" => BlendMode::Exclusion,
        b"Sbtr" | b"fsub" | b"blendSubtraction" => BlendMode::Subtract,
        b"fdiv" | b"blendDivide" => BlendMode::Divide,
        b"H   " => BlendMode::Hue,
        b"Strt" => BlendMode::Saturation,
        b"Clr " => BlendMode::Color,
        b"Lmns" => BlendMode::Luminosity,
        _ => {
            let key: [u8; 4] = value.try_into().ok()?;
            return BlendMode::from_psd_key(key);
        }
    };
    Some(mode)
}

/// Whether a refreshed proxy may bake the modeled filter operators and mask.
/// A preserved filter whose `blendOptions` are present but malformed is not
/// interpretable, so baking refuses rather than substituting defaults.
pub fn can_bake_smart_filter_blending(object: &SmartObject) -> bool {
    if !object.smart_filters_enabled || object.config_descriptor.is_empty() {
        return true;
    }
    let Ok(DescValue::Object { items, .. }) = read_layer_data_descriptor(&object.config_descriptor)
    else {
        return false;
    };
    let filters = match get_object_item(&items, b"filterFX") {
        None => return true,
        Some(DescValue::Object { items, .. }) => get_object_item(items, b"filterFXList"),
        _ => return false,
    };
    let Some(DescValue::List(filters)) = filters else {
        return false;
    };
    filters.iter().all(|filter| {
        let DescValue::Object { items, .. } = filter else {
            return false;
        };
        if !bool_item(items, b"enab", true) {
            return true;
        }
        let blend = match get_object_item(items, b"blendOptions") {
            None => return true,
            Some(DescValue::Object { items, .. }) => items,
            _ => return false,
        };
        let mode_ok = match get_object_item(blend, b"Md  ") {
            None => true,
            Some(DescValue::Enum { value, .. }) => blend_mode_from_descriptor(value).is_some(),
            _ => false,
        };
        let opacity_ok = match get_object_item(blend, b"Opct") {
            None => true,
            Some(DescValue::UnitFloat { unit, value }) => {
                unit == b"#Prc" && value.is_finite() && (0.0..=100.0).contains(value)
            }
            _ => false,
        };
        mode_ok && opacity_ok
    })
}

/// The `BlnM` descriptor enum value for a blend mode.
pub(crate) fn blend_mode_descriptor_key(mode: BlendMode) -> &'static [u8] {
    match mode {
        BlendMode::Normal | BlendMode::PassThrough => b"Nrml",
        BlendMode::Dissolve => b"Dslv",
        BlendMode::Darken => b"Drkn",
        BlendMode::Multiply => b"Mltp",
        BlendMode::ColorBurn => b"CBrn",
        BlendMode::LinearBurn => b"linearBurn",
        BlendMode::DarkerColor => b"darkerColor",
        BlendMode::Lighten => b"Lghn",
        BlendMode::Screen => b"Scrn",
        BlendMode::ColorDodge => b"CDdg",
        BlendMode::LinearDodge => b"linearDodge",
        BlendMode::LighterColor => b"lighterColor",
        BlendMode::Overlay => b"Ovrl",
        BlendMode::SoftLight => b"SftL",
        BlendMode::HardLight => b"HrdL",
        BlendMode::VividLight => b"vividLight",
        BlendMode::LinearLight => b"linearLight",
        BlendMode::PinLight => b"pinLight",
        BlendMode::HardMix => b"hardMix",
        BlendMode::Difference => b"Dfrn",
        BlendMode::Exclusion => b"Xclu",
        BlendMode::Subtract => b"blendSubtraction",
        BlendMode::Divide => b"blendDivide",
        BlendMode::Hue => b"H   ",
        BlendMode::Saturation => b"Strt",
        BlendMode::Color => b"Clr ",
        BlendMode::Luminosity => b"Lmns",
    }
}

/// Read a bool item, falling back to `default` when missing or the wrong type.
fn bool_item(items: &[(Vec<u8>, DescValue)], key: &[u8], default: bool) -> bool {
    match get_object_item(items, key) {
        Some(DescValue::Bool(value)) => *value,
        _ => default,
    }
}

/// Whether any retained config still references a document-level source.
/// Losing configs remain serialization data even when another content kind wins.
pub fn layer_references_smart_source(layer: &Layer, uuid: &str) -> bool {
    layer.extra_blocks().iter().any(|block| {
        match &block.key {
            b"SoLd" | b"SoLE" => {
                let Ok(DescValue::Object { items, .. }) = read_layer_data_descriptor(&block.data) else { return false; };
                matches!(get_object_item(&items, b"Idnt"), Some(DescValue::Text(id)) if id.trim_end_matches('\0') == uuid)
            }
            b"plLd" | b"PlLd" => read_placed_layer_uuid(&block.data).is_ok_and(|id| id.trim_end_matches('\0') == uuid),
            _ => false,
        }
    })
}

/// The config tagged block, preferring the modern descriptors over the legacy
/// placed-layer one (matching psd-tools' lookup order).
fn find_config_block(blocks: &[LayerBlock]) -> Option<&LayerBlock> {
    [b"SoLd", b"SoLE", b"plLd", b"PlLd"]
        .into_iter()
        .find_map(|key| blocks.iter().find(|b| &b.key == key))
}

// ---------------------------------------------------------------------------
// Document-level linked-layer list
// ---------------------------------------------------------------------------

/// Parse every linked record in the preserved top-level tagged blocks. On any
/// malformed block, keep what parsed so far instead of failing the file.
fn collect_linked_records(
    layer_section_extra: &[u8],
    is_psb: bool,
) -> Result<Vec<LinkedRecord>, PsdError> {
    let mut records = Vec::new();
    let mut r = Reader::new(layer_section_extra);
    while r.remaining() >= 12 {
        crate::read::cancel::check()?;
        let Ok(sig) = r.take(4) else { break };
        if sig != b"8BIM" {
            break;
        }
        let Ok(key) = r.take(4) else { break };
        let len = if is_psb && is_psb_big_key(&arr4(key)) {
            let Ok(len) = r.u64() else { break };
            usize::try_from(len).unwrap_or(usize::MAX)
        } else {
            let Ok(len) = r.u32() else { break };
            len as usize
        };
        let Ok(data) = r.take(len) else {
            break;
        };
        // A global tagged block is padded externally to a 4-byte boundary.
        if r.skip((4 - len % 4) % 4).is_err() {
            break;
        }
        if matches!(key, b"lnkD" | b"lnk2" | b"lnk3" | b"lnkE") {
            match parse_linked_layers(data) {
                Ok(mut parsed) => records.append(&mut parsed),
                Err(PsdError::Cancelled) => return Err(PsdError::Cancelled),
                Err(_) => {}
            }
        }
    }
    Ok(records)
}

/// Parse a linked-layer list: a sequence of `u64`-length-prefixed records,
/// each padded to a 4-byte boundary.
fn parse_linked_layers(data: &[u8]) -> Result<Vec<LinkedRecord>, PsdError> {
    let mut r = Reader::new(data);
    let mut out = Vec::new();
    while r.remaining() >= 8 {
        crate::read::cancel::check()?;
        let len = r.u64()? as usize;
        let block = r.take(len)?;
        let pad = (4 - len % 4) % 4;
        r.skip(pad)?;
        out.push(parse_linked_layer(block)?);
    }
    Ok(out)
}

#[cfg(test)]
thread_local! {
    static LINK_CHUNK_HOOK: std::cell::Cell<Option<fn(usize)>> = const {
        std::cell::Cell::new(None)
    };
}

fn parse_linked_layer(data: &[u8]) -> Result<LinkedRecord, PsdError> {
    let mut r = Reader::new(data);
    let kind = arr4(r.take(4)?);
    let version = r.u32()?;
    if !(1..=8).contains(&version) {
        return Err(PsdError::Unsupported(format!(
            "linked layer version {version}"
        )));
    }
    let uuid = read_pascal_string(&mut r)?;
    let filename = read_unicode_string(&mut r)?;
    let filetype = arr4(r.take(4)?);
    let creator = arr4(r.take(4)?);
    let datasize = r.u64()? as usize;
    let open_file = r.u8()? != 0;
    if open_file {
        skip_descriptor_block(&mut r)?;
    }

    let mut payload = None;
    let mut payload_digest = 0;
    match &kind {
        b"liFD" => {
            let bytes = r.take(datasize)?;
            let mut out = Vec::new();
            crate::read::cancel::reserve(&mut out, datasize)?;
            for chunk in bytes.chunks(32 * 1024) {
                crate::read::cancel::check()?;
                out.extend_from_slice(chunk);
                #[cfg(test)]
                if pictura_core::job::current().is_some() {
                    LINK_CHUNK_HOOK.with(|hook| {
                        if let Some(hook) = hook.get() {
                            hook(out.len());
                        }
                    });
                }
            }
            crate::read::cancel::check()?;
            payload_digest =
                pictura_core::content_digest_cancellable(&out).ok_or(PsdError::Cancelled)?;
            payload = Some(out.into());
        }
        b"liFE" => {
            skip_descriptor_block(&mut r)?; // linked_file descriptor
            if version > 3 {
                r.skip(16)?; // timestamp: u32 + 4 bytes + f64
            }
            let _filesize = r.u64()?;
            if version > 2 {
                let _ = r.take(datasize)?;
            }
        }
        b"liFA" => r.skip(8)?,
        _ => {}
    }
    if version >= 5 {
        let _child_id = read_unicode_string(&mut r)?;
    }
    if version >= 6 {
        r.skip(8)?; // mod_time
    }
    if version >= 7 {
        r.skip(1)?; // lock_state
    }
    if &kind == b"liFE" && version == 2 {
        let _ = r.take(datasize)?;
    }
    Ok(LinkedRecord {
        kind,
        version,
        uuid,
        filename,
        filetype,
        creator,
        payload,
        payload_digest,
    })
}

/// Rebuild the preserved top-level tagged blocks without the linked-source
/// record(s) whose Pascal uuid equals `uuid`.
///
/// Every non-matched block is copied byte-for-byte (padding included); a
/// matched `lnkD`/`lnk2`/`lnk3`/`lnkE` block is re-emitted with the same key, a
/// recomputed exact length, and external padding to a 4-byte boundary. A
/// malformed block is copied verbatim.
/// Returns `Some` only when at least one record was removed, `None` otherwise
/// (so the caller's bytes are left untouched).
pub fn remove_linked_source(
    layer_section_extra: &[u8],
    uuid: &str,
    is_psb: bool,
) -> Option<Vec<u8>> {
    let mut out = Vec::with_capacity(layer_section_extra.len());
    let mut removed = false;
    let mut r = Reader::new(layer_section_extra);
    while r.remaining() >= 12 {
        let start = r.pos;
        let Ok(sig) = r.take(4) else { break };
        if sig != b"8BIM" {
            r.pos = start;
            break;
        }
        let Ok(key) = r.take(4) else {
            r.pos = start;
            break;
        };
        let big = is_psb && is_psb_big_key(&arr4(key));
        let len = if big {
            let Ok(len) = r.u64() else {
                r.pos = start;
                break;
            };
            usize::try_from(len).unwrap_or(usize::MAX)
        } else {
            let Ok(len) = r.u32() else {
                r.pos = start;
                break;
            };
            len as usize
        };
        let Ok(data) = r.take(len) else {
            r.pos = start;
            break;
        };
        // A global tagged block is padded externally to a 4-byte boundary.
        if r.skip((4 - len % 4) % 4).is_err() {
            r.pos = start;
            break;
        }
        let end = r.pos;
        if matches!(key, b"lnkD" | b"lnk2" | b"lnk3" | b"lnkE") {
            if let Some(kept) = remove_linked_records(data, uuid) {
                crate::write::write_tag_document(&mut out, &arr4(key), &kept, is_psb);
                removed = true;
                continue;
            }
        }
        out.extend_from_slice(&layer_section_extra[start..end]);
    }
    if r.remaining() > 0 {
        out.extend_from_slice(&layer_section_extra[r.pos..]);
    }
    removed.then_some(out)
}

/// Drop every record whose uuid equals `uuid` from a linked-layer list, keeping
/// the surviving records' exact bytes. `None` when the list is malformed or
/// nothing matched, so the caller can copy the whole block verbatim.
fn remove_linked_records(data: &[u8], uuid: &str) -> Option<Vec<u8>> {
    let records = parse_linked_layers(data).ok()?;
    if !records.iter().any(|record| record.uuid == uuid) {
        return None;
    }
    let mut r = Reader::new(data);
    let mut out = Vec::with_capacity(data.len());
    for record in &records {
        let start = r.pos;
        let len = r.u64().ok()? as usize;
        r.take(len).ok()?;
        let pad = (4 - len % 4) % 4;
        r.skip(pad).ok()?;
        if record.uuid != uuid {
            out.extend_from_slice(&data[start..r.pos]);
        }
    }
    if r.remaining() > 0 {
        out.extend_from_slice(&data[r.pos..]);
    }
    Some(out)
}

/// Replace the payload of the `liFD` record whose Pascal uuid equals `uuid` in
/// the preserved top-level tagged blocks, keeping every other byte verbatim
/// (padding and framing included). Returns `Some` only when a record's payload
/// was rewritten, `None` otherwise.
pub fn replace_embedded_payload(
    layer_section_extra: &[u8],
    uuid: &str,
    new_payload: &[u8],
    is_psb: bool,
) -> Option<Vec<u8>> {
    let mut out = Vec::with_capacity(layer_section_extra.len());
    let mut changed = false;
    let mut r = Reader::new(layer_section_extra);
    while r.remaining() >= 12 {
        let start = r.pos;
        let Ok(sig) = r.take(4) else { break };
        if sig != b"8BIM" {
            r.pos = start;
            break;
        }
        let Ok(key) = r.take(4) else {
            r.pos = start;
            break;
        };
        let big = is_psb && is_psb_big_key(&arr4(key));
        let len = if big {
            let Ok(len) = r.u64() else {
                r.pos = start;
                break;
            };
            usize::try_from(len).unwrap_or(usize::MAX)
        } else {
            let Ok(len) = r.u32() else {
                r.pos = start;
                break;
            };
            len as usize
        };
        let Ok(data) = r.take(len) else {
            r.pos = start;
            break;
        };
        if r.skip((4 - len % 4) % 4).is_err() {
            r.pos = start;
            break;
        }
        let end = r.pos;
        if matches!(key, b"lnkD" | b"lnk2" | b"lnk3" | b"lnkE") {
            if let Some(kept) = replace_linked_payload(data, uuid, new_payload) {
                crate::write::write_tag_document(&mut out, &arr4(key), &kept, is_psb);
                changed = true;
                continue;
            }
        }
        out.extend_from_slice(&layer_section_extra[start..end]);
    }
    if r.remaining() > 0 {
        out.extend_from_slice(&layer_section_extra[r.pos..]);
    }
    changed.then_some(out)
}

/// Replace the payload of the matched `liFD` record inside a linked-layer list,
/// re-framing that record's `u64` length and 4-byte pad. Other records are
/// copied byte-for-byte. `None` when the list is malformed or no `liFD` record
/// has the uuid.
fn replace_linked_payload(data: &[u8], uuid: &str, new_payload: &[u8]) -> Option<Vec<u8>> {
    let records = parse_linked_layers(data).ok()?;
    if !records
        .iter()
        .any(|record| record.uuid == uuid && record.kind == *b"liFD")
    {
        return None;
    }
    let mut r = Reader::new(data);
    let mut out = Vec::with_capacity(data.len() + new_payload.len());
    for record in &records {
        let start = r.pos;
        let len = r.u64().ok()? as usize;
        let block = r.take(len).ok()?;
        let pad = (4 - len % 4) % 4;
        r.skip(pad).ok()?;
        let end = r.pos;
        if record.uuid == uuid && record.kind == *b"liFD" {
            let new_block = splice_payload(block, new_payload)?;
            out.extend_from_slice(&(new_block.len() as u64).to_be_bytes());
            out.extend_from_slice(&new_block);
            let pad = (4 - new_block.len() % 4) % 4;
            out.extend(std::iter::repeat_n(0u8, pad));
        } else {
            out.extend_from_slice(&data[start..end]);
        }
    }
    if r.remaining() > 0 {
        out.extend_from_slice(&data[r.pos..]);
    }
    Some(out)
}

/// Replace the payload span of one `liFD` record block, updating its `u64`
/// size field; the uuid/filename/type headers and version trailer stay verbatim.
fn splice_payload(block: &[u8], new_payload: &[u8]) -> Option<Vec<u8>> {
    let mut r = Reader::new(block);
    r.take(4).ok()?;
    r.u32().ok()?;
    read_pascal_string(&mut r).ok()?;
    read_unicode_string(&mut r).ok()?;
    r.take(4).ok()?;
    r.take(4).ok()?;
    let size_off = r.pos;
    let datasize = r.u64().ok()? as usize;
    if r.u8().ok()? != 0 {
        skip_descriptor_block(&mut r).ok()?;
    }
    let payload_start = r.pos;
    if payload_start + datasize > block.len() {
        return None;
    }
    let mut out = Vec::with_capacity(block.len() - datasize + new_payload.len());
    out.extend_from_slice(&block[..size_off]);
    out.extend_from_slice(&(new_payload.len() as u64).to_be_bytes());
    out.extend_from_slice(&block[size_off + 8..payload_start]);
    out.extend_from_slice(new_payload);
    out.extend_from_slice(&block[payload_start + datasize..]);
    Some(out)
}

// ---------------------------------------------------------------------------
// Layer config descriptors
// ---------------------------------------------------------------------------

/// `SoLd`/`SoLE`: `soLD` + outer version + a version-16 `DescriptorBlock`.
pub(crate) fn read_layer_data_descriptor(data: &[u8]) -> Result<DescValue, PsdError> {
    let mut r = Reader::new(data);
    let _kind = r.take(4)?;
    let _version = r.u32()?;
    descriptor::read_descriptor(&mut r)
}

/// Legacy `plLd`/`PlLd`: `plcL` + version + a Pascal (MacRoman) uuid.
fn read_placed_layer_uuid(data: &[u8]) -> Result<String, PsdError> {
    let mut r = Reader::new(data);
    let _kind = r.take(4)?;
    let _version = r.u32()?;
    read_pascal_string(&mut r)
}

/// Pascal string (length byte + bytes). MacRoman high bytes are approximated as
/// lossy UTF-8, which is exact for the ASCII uuids and filenames here.
fn read_pascal_string(r: &mut Reader) -> Result<String, PsdError> {
    let len = r.u8()? as usize;
    let data = r.take(len)?;
    Ok(String::from_utf8_lossy(data).into_owned())
}

fn arr4(s: &[u8]) -> [u8; 4] {
    let mut a = [0u8; 4];
    a.copy_from_slice(&s[..4]);
    a
}

/// Return the XMP packet from an embedded payload when it carries `crs:`
/// settings, else `None`.
fn extract_crs(payload: &[u8]) -> Option<Vec<u8>> {
    let start = find_subslice(payload, b"<x:xmpmeta")?;
    let rest = &payload[start..];
    let len = find_subslice(rest, b"</x:xmpmeta>")
        .map(|i| i + b"</x:xmpmeta>".len())
        .or_else(|| find_subslice(rest, b"/>").map(|i| i + 2))?;
    let packet = &rest[..len];
    find_subslice(packet, b"crs:")?;
    crate::read::cancel::copy(packet).ok()
}

/// Naive substring search; payloads are ~1 MiB and this runs once per embedded
/// object, so a two-pointer scan is plenty.
pub(crate) fn find_subslice(haystack: &[u8], needle: &[u8]) -> Option<usize> {
    if needle.is_empty() || haystack.len() < needle.len() {
        return None;
    }
    let Some(job) = pictura_core::job::current() else {
        return haystack
            .windows(needle.len())
            .position(|window| window == needle);
    };
    for (offset, candidate) in haystack.windows(needle.len()).enumerate() {
        if offset.is_multiple_of(4096) && job.cancelled() {
            return None;
        }
        if candidate == needle {
            return Some(offset);
        }
    }
    None
}

#[cfg(test)]
mod tests;
