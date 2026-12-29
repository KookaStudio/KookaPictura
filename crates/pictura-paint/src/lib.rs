//! Brush engine primitives: stroke configuration, dab spacing, and tip coverage.

pub mod art_history;
pub mod bristle;
pub mod bristle_preview;
pub mod bucket;
pub mod dynamics;
pub mod eraser;
mod fill;
mod fill_native;
mod fill_uniform;
pub mod focus;
pub mod gradient;
pub mod healing;
pub mod media_tip;
pub mod mixer;
pub mod pattern;
pub mod replace;
pub mod scripted;
pub mod smudge;
pub mod spacing;
pub mod stamp;
pub mod stroke;
pub mod texture;
pub mod tip;
pub mod tone;
mod tone_native;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Rgba {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum PaintMode {
    Normal,
    Dissolve,
    Behind,
    Clear,
    Multiply,
}

#[derive(Clone, Copy, Debug)]
pub struct StrokeSample {
    pub x: f32,
    pub y: f32,
    pub pressure: f32,
}

#[derive(Clone, Copy, Debug)]
pub struct StrokeConfig {
    pub color: Rgba,
    pub background: Rgba,
    pub diameter: u32,
    pub hardness: u8,
    pub roundness: u8,
    pub angle_deg: i32,
    pub spacing: spacing::SpacingMode,
    pub opacity: u8,
    pub flow: u8,
    pub mode: PaintMode,
    pub aliased: bool,
    /// A hard square tip `diameter` wide (the Eraser's Block mode); roundness,
    /// angle, hardness, and aliasing do not apply. The square covers exactly
    /// `diameter` pixels along each axis, whatever the dab's position in its
    /// pixel.
    pub square: bool,
    /// Scattering and Shape Dynamics, per step: `count` dabs (1–16), each
    /// offset up to `scatter` % of the diameter in both axes, shrunk by up to
    /// `size_jitter` %, turned by up to ±`angle_jitter`°, and flattened by up
    /// to `roundness_jitter` %. The Paint stroke only; per-dab tools ignore it.
    pub scatter: u16,
    pub count: u8,
    pub size_jitter: u8,
    pub angle_jitter: u16,
    pub roundness_jitter: u8,
    /// A fixed per-pixel coverage drop in `0..=100` %, keyed to the layer
    /// coordinates: the pencil's paper grain. 0 is off.
    pub grain: u8,
    /// Wet Edges: the accumulated coverage goes through [`tip::wet_edge`], so a
    /// built-up interior paints lighter than its partially covered rim.
    pub wet_edges: bool,
    /// Noise: the soft edge of the accumulated coverage takes a fixed
    /// per-pixel variation ([`tip::noise_edge`]); full and empty coverage are
    /// left alone.
    pub noise: bool,
    /// Smoothing: the path between samples follows a curve through them
    /// instead of straight segments.
    pub smoothing: bool,
    pub flip_x: bool,
    pub flip_y: bool,
    pub auto_erase: bool,
    /// Scale each dab's diameter by the sample pressure (the options bar's
    /// "Always use Pressure for Size"). Off leaves pressure out of the size.
    pub pressure_size: bool,
    /// Scale each dab's flow and opacity cap by the sample pressure (the
    /// options bar's "Always use Pressure for Opacity").
    pub pressure_opacity: bool,
    /// Shape Dynamics, Scattering, Texture, Dual Brush, Color Dynamics,
    /// Transfer, and Brush Pose.
    pub dynamics: dynamics::Dynamics,
    /// A bristle tip: the dab is the union of individual bristle tracks instead
    /// of one smooth profile. `None` is the smooth tip every other brush uses.
    pub bristle: Option<bristle::BristleTip>,
    /// The projected pen tilt a bristle dab leans by. The stroke sets it per
    /// dab from Brush Projection; see [`bristle::BristleTip::tracks`].
    pub bristle_lean: [f32; 2],
    pub media_tip: Option<media_tip::MediaTip>,
}

impl StrokeConfig {
    /// Clamp every field: diameter 1..=5000, hardness/opacity/flow/roundness 0..=100, angle
    /// -180..=180, and the dynamics to their ranges.
    pub fn sanitized(&self) -> StrokeConfig {
        StrokeConfig {
            diameter: self.diameter.clamp(1, 5000),
            hardness: self.hardness.min(100),
            roundness: self.roundness.min(100),
            angle_deg: self.angle_deg.clamp(-180, 180),
            opacity: self.opacity.min(100),
            flow: self.flow.min(100),
            scatter: self.scatter.min(1000),
            count: self.count.clamp(1, 16),
            size_jitter: self.size_jitter.min(100),
            angle_jitter: self.angle_jitter.min(180),
            roundness_jitter: self.roundness_jitter.min(100),
            grain: self.grain.min(100),
            dynamics: self.dynamics.sanitized(),
            bristle: self
                .bristle
                .filter(|_| self.media_tip.is_none())
                .map(bristle::BristleTip::sanitized),
            media_tip: self
                .media_tip
                .filter(|_| !self.square)
                .map(media_tip::MediaTip::sanitized),
            ..*self
        }
    }

