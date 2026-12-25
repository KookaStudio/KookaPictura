//! Source representation and profile provenance, changed as checked values.

use std::collections::HashMap;
use std::sync::Arc;

use crate::{BitDepth, ColorMode, Plane, PsdRect, Samples, SourceChannels, SourcePlanes};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct DocumentStateError(pub(crate) &'static str);

impl std::fmt::Display for DocumentStateError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(self.0)
    }
}

impl std::error::Error for DocumentStateError {}

/// Recorded provenance is independent of the current working pixels. Native
/// stores can be absent while layers still retain samples at the recorded depth.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct SourceState {
    mode: Option<ColorMode>,
    depth: Option<BitDepth>,
    planes: Option<SourcePlanes>,
    palette: Option<[u8; 768]>,
    multichannel_plates: bool,
    original_profile: Option<Plane<u8>>,
    working_profile: Option<Plane<u8>>,
    jpeg2000_indexed: Option<Plane<u8>>,
    cmyk_encodings: CmykEncodings,
    cmyk_read: Option<CmykReadSettings>,
}

/// The CMYK numbers a CMYK document's colours were mapped from, keyed by the
/// RGB they decode to, so a save can emit them instead of re-encoding the
/// mapped colour (an ICC round trip drifts near the gamut edge). Entries are
/// hints: the writer emits only those that still decode to their key.
///
/// ponytail: one entry per distinct recorded colour, never pruned; a large
/// photo adds a few MB. Shared across snapshots by the `Arc`.
#[derive(Clone, Default, PartialEq)]
pub struct CmykEncodings(Arc<HashMap<[u8; 3], [u8; 4]>>);

impl CmykEncodings {
    pub fn get(&self, rgb: [u8; 3]) -> Option<[u8; 4]> {
        self.0.get(&rgb).copied()
    }
    pub fn iter(&self) -> impl Iterator<Item = ([u8; 3], [u8; 4])> + '_ {
        self.0.iter().map(|(rgb, cmyk)| (*rgb, *cmyk))
    }
    pub fn len(&self) -> usize {
        self.0.len()
    }
    pub fn is_empty(&self) -> bool {
        self.0.is_empty()
    }
}

impl std::fmt::Debug for CmykEncodings {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "CmykEncodings({} colours)", self.0.len())
    }
}

/// The ICC conversion that produced the working RGB from retained CMYK.
#[derive(Debug, Clone, PartialEq)]
pub struct CmykReadSettings {
    pub profile: Plane<u8>,
    /// ICC rendering intent code (0 through 3).
    pub intent: u8,
    pub black_point_compensation: bool,
    pub dither: bool,
}

/// Plane identities never keep old pixel allocations alive. Digests only rule
/// out a match, so collisions cannot authorize reuse.
#[derive(Debug, Clone)]
pub struct CmykMatch {
    plates: [u64; 4],
    rgb: [u64; 3],
    digests: [u64; 3],
}

impl CmykMatch {
    /// A profile-free PSD component uses inverted ink values for both plates.
    pub fn component(color: u8, black: u8) -> u8 {
        (u16::from(color) * u16::from(black) / 255) as u8
    }
}

impl SourceChannels {
    pub fn retained_channel(&self, rect: PsdRect, depth: BitDepth, id: i16) -> Option<&Samples> {
        if self.rect != rect || self.depth != depth {
            return None;
        }
        let (_, samples) = self.planes.iter().find(|(channel, _)| *channel == id)?;
        (samples.depth() == depth).then_some(samples)
    }

    fn cmyk_plates(&self) -> Option<[&Plane<u8>; 4]> {
        let plate = |id| match self.retained_channel(self.rect, self.depth, id)? {
            Samples::U8(data) => Some(data),
            _ => None,
        };
        Some([plate(0)?, plate(1)?, plate(2)?, plate(3)?])
    }

