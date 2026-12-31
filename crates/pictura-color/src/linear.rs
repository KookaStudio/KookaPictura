//! Scene-linear colour (#1507): linear profiles from chromaticities, the way
//! back from any RGB or Gray profile to linear light, and a floating-point
//! transform to sRGB. OpenEXR and the 32-bit canvas use them.

use lcms2::{
    CIExyY, CIExyYTRIPLE, DisallowCache, Flags, GlobalContext, Intent as LcmsIntent, PixelFormat,
    Profile as LcmsProfile, Tag, TagSignature, ToneCurve, Transform,
};

use super::builtin::{described, gray_profile};
use super::chroma::{bradford, invert, mul, mul_vec, xyz_to_xy, Mat3, D50_XY, IDENTITY};
use super::{ColorError, Profile};

/// The CIE xy of an RGB space's primaries and white.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Chromaticities {
    pub red: [f64; 2],
    pub green: [f64; 2],
    pub blue: [f64; 2],
    pub white: [f64; 2],
}

impl Chromaticities {
    pub const REC709: Self = Self {
        red: [0.64, 0.33],
        green: [0.30, 0.60],
        blue: [0.15, 0.06],
        white: [0.3127, 0.3290],
    };

    /// Whether the primaries span a triangle and the white is a real colour.
    fn usable(&self) -> bool {
        let points = [self.red, self.green, self.blue, self.white];
        let [r, g, b] = [self.red, self.green, self.blue];
        let area = (g[0] - r[0]) * (b[1] - r[1]) - (b[0] - r[0]) * (g[1] - r[1]);
        points
            .iter()
            .flatten()
            .all(|v| v.is_finite() && v.abs() <= 2.0)
            && points.iter().all(|p| p[1].abs() > 1e-6)
            && self.white[0] > 0.0
            && self.white[1] > 0.0
            && self.white[0] + self.white[1] < 1.0
            && area.abs() > 1e-4
    }

    /// The share of red, green and blue in the luminance of a linear pixel, or
    /// `None` when the chromaticities describe no RGB space. They sum to 1.
    pub fn luminance_weights(&self) -> Option<[f64; 3]> {
        if !self.usable() {
            return None;
        }
        let points = [self.red, self.green, self.blue];
        let column = |[x, y]: [f64; 2]| [x, y, 1.0 - x - y];
        let primaries: Mat3 =
            std::array::from_fn(|r| std::array::from_fn(|c| column(points[c])[r]));
        let scale = mul_vec(&invert(&primaries)?, column(self.white));
        Some(std::array::from_fn(|c| {
            scale[c] * points[c][1] / self.white[1]
        }))
    }

    fn rounded(self) -> Self {
        let round = |p: [f64; 2]| p.map(|v| (v * 1e4).round() / 1e4);
        Self {
            red: round(self.red),
            green: round(self.green),
            blue: round(self.blue),
            white: round(self.white),
        }
    }
}

fn xyy([x, y]: [f64; 2]) -> CIExyY {
    CIExyY { x, y, Y: 1.0 }
}

impl Profile {
    /// A linear RGB profile, or `None` when the chromaticities describe no
    /// RGB space.
    pub fn linear_rgb(chromaticities: &Chromaticities) -> Option<Profile> {
        if !chromaticities.usable() {
            return None;
        }
        let curve = ToneCurve::new(1.0);
        let profile = LcmsProfile::new_rgb(
            &xyy(chromaticities.white),
            &CIExyYTRIPLE {
                Red: xyy(chromaticities.red),
                Green: xyy(chromaticities.green),
                Blue: xyy(chromaticities.blue),
            },
            &[&curve, &curve, &curve],
        )
        .ok()?;
        Some(Profile(described(profile, "Linear RGB"), None))
    }

    /// A linear Gray profile.
    pub fn linear_gray() -> Profile {
        gray_profile(ToneCurve::new(1.0), "Linear Gray")
    }

    fn xyz_tag(&self, tag: TagSignature) -> Option<[f64; 3]> {
        match self.0.read_tag(tag) {
            Tag::CIEXYZ(v) => Some([v.X, v.Y, v.Z]),
            _ => None,
        }
    }

