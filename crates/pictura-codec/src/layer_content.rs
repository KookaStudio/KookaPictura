//! PSD content parameters and their lossless raw encodings.

pub mod basic;
pub mod brightness_contrast;
pub mod channel_mixer;
pub mod color_balance;
pub mod color_lookup;
pub mod curves;
pub mod defaults;
pub mod fill;
pub mod gradient_map;
pub mod light;
pub mod selective_color;

use std::borrow::Cow;

use pictura_core::{Adjustment, AdjustmentData, FillContent};

use crate::budget::DecodeBudget;
use crate::layer_content_budget::{self, optional, ContentError::Malformed, ContentResult};
use crate::{DescValue, PsdError};

pub use basic::{
    decode_solid_fill, encode_clarity_dehaze, encode_hue_saturation, encode_hue_saturation_params,
    encode_invert, encode_photo_filter, encode_posterize, encode_solid_color_fill,
    encode_threshold, hue_saturation_band, set_hue_saturation_band, HUE2_COLORIZE_MARKER,
    HUE_RANGE_BANDS,
};
pub use brightness_contrast::{
    encode_brightness_contrast, encode_brightness_contrast_legacy,
    encode_brightness_contrast_params,
};
pub use channel_mixer::{encode_channel_mixer, encode_channel_mixer_ink};
pub use color_balance::encode_color_balance;
pub use color_lookup::{encode_color_lookup, identity_cube};
pub use curves::encode_curves;
pub use defaults::{encode_shadows_highlights, encode_shadows_highlights_local, Defaults};
pub use fill::{
    decode_gradient_fill, decode_pattern_fill, encode_gradient_fill, encode_gradient_fill_params,
    encode_pattern_fill, gradient_params_from_desc, pattern_params_from_desc,
    pattern_params_from_desc_with_link,
};
pub use gradient_map::{encode_gradient_map, gradient_map_dither};
pub use light::{decode_light, encode_light};
pub use selective_color::encode_selective_color;

pub fn decode_adjustment(data: &AdjustmentData) -> Option<Adjustment> {
    decode_adjustment_within(data, &mut DecodeBudget::unlimited())
        .ok()
        .flatten()
}

pub(crate) fn decode_adjustment_within(
    data: &AdjustmentData,
    budget: &mut DecodeBudget,
) -> Result<Option<Adjustment>, PsdError> {
    let d = &data.data;
    Ok(match &data.key {
        b"nvrt" | b"invr" => Some(Adjustment::Invert),
        b"post" => crate::adjustment_params::fields::POSTERIZE_LEVELS
            .read(d)
            .filter(|v| (2..=255).contains(v))
            .map(|v| Adjustment::Posterize(v as u8)),
        b"thrs" => crate::adjustment_params::fields::THRESHOLD_LEVEL
            .read(d)
            .filter(|v| (1..=255).contains(v))
            .map(|v| Adjustment::Threshold(v as u8)),
        b"brit" => brightness_contrast::decode_brit(d),
        b"levl" => basic::decode_levels(d),
        b"hue2" | b"hue " => return optional(basic::decode_hue_saturation_using(d, budget)),
        b"expA" => basic::decode_exposure(d),
        b"PkLt" => light::decode_light(d),
        b"PkCD" => basic::decode_clarity_dehaze(d),
        b"phfl" => basic::decode_photo_filter(d),
        b"shdH" => basic::decode_shadows_highlights(d),
        b"shd2" => basic::decode_shadows_highlights_local(d),
        b"gdrm" | b"grdm" => return optional(gradient_map::decode_gradient_map_using(d, budget)),
        b"blnc" => color_balance::decode_color_balance(d),
        b"mixr" => channel_mixer::decode_channel_mixer(d),
        b"curv" => return optional(curves::decode_curves_using(d, budget)),
        b"selc" => selective_color::decode_selective_color(d),
        key => return optional(adjustment_descriptor(key, Descriptor::Raw(d), budget)),
    })
}

// Resolve bytes only after dispatch. Normalization probes fill keys before adjustments.
enum Descriptor<'a> {
    Raw(&'a [u8]),
    Parsed(&'a DescValue),
}

impl<'a> Descriptor<'a> {
    fn read(self, budget: &mut DecodeBudget) -> ContentResult<Cow<'a, DescValue>> {
        match self {
            Self::Raw(bytes) => layer_content_budget::read_descriptor(bytes, budget)?
                .map(Cow::Owned)
                .ok_or(Malformed),
            Self::Parsed(obj) => Ok(Cow::Borrowed(obj)),
        }
    }
}