    /// Only certify a relationship checked against the actual 8-bit plates.
    pub fn remember_cmyk(&mut self, rgb: [&Plane<u8>; 3]) {
        self.cmyk_match = self.cmyk_plates().and_then(|plates| {
            let black = plates[3].as_slice();
            for (color, working) in plates.iter().zip(rgb) {
                if color.len() != black.len()
                    || working.len() != black.len()
                    || color
                        .iter()
                        .zip(black)
                        .zip(working.as_slice())
                        .any(|((&ink, &k), &value)| CmykMatch::component(ink, k) != value)
                {
                    return None;
                }
            }
            Some(Arc::new(CmykMatch {
                plates: plates.map(Plane::ident),
                rgb: rgb.map(Plane::ident),
                digests: rgb.map(|p| crate::content_digest(p.as_slice())),
            }))
        });
    }

    /// Unknown evidence requires forward conversion. New storage alone is not an edit.
    pub fn profile_free_cmyk_matches(&self, rgb: [&Plane<u8>; 3]) -> Option<bool> {
        let cached = self.cmyk_match.as_ref()?;
        if cached.plates != self.cmyk_plates()?.map(Plane::ident) {
            return None;
        }
        let ids = rgb.map(Plane::ident);
        if ids == cached.rgb {
            return Some(true);
        }
        (0..3)
            .any(|i| {
                ids[i] != cached.rgb[i]
                    && crate::content_digest(rgb[i].as_slice()) != cached.digests[i]
            })
            .then_some(false)
    }
}

impl SourceState {
    pub fn cmyk_read(&self) -> Option<&CmykReadSettings> {
        self.cmyk_read.as_ref()
    }

    pub fn set_cmyk_read(&mut self, settings: CmykReadSettings) {
        self.cmyk_read = Some(settings);
    }

    pub fn new(
        mode: Option<ColorMode>,
        depth: Option<BitDepth>,
        planes: Option<SourcePlanes>,
        palette: Option<[u8; 768]>,
    ) -> Result<Self, DocumentStateError> {
        let state = Self {
            mode,
            depth,
            planes,
            palette,
            ..Self::default()
        };
        state.validate()?;
        Ok(state)
    }

    fn validate(&self) -> Result<(), DocumentStateError> {
        if (self.mode == Some(ColorMode::Indexed)) != self.palette.is_some() {
            return Err(DocumentStateError(
                "Indexed source mode requires its palette",
            ));
        }
        if let Some(store) = &self.planes {
            let matches = matches!(
                (&store.samples, store.depth),
                (Samples::U8(_), BitDepth::One | BitDepth::Eight)
                    | (Samples::U16(_), BitDepth::Sixteen)
                    | (Samples::F32(_), BitDepth::ThirtyTwo)
            );
            if !matches {
                return Err(DocumentStateError(
                    "source sample representation does not match depth",
                ));
            }
            if self.depth.is_some_and(|depth| depth != store.depth) {
                return Err(DocumentStateError(
                    "retained source depth does not match recorded depth",
                ));
            }
        }
        Ok(())
    }

    pub fn mode(&self) -> Option<ColorMode> {
        self.mode
    }
    /// Whether mode 7 stores every file plane in the document channel list.
    pub fn multichannel_plates(&self) -> bool {
        self.multichannel_plates
    }

    pub fn set_multichannel_plates(&mut self) {
        self.mode = Some(ColorMode::Multichannel);
        self.palette = None;
        self.multichannel_plates = true;
    }

    pub fn depth(&self) -> Option<BitDepth> {
        self.depth
    }
    pub fn planes(&self) -> &Option<SourcePlanes> {
        &self.planes
    }
    /// Source channel at the requested canvas and native sample depth.
    pub fn retained_plane(
        &self,
        width: u32,
        height: u32,
        depth: BitDepth,
        index: usize,
    ) -> Option<Samples> {
        let store = self.planes.as_ref()?;
        if (store.width, store.height, store.depth) != (width, height, depth) {
            return None;
        }
        let stride = if depth == BitDepth::One {
            (width as usize).div_ceil(8)
        } else {
            width as usize
        };
        let len = stride.checked_mul(height as usize)?;
        let start = index.checked_mul(len)?;
        store.samples.slice(start..start.checked_add(len)?)
    }

