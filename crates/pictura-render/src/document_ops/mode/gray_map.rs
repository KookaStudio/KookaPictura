//! The working-Gray route of the Grayscale <-> RGB conversions: an lcms2
//! transform between the document's RGB profile and a Gray profile, used in
//! place of Rec. 601 luma and replication when the application supplies a
//! working Gray.
//!
//! ponytail: approximate. ACE's gray conversion is unpublished; lcms2 with the
//! caller's intent stands in.

use pictura_codec::{convert_space, convert_space_16, ConversionOptions, Profile};
use pictura_core::Document;

pub(super) struct GrayMap {
    rgb: Profile,
    gray: Profile,
    options: ConversionOptions,
}

fn owned(profile: &Profile) -> Option<Profile> {
    Profile::from_icc(&profile.to_icc()).ok()
}

fn document_profile(doc: &Document) -> Option<Profile> {
    Profile::from_icc(doc.source.working_profile().as_deref()?).ok()
}

impl GrayMap {
    /// RGB -> Gray: from the document's RGB profile (sRGB when untagged) to
    /// `working_gray`.
    pub(super) fn to_gray(
        doc: &Document,
        working_gray: &Profile,
        options: ConversionOptions,
    ) -> Option<Self> {
        let rgb = document_profile(doc)
            .filter(Profile::is_rgb_space)
            .unwrap_or_else(Profile::srgb);
        Self::new(rgb, owned(working_gray)?, options)
    }

    /// Gray -> RGB: from the document's Gray profile (`working_gray` when
    /// untagged) to sRGB.
    pub(super) fn to_rgb(
        doc: &Document,
        working_gray: &Profile,
        options: ConversionOptions,
    ) -> Option<Self> {
        let gray = match document_profile(doc).filter(Profile::is_gray_space) {
            Some(profile) => profile,
            None => owned(working_gray)?,
        };
        Self::new(Profile::srgb(), gray, options)
    }

    fn new(rgb: Profile, gray: Profile, options: ConversionOptions) -> Option<Self> {
        (rgb.is_rgb_space() && gray.is_gray_space()).then_some(Self { rgb, gray, options })
    }

    fn convert8(&self, src: &Profile, dst: &Profile, data: &[u8]) -> Option<Vec<u8>> {
        convert_space(
            src,
            dst,
            data,
            self.options.intent,
            self.options.black_point_compensation,
        )
        .ok()
    }

    fn convert16(&self, src: &Profile, dst: &Profile, data: &[u16]) -> Option<Vec<u16>> {
        convert_space_16(
            src,
            dst,
            data,
            self.options.intent,
            self.options.black_point_compensation,
        )
        .ok()
    }

    /// One gray plane from three 8-bit color planes.
    pub(super) fn gray8(&self, r: &[u8], g: &[u8], b: &[u8]) -> Option<Vec<u8>> {
        let packed: Vec<u8> = (0..r.len()).flat_map(|i| [r[i], g[i], b[i]]).collect();
        self.convert8(&self.rgb, &self.gray, &packed)
    }

    /// One gray plane from three 16-bit color planes.
    pub(super) fn gray16(&self, r: &[u16], g: &[u16], b: &[u16]) -> Option<Vec<u16>> {
        let packed: Vec<u16> = (0..r.len()).flat_map(|i| [r[i], g[i], b[i]]).collect();
        self.convert16(&self.rgb, &self.gray, &packed)
    }

    /// Three color planes (plane-major) from one 8-bit gray plane.
    pub(super) fn rgb8(&self, gray: &[u8]) -> Option<Vec<u8>> {
        let packed = self.convert8(&self.gray, &self.rgb, gray)?;
        Some(planar(&packed, gray.len()))
    }

    /// Three color planes (plane-major) from one 16-bit gray plane.
    pub(super) fn rgb16(&self, gray: &[u16]) -> Option<Vec<u16>> {
        let packed = self.convert16(&self.gray, &self.rgb, gray)?;
        Some(planar(&packed, gray.len()))
    }
}

fn planar<T: Copy>(packed: &[T], n: usize) -> Vec<T> {
    (0..3)
        .flat_map(|c| (0..n).map(move |i| packed[i * 3 + c]))
        .collect()
}