pub fn decode_adjustment_from_desc(key: &[u8; 4], obj: &DescValue) -> Option<Adjustment> {
    adjustment_descriptor(key, Descriptor::Parsed(obj), &mut DecodeBudget::unlimited()).ok()
}

fn adjustment_descriptor(
    key: &[u8; 4],
    input: Descriptor<'_>,
    budget: &mut DecodeBudget,
) -> ContentResult<Adjustment> {
    match key {
        b"vibA" => basic::vibrance_from_desc(input.read(budget)?.as_ref()),
        b"blwh" => basic::black_white_from_desc(input.read(budget)?.as_ref()),
        b"clrL" => {
            let input = match input {
                Descriptor::Raw(bytes) => {
                    Descriptor::Raw(bytes.strip_prefix(&[0, 1]).ok_or(Malformed)?)
                }
                parsed => parsed,
            };
            return color_lookup::color_lookup_from_desc_using(
                input.read(budget)?.as_ref(),
                budget,
            );
        }
        b"CgEd" => brightness_contrast::cged_from_desc(input.read(budget)?.as_ref()),
        _ => None,
    }
    .ok_or(Malformed)
}

pub fn decode_fill(data: &AdjustmentData) -> Option<FillContent> {
    decode_fill_within(data, &mut DecodeBudget::unlimited())
        .ok()
        .flatten()
}

pub(crate) fn decode_fill_within(
    data: &AdjustmentData,
    budget: &mut DecodeBudget,
) -> Result<Option<FillContent>, PsdError> {
    optional(fill_descriptor(
        &data.key,
        Descriptor::Raw(&data.data),
        budget,
    ))
}

pub fn decode_fill_from_desc(key: &[u8; 4], obj: &DescValue) -> Option<FillContent> {
    decode_fill_from_desc_within(key, obj, &mut DecodeBudget::unlimited())
        .ok()
        .flatten()
}

pub(crate) fn decode_fill_from_desc_within(
    key: &[u8; 4],
    obj: &DescValue,
    budget: &mut DecodeBudget,
) -> Result<Option<FillContent>, PsdError> {
    optional(fill_descriptor(key, Descriptor::Parsed(obj), budget))
}

fn fill_descriptor(
    key: &[u8; 4],
    input: Descriptor<'_>,
    budget: &mut DecodeBudget,
) -> ContentResult<FillContent> {
    match key {
        b"SoCo" => {
            if let Descriptor::Raw([r, g, b, a]) = input {
                return Ok(FillContent::Solid([*r, *g, *b, *a]));
            }
            basic::solid_fill_from_desc(input.read(budget)?.as_ref()).ok_or(Malformed)
        }
        b"GdFl" => fill::gradient_params_from_desc_using(input.read(budget)?.as_ref(), budget)
            .map(FillContent::Gradient),
        b"PtFl" => fill::pattern_params_from_desc_using(input.read(budget)?.as_ref(), None, budget)
            .map(FillContent::Pattern),
        _ => Err(Malformed),
    }
}

fn vector_fill_key(obj: &DescValue) -> Option<&'static [u8; 4]> {
    if basic::desc_item(obj, b"Grad").is_some() {
        Some(b"GdFl")
    } else if basic::desc_item(obj, b"Ptrn").is_some() {
        Some(b"PtFl")
    } else if basic::desc_item(obj, b"Clr ").is_some() {
        Some(b"SoCo")
    } else {
        None
    }
}

pub fn decode_vector_fill(d: &[u8]) -> Option<FillContent> {
    decode_vector_fill_within(d, &mut DecodeBudget::unlimited())
        .ok()
        .flatten()
}

pub(crate) fn decode_vector_fill_within(
    d: &[u8],
    budget: &mut DecodeBudget,
) -> Result<Option<FillContent>, PsdError> {
    let Some(bytes) = d.get(4..) else {
        return Ok(None);
    };
    let Some(obj) = layer_content_budget::read_descriptor(bytes, budget)? else {
        return Ok(None);
    };
    let Some(key) = vector_fill_key(&obj) else {
        return Ok(None);
    };
    decode_fill_from_desc_within(key, &obj, budget)
}