    pub fn palette(&self) -> Option<[u8; 768]> {
        self.palette
    }
    pub fn palette_ref(&self) -> Option<&[u8; 768]> {
        self.palette.as_ref()
    }
    pub fn original_profile(&self) -> &Option<Plane<u8>> {
        &self.original_profile
    }
    pub fn working_profile(&self) -> &Option<Plane<u8>> {
        &self.working_profile
    }
    /// Original validated indexed JPEG 2000 bytes, shared across snapshots.
    pub fn jpeg2000_indexed(&self) -> &Option<Plane<u8>> {
        &self.jpeg2000_indexed
    }

    pub fn set_jpeg2000_indexed(&mut self, data: Option<Plane<u8>>) {
        self.jpeg2000_indexed = data;
    }

    /// Mode and palette form one representation; neither is published alone.
    pub fn set_encoding(
        &mut self,
        mode: Option<ColorMode>,
        palette: Option<[u8; 768]>,
    ) -> Result<(), DocumentStateError> {
        if (mode == Some(ColorMode::Indexed)) != palette.is_some() {
            return Err(DocumentStateError(
                "Indexed source mode requires its palette",
            ));
        }
        if mode != Some(ColorMode::Cmyk) {
            self.cmyk_read = None;
        }
        self.mode = mode;
        self.palette = palette;
        self.multichannel_plates = false;
        Ok(())
    }

    /// Change the recorded depth and retained planes together. Layer stores
    /// are checked against this provenance when they are consumed.
    pub fn set_native(
        &mut self,
        depth: Option<BitDepth>,
        planes: Option<SourcePlanes>,
    ) -> Result<(), DocumentStateError> {
        let candidate = Self {
            depth,
            planes,
            ..self.clone()
        };
        candidate.validate()?;
        *self = candidate;
        Ok(())
    }

    pub fn replace_planes(
        &mut self,
        planes: Option<SourcePlanes>,
    ) -> Result<(), DocumentStateError> {
        self.set_native(self.depth, planes)
    }

    /// Replace samples without changing the store's geometry or representation.
    pub fn replace_samples(&mut self, samples: Samples) -> Result<(), DocumentStateError> {
        let Some(store) = self.planes.as_mut() else {
            return Err(DocumentStateError("no source planes"));
        };
        let same_variant = matches!(
            (&store.samples, &samples),
            (Samples::U8(_), Samples::U8(_))
                | (Samples::U16(_), Samples::U16(_))
                | (Samples::F32(_), Samples::F32(_))
        );
        if !same_variant || store.samples.len() != samples.len() {
            return Err(DocumentStateError(
                "source sample shape or representation changed",
            ));
        }
        store.samples = samples;
        Ok(())
    }

    pub fn cmyk_encodings(&self) -> &CmykEncodings {
        &self.cmyk_encodings
    }
    /// Record `(rgb, cmyk)` pairs; a later pair for the same RGB wins.
    pub fn record_cmyk_encodings(&mut self, pairs: impl IntoIterator<Item = ([u8; 3], [u8; 4])>) {
        let mut pairs = pairs.into_iter().peekable();
        if pairs.peek().is_some() {
            Arc::make_mut(&mut self.cmyk_encodings.0).extend(pairs);
        }
    }

    pub fn set_original_profile(&mut self, profile: Option<Plane<u8>>) {
        self.original_profile = profile;
    }
    pub fn set_working_profile(&mut self, profile: Option<Plane<u8>>) {
        if self.working_profile != profile {
            self.jpeg2000_indexed = None;
        }
        self.working_profile = profile;
    }
}

#[cfg(test)]
mod tests;
