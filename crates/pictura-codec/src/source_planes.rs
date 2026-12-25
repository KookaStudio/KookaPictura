//! Source-plane selection for PSD, PSB and layered TIFF output.
mod bitmap;
mod cmyk;
mod duotone;
mod indexed;

use crate::depth::{depth_bits, depth_of, output_depth};
use crate::error::PsdError;
use pictura_core::{ColorMode, Document, Layer, Samples};
use std::borrow::Cow;

pub(crate) use bitmap::{
    bitmap_planes, fallback_extra_planes, is_bitmap_source, validate_extra_channels, writes_bitmap,
};
pub(crate) use cmyk::cmyk_composite_planes;
#[cfg(test)]
pub(crate) use cmyk::{cmyk_layer_color_planes, forward_conversions, reset_forward_conversions};
pub(crate) use duotone::flat_source_mode;
pub(crate) use indexed::writes_indexed;
pub use indexed::{gif_indexed_source_is_current, indexed_source_is_current};

/// The output depth and the synthesized layer modes `doc` writes.
pub(crate) struct LayerModes {
    pub depth: u16,
    pub lab: bool,
    pub cmyk: bool,
    pub indexed: bool,
}

pub(crate) fn layer_modes(doc: &Document) -> Result<LayerModes, PsdError> {
    let plane = doc.width as usize * doc.height as usize;
    let bitmap_mode = writes_bitmap(doc);
    let depth = if bitmap_mode { 1 } else { output_depth(doc)? };
    Ok(LayerModes {
        depth,
        lab: doc.source.mode() == Some(ColorMode::Lab)
            && doc.composite.channels == 3
            && (depth != 8 || doc.source.depth().is_none()),
        cmyk: doc.source.mode() == Some(ColorMode::Cmyk)
            && doc.composite.channels == 3
            && (depth != 8 || doc.source.depth().is_none()),
        indexed: writes_indexed(doc, depth, plane),
    })
}

#[derive(Default)]
pub(crate) struct LayerColors {
    // Lab preserves channel order. CMYK and Indexed replace the RGB set.
    pub aligned: Vec<Option<Vec<u8>>>,
    pub replacement: Vec<Vec<u8>>,
}

impl LayerModes {
    pub fn layers(&self, doc: &Document) -> impl Fn(&Layer) -> LayerColors + '_ {
        let profile = if self.cmyk {
            crate::icc::cmyk_profile_from_resources(doc)
        } else {
            None
        };
        let options = cmyk::read_options(doc, profile.as_ref());
        let known = if self.cmyk {
            cmyk::exact_encodings(doc, profile.as_ref())
        } else {
            Default::default()
        };
        move |layer| {
            let mut colors = LayerColors::default();
            if self.lab {
                colors.aligned = lab_layer_color_planes(layer, self.depth);
            } else if self.cmyk {
                colors.replacement = cmyk::cmyk_layer_color_planes(
                    layer,
                    self.depth,
                    profile.as_ref(),
                    options,
                    &known,
                );
            } else if self.indexed {
                if let Some(index) = indexed::index_layer_plane(layer, self.depth) {
                    colors.replacement.push(index);
                }
            }
            colors
        }
    }

    pub fn composite(&self, doc: &Document, plane: usize) -> Option<Vec<u8>> {
        if self.lab {
            let current = &doc.composite.data[..3 * plane];
            let retained = color_planes(3, |i| composite_retained_8(doc, self.depth, i));
            Some(lab_bytes(current, retained))
        } else if self.cmyk {
            Some(cmyk_composite_planes(doc, self.depth, plane))
        } else if self.indexed {
            composite_retained(doc, self.depth, 0).map(|samples| samples.to_bytes())
        } else {
            None
        }
    }
}

pub(crate) fn composite_retained(doc: &Document, depth: u16, index: usize) -> Option<Samples> {
    let source = doc.source.planes().as_ref()?;
    if depth_of(Some(source.depth)) != depth {
        return None;
    }
    doc.source
        .retained_plane(doc.width, doc.height, source.depth, index)
}

pub(crate) fn layer_retained(layer: &Layer, depth: u16, id: i16) -> Option<Samples> {
    let source = layer.source_channels.as_ref()?;
    if depth_of(Some(source.depth)) != depth {
        return None;
    }
    source
        .retained_channel(layer.rect, source.depth, id)
        .cloned()
}

fn color_planes(count: usize, get: impl FnMut(usize) -> Option<Vec<u8>>) -> Option<Vec<u8>> {
    (0..count)
        .map(get)
        .collect::<Option<Vec<_>>>()
        .map(|planes| planes.concat())
}