    /// This config with one sample's pressure applied: the diameter and/or the
    /// flow and opacity cap scale by `pressure` (clamped to 0..=1). The stroke
    /// keeps its own config, so the next sample starts from the same values.
    pub fn pressure_scaled(&self, pressure: f32) -> StrokeConfig {
        let p = pressure.clamp(0.0, 1.0);
        let mut cfg = *self;
        if cfg.pressure_size {
            cfg.diameter = ((cfg.diameter as f32 * p).round() as u32).max(1);
        }
        if cfg.pressure_opacity {
            cfg.flow = (cfg.flow as f32 * p).round() as u8;
            cfg.opacity = (cfg.opacity as f32 * p).round() as u8;
        }
        cfg
    }
}

impl Default for StrokeConfig {
    fn default() -> Self {
        Self {
            color: Rgba {
                r: 0,
                g: 0,
                b: 0,
                a: 255,
            },
            background: Rgba {
                r: 255,
                g: 255,
                b: 255,
                a: 255,
            },
            diameter: 12,
            hardness: 100,
            roundness: 100,
            angle_deg: 0,
            spacing: spacing::SpacingMode::Fixed(25),
            opacity: 100,
            flow: 100,
            mode: PaintMode::Normal,
            aliased: false,
            square: false,
            scatter: 0,
            count: 1,
            size_jitter: 0,
            angle_jitter: 0,
            roundness_jitter: 0,
            grain: 0,
            wet_edges: false,
            noise: false,
            smoothing: false,
            flip_x: false,
            flip_y: false,
            auto_erase: false,
            pressure_size: false,
            pressure_opacity: false,
            dynamics: dynamics::Dynamics::default(),
            bristle: None,
            bristle_lean: [0.0; 2],
            media_tip: None,
        }
    }
}

pub use bristle::{BristleDab, BristleShape, BristleTip};
pub use fill::Alpha;
pub use healing::HealStroke;
pub use stroke::{paint_stroke, Coverage, PaintError, Stroke, StrokeKind, StrokeOutcome};
pub use tip::{noise_edge, tip_coverage, wet_edge};

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sanitized_clamps_out_of_range_fields() {
        let cfg = StrokeConfig {
            diameter: 99999,
            hardness: 200,
            roundness: 200,
            angle_deg: 400,
            opacity: 250,
            flow: 250,
            ..StrokeConfig::default()
        }
        .sanitized();
        assert_eq!(cfg.diameter, 5000);
        assert_eq!(cfg.hardness, 100);
        assert_eq!(cfg.roundness, 100);
        assert_eq!(cfg.opacity, 100);
        assert_eq!(cfg.flow, 100);
        assert_eq!(cfg.angle_deg, 180);
    }

    #[test]
    fn sanitized_clamps_low_and_negative() {
        let cfg = StrokeConfig {
            diameter: 0,
            angle_deg: -400,
            ..StrokeConfig::default()
        }
        .sanitized();
        assert_eq!(cfg.diameter, 1);
        assert_eq!(cfg.angle_deg, -180);
    }

    #[test]
    fn default_matches_cs6_basics() {
        let cfg = StrokeConfig::default();
        assert_eq!(cfg.diameter, 12);
        assert_eq!(cfg.hardness, 100);
        assert_eq!(cfg.roundness, 100);
        assert_eq!(cfg.spacing, spacing::SpacingMode::Fixed(25));
        assert_eq!(
            cfg.color,
            Rgba {
                r: 0,
                g: 0,
                b: 0,
                a: 255
            }
        );
        assert_eq!(
            cfg.background,
            Rgba {
                r: 255,
                g: 255,
                b: 255,
                a: 255
            }
        );
    }
}