    /// The matrix profile's own chromaticities, its adaptation to D50 undone
    /// and rounded to four decimals, or `None` for a profile without a matrix.
    pub fn chromaticities(&self) -> Option<Chromaticities> {
        let r = self.xyz_tag(TagSignature::RedColorantTag)?;
        let g = self.xyz_tag(TagSignature::GreenColorantTag)?;
        let b = self.xyz_tag(TagSignature::BlueColorantTag)?;
        let adapted: Mat3 = std::array::from_fn(|i| [r[i], g[i], b[i]]);
        // An ICC v2 profile has no `chad`; its media white is the source white.
        let undo = match self.0.read_tag(TagSignature::ChromaticAdaptationTag) {
            // The tag is a row-major 3×3 matrix; lcms2 types its nine doubles
            // as an xyY triple.
            Tag::CIExyYTRIPLE(m) => invert(&[
                [m.Red.x, m.Red.y, m.Red.Y],
                [m.Green.x, m.Green.y, m.Green.Y],
                [m.Blue.x, m.Blue.y, m.Blue.Y],
            ])?,
            _ => self
                .xyz_tag(TagSignature::MediaWhitePointTag)
                .filter(|w| w.iter().all(|v| *v > 0.0))
                .map_or(IDENTITY, |w| bradford(D50_XY, xyz_to_xy(w))),
        };
        let native = mul(&undo, &adapted);
        let column = |c: usize| xyz_to_xy(std::array::from_fn(|i| native[i][c]));
        let found = Chromaticities {
            red: column(0),
            green: column(1),
            blue: column(2),
            white: xyz_to_xy(native.map(|row| row.iter().sum())),
        };
        found.usable().then(|| found.rounded())
    }
}

/// One channel's encoded-to-linear curve, defined over every finite value.
enum Curve {
    Linear,
    Curve {
        curve: ToneCurve,
        /// The curve's value at 1 and the gamma that continues it. Set for a
        /// table, which stops at 1; a parametric curve continues itself.
        beyond: Option<(f32, f32)>,
    },
}

impl Curve {
    fn read(profile: &Profile, tag: TagSignature) -> Option<Self> {
        let Tag::ToneCurve(curve) = profile.0.read_tag(tag) else {
            return None;
        };
        if curve.is_linear() {
            return Some(Self::Linear);
        }
        let beyond = (curve.parametric_type() == 0).then(|| {
            let gamma = curve.estimated_gamma(f64::MAX).unwrap_or(2.2);
            (curve.eval(1.0f32), gamma.clamp(0.1, 10.0) as f32)
        });
        Some(Self::Curve {
            curve: curve.to_owned(),
            beyond,
        })
    }

    fn eval(&self, value: f32) -> f32 {
        let Self::Curve { curve, beyond } = self else {
            return value;
        };
        let magnitude = value.abs();
        let linear = match beyond {
            Some((white, gamma)) if magnitude > 1.0 => white * magnitude.powf(*gamma),
            _ => curve.eval(magnitude),
        };
        linear.copysign(value)
    }
}

enum Plan {
    Curves(Box<[Curve; 3]>, Chromaticities),
    Gray(Curve),
    /// A profile without a matrix, through lcms2 to linear Rec. 709.
    Convert(FloatTransform),
}

/// Converts a profile's encoded RGB samples to linear light with the same
/// primaries. A Gray profile's samples are carried in all three channels.
pub struct Linearizer(Plan);

impl Linearizer {
    pub fn new(profile: &Profile) -> Result<Self, ColorError> {
        if profile.is_gray_space() {
            return Curve::read(profile, TagSignature::GrayTRCTag)
                .map(|curve| Self(Plan::Gray(curve)))
                .ok_or_else(|| ColorError::Unsupported("gray profile without a curve".into()));
        }
        let curves = [
            TagSignature::RedTRCTag,
            TagSignature::GreenTRCTag,
            TagSignature::BlueTRCTag,
        ]
        .map(|tag| Curve::read(profile, tag));
        if let ([Some(r), Some(g), Some(b)], Some(chromaticities)) =
            (curves, profile.chromaticities())
        {
            return Ok(Self(Plan::Curves(Box::new([r, g, b]), chromaticities)));
        }
        let rec709 =
            Profile::linear_rgb(&Chromaticities::REC709).expect("Rec. 709 is an RGB space");
        FloatTransform::new(profile, &rec709).map(|t| Self(Plan::Convert(t)))
    }

