//! Sampled brush tips from Brushes library rows.

use pictura_codec::preset_library::{decode, Format, Kind, Payload};
use pictura_paint::media_tip::{AirbrushTip, ErodibleShape, ErodibleTip, MediaTip};
use pictura_paint::stroke::SampledTip;
use std::hash::{DefaultHasher, Hash, Hasher};

use super::ffi::PaintTip;

pub(super) fn media_config(tip: &PaintTip) -> Option<MediaTip> {
    let percent = |value: i32| value.clamp(0, 100) as u8;
    match tip.media.kind {
        1 => Some(MediaTip::Erodible(ErodibleTip {
            shape: match tip.media.shape {
                1 => ErodibleShape::Flat,
                2 => ErodibleShape::Round,
                _ => ErodibleShape::Point,
            },
            softness: percent(tip.media.softness),
            wear: tip.media.wear as f32,
        })),
        2 => Some(MediaTip::Airbrush(AirbrushTip {
            distortion: percent(tip.media.distortion),
            granularity: percent(tip.media.granularity),
            spatter_size: percent(tip.media.spatter_size),
            spatter_amount: percent(tip.media.spatter_amount),
        })),
        _ => None,
    }
}

/// The sampled tip of one native Brushes library row, or `None` when the row
/// is not a sampled brush.
pub(super) fn sampled_tip(preset: &[u8]) -> Option<SampledTip> {
    let mut parsed = decode(Kind::Brushes, Format::Native, preset).ok()?;
    let Some(Payload::Brush(brush)) = parsed.library.entries.pop().map(|row| row.payload) else {
        return None;
    };
    SampledTip::new(brush.width, brush.height, brush.coverage)
}

/// The intern key of `preset`'s sampled tip, decoding it the first time, and
/// its sample size in `sample_size`; 0 (and size 0) when it is not one.
pub(super) fn intern_brush_tip(preset: &[u8], sample_size: &mut i32) -> u64 {
    *sample_size = 0;
    if preset.is_empty() {
        return 0;
    }
    let mut hasher = DefaultHasher::new();
    preset.hash(&mut hasher);
    // 0 means "round tip" on the bridge, so a key is never 0.
    let key = hasher.finish().max(1);
    match SampledTip::intern(key, || sampled_tip(preset)) {
        Some(tip) => {
            *sample_size = tip.size().min(i32::MAX as u32) as i32;
            key
        }
        None => 0,
    }
}

/// The interned tip under `key`, or `None` for 0 or a key never interned.
pub(super) fn interned_tip(key: u64) -> Option<&'static SampledTip> {
    if key == 0 {
        return None;
    }
    SampledTip::intern(key, || None)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_non_brush_row_has_no_key() {
        let mut size = 7;
        assert_eq!(intern_brush_tip(&[], &mut size), 0);
        assert_eq!(size, 0);
        assert_eq!(intern_brush_tip(b"not a preset", &mut size), 0);
        assert!(interned_tip(0).is_none());
        assert!(interned_tip(0xDEAD_BEEF).is_none());
    }
}
