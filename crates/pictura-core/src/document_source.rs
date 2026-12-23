//! Source representation and profile provenance, changed as checked values.

use std::collections::HashMap;
use std::sync::Arc;

use crate::{BitDepth, ColorMode, Plane, Samples, SourcePlanes};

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

impl SourceState {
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