    /// The primaries of the output; Rec. 709 for a Gray profile.
    pub fn chromaticities(&self) -> Chromaticities {
        match &self.0 {
            Plan::Curves(_, chromaticities) => *chromaticities,
            Plan::Gray(_) | Plan::Convert(_) => Chromaticities::REC709,
        }
    }

    pub fn apply(&self, pixels: &mut [[f32; 3]]) {
        match &self.0 {
            Plan::Curves(curves, _) => {
                if curves.iter().all(|c| matches!(c, Curve::Linear)) {
                    return;
                }
                for pixel in pixels {
                    for (value, curve) in pixel.iter_mut().zip(curves.iter()) {
                        *value = curve.eval(*value);
                    }
                }
            }
            Plan::Gray(curve) => {
                for pixel in pixels {
                    *pixel = [curve.eval(pixel[0]); 3];
                }
            }
            Plan::Convert(transform) => transform.apply(pixels),
        }
    }
}

/// A reusable floating-point transform to an RGB profile. A Gray source is
/// read from the first channel.
pub struct FloatTransform {
    transform: FloatPixels,
}

enum FloatPixels {
    Rgb(Transform<[f32; 3], [f32; 3], GlobalContext, DisallowCache>),
    Gray(Transform<f32, [f32; 3], GlobalContext, DisallowCache>),
}

impl FloatTransform {
    pub fn new(src: &Profile, dst: &Profile) -> Result<Self, ColorError> {
        let error = |e: lcms2::Error| ColorError::Unsupported(e.to_string());
        let intent = LcmsIntent::RelativeColorimetric;
        let transform = if src.is_gray_space() {
            FloatPixels::Gray(
                Transform::new_flags_context(
                    GlobalContext::new(),
                    &src.0,
                    PixelFormat::GRAY_FLT,
                    &dst.0,
                    PixelFormat::RGB_FLT,
                    intent,
                    Flags::NO_CACHE,
                )
                .map_err(error)?,
            )
        } else {
            FloatPixels::Rgb(
                Transform::new_flags_context(
                    GlobalContext::new(),
                    &src.0,
                    PixelFormat::RGB_FLT,
                    &dst.0,
                    PixelFormat::RGB_FLT,
                    intent,
                    Flags::NO_CACHE,
                )
                .map_err(error)?,
            )
        };
        Ok(Self { transform })
    }

