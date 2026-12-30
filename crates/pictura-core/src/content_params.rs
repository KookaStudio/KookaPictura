//! Shared adjustment and generated-fill parameters.

#[derive(Debug, Clone, PartialEq)]
pub struct LevelsParams {
    pub input_black: u8,
    pub input_white: u8,
    pub gamma: f64,
    pub output_black: u8,
    pub output_white: u8,
    /// Optional per-channel records (`levl` records 1–3). Applied to their own
    /// plane before the composite record, as Curves' channel curves are.
    pub red: Option<LevelsChannel>,
    pub green: Option<LevelsChannel>,
    pub blue: Option<LevelsChannel>,
}

/// One channel's Levels record.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct LevelsChannel {
    pub input_black: u8,
    pub input_white: u8,
    pub gamma: f64,
    pub output_black: u8,
    pub output_white: u8,
}

impl LevelsParams {
    /// The composite record, in the per-channel shape.
    pub fn composite(&self) -> LevelsChannel {
        LevelsChannel {
            input_black: self.input_black,
            input_white: self.input_white,
            gamma: self.gamma,
            output_black: self.output_black,
            output_white: self.output_white,
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct CurvesParams {
    /// Monotone composite control points in `(input, output)` order, inclusive
    /// of endpoints, or a dense pencil table with one pair per input code.
    pub points: Vec<(u8, u8)>,
    /// Optional per-channel curves, each in the same `(input, output)` order as
    /// `points`. Applied to their own plane before the composite `points` curve.
    pub red: Option<Vec<(u8, u8)>>,
    pub green: Option<Vec<(u8, u8)>>,
    pub blue: Option<Vec<(u8, u8)>>,
    /// Fourth component for a CMYK document.
    pub black: Option<Vec<(u8, u8)>>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct BrightnessContrastParams {
    pub brightness: i16,
    pub contrast: i16,
    pub use_legacy: bool,
}

impl BrightnessContrastParams {
    /// The (brightness, contrast) slider ranges: −150…150 and −50…100 for the
    /// normal curve, −100…100 for both in legacy mode.
    pub fn ranges(use_legacy: bool) -> ((i16, i16), (i16, i16)) {
        if use_legacy {
            ((-100, 100), (-100, 100))
        } else {
            ((-150, 150), (-50, 100))
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ExposureParams {
    /// Exposure in stops (EV).
    pub exposure: f64,
    pub offset: f64,
    pub gamma: f64,
}

#[derive(Debug, Clone, PartialEq)]
pub struct HueSaturationParams {
    pub hue: i16,
    pub saturation: i16,
    pub lightness: i16,
    /// Absolute Colorize mode (PSD `hue2` flag plus colorization triple).
    pub colorize: bool,
    /// Absolute Colorize hue in degrees `0..=360`.
    pub colorize_hue: i16,
    /// Absolute Colorize saturation in percent `0..=100`.
    pub colorize_saturation: i16,
    /// Colorize lightness in percent `-100..=100`.
    pub colorize_lightness: i16,
    /// The colour ranges (Reds … Magentas) that carry an edit or a moved band;
    /// empty when every range is at its default band with no edit.
    pub ranges: Vec<HueRange>,
}

/// One Hue/Saturation colour range: its hue band in degrees (full effect
/// between the sustain points, ramping to none at the ramp points; a band may
/// wrap through 0) and the Hue / Saturation / Lightness applied within it.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct HueRange {
    /// Which PSD range record this is: Reds = 0 … Magentas = 5.
    pub slot: u8,
    pub begin_ramp: i16,
    pub begin_sustain: i16,
    pub end_sustain: i16,
    pub end_ramp: i16,
    pub hue: i16,
    pub saturation: i16,
    pub lightness: i16,
}

#[derive(Debug, Clone, PartialEq)]
pub struct BlackWhiteParams {
    /// Contributions in percent, matching the CS6 -200…+300 sliders.
    pub red: f64,
    pub yellow: f64,
    pub green: f64,
    pub cyan: f64,
    pub blue: f64,
    pub magenta: f64,
    pub tint: bool,
    /// Tint tone when `tint` is set (spec's Tint colour swatch).
    pub tint_color: [u8; 3],
}

#[derive(Debug, Clone, PartialEq)]
pub struct PhotoFilterParams {
    pub color: [u8; 3],
    pub density: f64,
    pub preserve_luminosity: bool,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ChannelMixerParams {
    pub monochrome: bool,
    /// Output-channel mixes in percent, as `[red, green, blue]` sources.
    pub red: [f64; 3],
    pub green: [f64; 3],
    pub blue: [f64; 3],
    /// Per-output-channel constant in percent.
    pub constant: [f64; 3],
    /// CMYK output rows (C, M, Y, K) over `[C, M, Y, K]` sources.
    pub ink: [[f64; 4]; 4],
    /// Per-output-channel constant in percent for the CMYK rows.
    pub ink_constant: [f64; 4],
}

impl Default for ChannelMixerParams {
    fn default() -> Self {
        Self {
            monochrome: false,
            red: [100.0, 0.0, 0.0],
            green: [0.0, 100.0, 0.0],
            blue: [0.0, 0.0, 100.0],
            constant: [0.0; 3],
            ink: [
                [100.0, 0.0, 0.0, 0.0],
                [0.0, 100.0, 0.0, 0.0],
                [0.0, 0.0, 100.0, 0.0],
                [0.0, 0.0, 0.0, 100.0],
            ],
            ink_constant: [0.0; 4],
        }
    }
}

/// Signed Clarity and Dehaze slider positions, each in -100..=100.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct ClarityDehazeParams {
    pub clarity: i16,
    pub dehaze: i16,
}

impl ClarityDehazeParams {
    pub fn is_valid(self) -> bool {
        (-100..=100).contains(&self.clarity) && (-100..=100).contains(&self.dehaze)
    }
}

/// The Light adjustment (#1517): the Camera Raw Basic panel's Light group.
/// Exposure is in stops (`-5..=5`); the other five are `-100..=100`.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct LightParams {
    pub exposure: f64,
    pub contrast: f64,
    pub highlights: f64,
    pub shadows: f64,
    pub whites: f64,
    pub blacks: f64,
}

impl LightParams {
    /// The six values in control order, as stored in the `PkLt` block.
    pub const fn values(&self) -> [f64; 6] {
        [
            self.exposure,
            self.contrast,
            self.highlights,
            self.shadows,
            self.whites,
            self.blacks,
        ]
    }

    pub const fn from_values(v: [f64; 6]) -> Self {
        Self {
            exposure: v[0],
            contrast: v[1],
            highlights: v[2],
            shadows: v[3],
            whites: v[4],
            blacks: v[5],
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct VibranceParams {
    pub vibrance: i16,
    pub saturation: i16,
}

/// A legacy pointwise adjustment when `local` is absent, otherwise a
/// neighborhood-based Shadows/Highlights operation.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct ShadowsHighlightsParams {
    pub shadows_amount: f64,
    pub highlights_amount: f64,
    pub local: Option<ShadowsHighlightsOptions>,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct ShadowsHighlightsOptions {
    pub shadows_width: f64,
    pub shadows_radius: f64,
    pub highlights_width: f64,
    pub highlights_radius: f64,
    pub brightness: f64,
    pub color_correction: f64,
    pub midtone_contrast: f64,
    pub black_clip: f64,
    pub white_clip: f64,
}

impl ShadowsHighlightsOptions {
    pub const FACTORY: Self = Self {
        shadows_width: 50.0,
        shadows_radius: 30.0,
        highlights_width: 50.0,
        highlights_radius: 30.0,
        brightness: 0.0,
        color_correction: 20.0,
        midtone_contrast: 0.0,
        black_clip: 0.01,
        white_clip: 0.01,
    };

    pub fn is_valid(self) -> bool {
        [self.shadows_width, self.highlights_width]
            .into_iter()
            .all(|v| (0.0..=100.0).contains(&v))
            && [self.shadows_radius, self.highlights_radius]
                .into_iter()
                .all(|v| (0.0..=500.0).contains(&v))
            && [
                self.brightness,
                self.color_correction,
                self.midtone_contrast,
            ]
            .into_iter()
            .all(|v| (-100.0..=100.0).contains(&v))
            && [self.black_clip, self.white_clip]
                .into_iter()
                .all(|v| (0.0..=10.0).contains(&v))
    }
}

impl ShadowsHighlightsParams {
    /// The slot count of a Smart Filter step (`to_slots`).
    pub const SLOTS: usize = 11;

    pub fn is_valid(self) -> bool {
        (0.0..=100.0).contains(&self.shadows_amount)
            && (0.0..=100.0).contains(&self.highlights_amount)
            && self.local.is_none_or(ShadowsHighlightsOptions::is_valid)
    }

    /// The Smart Filter step's slots: the amounts, then the local options in
    /// declaration order. A legacy pointwise value takes the factory options.
    pub fn to_slots(self) -> [f64; Self::SLOTS] {
        let o = self.local.unwrap_or(ShadowsHighlightsOptions::FACTORY);
        [
            self.shadows_amount,
            self.highlights_amount,
            o.shadows_width,
            o.shadows_radius,
            o.highlights_width,
            o.highlights_radius,
            o.brightness,
            o.color_correction,
            o.midtone_contrast,
            o.black_clip,
            o.white_clip,
        ]
    }

    /// The local parameters of `to_slots` output; `None` for the wrong length
    /// or an invalid value.
    pub fn from_slots(slots: &[f64]) -> Option<Self> {
        let s: &[f64; Self::SLOTS] = slots.try_into().ok()?;
        let params = Self {
            shadows_amount: s[0],
            highlights_amount: s[1],
            local: Some(ShadowsHighlightsOptions {
                shadows_width: s[2],
                shadows_radius: s[3],
                highlights_width: s[4],
                highlights_radius: s[5],
                brightness: s[6],
                color_correction: s[7],
                midtone_contrast: s[8],
                black_clip: s[9],
                white_clip: s[10],
            }),
        };
        params.is_valid().then_some(params)
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ColorBalanceParams {
    /// Per-band `[cyan-red, magenta-green, yellow-blue]` shifts, -100…+100.
    pub shadows: [f64; 3],
    pub midtones: [f64; 3],
    pub highlights: [f64; 3],
    pub preserve_luminosity: bool,
}

/// The channel space Color Balance shifts in. The working raster is always
/// RGB; a Lab or CMYK document selects its source space so the three pairs
/// move the channels the Help's readout names.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub enum ColorBalanceMode {
    #[default]
    Rgb,
    Grayscale,
    Lab,
    Cmyk,
}

impl From<crate::ColorMode> for ColorBalanceMode {
    fn from(mode: crate::ColorMode) -> Self {
        match mode {
            crate::ColorMode::Grayscale => Self::Grayscale,
            crate::ColorMode::Lab => Self::Lab,
            crate::ColorMode::Cmyk => Self::Cmyk,
            _ => Self::Rgb,
        }
    }
}

/// How a Selective Color correction scales: relative scales by the source ink,
/// absolute by full scale.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SelectiveColorMethod {
    Relative,
    Absolute,
}

/// One CMYK correction pair of a Selective Color family, each `-100..=100`.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct SelectiveRange {
    pub c: i16,
    pub m: i16,
    pub y: i16,
    pub k: i16,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SelectiveColorParams {
    pub method: SelectiveColorMethod,
    /// Nine ranges in the reference's order: reds, yellows, greens, cyans, blues,
    /// magentas, whites, neutrals, blacks.
    pub ranges: [SelectiveRange; 9],
}

impl Default for SelectiveColorParams {
    fn default() -> Self {
        Self {
            method: SelectiveColorMethod::Relative,
            ranges: [SelectiveRange::default(); 9],
        }
    }
}

/// One colour stop of a [`GradientMapParams`] gradient.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct GradientStop {
    /// PSD gradient position, `0..=4096`.
    pub location: u16,
    pub color: [u8; 3],
}

#[derive(Debug, Clone, PartialEq)]
pub struct GradientMapParams {
    pub stops: Vec<GradientStop>,
    pub reverse: bool,
    /// Opacity stops; empty is opaque. Where the gradient is part transparent
    /// the mapped colour is blended over the original pixel.
    pub transparency: Vec<OpacityStop>,
}

/// One opacity stop of a [`GradientMapParams`] gradient.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct OpacityStop {
    /// PSD gradient position, `0..=4096`.
    pub location: u16,
    /// Percent, `0..=100`.
    pub opacity: u8,
}

/// The geometry of a gradient fill (`GdFl`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum GradientKind {
    Linear,
    Radial,
    Angle,
    Reflected,
    Diamond,
}

/// A gradient fill (`GdFl`): the stops plus the geometry parameters psd-tools
/// reads from the descriptor. Like [`GradientMapParams`] it reuses
/// [`GradientStop`]; unlike a gradient map it is composited over the layer rect
/// rather than applied to the backdrop.
#[derive(Debug, Clone, PartialEq)]
pub struct GradientFillParams {
    pub stops: Vec<GradientStop>,
    pub reverse: bool,
    pub kind: GradientKind,
    pub angle_deg: f32,
    pub scale: f32,
}

/// A pattern fill (`PtFl`): the id of a pattern in the document's pattern
/// library plus the tiling controls. Like [`GradientFillParams`] it is
/// composited over the layer rect rather than applied to the backdrop.
#[derive(Debug, Clone, PartialEq)]
pub struct PatternFillParams {
    pub pattern_id: String,
    /// Tile scale in percent (100 = one pattern pixel per layer pixel).
    pub scale: f32,
    /// Anchor the tile at the layer's top-left when set, else at the document
    /// origin.
    pub link_with_layer: bool,
    /// Pixel offset added to the tiled sample.
    pub origin: (i32, i32),
}

/// The `lookupType` of a Color Lookup (`clrL`) adjustment.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ColorLookupKind {
    /// A 3-D LUT (the only kind this engine renders).
    ThreeDLut,
    AbstractProfile,
    DeviceLinkProfile,
}

/// A parsed 3-D lookup table: `size` grid steps per axis and `size³` RGB points
/// in `.CUBE` order (red index varies fastest, then green, then blue), each
/// component in `0.0..=1.0`.
#[derive(Debug, Clone, PartialEq)]
pub struct Lut3d {
    pub size: usize,
    pub points: Vec<[f32; 3]>,
}

/// A Color Lookup (`clrL`) adjustment. `lookup` is the parsed embedded `.CUBE`
/// for a 3-D LUT; it is `None` for an abstract-profile or device-link kind, a
/// non-`.CUBE` embedded format, or malformed data, and such a layer is a no-op.
#[derive(Debug, Clone, PartialEq)]
pub struct ColorLookupParams {
    pub kind: ColorLookupKind,
    pub lookup: Option<Lut3d>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AutoKind {
    BrightnessContrast,
    Tone,
    Contrast,
    Color,
}

/// Options shared by the Levels/Curves Auto fit and configured direct Auto.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct AutoOptions {
    pub algorithm: AutoKind,
    pub shadow_clip: f64,
    pub highlight_clip: f64,
    pub shadow: [u8; 3],
    pub midtone: [u8; 3],
    pub highlight: [u8; 3],
    pub snap_midtones: bool,
}

impl Default for AutoOptions {
    fn default() -> Self {
        Self {
            algorithm: AutoKind::Tone,
            shadow_clip: 0.1,
            highlight_clip: 0.1,
            shadow: [0; 3],
            midtone: [128; 3],
            highlight: [255; 3],
            snap_midtones: false,
        }
    }
}

/// A single destructive adjustment.
#[derive(Debug, Clone, PartialEq)]
pub enum Adjustment {
    Levels(LevelsParams),
    Curves(CurvesParams),
    BrightnessContrast(BrightnessContrastParams),
    Exposure(ExposureParams),
    HueSaturation(HueSaturationParams),
    BlackWhite(BlackWhiteParams),
    PhotoFilter(PhotoFilterParams),
    ChannelMixer(ChannelMixerParams),
    Vibrance(VibranceParams),
    /// Image > Adjustments > Shadows/Highlights: lifts shadows and pulls
    /// highlights by amount, without a local surround.
    ShadowsHighlights(ShadowsHighlightsParams),
    ColorBalance(ColorBalanceParams),
    SelectiveColor(SelectiveColorParams),
    Auto(AutoKind),
    ConfiguredAuto(AutoOptions),
    Invert,
    Posterize(u8),
    Threshold(u8),
    Desaturate,
    /// Image > Adjustments > Equalize: spread the combined RGB histogram
    /// evenly over 0..=255 (behavioural approximation; CS6's is unpublished).
    Equalize,
    GradientMap(GradientMapParams),
    /// Color Lookup (`clrL`): samples a parsed 3-D lookup, or is a no-op when
    /// [`ColorLookupParams::lookup`] is `None`.
    ColorLookup(ColorLookupParams),
    /// Light (`PkLt`, project-owned): Exposure, Contrast and the four tone
    /// bands, rendered by the kernel shared with Pictura Raw's Basic stage.
    Light(LightParams),
    ClarityDehaze(ClarityDehazeParams),
    /// Image > Adjustments > Replace Color (#164): an HSL shift feathered by
    /// each pixel's colour match to the sampled colours. Dialog-only, so it
    /// has no PSD encoding; native-depth apply refuses it.
    ReplaceColor(ReplaceColorParams),
    /// Image > Adjustments > Match Color (#352): a Lab mean/std transfer from
    /// a source image's statistics, with neutralize / luminance / colour
    /// intensity / fade modifiers. Dialog-only, so it has no PSD encoding;
    /// native-depth apply refuses it.
    MatchColor(MatchColorParams),
    /// Image > Adjustments > Variations (#1859): an approximation of CS6's
    /// thumbnail-grid tonal colour/lightness/saturation adjustment.
    /// Dialog-only and 8-bit only; native-depth apply refuses it.
    Variations(VariationsParams),
}

/// One tonal band of the Variations approximation: a signed RGB colour shift
/// and a signed equal-channel lightness shift, both in percent `-100..=100`.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct VariationsBand {
    pub color: [f64; 3],
    pub lightness: f64,
}

/// Variations' full parameter set: the three tonal bands plus a global
/// saturation shift in percent `-100..=100`.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct VariationsParams {
    pub shadows: VariationsBand,
    pub midtones: VariationsBand,
    pub highlights: VariationsBand,
    pub saturation: f64,
}

impl VariationsParams {
    /// The slot count of a Smart Filter step (`to_slots`).
    pub const SLOTS: usize = 13;

    pub fn is_valid(self) -> bool {
        let in_range = |v: f64| v.is_finite() && (-100.0..=100.0).contains(&v);
        [self.shadows, self.midtones, self.highlights]
            .into_iter()
            .all(|band| band.color.into_iter().all(in_range) && in_range(band.lightness))
            && in_range(self.saturation)
    }

    /// The Smart Filter step's slots: the three bands' colour and lightness,
    /// then saturation.
    pub fn to_slots(self) -> [f64; Self::SLOTS] {
        [
            self.shadows.color[0],
            self.shadows.color[1],
            self.shadows.color[2],
            self.shadows.lightness,
            self.midtones.color[0],
            self.midtones.color[1],
            self.midtones.color[2],
            self.midtones.lightness,
            self.highlights.color[0],
            self.highlights.color[1],
            self.highlights.color[2],
            self.highlights.lightness,
            self.saturation,
        ]
    }

    /// The parameters of `to_slots` output; `None` for the wrong length or an
    /// invalid value.
    pub fn from_slots(slots: &[f64]) -> Option<Self> {
        let s: &[f64; Self::SLOTS] = slots.try_into().ok()?;
        let band = |at: usize| VariationsBand {
            color: [s[at], s[at + 1], s[at + 2]],
            lightness: s[at + 3],
        };
        let params = Self {
            shadows: band(0),
            midtones: band(4),
            highlights: band(8),
            saturation: s[12],
        };
        params.is_valid().then_some(params)
    }
}

/// Per-channel Lab statistics (mean, then standard deviation) of an image,
/// a layer, or a selection of one. Computed by the adjustment statistics kernel.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct MatchColorStats {
    pub mean: [f64; 3],
    pub std: [f64; 3],
}

impl MatchColorStats {
    /// Zeroed statistics: no pixel contributed weight. As the *source* the
    /// kernel short-circuits to an identity (nothing to match); as the
    /// *target* the flat-channel guard keeps the buffer's contrast and only
    /// the source's mean transfers.
    pub const ZERO: MatchColorStats = MatchColorStats {
        mean: [0.0; 3],
        std: [0.0; 3],
    };
}

/// Match Color's full parameter set: the target's and the source's Lab
/// statistics plus the four dialog modifiers. `luminance` and
/// `color_intensity` span `1..=200` percent; `fade` spans `0..=100` percent
/// of the adjustment withheld (0 is the full match, 100 the identity).
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct MatchColorParams {
    pub target: MatchColorStats,
    pub source: MatchColorStats,
    pub neutralize: bool,
    pub luminance: f64,
    pub color_intensity: f64,
    pub fade: f64,
}

/// One eyedropper reading: the document position it was taken at (negative
/// when it was not read off the canvas) plus its RGB.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ReplaceColorSample {
    pub x: i32,
    pub y: i32,
    pub rgb: [u8; 3],
}

/// Replace Color's full parameter set. `fuzziness` is `0..=200`; `hue` is
/// degrees `-180..=180`; `saturation` / `lightness` are `-100..=100`.
#[derive(Debug, Clone, PartialEq)]
pub struct ReplaceColorParams {
    pub samples: Vec<ReplaceColorSample>,
    pub fuzziness: f64,
    pub localized: bool,
    pub hue: f64,
    pub saturation: f64,
    pub lightness: f64,
}

#[derive(Debug, Clone, PartialEq)]
pub enum FillContent {
    Solid([u8; 4]),
    Gradient(GradientFillParams),
    Pattern(PatternFillParams),
}
