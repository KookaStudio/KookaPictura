//! Pictura Raw: typed read/write of the on-disk camera-raw smart filter.
//!
//! The on-disk form is the reference's standard camera-raw smart filter
//! (`filterID 2683`, name `"Camera Raw Filter"`) inside `SoLd.filterFX`, so
//! the reference can render it; "Pictura Raw" is only our user-facing name.
//!
//! This module is the Camera Raw adapter: the `Fltr` key map, the settings
//! codec, and the filter record. The smart-filter config edit protocol (block
//! discovery, framing, padding, typed-view sync) lives in the
//! `crate::smart_filter` edit module.
//!
//! ponytail: behavioural parity only. The `Fltr` short keys and their value
//! types are grounded on a reference Photoshop descriptor; see
//! `docs/dev/camera-raw-cc-notes.md` §Fltr key map. Document-level
//! `FXid`/`FEid`/`FMsk` render caches are not authored (the baked proxy carries
//! the pixels).

use pictura_core::{
    FilterMask, Layer, PicturaRawSettings, SmartFilter, SmartObject, SmartObjectKind,
};

use crate::descriptor::{get_object_item, set_object_item, DescValue};
use crate::error::PsdError;

mod codec;
mod text;
mod xmp;

pub use codec::{decode_pictura_raw_settings, encode_pictura_raw_fltr};
pub use text::{pictura_raw_from_text, pictura_raw_from_text_checked, pictura_raw_to_text};
pub use xmp::{
    merge_raw_xmp, pictura_raw_from_xmp, pictura_raw_to_xmp, raw_settings_key,
    raw_xmp_has_settings, validate_raw_settings, validate_raw_settings_xmp,
};

#[cfg(test)]
mod tests;

// The two constants below, the `Fltr` class ID `Adobe Camera Raw Filter`, the
// `Nm  ` value, and `filterID 2683` are the reference's on-disk identifiers for the
// camera-raw smart filter. They are kept byte-for-byte for the reference
// compatibility and used nominatively; see NOTICE.md.
/// The PSD smart-filter id of the camera-raw filter.
pub const CAMERA_RAW_FILTER_ID: i32 = 2683;
/// The filter's display name as stored in `filterFXList[].Nm  `.
pub const CAMERA_RAW_FILTER_NAME: &str = "Camera Raw Filter";

/// Attach the camera-raw smart filter carrying `settings` to `layer`.
///
/// A thin wrapper over [`crate::attach_smart_filter`] with the camera-raw
/// filter id.
pub fn attach_pictura_raw_filter(
    layer: &mut Layer,
    settings: &PicturaRawSettings,
    selection: Option<FilterMask>,
) -> Result<(), PsdError> {
    crate::smart_filter::attach_smart_filter(layer, new_filter(settings), selection)
}

/// Pictura's private `Fltr` key: the settings develop the object's embedded raw
/// file, with an absolute white balance, instead of filtering its pixels.
const RAW_DEVELOP_KEY: &[u8] = b"PkRw";

/// The camera-raw filter record that develops an embedded raw file with
/// `settings` (#1466).
pub fn raw_develop_filter(settings: &PicturaRawSettings) -> SmartFilter {
    let mut fltr = encode_pictura_raw_fltr(settings);
    if let DescValue::Object { items, .. } = &mut fltr {
        set_object_item(items, RAW_DEVELOP_KEY, DescValue::Bool(true));
    }
    SmartFilter {
        options: crate::descriptor::write_descriptor(&fltr).into(),
        ..new_filter(settings)
    }
}

/// Whether `filter` is a [`raw_develop_filter`] record.
pub fn is_raw_develop_filter(filter: &SmartFilter) -> bool {
    filter.filter_id == CAMERA_RAW_FILTER_ID
        && matches!(
            crate::camera_raw_options(&filter.options),
            Ok(DescValue::Object { items, .. })
                if matches!(get_object_item(&items, RAW_DEVELOP_KEY), Some(DescValue::Bool(true)))
        )
}

/// Whether `object` embeds a camera raw file.
pub fn is_raw_smart_object(object: &SmartObject) -> bool {
    object.kind == SmartObjectKind::Embedded
        && object
            .payload()
            .is_some_and(|bytes| crate::sniff_raw(bytes).is_some())
}

fn new_filter(settings: &PicturaRawSettings) -> SmartFilter {
    SmartFilter {
        filter_id: CAMERA_RAW_FILTER_ID,
        name: CAMERA_RAW_FILTER_NAME.to_string(),
        enabled: true,
        options: crate::descriptor::write_descriptor(&encode_pictura_raw_fltr(settings)).into(),
        ..Default::default()
    }
}
