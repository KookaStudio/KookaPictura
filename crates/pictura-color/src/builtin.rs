//! Built-in working-space profiles beyond the RGB/CMYK set and profile tag
//! capability queries.

use lcms2::{
    CIExyY, ColorSpaceSignature, Locale, Profile as LcmsProfile, Tag, TagSignature, ToneCurve, MLU,
};

use super::Profile;

const D50: CIExyY = CIExyY {
    x: 0.34567,
    y: 0.35850,
    Y: 1.0,
};

pub(super) fn described(mut profile: LcmsProfile, name: &str) -> LcmsProfile {
    let mut mlu = MLU::new(1);
    if mlu.set_text(name, Locale::none()) {
        profile.write_tag(TagSignature::ProfileDescriptionTag, Tag::MLU(&mlu));
    }
    profile
}

pub(super) fn gray_profile(curve: ToneCurve, name: &str) -> Profile {
    let profile = LcmsProfile::new_gray(&D50, &curve).expect("built-in gray profile is valid");
    Profile(described(profile, name), None)
}

impl Profile {
    /// Gray with a 1.8 gamma tone curve and a D50 white.
    pub fn gray_gamma18() -> Profile {
        gray_profile(ToneCurve::new(1.8), "Gray Gamma 1.8")
    }

    /// Gray with a 2.2 gamma tone curve and a D50 white.
    pub fn gray_gamma22() -> Profile {
        gray_profile(ToneCurve::new(2.2), "Gray Gamma 2.2")
    }

    /// sGray: a gray profile with the sRGB transfer curve.
    pub fn s_gray() -> Profile {
        const N: usize = 4096;
        let mut table = [0u16; N];
        for (i, slot) in table.iter_mut().enumerate() {
            let encoded = i as f64 / (N - 1) as f64;
            let linear = if encoded <= 0.04045 {
                encoded / 12.92
            } else {
                ((encoded + 0.055) / 1.055).powf(2.4)
            };
            *slot = (linear * 65535.0).round() as u16;
        }
        gray_profile(ToneCurve::new_tabulated(&table), "sGray")
    }

    /// A dot-gain gray working profile for spot channels.
    ///
    /// ponytail: an effective-gamma approximation (20% maps to gamma 2.2),
    /// not a measured press dot-gain curve; no conversion path uses it yet.
    pub fn dot_gain(percent: f64) -> Profile {
        let percent = percent.clamp(10.0, 40.0);
        let gamma = 1.8 + percent / 50.0;
        let name = format!("Dot Gain {percent:.0}%");
        gray_profile(ToneCurve::new(gamma), &name)
    }

    pub fn is_rgb_space(&self) -> bool {
        matches!(self.0.color_space(), ColorSpaceSignature::RgbData)
    }

    pub fn is_cmyk_space(&self) -> bool {
        matches!(self.0.color_space(), ColorSpaceSignature::CmykData)
    }

    pub fn is_gray_space(&self) -> bool {
        matches!(self.0.color_space(), ColorSpaceSignature::GrayData)
    }

    /// Whether the profile carries a transform in both directions: matrix/TRC
    /// or A2B0+B2A0 for RGB, A2B0+B2A0 for CMYK, and Gray TRC or A2B0+B2A0
    /// for Gray.
    pub fn is_bidirectional(&self) -> bool {
        let tags = self.0.tag_signatures();
        let has = |tag| tags.contains(&tag);
        match self.0.color_space() {
            ColorSpaceSignature::RgbData => {
                (has(TagSignature::RedTRCTag)
                    && has(TagSignature::GreenTRCTag)
                    && has(TagSignature::BlueTRCTag))
                    || (has(TagSignature::AToB0Tag) && has(TagSignature::BToA0Tag))
            }
            ColorSpaceSignature::CmykData => {
                has(TagSignature::AToB0Tag) && has(TagSignature::BToA0Tag)
            }
            ColorSpaceSignature::GrayData => {
                has(TagSignature::GrayTRCTag)
                    || (has(TagSignature::AToB0Tag) && has(TagSignature::BToA0Tag))
            }
            _ => false,
        }
    }
}

/// The 8-bit lookup a relative-colorimetric conversion between two Gray
/// profiles makes: entry `g` is `src` gray `g` in `dst`. `None` when either
/// profile is not Gray or the transform cannot be built.
pub fn gray_lookup(src: &Profile, dst: &Profile) -> Option<[u8; 256]> {
    if !src.is_gray_space() || !dst.is_gray_space() {
        return None;
    }
    let ramp: Vec<u8> = (0..=255).collect();
    let out =
        crate::convert_space(src, dst, &ramp, crate::Intent::RelativeColorimetric, false).ok()?;
    out.try_into().ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn gray_builtin_profiles_parse() {
        for (profile, name) in [
            (Profile::gray_gamma18(), "Gray Gamma 1.8"),
            (Profile::gray_gamma22(), "Gray Gamma 2.2"),
            (Profile::s_gray(), "sGray"),
            (Profile::dot_gain(20.0), "Dot Gain 20%"),
            (Profile::dot_gain(30.0), "Dot Gain 30%"),
        ] {
            assert_eq!(profile.channels(), Some(1));
            assert!(profile.is_bidirectional(), "{name}");
            let bytes = profile.to_icc();
            let reparsed = Profile::from_icc(&bytes).expect("serialized profile parses");
            assert_eq!(reparsed.description().as_deref(), Some(name));
        }
        assert_ne!(
            Profile::dot_gain(10.0).to_icc(),
            Profile::dot_gain(40.0).to_icc()
        );
        assert!(Profile::srgb().is_bidirectional());
        assert!(Profile::coated_cmyk().is_bidirectional());
    }

    #[test]
    fn gray_lookup_follows_the_tone_curves() {
        let same = gray_lookup(&Profile::gray_gamma22(), &Profile::gray_gamma22()).unwrap();
        assert!(same
            .iter()
            .enumerate()
            .all(|(i, &v)| (i32::from(v) - i as i32).abs() <= 1));
        let lighter = gray_lookup(&Profile::gray_gamma18(), &Profile::gray_gamma22()).unwrap();
        assert_eq!((lighter[0], lighter[255]), (0, 255));
        let expected = ((128.0f64 / 255.0).powf(1.8 / 2.2) * 255.0).round() as i32;
        assert!(
            (i32::from(lighter[128]) - expected).abs() <= 1,
            "{}",
            lighter[128]
        );
        assert!(gray_lookup(&Profile::srgb(), &Profile::s_gray()).is_none());
    }
}