    pub fn apply(&self, pixels: &mut [[f32; 3]]) {
        match &self.transform {
            FloatPixels::Rgb(t) => t.transform_in_place(pixels),
            FloatPixels::Gray(t) => {
                let gray: Vec<f32> = pixels.iter().map(|p| p[0]).collect();
                t.transform_pixels(&gray, pixels);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const REC2020: Chromaticities = Chromaticities {
        red: [0.708, 0.292],
        green: [0.170, 0.797],
        blue: [0.131, 0.046],
        white: [0.3127, 0.3290],
    };

    #[test]
    fn linear_profiles_round_trip_chromaticities() {
        let aces = Chromaticities {
            red: [0.7347, 0.2653],
            green: [0.0, 1.0],
            blue: [0.0001, -0.077],
            white: [0.32168, 0.33767],
        };
        for wanted in [Chromaticities::REC709, REC2020, aces] {
            let profile = Profile::linear_rgb(&wanted).expect("an RGB space");
            assert!(!profile.is_srgb());
            // Through the ICC bytes a document stores.
            let stored = Profile::from_icc(&profile.to_icc()).expect("parses");
            let found = stored.chromaticities().expect("a matrix profile");
            let points = |c: Chromaticities| [c.red, c.green, c.blue, c.white];
            for (a, b) in points(found)
                .iter()
                .flatten()
                .zip(points(wanted).iter().flatten())
            {
                assert!((a - b).abs() <= 6e-4, "{found:?} for {wanted:?}");
            }
            let mut pixels = [[-0.5, 0.25, 12.0]];
            Linearizer::new(&stored).unwrap().apply(&mut pixels);
            assert_eq!(pixels, [[-0.5, 0.25, 12.0]], "linear samples are untouched");
        }
        let flat = Chromaticities {
            green: [0.64, 0.33],
            ..Chromaticities::REC709
        };
        assert!(Profile::linear_rgb(&flat).is_none());
        let nan = Chromaticities {
            white: [f64::NAN, 0.3],
            ..Chromaticities::REC709
        };
        assert!(Profile::linear_rgb(&nan).is_none());
    }

    #[test]
    fn luminance_weights_follow_the_primaries() {
        for (space, wanted) in [
            (Chromaticities::REC709, [0.2126, 0.7152, 0.0722]),
            (REC2020, [0.2627, 0.6780, 0.0593]),
        ] {
            let found = space.luminance_weights().expect("an RGB space");
            for (a, b) in found.iter().zip(wanted) {
                assert!((a - b).abs() < 1e-4, "{found:?}");
            }
            assert!((found.iter().sum::<f64>() - 1.0).abs() < 1e-12);
        }
        let flat = Chromaticities {
            green: [0.64, 0.33],
            ..Chromaticities::REC709
        };
        assert!(flat.luminance_weights().is_none());
    }

    #[test]
    fn linearizer_extends_past_white() {
        let decode = |v: f64| ((v + 0.055) / 1.055).powf(2.4);
        let srgb = Linearizer::new(&Profile::srgb()).unwrap();
        assert_eq!(srgb.chromaticities(), Chromaticities::REC709);
        let mut pixels = [[0.5, 2.0, -0.5]];
        srgb.apply(&mut pixels);
        let near = |a: f32, b: f64| (f64::from(a) - b).abs() <= 1e-4 * b.abs().max(1.0);
        assert!(near(pixels[0][0], decode(0.5)), "{pixels:?}");
        assert!(near(pixels[0][1], decode(2.0)), "{pixels:?}");
        assert!(near(pixels[0][2], -decode(0.5)), "{pixels:?}");

        // A table curve stops at 1 and is continued with its gamma.
        let table = Linearizer::new(&Profile::pro_photo()).unwrap();
        let mut pixels = [[1.0, 2.0, 0.5]];
        table.apply(&mut pixels);
        assert!(near(pixels[0][0], 1.0));
        assert!((pixels[0][1] - 2f32.powf(1.8)).abs() < 0.1, "{pixels:?}");
        assert!((pixels[0][2] - 0.5f32.powf(1.8)).abs() < 1e-3, "{pixels:?}");

        let gray = Linearizer::new(&Profile::gray_gamma22()).unwrap();
        let mut pixels = [[2.0, 0.0, 0.0]];
        gray.apply(&mut pixels);
        assert!(near(pixels[0][0], 2f64.powf(2.2)) && pixels[0][2] == pixels[0][0]);
    }

    #[test]
    fn float_transform_encodes_linear_light() {
        let encode = |v: f64| 1.055 * v.powf(1.0 / 2.4) - 0.055;
        for src in [
            Profile::linear_rgb(&Chromaticities::REC709).unwrap(),
            Profile::linear_gray(),
        ] {
            let mut pixels = [[0.18f32; 3], [0.01; 3], [1.0; 3]];
            FloatTransform::new(&src, &Profile::srgb())
                .unwrap()
                .apply(&mut pixels);
            for (pixel, linear) in pixels.iter().zip([0.18, 0.01, 1.0]) {
                for value in pixel {
                    assert!(
                        (f64::from(*value) - encode(linear)).abs() < 2e-3,
                        "{pixels:?}"
                    );
                }
            }
        }
    }
}