/// A missing or invalid hint falls back to comparing converted bytes.
fn select_color(
    current: &[u8],
    retained: Option<Vec<u8>>,
    evidence: Option<bool>,
    decode: impl FnOnce(&[u8]) -> Vec<u8>,
    encode: impl FnOnce(Option<(&[u8], &[u8])>) -> Vec<u8>,
) -> Vec<u8> {
    let Some(bytes) = retained else {
        return encode(None);
    };
    match evidence {
        Some(true) => bytes,
        Some(false) => encode(None),
        None => {
            let forward = decode(&bytes);
            if forward == current {
                bytes
            } else {
                encode(Some((&bytes, &forward)))
            }
        }
    }
}

fn lab_bytes(current: &[u8], retained: Option<Vec<u8>>) -> Vec<u8> {
    select_color(
        current,
        retained,
        None,
        crate::color_mode::lab_to_rgb,
        |_| crate::color_mode::rgb_to_lab(current),
    )
}

fn rgb_positions(layer: &Layer) -> Option<[usize; 3]> {
    let channels = layer.channels();
    if channels
        .iter()
        .filter(|channel| (0..3).contains(&channel.id))
        .count()
        != 3
    {
        return None;
    }
    let position = |id| channels.iter().position(|c| c.id == id);
    let positions = [position(0)?, position(1)?, position(2)?];
    let len = channels[positions[0]].data.len();
    if positions.iter().any(|&i| channels[i].data.len() != len) {
        return None;
    }
    Some(positions)
}

fn layer_rgb(layer: &Layer) -> Option<([usize; 3], Vec<u8>)> {
    let positions = rgb_positions(layer)?;
    let channels = layer.channels();
    Some((
        positions,
        positions.map(|i| channels[i].data.as_slice()).concat(),
    ))
}

pub(crate) fn lab_layer_color_planes(layer: &Layer, depth: u16) -> Vec<Option<Vec<u8>>> {
    let Some((positions, current)) = layer_rgb(layer) else {
        return Vec::new();
    };
    let plane = current.len() / 3;
    let retained = color_planes(3, |id| layer_retained_8(layer, depth, id as i16));
    let lab = lab_bytes(&current, retained);
    let mut out = vec![None; layer.channels().len()];
    for (c, i) in positions.into_iter().enumerate() {
        out[i] = Some(lab[c * plane..(c + 1) * plane].to_vec());
    }
    out
}

/// The retained native composite plane at `index`, narrowed to 8-bit.
///
/// `native_plane` borrows a retained native plane only when
/// narrowing it reproduces the plane the builder passes as `current`. For
/// Lab/CMYK the planes are color-encoded and the 8-bit store is the *narrowed*
/// encoding, so `current` must be this narrowed-retained plane, not
/// `rgb_to_lab`/`rgb_to_cmyk` of the working RGB. At depth 8 the store is
/// already 8-bit, so this is the identity.
pub(crate) fn composite_retained_8(doc: &Document, depth: u16, index: usize) -> Option<Vec<u8>> {
    let retained = composite_retained(doc, depth, index)?;
    if retained.len() != doc.width as usize * doc.height as usize {
        return None;
    }
    Some(retained.narrow_to_u8())
}

/// The retained native layer channel `id`, narrowed to 8-bit (identity at
/// depth 8). See [`composite_retained_8`].
///
/// A hand-built or corrupt store can carry a plane shorter than the layer rect
/// demands; rejecting it here keeps `narrow_channel` in bounds and lets the
/// caller fall back to re-encoding, matching the old typed-error behavior.
pub(crate) fn layer_retained_8(layer: &Layer, depth: u16, id: i16) -> Option<Vec<u8>> {
    let retained = layer_retained(layer, depth, id)?;
    let width = layer.rect.width().max(0) as usize;
    let height = layer.rect.height().max(0) as usize;
    if retained.len() != width * height {
        return None;
    }
    Some(retained.narrow_to_u8())
}

/// The native-depth plane to emit for one channel. When `depth` is 8 the
/// current plane is borrowed unchanged. At 16/32, `retained` (the decoded source
/// samples, when its length matches the plane) is used if narrowing it yields
/// `current`; otherwise `current` is widened. A length other than exactly
/// `width * height` is rejected, so widening cannot index out of bounds.
pub(crate) fn native_plane<'a>(
    retained: Option<&Samples>,
    current: &'a [u8],
    width: usize,
    height: usize,
    depth: u16,
) -> Result<Cow<'a, [u8]>, PsdError> {
    let pixels = width
        .checked_mul(height)
        .ok_or_else(|| PsdError::Invalid("channel plane size overflow".into()))?;
    if current.len() != pixels {
        return Err(PsdError::Invalid("channel plane length mismatch".into()));
    }
    if depth == 8 {
        return Ok(Cow::Borrowed(current));
    }
    let native = depth_bits(depth).ok_or_else(|| PsdError::Invalid("sample depth".into()))?;
    if let Some(ret) = retained {
        if ret.depth() == native && ret.len() == pixels && ret.narrow_to_u8() == current {
            return Ok(Cow::Owned(ret.to_bytes()));
        }
    }
    Ok(Cow::Owned(
        Samples::widen_from_u8(current, native).to_bytes(),
    ))
}
