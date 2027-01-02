//! The camera raw develop at a set of Pictura Raw settings: shared by the raw
//! open, its previews and DNG output, and an embedded raw Smart Object.

use pictura_adjust::render_pictura_raw_rgb16_sized;
pub use pictura_adjust::{raw_tile_halo, with_raw_tile};
use pictura_codec::{CameraRgb, DevelopedRgb, PsdError, RawLook, WhiteBalance};
use pictura_core::PicturaRawSettings;

const MIN_TEMPERATURE: f64 = 2000.0;
const MAX_TEMPERATURE: f64 = 50000.0;
const TINT_REACH: f64 = 150.0;

fn reason(error: PsdError) -> String {
    match error {
        PsdError::Unsupported(text) | PsdError::Invalid(text) => text,
        other => other.to_string(),
    }
}

/// The size the develop produces: the default crop, turned by the
/// orientation.
pub fn developed_size(look: &RawLook, camera: &CameraRgb) -> (usize, usize) {
    let whole = |value: f64| {
        if value.is_finite() {
            value.round().max(0.0) as usize
        } else {
            0
        }
    };
    let x = whole(look.crop.x).min(camera.width.saturating_sub(1));
    let y = whole(look.crop.y).min(camera.height.saturating_sub(1));
    let (w, h) = (
        whole(look.crop.width).clamp(1, camera.width.saturating_sub(x).max(1)),
        whole(look.crop.height).clamp(1, camera.height.saturating_sub(y).max(1)),
    );
    if (5..=8).contains(&look.orientation) {
        (h, w)
    } else {
        (w, h)
    }
}

/// Split the absolute white balance out of `settings` for the colour stage;
/// what remains runs in the relative develop stages.
fn split_white_balance(
    settings: &PicturaRawSettings,
    as_shot: WhiteBalance,
) -> (WhiteBalance, PicturaRawSettings) {
    let white_balance = WhiteBalance {
        temperature: settings
            .basic
            .temperature
            .unwrap_or(as_shot.temperature)
            .clamp(MIN_TEMPERATURE, MAX_TEMPERATURE),
        tint: settings
            .basic
            .tint
            .unwrap_or(as_shot.tint)
            .clamp(-TINT_REACH, TINT_REACH),
    };
    let mut rest = settings.clone();
    rest.basic.temperature = None;
    rest.basic.tint = None;
    (white_balance, rest)
}

/// Develop `camera` with `settings`: the colour stage at the settings' white
/// balance, the Exposure joining `BaselineExposure` in linear light so a
/// negative one recovers what the baseline would clip (#1648), then the
/// other Pictura Raw controls at 16 bits.
pub fn develop_pixels(
    camera: CameraRgb,
    look: &RawLook,
    as_shot: WhiteBalance,
    settings: &PicturaRawSettings,
) -> Result<DevelopedRgb, String> {
    let (white_balance, mut rest) = split_white_balance(settings, as_shot);
    let exposure = rest.basic.exposure.take().filter(|v| v.is_finite());
    let exposed;
    let look = match exposure {
        Some(stops) if stops != 0.0 => {
            let mut l = look.clone();
            l.color.baseline_exposure += stops;
            exposed = l;
            &exposed
        }
        _ => look,
    };
    let mut developed = pictura_codec::develop_raw(camera, look, white_balance).map_err(reason)?;
    let (width, height, rgb) =
        render_pictura_raw_rgb16_sized(developed.width, developed.height, &developed.rgb, &rest)
            .map_err(|error| error.to_string())?;
    developed.width = width;
    developed.height = height;
    developed.rgb = rgb;
    Ok(developed)
}

pub fn to8(v: u16) -> u8 {
    ((v as u32 + 128) / 257) as u8
}

/// Already-rendered sRGB has no camera matrix or linear baseline exposure.
/// Map the dialog's absolute white balance to the relative Filter controls.
pub fn develop_rendered_pixels(
    camera: CameraRgb,
    settings: &PicturaRawSettings,
    depth: Option<&[u8]>,
) -> Result<DevelopedRgb, String> {
    let mut relative = settings.clone();
    relative.basic.temperature = relative.basic.temperature.map(|kelvin| {
        let scale = if kelvin < 6500.0 { 45.0 } else { 435.0 };
        ((kelvin - 6500.0) / scale).clamp(-100.0, 100.0)
    });
    let (width, height, rgb) = pictura_adjust::render_pictura_raw_rgb16_with_depth(
        camera.width,
        camera.height,
        &camera.rgb,
        &relative,
        depth,
    )
    .map_err(|error| error.to_string())?;
    Ok(DevelopedRgb { width, height, rgb })
}
